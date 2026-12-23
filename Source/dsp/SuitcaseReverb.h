// SuitcaseReverb.h - a valve reverb in a box with a handle, of about 1966: one 6EU7, one 6AQ5 and a long two-spring tank (Premier 90,
// from two tracings of the real thing, by Dave S. and by A. D. Forbes, 1996, who also wrote the voltages down).
//
//   in        two jacks, 68k each, 470k. What is left empty is grounded, so INSTR loses half; MIKE does not (Forbes' drawing)
//   V1a       half 6EU7, 180k plate, 1k cathode without a capacitor. Two ways out:
//   straight  from its CATHODE, through NORM VOLUME (a rheostat) and 1k, to the cathode of V1b: never inverted, never very loud
//   springs   from its plate, 10n, 470k -> 6AQ5, 1k // 100u -> transformer -> tank -> REVERB INTENSITY 50k -> 10n, 470k -> grid of V1b
//   V1b       the other half, 180k plate, 1k cathode, 10n out: it amplifies what comes to its grid and what comes to its cathode
//   footswitch  grounds the tank's output: the springs go quiet and the straight sound stays
//
// The two cathodes hang from the same wire, so a little of the reverb goes back into V1a and round the springs again, more with NORM
// VOLUME up. The five nodes round the triodes are solved together for that reason. The drawings differ in the pots (2k and 40k measured,
// 5k and 50k written: the written ones are used) and in the 6AQ5's cathode resistor (1k // 100u here; the other says "68", with 9 V
// across it, which cannot be). Supplies as measured: 136 V for the 6AQ5, 120 V for the 6EU7.
// Not on the drawings, chosen here: the transformer (10k : 8 ohm, 10 H, 300p), the tank's output (some 12 mV with the 6AQ5 flat out), a
// 1M load. Additions: DWELL, a pot in place of the 6AQ5's 470k (at the top it is the drawing), and NORM VOLUME fading to nothing below 1.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class SuitcaseReverb
{
public:
    struct Params { double normal = 0.5, intensity = 0.5, dwell = 1.0; bool springs = true, mike = false; };      // 0..1; springs: the footswitch

    void prepare (double rate)
    {
        fs = rate; slew = 1.0 - std::exp (-1.0 / (0.012 * rate)); tank.prepare (rate); toGrid.setLowPass (rate, 1.0 / (2 * kPi * 480e3 * 10e-9)); reset();
    }
    void reset()
    {
        tank.reset(); toGrid.reset(); p = want; open = p.springs ? 1.0 : 0.0; hot = p.mike ? 1.0 : 0.0; tune(); g1 = g2 = 0;
        // at rest: the capacitors carry nothing, the 6AQ5's cathode settles by itself
        k1 = k2 = 0.35; p1 = p2 = 60; n = 0; gc = gl = 0; h1 = h2 = 0; vk = 9; for (int i = 0; i < 60; ++i) nodes();
        gc = 2 * 10e-9 * fs; gl = 1.0 / (1e6 + 1 / gc); h1 = p1 - n; h2 = p2;
        for (int i = 0; i < 200; ++i) { double d; drive = space (kScreen / kMu - vk, d); vk += 0.1 * (kCathode * drive * 1e3 - vk); }
        vp = kPlate; double d; im = ip (vp, d); il = 0; ic = 0; uOld = 0;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        // ---- the grids. Each is worked out against its cathode of a sample ago, which hardly moves
        g1 = held (x * (kInstr + hot * (kMike - kInstr)), 31.7e3 + hot * 27.7e3, g1, k1);
        g2 = held (toGrid.highPass (wet), 20e3, g2, k2);
        nodes();
        const double c1 = gc * (p1 - n - h1), c2 = gl * (p2 - h2); h1 += 2 * c1 / gc; h2 += 2 * c2 / gc;
        // ---- the 6AQ5 against its transformer: what it magnetises, the coil of the tank as seen from here (it takes the current it is given,
        // whatever the note, until the plate runs out of volts), the losses and the windings' own capacitance
        double de; drive = space (kScreen / kMu + p.dwell * n - vk, de);
        const double t2 = 0.5 / fs, gm = t2 / 10.0, gw = 1.0 / (kCoilR + kCoilL / t2), gC = 300e-12 / t2, hm = im + gm * uOld, hw = gw * (uOld + (kCoilL / t2 - kCoilR) * il), hC = -gC * uOld - ic, sum = gm + gw + gC + 1 / 60e3;
        for (int i = 0; i < 12; ++i) { double d; const double u = kPlate - vp, f = ip (vp, d) - u * sum - hm - hw - hC, s = std::clamp (f / (d + sum), -60.0, 60.0); vp -= s; if (std::abs (s) < 1e-5) break; }
        const double u = kPlate - vp; im = hm + gm * u; il = hw + gw * u; ic = hC + gC * u; uOld = u;
        vk += (kCathode * drive - vk / 1e3) / (100e-6 * fs);
        // ---- the springs, and the footswitch across their output
        open += 4 * slew * ((want.springs ? 1.0 : 0.0) - open);
        wet = level * open * kTank * tank.process (il / 9e-3);
        return c2 * 1e6;
    }
    SpringTank& springs() { return tank; }
    // for the tests: the voltages at rest
    double plate1() const { return p1; } double plate2() const { return p2; } double cathode6() const { return vk; } double coil() const { return il; } double tankOut() const { return wet; }

private:
    static constexpr double kB = 120.0, kScreen = 136.0, kPlate = 131.0, kMike = 0.8736, kInstr = 0.4663;
    static constexpr double kMu = 9.06, kK = 7.56e-4, kCathode = 1.08, kCoilR = 1.75e3, kCoilL = 1.59, kTank = 0.012;      // 6AQ5 fitted to its curves at 250 V on the screen; 1.27 mH and 1 ohm in the tank, times 1250
    // plate current of the 6AQ5 with volts to spare, the soft start of any valve included
    static double space (double e, double& d) { const double w = 0.6, z = e / w, s = z > 30 ? z : std::log1p (std::exp (z)), v = w * s, r = std::sqrt (v); d = kK * 1.5 * r * (z > 30 ? 1.0 : 1.0 / (1.0 + std::exp (-z))); return kK * v * r; }
    double ip (double plate, double& d) const { const double v = std::max (0.0, plate - vk), q = v / 9.0; d = plate - vk > -4.0 ? drive * 0.63661977 / 9.0 / (1 + q * q) : 0.0; return drive * 0.63661977 * std::atan (q); }
    // a grid behind a resistor: it draws when it goes positive
    static double held (double v, double r, double g, double k)
    {
        if (v - k < -0.25) return v;
        for (int i = 0; i < 8; ++i) { double d; const double f = g - v + r * mahaffay::gridD (g - k, d), s = f / (1 + r * d); g -= s; if (std::abs (s) < 1e-7) break; }
        return g;
    }
    void nodes()
    {
        for (int it = 0; it < 25; ++it)
        {
            double a1, b1, a2, b2, dg; const double i1 = fast::triode (g1 - k1, p1 - k1, a1, b1), i2 = fast::triode (g2 - k2, p2 - k2, a2, b2), ig = mahaffay::gridD (p.dwell * n - vk, dg);
            const double gx = 1 / between, c = gc * (p1 - n - h1);
            // V1b's own pair, its plate put in terms of its cathode; the same for V1a, whose plate carries the 6AQ5's grid
            const double fp2 = (p2 - kB) / 180e3 + i2 + gl * (p2 - h2), dp2 = 1 / 180e3 + b2 + gl, fk2 = k2 / 1e3 + (k2 - k1) * gx - i2, s2 = a2 + b2;
            const double fn = n / 470e3 + p.dwell * ig - c, dn = 1 / 470e3 + p.dwell * p.dwell * dg + gc, fp1 = (p1 - kB) / 180e3 + i1 + c + gc * fn / dn, dp1 = 1 / 180e3 + b1 + gc - gc * gc / dn, fk1 = k1 / 1e3 + (k1 - k2) * gx - i1, s1 = a1 + b1;
            // plate step = -(f - s dk) / d;  cathode rows after putting that in
            const double A = 1e-3 + gx + s1 - b1 * s1 / dp1, B = 1e-3 + gx + s2 - b2 * s2 / dp2, r1 = -fk1 - b1 * fp1 / dp1, r2 = -fk2 - b2 * fp2 / dp2, det = A * B - gx * gx;
            const double e1 = std::clamp ((r1 * B + r2 * gx) / det, -0.5, 0.5), e2 = std::clamp ((r2 * A + r1 * gx) / det, -0.5, 0.5);
            const double q1 = std::clamp ((s1 * e1 - fp1) / dp1, -30.0, 30.0), q2 = std::clamp ((s2 * e2 - fp2) / dp2, -30.0, 30.0), qn = (gc * q1 - fn) / dn;
            k1 += e1; k2 += e2; p1 += q1; p2 += q2; n += qn;
            if (std::abs (e1) + std::abs (e2) + 0.01 * (std::abs (q1) + std::abs (q2) + std::abs (qn)) < 1e-7) break;
        }
    }
    void tune()
    {
        const double g = 1.0 - std::pow (1.0 - slew, 32.0); auto go = [g] (double& a, double b) { a += g * (b - a); };
        go (p.normal, want.normal); go (p.intensity, want.intensity); go (p.dwell, want.dwell); go (hot, want.mike ? 1.0 : 0.0);
        level = (std::pow (24.0, p.intensity) - 1.0) / 23.0;
        const double low = std::max (0.0, 1.0 - 10.0 * p.normal); between = 1e3 + 5e3 * (1 - p.normal) + 3e6 * low * low * low * low;
    }
    double fs = 96000, slew = 0.01, hot = 0, level = 0, between = 3.5e3, open = 1, gc = 0, gl = 0, h1 = 0, h2 = 0, drive = 9e-3;
    double g1 = 0, g2 = 0, k1 = 0.35, k2 = 0.35, p1 = 60, p2 = 60, n = 0, vk = 9, vp = 131, im = 0, il = 0, ic = 0, uOld = 0, wet = 0; unsigned tick = 0; Params p, want; SpringTank tank; OnePole toGrid;
};
} // namespace decade
