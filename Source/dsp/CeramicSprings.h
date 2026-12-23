// CeramicSprings.h - a long grey box with a handle, three valves and one knob (Danelectro Reverb Box, model 9100, from its own drawing).
//
//   in       NORMAL 68k, STRONG 560k, both on the 220k of the first grid: 0.76 and 0.28 of what comes in
//   V1       half 12AX7, 220k plate, 2k2 // 10u, 10n: some 55 times. It feeds the 6C4 and, by 1M, the straight side of the pot
//   V2       6C4, 100k plate, 4k7 // 10u, 10n and 27k straight into the springs. No transformer: what moves them is a ceramic block, like a
//            record player's pick-up, and another one listens at the far end, right on the grid of V3. A block is a capacitor: with the 27k
//            in front it loses treble, with the 1M behind it loses bass, and there is no coil to fill up
//   V3       the other half as a cathode follower, 10k, 470n. The footswitch grounds what comes out of it: the springs go quiet
//   REVERB   100k with its WIPER ON THE GROUND: the springs at one end (15k), the straight sound at the other (1M), 100k from each to the
//            output. It is a pan pot: at 0 nothing but the straight sound, at 10 nothing but springs
//   supply   360 V, 68k, 10u -> 235 V for the three. It sags a little when the 6C4 is pushed
//
// The 6C4 has 6 V of bias and V1 hands it that from about a tenth of a volt of guitar on, so the springs get a dirty sound long before the
// straight one gives in. The straight sound comes out upside down, as in the original.
// Not on the drawing, chosen here: the ceramic blocks (2n each), how much they lose, how much brighter than a coil they are ("bright and
// extended", say those who mend them: a shelf of 6 dB), the springs themselves (SpringTank.h) and the 1M of the amplifier behind.
// Addition: dry, which takes the straight sound away without touching the springs.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class CeramicSprings
{
public:
    struct Params { double reverb = 0.5, dry = 1.0; bool springs = true, strong = false; };      // reverb, dry 0..1; springs: the footswitch

    void prepare (double rate)
    {
        fs = rate; slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); cut = 1.0 - std::exp (-1.0 / (0.003 * rate));
        bright.setHighShelf (rate, 2200.0, 6.0); pickHp.setLowPass (rate, 1.0 / (2 * kPi * 1e6 * kBlock)); tank.prepare (rate); settle(); reset();
    }
    void reset()
    {
        p = want; hot = p.strong ? 1.0 : 0.0; open = p.springs ? 1.0 : 0.0; tick = 0; tank.reset(); bright.reset(); pickHp.reset(); miller = 0; pots();
        vb = still[0]; k1 = still[1]; k2 = still[2]; k3 = still[3]; p1 = still[4]; p2 = still[5]; g1 = n = 0; pick = 0;
        c1 = p1; j1 = 0; c2 = p2; block = 0; j2 = 0; c3 = k3;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pot glides by itself
    SpringTank& springs() { return tank; }

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) pots();
        const double T = 1.0 / fs;
        // ---- V1, with the 6C4's grid hanging from it
        miller += millerK * (x * into - miller); g1 = held (miller, source, g1, k1);
        const double r1 = 0.5 * T / 10e-9, h1 = c1 + r1 * j1; double i1 = 0;
        for (int it = 0; it < 14; ++it)
        {
            double a, b, d; i1 = fast::triode (g1 - k1, p1 - k1, a, b); const double ig = mahaffay::gridD (n - k2, d), c = (p1 - n - h1) / r1;
            const double f = (p1 - vb) / 220e3 + i1 + c, q = n / 507e3 + ig - c, A = 1 / 220e3 + b + 1 / r1, D = 1 / 507e3 + d + 1 / r1, det = A * D - 1 / (r1 * r1);
            const double s = std::clamp ((f * D + q / r1) / det, -60.0, 60.0), t = std::clamp ((q * A + f / r1) / det, -60.0, 60.0); p1 -= s; n -= t;
            if (std::abs (s) + std::abs (t) < 1e-6) break;
        }
        j1 = (p1 - n - h1) / r1; c1 = h1 + r1 * j1;
        // ---- the 6C4 into 10n, 27k and the block
        const double rb = 0.5 * T / kBlock, r2 = 27e3 + r1 + rb, h2 = c2 + block + (r1 + rb) * j2; double i2 = 0;
        for (int it = 0; it < 14; ++it)
        {
            double a, b; i2 = mahaffay::korenD (mahaffay::ECC82, n - k2, p2 - k2, a, b);
            const double s = std::clamp (((p2 - vb) / 100e3 + i2 + (p2 - h2) / r2) / (1 / 100e3 + b + 1 / r2), -60.0, 60.0); p2 -= s; if (std::abs (s) < 1e-6) break;
        }
        const double j = (p2 - h2) / r2; c2 += r1 * (j + j2); block += rb * (j + j2); j2 = j;
        // ---- the springs, the far block, the follower
        pick = pickHp.highPass (kPick * tank.process (bright.process (block / 70.0)));
        double i3 = 0; const double load = 1 / 10e3 + 1 / 45e3;
        for (int it = 0; it < 14; ++it) { double a, b; i3 = fast::triode (pick - k3, vb - k3, a, b); const double s = (k3 / 10e3 + (k3 - c3) / 45e3 - i3) / (load + a + b); k3 -= s; if (std::abs (s) < 1e-7) break; }
        c3 += (k3 - c3) * T / (45e3 * 470e-9);
        // ---- what moves slowly: the cathodes and the supply
        k1 += (i1 - k1 / 2.2e3) * T / 10e-6; k2 += (i2 + drawn() - k2 / 4.7e3) * T / 10e-6; vb += ((kRaw - vb) / 68e3 - (vb - p1) / 220e3 - (vb - p2) / 100e3 - i3) * T / 10e-6;
        open += cut * ((want.springs ? 1.0 : 0.0) - open);
        return wetGain * open * (k3 - c3) + dryGain * n;
    }
    // for the tests
    double plate1() const { return p1; } double plate2() const { return p2; } double cathode1() const { return k1; } double cathode2() const { return k2; } double cathode3() const { return k3; } double supply() const { return vb; } double driven() const { return block; } double heard() const { return pick; }

private:
    static constexpr double kRaw = 360.0, kBlock = 2e-9, kPick = 1.0;

    // the voltages at rest: the bias finds itself with the capacitors open
    void settle()
    {
        vb = 235; k1 = 1.25; k2 = 6; k3 = 2.8; p1 = p2 = 110; double a, b;
        for (int i = 0; i < 4000; ++i)
        {
            const double i1 = fast::triode (-k1, p1 - k1, a, b), i2 = mahaffay::korenD (mahaffay::ECC82, -k2, p2 - k2, a, b), i3 = fast::triode (-k3, vb - k3, a, b);
            p1 += 0.05 * (vb - 220e3 * i1 - p1); k1 += 0.05 * (2.2e3 * i1 - k1); p2 += 0.05 * (vb - 100e3 * i2 - p2); k2 += 0.05 * (4.7e3 * i2 - k2); k3 += 0.05 * (10e3 * i3 - k3); vb += 0.05 * (kRaw - 68e3 * (i1 + i2 + i3) - vb);
        }
        still[0] = vb; still[1] = k1; still[2] = k2; still[3] = k3; still[4] = p1; still[5] = p2;
    }
    double drawn() const { double d; return mahaffay::gridD (n - k2, d); }
    static double held (double v, double r, double g, double k)      // a grid behind a resistor: it draws when it goes positive
    {
        if (v - k < -0.25) return v;
        for (int i = 0; i < 8; ++i) { double d; const double f = g - v + r * mahaffay::gridD (g - k, d), s = f / (1 + r * d); g -= s; if (std::abs (s) < 1e-7) break; }
        return g;
    }
    void pots()
    {
        auto go = [this] (double& a, double b) { a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); };
        if (tick > 0) { go (p.reverb, want.reverb); go (p.dry, want.dry); go (hot, want.strong ? 1.0 : 0.0); }
        into = 220.0 / 288.0 + hot * (220.0 / 780.0 - 220.0 / 288.0); source = 51.9e3 + hot * (157.9e3 - 51.9e3); millerK = 1.0 - std::exp (-1.0 / (source * 100e-12 * fs));
        // the output: each end of the pot to its own share of the track, 100k from each to the jack, 1M behind it
        const double gt = 1 / 15e3 + 1 / (100e3 * p.reverb + 0.5) + 1e-5, gb = 1e-6 + 1 / (100e3 * (1 - p.reverb) + 0.5) + 1e-5, o = 2.1 - 1e-5 / gt - 1e-5 / gb;
        wetGain = 1 / (15e3 * gt * o); dryGain = p.dry * 1e-6 / (gb * o);
    }

    double fs = 96000, slew = 0.1, cut = 0.01, hot = 0, open = 1, into = 0.76, source = 52e3, millerK = 1, miller = 0, wetGain = 0, dryGain = 0;
    double vb = 235, k1 = 1.25, k2 = 6, k3 = 2.8, p1 = 110, p2 = 110, g1 = 0, n = 0, c1 = 0, j1 = 0, c2 = 0, j2 = 0, block = 0, c3 = 0, pick = 0, still[6] {};
    unsigned tick = 0; Params p, want; SpringTank tank; Biquad bright; OnePole pickHp;
};
} // namespace decade
