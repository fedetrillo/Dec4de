// AdvLimiter.h - the output limiter with its controls exposed ("advanced mode" of G2S7):
// GAIN into it (push for loudness), CEILING, RELEASE (or AUTO: fast on transients, slow on
// sustained material), and an optional SOFT CLIP stage ahead of it that rounds the peaks off
// so the limiter has less to do. Stereo-linked, fixed 1.5 ms look-ahead (latency never moves).
// The gain comes down along those 1.5 ms and is there when the peak is: it used to drop all at once, which clicks.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace decade
{

class AdvLimiter
{
public:
    struct Params { double gainDb = 0.0, ceilingDb = -0.3, releaseMs = 80.0, softness = 0.5; bool autoRelease = false, softClip = false, clipper = false; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        look = std::max (1, (int) std::round (0.0015 * fs));
        bufL.assign ((size_t) look + 1, 0.0f);
        bufR.assign ((size_t) look + 1, 0.0f);
        peaks.assign ((size_t) look + 1, 0.0f);
        ramp.assign ((size_t) look, 1.0f);
        set (par);
        reset();
    }
    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        std::fill (peaks.begin(), peaks.end(), 0.0f); std::fill (ramp.begin(), ramp.end(), 1.0f); rampSum = look; rampAt = 0; highest = 0.0f;
        pos = 0; gain = 1.0f; fresh = true; reduction = 0.0f; inHold = outHold = 0.0f; slowEnv = 1.0f; xPrev[0] = xPrev[1] = 0.0; fPrev[0] = fPrev[1] = 0.0;
    }
    int latency() const { return look; }

    void set (const Params& p)
    {
        par = p;
        preTo = (float) std::pow (10.0, p.gainDb / 20.0);
        ceilingTo = (float) std::pow (10.0, std::min (p.ceilingDb, 0.0) / 20.0);
        glide = (float) (1.0 - std::exp (-1.0 / (0.005 * fs)));
        rel = (float) std::exp (-1.0 / (0.001 * std::clamp (p.releaseMs, 1.0, 2000.0) * fs));
        relFast = (float) std::exp (-1.0 / (0.020 * fs));
        relSlow = (float) std::exp (-1.0 / (0.600 * fs));
        relMid = (float) std::exp (-1.0 / (0.300 * fs));
    }

    inline void process (float& l, float& r, bool active = true)
    {
        // GAIN and CEILING glide to where their knobs are; before the first sample they are there already
        const float to = active ? preTo : 1.0f;
        if (fresh) { fresh = false; pre = to; ceiling = ceilingTo; }
        if (pre != to) { pre += glide * (to - pre); if (std::abs (pre - to) < 1.0e-4f * to) pre = to; }
        if (ceiling != ceilingTo) { ceiling += glide * (ceilingTo - ceiling); if (std::abs (ceiling - ceilingTo) < 1.0e-4f) ceiling = ceilingTo; }
        if (! active)
        {   // off: still through the look-ahead delay, so the reported latency holds and switching is click-free
            bufL[(size_t) pos] = l * pre; bufR[(size_t) pos] = r * pre; peaks[(size_t) pos] = 0.0f;
            const int rd = (pos + 1) % (look + 1);
            if (gain != 1.0f) { gain += glide * (1.0f - gain); if (gain > 0.9999f) gain = 1.0f; }
            const float g = eased (gain); highest = 0.0f;
            l = bufL[(size_t) rd] * g; r = bufR[(size_t) rd] * g;
            pos = rd; reduction = 0.0f;
            return;
        }
        l *= pre; r *= pre;
        if (par.clipper)
        {   // clipper: no gain riding, every peak is cut at the ceiling (anti-aliased), through the
            // same look-ahead delay so the latency does not move between modes
            const float inPk = std::max (std::abs (l), std::abs (r));
            l = (float) clip (l, 0); r = (float) clip (r, 1);
            const float outPk = std::max (std::abs (l), std::abs (r));
            bufL[(size_t) pos] = l; bufR[(size_t) pos] = r; peaks[(size_t) pos] = 0.0f;
            const int rd = (pos + 1) % (look + 1);
            l = std::clamp (bufL[(size_t) rd], -ceiling, ceiling);
            r = std::clamp (bufR[(size_t) rd], -ceiling, ceiling);
            // meter: held peaks in against held peaks out (sample by sample, the zero crossings read as huge cuts)
            inHold = std::max (inPk, inHold * 0.9995f); outHold = std::max (outPk, outHold * 0.9995f);
            reduction = inHold > outHold && inHold > 1e-6f ? 1.0f - outHold / inHold : 0.0f;
            gain = 1.0f; eased (1.0f); highest = 0.0f;
            pos = rd;
            return;
        }
        if (par.softClip)
        {   // rounds off everything above about -6 dB under the ceiling, unity below
            auto sc = [this] (float x)
            {
                const float t = 0.5f * ceiling, a = std::abs (x);
                if (a <= t) return x;
                const float y = t + (ceiling * 1.12f - t) * std::tanh ((a - t) / (ceiling * 1.12f - t));
                return std::copysign (y, x);
            };
            l = sc (l); r = sc (r);
        }
        const float pk = std::max (std::abs (l), std::abs (r));
        const float leaving = peaks[(size_t) pos];
        bufL[(size_t) pos] = l; bufR[(size_t) pos] = r; peaks[(size_t) pos] = pk;
        const int rd = (pos + 1) % (look + 1);
        if (pk >= highest) highest = pk;
        else if (leaving >= highest) highest = *std::max_element (peaks.begin(), peaks.end());
        const float target = highest > ceiling ? ceiling / highest : 1.0f;
        if (target < gain) gain = target;
        else if (par.autoRelease)
        {   // fast release on short peaks, slow when the limiter has been working for a while
            slowEnv = target < slowEnv ? slowEnv + 0.02f * (target - slowEnv) : target + relSlow * (slowEnv - target);
            const float rr = slowEnv < 0.85f ? relMid : relFast;
            gain = target + rr * (gain - target);
        }
        else gain = target + rel * (gain - target);
        const float g = eased (gain);
        l = std::clamp (bufL[(size_t) rd] * g, -ceiling, ceiling);
        r = std::clamp (bufR[(size_t) rd] * g, -ceiling, ceiling);
        reduction = 1.0f - g;
        pos = rd;
    }
    float gainReduction() const { return reduction; }

private:
    // the mean of the last 1.5 ms of gain: a drop becomes a straight way down, over before its peak comes out
    inline float eased (float g)
    {
        rampSum += (double) g - ramp[(size_t) rampAt]; ramp[(size_t) rampAt] = g;
        if (++rampAt >= look) { rampAt = 0; double s = 0.0; for (float x : ramp) s += x; rampSum = s; }       // rounding never piles up
        return (float) (rampSum / look);
    }

    // soft-knee clip, normalised to a ceiling of 1: SOFTNESS 0 = hard clip, 1 = tanh. First-order
    // antiderivative anti-aliasing (ADAA) keeps the clipped edges from folding back as noise.
    static inline double fHard (double x) { return std::clamp (x, -1.0, 1.0); }
    static inline double FHard (double x) { const double a = std::abs (x); return a <= 1.0 ? 0.5 * x * x : a - 0.5; }
    static inline double fSoft (double x) { return std::tanh (x); }
    static inline double FSoft (double x) { const double a = std::abs (x); return a > 18.0 ? a - 0.6931471805599453 : std::log (std::cosh (x)); }
    inline double shape (double x) const { const double s = par.softness; return (1.0 - s) * fHard (x) + s * fSoft (x); }
    inline double antider (double x) const { const double s = par.softness; return (1.0 - s) * FHard (x) + s * FSoft (x); }
    inline double clip (double x, int ch)
    {
        const double c = ceiling, u = x / c;
        const double Fu = antider (u);
        double y;
        const double d = u - xPrev[ch];
        if (std::abs (d) < 1e-5) y = shape (0.5 * (u + xPrev[ch]));
        else y = (Fu - fPrev[ch]) / d;
        xPrev[ch] = u; fPrev[ch] = Fu;
        return y * c;
    }
    double xPrev[2] { 0.0, 0.0 }, fPrev[2] { 0.0, 0.0 };

    double fs = 48000;
    Params par;
    int look = 72, pos = 0;
    bool fresh = true;
    float pre = 1.0f, preTo = 1.0f, ceiling = 0.966f, ceilingTo = 0.966f, glide = 0.004f, rel = 0.999f, relFast = 0.99f, relSlow = 0.9999f, relMid = 0.9998f, gain = 1.0f, reduction = 0.0f, slowEnv = 1.0f, inHold = 0.0f, outHold = 0.0f;
    std::vector<float> bufL, bufR, peaks, ramp;
    double rampSum = 72.0;
    int rampAt = 0;
    float highest = 0.0f;
};

} // namespace decade
