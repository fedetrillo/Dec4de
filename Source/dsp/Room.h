// Room.h - small natural room for after the cabinet (mono in -> stereo out).
//
//   pre-delay -> early reflections (12 taps per side, wall absorption, decorrelated L/R)
//             -> input diffusion (4 allpasses) -> 8-line FDN late tail
//                (Householder, per-line HF damping, slow delay modulation against metallic ringing)
//   wet = early + late (late fades in behind the early pattern), high-passed so the low end stays tight
//
// SIZE 0..1: vocal booth -> small studio live room. Lengths and RT60 scale with it.
#pragma once
#include "Filters.h"
#include <vector>
#include <array>

namespace decade
{

class Room
{
public:
    static constexpr int L = 8;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // late lines: up to 2.2x their base length (+ modulation headroom)
        const int maxLate = (int) std::ceil (fs * 0.001 * kLateMs[L - 1] * 2.3) + 64;
        for (auto& b : late) b.assign ((size_t) maxLate, 0.0);
        er.assign ((size_t) std::ceil (fs * 0.095) + 8, 0.0);              // pre-delay + early taps
        for (int i = 0; i < 4; ++i) ap[i].assign ((size_t) std::ceil (fs * 0.001 * kApMs[i] * 2.3) + 4, 0.0);
        for (int i = 0; i < L; ++i) lfoPhase[i] = 0.37 * i;
        wetHpL.setHighPass (fs, 140.0, 0.707); wetHpR.setHighPass (fs, 140.0, 0.707);
        erLpL.setLowPass (fs, 6500.0); erLpR.setLowPass (fs, 6500.0);
        size = -1.0;
        setSize (0.4);
        reset();
    }

    void reset()
    {
        for (auto& b : late) std::fill (b.begin(), b.end(), 0.0);
        std::fill (er.begin(), er.end(), 0.0);
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.0);
        for (auto& d : damp) d.reset();
        wetHpL.reset(); wetHpR.reset(); erLpL.reset(); erLpR.reset();
        lateIdx = 0; erIdx = 0; for (auto& i : apIdx) i = 0;
    }

    // 0..1 : small booth -> live room
    void setSize (double s)
    {
        s = std::clamp (s, 0.0, 1.0);
        if (std::abs (s - size) < 1e-4) return;
        size = s;
        const double scale = 0.55 + 1.45 * s;                   // room dimension factor
        const double rt60 = 0.22 + 0.95 * s * s + 0.18 * s;      // seconds
        const double dampHz = 9000.0 - 5000.0 * s;               // bigger rooms are darker in the tail
        preDelay = (int) (fs * 0.001 * (2.0 + 9.0 * s));

        // early reflections: image-source-like pattern, gain ~ 1/distance, alternated L/R
        for (int k = 0; k < kTaps; ++k)
        {
            const double msL = kErMs[k] * scale, msR = kErMs[(k + 5) % kTaps] * scale * 1.07;
            erTapL[k] = std::min ((int) er.size() - 2, preDelay + (int) (fs * 0.001 * msL));
            erTapR[k] = std::min ((int) er.size() - 2, preDelay + (int) (fs * 0.001 * msR));
            erGainL[k] = kErGain[k] * (k & 1 ? -1.0 : 1.0);
            erGainR[k] = kErGain[(k + 5) % kTaps] * (k & 2 ? -1.0 : 1.0);
        }
        // late tail
        for (int i = 0; i < L; ++i)
        {
            lateLen[i] = std::min ((int) late[i].size() - 40, std::max (16, (int) (fs * 0.001 * kLateMs[i] * scale)));
            g[i] = std::pow (10.0, -3.0 * lateLen[i] / (rt60 * fs));
            damp[i].setLowPass (fs, dampHz);
        }
        for (int i = 0; i < 4; ++i) apLen[i] = std::max (4, std::min ((int) ap[i].size() - 2, (int) (fs * 0.001 * kApMs[i] * scale)));
        lateGain = 0.55 + 0.25 * s;
    }

    inline void process (double x, double& outL, double& outR)
    {
        // ---- pre-delay + early reflections
        const int en = (int) er.size();
        er[(size_t) erIdx] = x;
        double eL = 0.0, eR = 0.0;
        for (int k = 0; k < kTaps; ++k)
        {
            int rl = erIdx - erTapL[k]; if (rl < 0) rl += en;
            int rr = erIdx - erTapR[k]; if (rr < 0) rr += en;
            eL += erGainL[k] * er[(size_t) rl];
            eR += erGainR[k] * er[(size_t) rr];
        }
        int rp = erIdx - preDelay; if (rp < 0) rp += en;
        const double direct = er[(size_t) rp];
        if (++erIdx >= en) erIdx = 0;
        eL = erLpL.lowPass (eL); eR = erLpR.lowPass (eR);     // wall absorption

        // ---- input diffusion (Schroeder allpasses) feeding the tail
        double d = 0.5 * direct + 0.25 * (eL + eR);
        for (int i = 0; i < 4; ++i)
        {
            auto& b = ap[i];
            const int n = (int) b.size();
            int r = apIdx[i] - apLen[i]; if (r < 0) r += n;
            const double del = b[(size_t) r];
            const double v = d + kApG * del;
            b[(size_t) apIdx[i]] = v;
            d = del - kApG * v;
            if (++apIdx[i] >= n) apIdx[i] = 0;
        }

        // ---- late FDN with modulated, damped lines
        std::array<double, L> o;
        double sum = 0.0;
        const int n = (int) late[0].size();
        for (int i = 0; i < L; ++i)
        {
            // slow modulation (0.2..0.9 Hz, +-0.35 ms) on the read position
            lfoPhase[i] += kLfoHz[i] / fs; if (lfoPhase[i] >= 1.0) lfoPhase[i] -= 1.0;
            const double mod = (i < 4 ? 1.0 : 0.6) * 0.00035 * fs * std::sin (6.283185307179586 * lfoPhase[i]);
            const double pos = (double) lateIdx - (double) lateLen[i] - mod;
            double fp = std::floor (pos);
            const double fr = pos - fp;
            int r0 = (int) fp; while (r0 < 0) r0 += n;
            int r1 = r0 + 1; if (r1 >= n) r1 -= n;
            const double rd = late[i][(size_t) r0] * (1.0 - fr) + late[i][(size_t) r1] * fr;
            o[i] = damp[i].lowPass (rd) * g[i];
            sum += o[i];
        }
        const double hh = 2.0 / L * sum;    // Householder reflection
        double tL = 0.0, tR = 0.0;
        for (int i = 0; i < L; ++i)
        {
            late[i][(size_t) lateIdx] = (o[i] - hh) + ((i & 1) ? -d : d);
            tL += o[i] * kOutL[i];
            tR += o[i] * kOutR[i];
        }
        if (++lateIdx >= n) lateIdx = 0;

        // 0.4: same wet level as the previous room, so MIX settings carry over
        outL = 0.4 * wetHpL.process (0.9 * eL + lateGain * 0.5 * tL);
        outR = 0.4 * wetHpR.process (0.9 * eR + lateGain * 0.5 * tR);
    }

private:
    static constexpr int kTaps = 12;
    // early reflection times (ms, before SIZE scaling) and relative gains
    static constexpr double kErMs[kTaps]   = { 3.1, 4.7, 6.2, 7.9, 9.4, 11.3, 13.8, 16.1, 18.9, 22.4, 26.3, 30.8 };
    static constexpr double kErGain[kTaps] = { 0.42, 0.36, 0.33, 0.29, 0.26, 0.23, 0.20, 0.17, 0.15, 0.12, 0.10, 0.08 };
    static constexpr double kLateMs[L] = { 29.7, 37.1, 41.3, 47.9, 53.3, 59.9, 67.1, 73.7 };
    static constexpr double kLfoHz[L]  = { 0.21, 0.37, 0.53, 0.71, 0.29, 0.47, 0.63, 0.89 };
    static constexpr double kOutL[L]   = { 1, -1, 1, 0, 1, 0, -1, 1 };
    static constexpr double kOutR[L]   = { 0, 1, -1, 1, -1, 1, 0, 1 };
    static constexpr double kApMs[4]   = { 1.3, 2.1, 3.3, 4.7 };
    static constexpr double kApG = 0.62;

    double fs = 48000, size = -1, lateGain = 0.6;
    std::array<std::vector<double>, L> late;
    std::array<int, L> lateLen {};
    std::array<double, L> g {}, lfoPhase {};
    std::array<OnePole, L> damp;
    std::vector<double> er;
    std::array<std::vector<double>, 4> ap;
    std::array<int, 4> apLen {}, apIdx {};
    int erTapL[kTaps] {}, erTapR[kTaps] {};
    double erGainL[kTaps] {}, erGainR[kTaps] {};
    Biquad wetHpL, wetHpR;
    OnePole erLpL, erLpR;
    int preDelay = 0, erIdx = 0, lateIdx = 0;
};

// Final low-cut / high-cut (12 dB/oct each). Out of the way at their extremes.
class OutputFilter
{
public:
    void prepare (double sampleRate) { fs = sampleRate; hpHz = lpHz = -1; reset(); }
    void reset() { for (auto& b : hp) b.reset(); for (auto& b : lp) b.reset(); }
    void set (double lowCutHz, double highCutHz)
    {
        hpOn = lowCutHz > 20.5;
        lpOn = highCutHz < 19500.0;
        if (hpOn && std::abs (lowCutHz - hpHz) > 0.05) { hpHz = lowCutHz; for (auto& b : hp) b.setHighPass (fs, lowCutHz, 0.707); }
        if (lpOn && std::abs (highCutHz - lpHz) > 0.5) { lpHz = highCutHz; for (auto& b : lp) b.setLowPass (fs, std::min (highCutHz, 0.45 * fs), 0.707); }
    }
    inline double process (double x, int ch)
    {
        if (hpOn) x = hp[ch].process (x);
        if (lpOn) x = lp[ch].process (x);
        return x;
    }
private:
    double fs = 48000, hpHz = -1, lpHz = -1;
    bool hpOn = false, lpOn = false;
    Biquad hp[2], lp[2];
};

} // namespace decade
