// AdvLimiter.h - the output limiter with its controls exposed ("advanced mode" of G2S7):
// GAIN into it (push for loudness), CEILING, RELEASE (or AUTO: fast on transients, slow on
// sustained material), and an optional SOFT CLIP stage ahead of it that rounds the peaks off
// so the limiter has less to do. Stereo-linked, fixed 1.5 ms look-ahead (latency never moves).
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace decade
{

class AdvLimiter
{
public:
    struct Params { double gainDb = 0.0, ceilingDb = -0.3, releaseMs = 80.0; bool autoRelease = false, softClip = false; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        look = std::max (1, (int) std::round (0.0015 * fs));
        bufL.assign ((size_t) look + 1, 0.0f);
        bufR.assign ((size_t) look + 1, 0.0f);
        peaks.assign ((size_t) look + 1, 0.0f);
        set (par);
        reset();
    }
    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        std::fill (peaks.begin(), peaks.end(), 0.0f);
        pos = 0; gain = 1.0f; reduction = 0.0f; slowEnv = 1.0f;
    }
    int latency() const { return look; }

    void set (const Params& p)
    {
        par = p;
        pre = (float) std::pow (10.0, p.gainDb / 20.0);
        ceiling = (float) std::pow (10.0, std::min (p.ceilingDb, 0.0) / 20.0);
        rel = (float) std::exp (-1.0 / (0.001 * std::clamp (p.releaseMs, 1.0, 2000.0) * fs));
        relFast = (float) std::exp (-1.0 / (0.020 * fs));
        relSlow = (float) std::exp (-1.0 / (0.600 * fs));
        relMid = (float) std::exp (-1.0 / (0.300 * fs));
    }

    inline void process (float& l, float& r, bool active = true)
    {
        if (! active) { reduction = 0.0f; return; }
        l *= pre; r *= pre;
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
        bufL[(size_t) pos] = l; bufR[(size_t) pos] = r; peaks[(size_t) pos] = pk;
        const int rd = (pos + 1) % (look + 1);
        float wmax = 0.0f;
        for (float p : peaks) wmax = std::max (wmax, p);
        const float target = wmax > ceiling ? ceiling / wmax : 1.0f;
        if (target < gain) gain = target;
        else if (par.autoRelease)
        {   // fast release on short peaks, slow when the limiter has been working for a while
            slowEnv = target < slowEnv ? slowEnv + 0.02f * (target - slowEnv) : target + relSlow * (slowEnv - target);
            const float rr = slowEnv < 0.85f ? relMid : relFast;
            gain = target + rr * (gain - target);
        }
        else gain = target + rel * (gain - target);
        l = std::clamp (bufL[(size_t) rd] * gain, -ceiling, ceiling);
        r = std::clamp (bufR[(size_t) rd] * gain, -ceiling, ceiling);
        reduction = 1.0f - gain;
        pos = rd;
    }
    float gainReduction() const { return reduction; }

private:
    double fs = 48000;
    Params par;
    int look = 72, pos = 0;
    float pre = 1.0f, ceiling = 0.966f, rel = 0.999f, relFast = 0.99f, relSlow = 0.9999f, relMid = 0.9998f, gain = 1.0f, reduction = 0.0f, slowEnv = 1.0f;
    std::vector<float> bufL, bufR, peaks;
};

} // namespace decade
