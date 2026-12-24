// SlamReverb.h - a small valve spring reverb of three stages for the way in of an amplifier, from the drawing signed Grant Wills (Valve Heaven,
// Rev 1.0, 2016): one 12AX7, one 6BX6 (EF80) and a short tank. No transformer: the pentode pushes a current into the springs.
// Two additions that are not on it: SATURATION and a GATE, both on the springs alone.
//
//   V1a       half 12AX7, 1M, 100k, 3k3 without a capacitor. It gives both sounds: the straight one at its cathode, two thirds of what came in,
//             and the one for the springs at its plate, 22n, DWELL 1M
//   V2        6BX6, its grid straight on the wiper, 150 // 47u, 15k, screen 68k and 47n (small: the low notes push less) -> 1u -> tank
//   V1b       the other half, its grid straight on the springs, 100k, 1k5 without a capacitor, 22n
//   MIX       250k from there to the cathode of V1a: one resistance with a sound at each end. At 10 some of the straight sound is still there
//   addition  between V1b's 22n and MIX. SATURATION: a third triode with a boost before it; at 0 it is out of the way. GATE: open while you play,
//             shut HOLD after you stop, listening to what comes IN, so the tail is cut however loud it is. Two units side by side share one gate
//
// Not on the drawing: the supplies (290 V after the bridge, 10k to the second), the pots' law (audio, 15 % in the middle), the coil (8EB2C1B: 800 ohm at
// 1 kHz, so 0.127 H, 58 ohm of wire), where its core gives up (9 mA), what the springs give (4 mV for 3 mA). The tank is SpringTank.h, whose
// owner sets it shorter, as the type 8 is. The 6BX6 is fitted to its sheet: 10 mA, 2.5 mA and 7.4 mA/V at 170 V, 170 V, -2 V.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class SlamReverb
{
public:
    struct Params
    {
        double dwell = 0.5, mix = 0.5, saturation = 0.0;                          // 0..1
        bool gate = false; double threshold = 0.01, hold = 0.2, release = 0.03;   // volts at the input, seconds, seconds
        double dry = 1.0; bool kill = false; double late = 0.0;                   // late: how long the springs take to answer; HOLD counts from there
    };

    void prepare (double rate)
    {
        fs = rate; slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); cut = 1.0 - std::exp (-1.0 / (0.004 * rate)); fall = std::exp (-1.0 / (0.014 * rate)); rise = 1.0 - std::exp (-1.0 / (0.0008 * rate));
        tank.prepare (rate); outHp.setLowPass (rate, 3.0); low.setLowPass (rate, 90.0); top.setLowPass (rate, 6500.0); reset();
    }
    void reset()
    {
        tank.reset(); outHp.reset(); low.reset(); top.reset(); p = want; shut = p.kill ? 0.0 : 1.0; tick = 0; laws();
        // at rest: no current through any coupling capacitor. The second supply feeds both halves of the 12AX7
        double a, b; b2 = 270.0; for (int n = 0; n < 30; ++n)
        {
            i1 = zero (0, 3e-3, [&] (double j) { return fast::triode (-kK1 * j, b2 - (100e3 + kK1) * j, a, b) - j; }); i3 = zero (0, 3e-3, [&] (double j) { return fast::triode (-1.5e3 * j, b2 - 101.5e3 * j, a, b) - j; });
            b2 = kB1 - 10e3 * (i1 + i3);
        }
        restK = k1 = kK1 * i1; p1 = b2 - 100e3 * i1; h1 = p1; g = 0; back = 0; p3 = b2 - 100e3 * i3; h3 = p3;
        k2 = 1.7; vs = 130; for (int n = 0; n < 4000; ++n) { double d; const double ik = space (vs / kMu - k2, d); vp = zero (0, kB1, [&] (double v) { double q; return kB1 - 15e3 * plate (ik, v - k2, q) - v; }); const double ia = plate (ik, vp - k2, d); vs += 0.02 * (kB1 - 68e3 * (ik - ia) - vs); k2 += 0.02 * (150 * ik - k2); }
        h2 = vp; il = 0; uL = 0; amps = 0;
        // the third triode: its point, and how much it gives there
        bias = zero (0, 3e-3, [&] (double j) { return fast::triode (-1.5e3 * j, b2 - 101.5e3 * j, a, b) - j; }); kS = 1.5e3 * bias; pS = b2 - 100e3 * bias; fast::triode (-kS, pS - kS, a, b); gainS = 100e3 * a / (1 + 100e3 * b); qS = pS; cS = 0;
        env = other = 0; since = 1e9; opened = false; gain = p.gate ? 0.0 : 1.0;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves
    void follow (SlamReverb* l) { leader = l; }     // the second unit of a pair: it tells the first what it hears and does what the first's gate does
    void knockOpen() { since = 0; opened = true; }  // somebody hit the box

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        // ---- V1a, DWELL and the grid of the 6BX6: all of it follows from that grid's voltage
        {
            const double q = 2 * fs * 22e-9, ru = 1e6 * (1 - aD) + 1.0, rl = 1e6 * aD + 20.0; double a, b, d, c = 0;
            for (int n = 0; n < 40; ++n)
            {
                c = g / rl + mahaffay::gridD (g - k2, d); const double dc = 1 / rl + d, dp = 1 + (ru + 1 / q) * dc, di = -dp / 100e3 - dc;
                p1 = g + (ru + 1 / q) * c + h1; i1 = (b2 - p1) / 100e3 - c; k1 = kK1 * (i1 + back);
                const double f = i1 - fast::triode (x - k1, p1 - k1, a, b), fp = di - (b * (dp - kK1 * di) - a * kK1 * di), s = std::clamp (f / fp, -400.0 / dp, 400.0 / dp); g -= s; if (std::abs (s) * dp < 1e-5) break;
            }
            h1 += 2 * c / q;
        }
        // ---- the 6BX6 against 15k and, behind 1u, the coil
        {
            const double zl = 0.127 * 2 * fs, zc = 1 / (2 * fs * 1e-6), z = 58.0 + zl + zc, v0 = h2 - zl * il - uL; double d; const double ik = space (g + vs / kMu - k2, d); double ia = 0;
            for (int n = 0; n < 16; ++n) { ia = plate (ik, vp - k2, d); const double f = (vp - kB1) / 15e3 + ia + (vp - v0) / z, s = std::clamp (f / (d + 1 / 15e3 + 1 / z), -80.0, 80.0); vp -= s; if (std::abs (s) < 1e-5) break; }
            const double was = il; il = (vp - v0) / z; uL = zl * (il - was) - uL; h2 += 2 * il * zc; amps = il;
            vs += ((kB1 - vs) / 68e3 - (ik - ia)) / (47e-9 * fs); k2 += (ik - k2 / 150) / (47e-6 * fs);
        }
        const double c = amps / kCore, push = amps / 3e-3 / std::sqrt (1 + c * c), e = kTank * tank.process (push);
        // ---- V1b on its 100k and MIX, whose 250k is always there whatever its wiper does
        double w;
        {
            const double r = 1 / (1 / (2 * fs * 22e-9) + 250e3), gs = 1e-5 + r; double a, b;
            for (int n = 0; n < 12; ++n) { const double v = (b2 * 1e-5 + r * h3 - i3) / gs, k = 1.5e3 * i3, f = i3 - fast::triode (-e - k, v - k, a, b), s = f / (1 + a * 1.5e3 + b * (1 / gs + 1.5e3)); i3 -= s; if (std::abs (s) < 1e-10) break; }
            p3 = (b2 * 1e-5 + r * h3 - i3) / gs; const double cur = r * (p3 - h3); w = 250e3 * cur; h3 += 2 * cur / (2 * fs * 22e-9);
        }
        // ---- the additions
        shut += cut * ((want.kill ? 0.0 : 1.0) - shut); const double heard = shut * listen (x) * saturate (w);
        // ---- MIX: a sound at each end, the springs' behind what V1b leaves
        const double straight = p.dry * (k1 - restK), end = heard + kThrough * straight, y = straight + aM * (end - straight);
        back = (w - (1 - kThrough) * straight) / 250e3; return y - outHp.lowPass (y);      // what goes back into V1a is the drawing's own: the additions stand behind it
    }
    SpringTank& springs() { return tank; }
    double open() const { return leader != nullptr ? leader->gain : gain; }
    // for the tests: supplies and points at rest, the coil's current, the springs after the additions
    struct Probe { double b2, p1, k1, vp, vs, k2, p3, k3, coil; }; Probe probe() const { return { b2, p1, k1, vp, vs, k2, p3, 1.5e3 * i3, amps }; }

private:
    static constexpr double kB1 = 290.0, kK1 = 3.3e3, kMu = 50.0, kK = 4.32e-3, kContact = 0.63, kCore = 9e-3, kTank = 4e-3, kThrough = 0.21;      // V1b's 68k against 250k
    static double law (double v) { return (std::exp2 (5 * v) - 1) / 31; }
    template <typename F> static double zero (double lo, double hi, F&& f) { for (int n = 0; n < 50; ++n) { const double m = 0.5 * (lo + hi); (f (m) > 0 ? lo : hi) = m; } return 0.5 * (lo + hi); }      // f falls
    static double space (double e, double& d) { const double w = 0.3, z = (e + kContact) / w, s = z > 30 ? z : std::log1p (std::exp (z)), v = w * s, r = std::sqrt (v); d = 1.5 * kK * r; return kK * v * r; }
    static double plate (double ik, double v, double& d) { if (v <= 0) { d = 1e-6; return 0; } const double q = v / 6.0, k = 0.8 * 0.63661977 * ik; d = k / 6.0 / (1 + q * q) + 1e-9; return k * std::atan (q); }
    // the boost takes the low end out first, as a treble-minded pedal does, and what the valve makes above 6.5 kHz is rounded off
    double saturate (double w)
    {
        const double bass = low.lowPass (w); if (p.saturation <= 0.0 && want.saturation <= 0.0) { top.lowPass (0.0); return w; }
        const double u = boost * (w - 0.8 * bass) + cS, r = 220e3; double v = u, a, b;      // the grid behind 220k and 22n: hit hard it draws, and moves its own bias
        if (v - kS > -0.25) for (int i = 0; i < 8; ++i) { double d; const double f = v - u + r * mahaffay::gridD (v - kS, d), s = f / (1 + r * d); v -= s; if (std::abs (s) < 1e-6) break; }
        cS += (-(u - v) / r - cS / 1e6) / (22e-9 * fs); cS = std::clamp (cS, -30.0, 0.0);
        for (int n = 0; n < 12; ++n) { const double i = fast::triode (v - kS, qS - kS, a, b), f = (qS - b2) / 100e3 + i, s = std::clamp (f / (1e-5 + b), -60.0, 60.0); qS -= s; if (std::abs (s) < 1e-4) break; }
        const double t = top.lowPass ((pS - qS) / gainS) * level; return w + blend * (t - w);
    }
    double listen (double x)
    {
        if (leader != nullptr) { leader->other = std::max (leader->other, std::abs (x)); return leader->gain; }
        env = std::max (std::max (std::abs (x), other), env * fall); other = 0;
        if (env > want.threshold) { opened = true; since = 0; } else if (env < 0.63 * want.threshold && opened) { since += 1 / fs; if (since > want.hold + want.late) opened = false; }      // 4 dB between opening and starting to count
        const bool on = opened || ! want.gate; gain += on ? rise * (1.0 - gain) : -gain * std::min (1.0, 3.0 / (std::max (0.002, want.release) * fs)); return gain;      // release: until it is 26 dB down
    }
    void laws()
    {
        aD = law (p.dwell); aM = law (p.mix); boost = 1.5 * std::pow (120.0, p.saturation); level = std::pow (boost, -0.75); blend = std::min (1.0, 8.0 * p.saturation);
    }
    void tune()
    {
        auto go = [this] (double& a, double b) { a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); };
        go (p.dwell, want.dwell); go (p.mix, want.mix); go (p.saturation, want.saturation); go (p.dry, want.dry); laws();
    }
    Params p, want; SpringTank tank; OnePole outHp, low, top; SlamReverb* leader = nullptr; unsigned tick = 0; bool opened = false;
    double fs = 96000, slew = 0.03, cut = 0.01, fall = 0.99, rise = 0.01, shut = 1, aD = 0, aM = 0, boost = 1, level = 1, blend = 0;
    double b2 = 270, i1 = 0, k1 = 0, restK = 0, p1 = 0, h1 = 0, g = 0, back = 0, k2 = 0, vs = 0, vp = 0, h2 = 0, il = 0, uL = 0, amps = 0, i3 = 0, p3 = 0, h3 = 0;
    double bias = 0, kS = 0, pS = 0, qS = 0, cS = 0, gainS = 1, env = 0, other = 0, since = 0, gain = 1;
};
} // namespace decade
