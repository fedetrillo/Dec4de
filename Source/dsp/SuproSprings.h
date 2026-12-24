// SuproSprings.h - the valve reverb in grey cloth that Valco made in Chicago about 1961 (Supro Reverberation; the Gretsch 6144 is nearly the
// same), from the tracing signed H. A. Dumble with its voltages written in: one 6DR7, one 6EU7 and a tank with a coil of many turns at each end.
//
//   in        two jacks, 470k each, 1M. An empty jack is left open, so a guitar loses a third and meets the first grid behind 320k
//   V1a       the small half of the 6DR7 (mu 68), 270k + 100k // 50n, 2k2 // 35u. It feeds everything through one 20n:
//   straight  270k over 12k: what the valve gave, the divider takes back
//   springs   470k -> V1b, the big half (mu 6), 5k plate, 500 // 35u -> 1k5, 1u -> tank. No transformer
//   V2a       half 6EU7, 270k, 2k2 // 35u, on the tank's other coil. RANGE hangs a capacitor there: TREBLE 20n, BASS 1u, NORMAL nothing. The
//             coil and the capacitor ring together, at about 1.9 kHz and 270 Hz: each position is a hump and a cut above it
//   mix       INTENSITY 500k between the straight sound and the output, 470k from the springs: one goes down while the other comes up
//   V2b       the other half as a follower, 20n out
//   pedal     shorts the coil that drives the tank: nothing new goes in and what rings dies away by itself. INTENSITY at the end of its
//             turn clicks, and that switch cuts the springs off for good
//
// The drawing says 12DR7 with 6.3 V on the heater; it is the 6DR7 either way. Its plates read 65, 123, 98.9 V: here see test_supro.cpp.
// Not on the drawing, chosen here: 2k7 for the follower's bias (only its voltages are written), the pot's law (linear), the coils' inductance
// (0.23 and 0.35 H, what Accutronics gives for coils of that resistance), their losses and saturation, how much the springs lose, and the
// valves' capacitances (the 6DR7's from the 6DE7's sheet for the big half). DRY is an addition: 1 is the drawing.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class SuproSprings
{
public:
    enum Range { bass, normal, treble };
    struct Params { double intensity = 0.5, dry = 1.0; int range = normal; bool springs = true; };      // 0..1; springs: the foot pedal

    void prepare (double rate)
    {
        fs = rate; slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); tank.prepare (rate); reset();
    }
    void reset()
    {
        tank.reset(); p = want; open = p.springs ? 1 : 0; on = p.intensity > kClick ? 1 : 0; logC = std::log (hang (p.range)); gy = 0; ey = y = el = 0; tune (1.0);
        auto rest = [] (auto&& f, double b, double rp, double rk, double& k, double& plate) { double lo = 0, hi = b / rp; for (int i = 0; i < 60; ++i) { const double m = 0.5 * (lo + hi); (f (-m * rk, b - m * (rp + rk)) > m ? lo : hi) = m; } k = lo * rk; plate = b - lo * rp; return lo; };
        double a, b; const double i1 = rest ([&] (double g, double v) { return small (g, v, a, b); }, kB2, 370e3, 2.2e3, k1, p1); s1 = kB2 - 100e3 * i1;
        rest ([&] (double g, double v) { return big (g + v / kMu, v, a, b); }, kB1, 5e3, 500, k3, p3);
        s2 = kB2 - 47e3 * (kFollower + 0.45e-3); for (int i = 0; i < 20; ++i) s2 = kB2 - 47e3 * (kFollower + rest ([&] (double g, double v) { return fast::triode (g, v, a, b); }, s2, 270e3, 2.2e3, k4, p4));
        g1 = g3 = eg1 = eg3 = 0; es1 = s1; ec1 = p1; es2 = s2; ec4 = p4; ec3 = p3; coil = ecoil = 0; eo = 0;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pot and the switches glide by themselves
    SpringTank& springs() { return tank; }

    // volts in, volts out
    double process (double x)
    {
        if ((++tick & 31) == 0) tune (slew);
        const double f2 = 2 * fs; double a, b, d;
        // ---- V1a and its grid, which its own plate loads (Miller)
        { const double v = x * 0.6803, r = 1 / 319.7e3, gm = kC1 * f2; for (int i = 0; i < 8; ++i) { const double f = (g1 - v) * r + gm * (g1 - eg1) + mahaffay::gridD (g1 - k1, d), s = f / (r + gm + d); g1 -= s; if (std::abs (s) < 1e-8) break; } eg1 = 2 * g1 - eg1; }
        {   // its plate, the divider (a2) and the grid of V1b behind 470k
            const double gs = 50e-9 * f2, gc = 20e-9 * f2, gm = kC3 * f2, ds = 1 / 100e3 + 1 / 270e3 + gs, da = gc + 1 / 282e3 + 1 / 470e3;
            double i = 0;
            for (int n = 0; n < 12; ++n)
            {
                s1 = (kB2 / 100e3 + p1 / 270e3 + gs * es1) / ds; a2 = (gc * (p1 - ec1) + g3 / 470e3) / da; i = small (g1 - k1, p1 - k1, a, b);
                const double f = (p1 - s1) / 270e3 + i + gc * (p1 - ec1 - a2), fp = 1 / 270e3 * (1 - 1 / 270e3 / ds) + b + gc * (1 - gc / da), fg = -gc / 470e3 / da;
                const double h = (g3 - a2) / 470e3 + gm * (g3 - eg3) + mahaffay::gridD (g3 - k3, d), hg = 1 / 470e3 * (1 - 1 / 470e3 / da) + gm + d, hp = -gc / da / 470e3;
                const double det = fp * hg - fg * hp, sp = std::clamp ((f * hg - h * fg) / det, -40.0, 40.0), sg = std::clamp ((h * fp - f * hp) / det, -10.0, 10.0);
                p1 -= sp; g3 -= sg; if (std::abs (sp) + std::abs (sg) < 1e-5) break;
            }
            es1 = 2 * s1 - es1; ec1 += 2 * (p1 - ec1 - a2); eg3 = 2 * g3 - eg3; k1 += (i - k1 / 2.2e3) / (35e-6 * fs);
        }
        {   // ---- V1b against its 5k and the coil, which asks for more volts the higher the note
            const double zl = kLin * f2, zc = 1 / (1e-6 * f2), z = 1.5e3 + 184 + zl + zc, v0 = ec3 - zl * ecoil; double i = 0;
            for (int n = 0; n < 12; ++n) { i = big (g3 - k3 + (p3 - k3) / kMu, p3 - k3, a, b); const double f = (p3 - kB1) / 5e3 + i + (p3 - v0) / z, s = std::clamp (f / (1 / 5e3 + 1 / z + a / kMu + b), -40.0, 40.0); p3 -= s; if (std::abs (s) < 1e-5) break; }
            coil = (p3 - v0) / z; ec3 += 2 * coil * zc; ecoil = 2 * coil - ecoil; k3 += (i - k3 / 500) / (35e-6 * fs);
        }
        // ---- the springs: they follow the current in the coil until its core is full; the pedal shorts it
        const double push = open * coil / 3e-3 / std::sqrt (1 + coil * coil / (kCore * kCore)), e = kTank * tank.process (push);
        // ---- the pick-up coil, with what RANGE hangs from it
        { const double zl = kLout * f2, gl = 1 / (142.5 + zl); y = ((e + zl * el) * gl + gy * ey) / (gy + 1 / kLoss + gl); const double i = (e + zl * el - y) * gl; el = 2 * i - el; ey = 2 * y - ey; }
        {   // ---- V2a
            const double gs = 100e-9 * f2, ds = 1 / 47e3 + 1 / 270e3 + gs, gc = 1 / (1 / (20e-9 * f2) + load); double i = 0;
            for (int n = 0; n < 12; ++n) { s2 = (kB2 / 47e3 - kFollower + p4 / 270e3 + gs * es2) / ds; i = fast::triode (y - k4, p4 - k4, a, b); const double f = (p4 - s2) / 270e3 + i + gc * (p4 - ec4), s = std::clamp (f / (1 / 270e3 * (1 - 1 / 270e3 / ds) + b + gc), -40.0, 40.0); p4 -= s; if (std::abs (s) < 1e-5) break; }
            const double c = gc * (p4 - ec4); wet = c * load; ec4 += 2 * c / (20e-9 * f2); es2 = 2 * s2 - es2; k4 += (i - k4 / 2.2e3) / (35e-6 * fs);
        }
        // ---- the two together, and the follower with its 20n into 1M
        const double w = kUnity * (p.dry * dryGain * a2 + wetGain * wet); eo += (w - eo) * 50.0 / fs; return w - eo;
    }
    // for the tests: the voltages at rest and what goes in and out of the tank
    struct Probe { double p1, k1, p3, k3, p4, k4, s2, coil, y; }; Probe probe() const { return { p1, k1, p3, k3, p4, k4, s2, coil, y }; }

private:
    static constexpr double kB1 = 280.4, kB2 = 256.0, kFollower = 0.536e-3, kUnity = 0.955, kClick = 0.004;
    static constexpr double kMu = 6.0, kK = 1.75e-3, kC1 = 185e-12, kC3 = 44e-12;                  // 150 V, -17.5 V: 35 mA, 6500 umho
    static constexpr double kLin = 0.23, kLout = 0.35, kLoss = 15e3, kCore = 12e-3, kTank = 1.4e-3;
    static double hang (int r) { return 200e-12 + (r == treble ? 20e-9 : r == bass ? 1e-6 : 0.0); }      // the cable is always there
    // 6DR7: the small half (fitted to 250 V, -3 V: 1.4 mA, 1600 umho, 40k, and to the drawing's own 65 V and 1.18 V), the big one with volts to spare or without
    static double small (double g, double v, double& dg, double& dp)
    {
        dg = dp = 0; if (v <= 1e-6) return 0; const double is = 1 / std::sqrt (20000.0 + v * v), a = 322.0 * (1 / 110.0 + g * is); if (a < -30) return 0;
        double sig; const double L = fast::tables.softplus (a, sig), e = v * L / 322.0, pw = fast::tables.p40 (e), di = 2 * mahaffay::ECC83.ex / 375.6 * pw;
        dg = di * v * sig * is; dp = di * (L / 322.0 - sig * g * v * v * is * is * is); return 2 / 375.6 * pw * e;
    }
    static double big (double e, double plate, double& de, double& dp)      // e = grid + plate / mu
    {
        const double w = 0.6, z = e / w, s = z > 30 ? z : std::log1p (std::exp (z)), v = w * s, r = std::sqrt (v), i = kK * v * r, u = std::max (0.0, plate) / 8.0, t = u > 20 ? 1.0 : std::tanh (u);
        de = kK * 1.5 * r * t * (z > 30 ? 1.0 : 1 / (1 + std::exp (-z))); dp = plate > 0 ? i * (1 - t * t) / 8.0 : 0; return i * t;
    }
    void tune (double g)
    {
        auto go = [g] (double& a, double b) { a += g * (b - a); };
        go (p.intensity, want.intensity); go (p.dry, want.dry); go (open, want.springs ? 1 : 0); go (on, want.intensity > kClick ? 1 : 0); go (logC, std::log (hang (want.range)));
        const double was = gy; gy = 2 * fs * std::exp (logC); if (was > 0) ey = y + (ey - y) * was / gy;      // a capacitor changes keeping its volts
        // nodes R (the springs' 470k, 2M2) and W (the output), the switch between them, INTENSITY from W to the straight divider
        const double gs = std::pow (10.0, 9 * on - 9), gp = 1 / (500e3 * p.intensity + 11.5e3), r = 1 / 470e3 + 1 / 2.2e6 + gs, w = gs + gp + 5e-8, det = r * w - gs * gs;
        dryGain = 12.0 / 282.0 * gp * r / det; wetGain = gs / 470e3 / det; const double atR = w / 470e3 / det; load = 470e3 / (1 - atR);
    }
    double fs = 96000, slew = 0.03, open = 1, on = 1, logC = 0, gy = 0, dryGain = 0, wetGain = 0, load = 9e5;
    double g1 = 0, eg1 = 0, k1 = 0, p1 = 0, s1 = 0, es1 = 0, ec1 = 0, a2 = 0, g3 = 0, eg3 = 0, k3 = 0, p3 = 0, ec3 = 0, coil = 0, ecoil = 0, el = 0, y = 0, ey = 0, k4 = 0, p4 = 0, s2 = 0, es2 = 0, ec4 = 0, wet = 0, eo = 0;
    unsigned tick = 0; Params p, want; SpringTank tank;
};
} // namespace decade
