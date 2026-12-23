// SlapBack.h - a single echo out of a bucket brigade: Electro-Harmonix Slap Back Echo EH-4700, from its schematic (1978).
//
//   in      220k, 0.1u -> half a 4558 turned over, 1M // 47p: x4.5, nothing much above 3.4 kHz -> 2k2 // 0.18u over 1k8: treble lifted 7 dB
//   delay   SAD1024A, its two halves in series: 512 samples. A unijunction and a 4013 clock it at 7.9 kHz (65 ms) or, with the switch
//           closed, 11.4 kHz (45 ms). What lies above half of that folds back down: the grain of the echo is that
//   filter  16k, 27k, 9k1, 0.015u, 0.018u round the other half of the 4558: 1 kHz with a hump of 2 dB -> 240R, 0.15u
//   out     BLEND 10k linear between the two -> 15k over 12k + 0.012u, which takes the 7 dB back off -> 0.0022u
//   The straight sound comes out flat and twice as loud; there are no repeats in the circuit.
//
// Not on the drawing: GAIN (the reissue's: up to 20 dB more ahead of everything; 0 = as drawn), REPEATS (an addition; 0 = as drawn), FILTER
// off (the big box had that switch: here it opens the filter to 3 kHz), 100 ms (the reissue's third time). Past that the clock stays and the
// line grows, as if there were more chips. Chosen here: where the chip clips (1.6 V), its losses and its noise.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Filters.h"

namespace decade
{
class SlapBack
{
public:
    struct Params { double gain = 0.0, blend = 0.5, repeats = 0.0, ms = 65.0; bool filter = true; };
    struct Extra { double sway = 0.0, wear = 0.0, hiss = 0.0, dry = 1.0; bool run = true, send = true; };       // for the echo suite
    static constexpr int kStages = 512;
    static constexpr double kSlowest = kStages / 0.100, kMaxMs = 4000.0;

    void prepare (double rate)
    {
        fs = rate; int n = 1; while (n < (int) (kSlowest * kMaxMs * 0.001) + 16) n <<= 1; line.assign ((size_t) n, 0.0f); mask = n - 1;
        hpIn.setLowPass (fs, 7.2); lpIn.setLowPass (fs, 3386.0); lift.setLowPass (fs, 893.0); lpOut.setLowPass (fs, 4420.0); lpJack.setLowPass (fs, 10800.0); drift[0].setLowPass (fs, 1.5); drift[1].setLowPass (fs, 1.5);
        slew = 1.0 - std::exp (-1.0 / (0.012 * fs)); belt = 1.0 - std::exp (-1.0 / (0.05 * fs)); reset();
    }
    void reset()
    {
        std::fill (line.begin(), line.end(), 0.0f); w = 0; ph = held = last = back = 0.0; p = want; e = ex; run = ex.run ? 1.0 : 0.0; sent = ex.send ? 1.0 : 0.0; open = want.filter ? 0.0 : 1.0; drop.reset();
        for (auto* f : { &hpIn, &lpIn, &lift, &lpOut, &lpJack, &drift[0], &drift[1] }) f->reset();
        sk[0].reset(); sk[1].reset(); tilt.reset(); tick = 0; tune();
    }
    void set (const Params& np) { want = np; want.ms = std::clamp (np.ms, 5.0, kMaxMs); }         // every chunk; everything glides by itself
    void set (const Params& np, const Extra& ne) { set (np); ex = ne; }

    // volts in, volts out
    double process (double x)
    {
        if ((++tick & 15) == 0) tune();
        double v = lpIn.lowPass (hpIn.highPass (x)) * amp; v = clip (v, 7.0);
        v -= 0.55 * lift.lowPass (v);                                       // the lift: 0.45 below 400 Hz, 1 above 900
        // ---- the chip
        run = std::clamp (run + (ex.run ? 1.0 / 0.15 : -1.0 / 0.5) / fs, 0.0, 1.0); sent += slew * ((ex.send ? 1.0 : 0.0) - sent);
        const double in = v * sent + back; ph += step * run * (1.0 + sway * drift[1].lowPass (drift[0].lowPass (noise())));
        if (ph >= 1.0)
        {
            ph -= 1.0; const double t = std::min (1.0, ph / std::max (1e-9, step * run)), s = in + (last - in) * t;       // where between two samples the clock fell
            line[(size_t) (++w & (unsigned) mask)] = (float) (clip (s, limit) + grain * noise());
            const int i = (int) length; const double f = length - i, a = line[(size_t) ((w - (unsigned) i) & (unsigned) mask)], b = line[(size_t) ((w - (unsigned) i - 1u) & (unsigned) mask)];
            held = drop.lowPass (a + f * (b - a));                          // what each bucket leaves behind
        }
        last = in;
        // ---- the filter; both stand ready so that the switch does not click
        const double out = 1.53 * held * std::min (1.0, 2.0 * run), wet = lpOut.lowPass ((1.0 - open) * sk[0].process (out) + open * sk[1].process (out));
        back = regen * wet;
        const double mix = e.dry * v * (1.0 - p.blend) + wet * p.blend;
        return lpJack.lowPass (mix - cut * tilt.highPass (mix));
    }
    double echo() const { return held; }

private:
    static double clip (double v, double lim) { const double a = std::abs (v), k = 0.6 * lim; if (a <= k) return v; const double y = k + (lim - k) * std::tanh ((a - k) / (lim - k)); return v > 0 ? y : -y; }
    double noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (double) seed * (2.0 / 4294967296.0) - 1.0; }
    void tune()
    {
        const double g = tick == 0 ? 1.0 : 1.0 - std::pow (1.0 - slew, 16.0), b = tick == 0 ? 1.0 : 1.0 - std::pow (1.0 - belt, 16.0); auto go = [g] (double& a, double to) { a += g * (to - a); };
        go (p.gain, want.gain); go (p.blend, want.blend); go (p.repeats, want.repeats); go (e.dry, ex.dry); go (e.hiss, ex.hiss); go (e.wear, ex.wear); go (open, want.filter ? 0.0 : 1.0); p.ms += b * (want.ms - p.ms);
        amp = 4.5454 * std::pow (10.0, p.gain); regen = 0.60 * p.repeats;
        const double fclk = std::max (kSlowest, kStages / (p.ms * 0.001)); step = std::min (0.98, fclk / fs); length = std::max (1.0, p.ms * 0.001 * fclk - 1.0);
        sway = 0.05 * ex.sway * std::sqrt (fs / 1.5); limit = 1.6 / (1.0 + 0.7 * e.wear); grain = 0.0006 + 0.03 * e.hiss * e.hiss;
        drop.setLowPass (fclk, fclk * (0.45 - 0.33 * e.wear));
        const double rs = 15e3 + 10e3 * p.blend * (1.0 - p.blend); cut = rs / (rs + 12e3); tilt.setLowPass (fs, 1.0 / (2.0 * kPi * 12e-9 * (rs + 12e3)));
        if (tick == 0) { sk[0].setLowPass (fs, 1013.0, 1.23); sk[1].setLowPass (fs, 3039.0, 1.23); }
        if (tick == 0) ++tick;
    }
    Params p, want; Extra e, ex; double fs = 96000.0, slew = 0, belt = 0, amp = 4.5, regen = 0, step = 0.1, length = 511, sway = 0, limit = 1.6, grain = 0, cut = 0.55, ph = 0, held = 0, last = 0, back = 0, run = 1, sent = 1, open = 0;
    std::vector<float> line; int mask = 0; unsigned w = 0, tick = 0; std::uint32_t seed = 0x51a9bac7u;
    OnePole hpIn, lpIn, lift, lpOut, lpJack, drift[2], drop, tilt; Biquad sk[2];
};
} // namespace decade
