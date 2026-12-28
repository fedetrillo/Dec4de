// SurfReverb.h - the valve reverb box that goes between the guitar and the amplifier, of 1961-66 (Fender Reverb Unit, model 6G15), from its
// factory drawing H-FA: a 12AT7, a 6K6GT, a 7025 and a long two-spring tank.
//
//   in        1M, both ways at once: the grid of V1a and, through 50n, the cathode follower
//   V1a       half 12AT7, 1k5 // 25u; 100k and 10k in its plate and the signal is taken BETWEEN them, a tenth of it: 10n, DWELL 250k
//   V1b       the other half, 100k, 1k5 without a capacitor, 2n, 220k -> 6K6GT, 1k // 25u -> transformer TR2 -> tank
//   V2a       half 7025, its grid straight on the springs, 100k, 1k5 // 6u; the cut-off pedal grounds that grid
//   TONE      100n, 50k with 10n under it, and 250p from its wiper: the springs come out with hardly anything under 1 kHz
//   MIXER     250k from those 250p to the cathode of V2b, the straight sound (2M2 and 2M2 at its grid, 100k, 100n)
//
// The mixer is one resistance with a sound at each end, and the 250p at the wet end is no short circuit for the low notes: at 10 the
// straight sound is still there, from the bass up to where the 250p let go. That is how it was. The two halves of the 7025 are therefore
// solved together with all that hangs between them; V1b, together with the grid of the 6K6.
// Not on the drawing: the transformer's figures (7500 : 8 ohm is what is sold to replace it; 8 H, 300p), the tank (8 ohm coil, 1 ohm of
// wire, 2250 ohm pick-up, by its usual replacement), how much it gives (20 mV) and where its core gives up (0.3 A), a 1M load. The 6K6GT is
// fitted to its data sheet. Addition: dry, for the suite, which takes the straight sound away before the follower.
#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include "FastTubes.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class SurfReverb
{
public:
    struct Params { double dwell = 0.5, mixer = 0.5, tone = 0.5, dry = 1.0; bool kill = false; };      // 0..1; kill: the cut-off pedal

    void prepare (double rate)
    {
        fs = rate; slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); cut = 1.0 - std::exp (-1.0 / (0.004 * rate));
        tank.prepare (rate); inHp.setLowPass (rate, 1.0 / (2 * kPi * 1.1e6 * 50e-9)); reset();
    }
    void reset()
    {
        tank.reset(); inHp.reset(); p = want; shut = p.kill ? 0.0 : 1.0; tick = 0; wet = 0;
        const double q = 2 * fs; g10n = 10e-9 * q; g2n = 2e-9 * q; load1 = 1 / (250e3 + 1 / g10n);
        network();
        // at rest: no current through any coupling capacitor. Each valve finds its own point
        double a, b, i = zero (0, 2.2e-3, [&] (double j) { return twelveAT7 (-1.5e3 * j, kB - 111.5e3 * j, a, b) - j; });
        i1 = i; k1 = 1.5e3 * i; h1 = kB - 10e3 * i; g2 = 0;
        i = zero (0, 2.4e-3, [&] (double j) { return twelveAT7 (-1.5e3 * j, kB - 101.5e3 * j, a, b) - j; });
        i2 = i; k2 = 1.5e3 * i; h2 = kB - 100e3 * i; n6 = 0;
        double d; vk = zero (0, 60, [&] (double v) { return kCathode * 1e3 * space (kScreen / kMu - v, d) - v; }); drive = space (kScreen / kMu - vk, d); vp = kPlate; im = ip (vp, d); il = ic = uOld = 0;
        i = zero (0, 2.4e-3, [&] (double j) { return fast::triode (-1.5e3 * j, kB - 101.5e3 * j, a, b) - j; });
        kr = 1.5e3 * i; vP = kB - 100e3 * i; vK = zero (100, 140, [&] (double v) { return 1e5 * fast::triode (kB / 2 - v, kB - v, a, b) - v; });
        const double full[4] { vP, 0, 0, vK }; for (int c = 0; c < 4; ++c) J[c] = gc[c] * full[c];
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        // ---- V1a, tapped between its two resistors
        {
            const double gj = 1e-4 + load1, src = kB * 1e-4 + load1 * h1; double a, b;
            for (int n = 0; n < 12; ++n) { const double vj = (src - i1) / gj, f = i1 - twelveAT7 (x - k1, vj - 100e3 * i1 - k1, a, b), s = f / (1 + b * (1 / gj + 100e3)); i1 -= s; if (std::abs (s) < 1e-10) break; }
            const double cur = load1 * ((src - i1) / gj - h1); h1 += 2 * cur / g10n; k1 += (i1 - k1 / 1.5e3) / (25e-6 * fs); pot = 250e3 * cur;
        }
        g2 = held (p.dwell * pot, p.dwell * (1 - p.dwell) * 250e3, g2, k2);
        // ---- V1b and the grid of the 6K6
        {
            const double gp = 1e-5 + g2n; double a, b, d;
            for (int n = 0; n < 20; ++n)
            {
                const double vP2 = (kB * 1e-5 - i2 + g2n * (n6 + h2)) / gp, vk2 = 1.5e3 * i2, f = i2 - twelveAT7 (g2 - vk2, vP2 - vk2, a, b), ig = mahaffay::gridD (n6 - vk, d), e = n6 / 220e3 + ig - g2n * (vP2 - n6 - h2);
                const double fi = 1 + a * 1.5e3 + b * (1 / gp + 1.5e3), fn = -b * g2n / gp, ei = g2n / gp, en = 1 / 220e3 + d + g2n - g2n * g2n / gp, det = fi * en - fn * ei;
                const double si = std::clamp ((f * en - fn * e) / det, -1e-3, 1e-3), sn = std::clamp ((fi * e - ei * f) / det, -40.0, 40.0); i2 -= si; n6 -= sn; if (std::abs (si) * 1e5 + std::abs (sn) < 1e-6) break;
            }
            const double vP2 = (kB * 1e-5 - i2 + g2n * (n6 + h2)) / gp; k2 = 1.5e3 * i2; h2 += 2 * (vP2 - n6 - h2);
        }
        // ---- the 6K6 against its transformer: what it magnetises, the coil of the tank seen from here, the losses and the windings' capacitance
        double de; drive = space (kScreen / kMu + n6 - vk, de);
        const double t2 = 0.5 / fs, gm = t2 / 8.0, gw = 1.0 / (kCoilR + kCoilL / t2), gC = 300e-12 / t2, hm = im + gm * uOld, hw = gw * (uOld + (kCoilL / t2 - kCoilR) * il), hC = -gC * uOld - ic, sum = gm + gw + gC + 1 / 60e3;
        for (int i = 0; i < 12; ++i) { double d; const double u = kPlate - vp, f = ip (vp, d) - u * sum - hm - hw - hC, s = std::clamp (f / (d + sum), -100.0, 100.0); vp -= s; if (std::abs (s) < 1e-5) break; }
        const double u = kPlate - vp; im = hm + gm * u; il = hw + gw * u; ic = hC + gC * u; uOld = u;
        vk += (kCathode * drive - vk / 1e3) / (25e-6 * fs);
        // ---- the springs, and the pedal across them
        shut += cut * ((want.kill ? 0.0 : 1.0) - shut); const double c = kTurns * il / kCore;
        wet = shut * kTank * tank.process (c / std::sqrt (1 + c * c));
        return last (-wet, kB / 2 + inHp.highPass (p.dry * x));      // V2a turns the springs over: which way round the tank is wired is not on the drawing
    }
    SpringTank& springs() { return tank; }
    // for the tests
    double at (int i) const { const double v[] { kB - 10e3 * i1 - 100e3 * i1, k1, kB - 100e3 * i2, k2, vp, vk, vP, kr, vK, kTurns * il, wet, n6 }; return v[i]; }

private:
    static constexpr double kB = 250.0, kScreen = 295.0, kPlate = 285.0, kTurns = 30.62, kCoilL = 1.27e-3 * 937.5, kCoilR = 400 + 1.5 * 937.5, kTank = 0.020, kCore = 0.3;
    static constexpr double kMu = 6.8, kK = 4.03e-4, kCathode = 1.17;      // 6K6GT: 32 mA and 5.5 mA at 250 V, 250 V, -18 V

    // 12AT7: the figures of CityAmp.h read from the tables
    static double twelveAT7 (double vgk, double vpk, double& dg, double& dp)
    {
        dg = dp = 0.0; if (vpk <= 1e-6) return 0.0;
        static constexpr auto t = city::ECC81; const double is = 1.0 / std::sqrt (t.kvb + vpk * vpk), a = t.kp * (1.0 / t.mu + vgk * is); if (a < -30.0) return 0.0;
        double sig; const double L = fast::tables.softplus (a, sig), e = vpk * L / t.kp, pw = fast::tables.p35 (e), di = 2.0 * t.ex / t.kg1 * pw;
        dg = di * vpk * sig * is; dp = di * (L / t.kp - sig * vgk * vpk * vpk * is * is * is); return 2.0 / t.kg1 * pw * e;
    }
    template <typename F> static double zero (double lo, double hi, F&& f) { for (int n = 0; n < 60; ++n) { const double m = 0.5 * (lo + hi); (f (m) > 0 ? lo : hi) = m; } return 0.5 * (lo + hi); }      // f falls
    static double space (double e, double& d) { const double w = 0.6, z = e / w, s = z > 30 ? z : std::log1p (std::exp (z)), v = w * s, r = std::sqrt (v); d = kK * 1.5 * r; return kK * v * r; }
    double ip (double plate, double& d) const { const double v = std::max (0.0, plate - vk), q = v / 9.0; d = plate - vk > -4.0 ? drive * 0.63661977 / 9.0 / (1 + q * q) : 0.0; return drive * 0.63661977 * std::atan (q); }
    static double held (double v, double r, double g, double k)      // a grid behind a resistor: it draws when it goes positive
    {
        if (v - k < -0.25) return v;
        for (int i = 0; i < 8; ++i) { double d; const double f = g - v + r * mahaffay::gridD (g - k, d), s = f / (1 + r * d); g -= s; if (std::abs (s) < 1e-7) break; }
        return g;
    }

    // ---- the 7025 and the pots. Nodes: plate, top, wiper and foot of TONE, wet end, wiper and straight end of MIXER, cathode of the follower
    enum { nP, nT, nW, nF, nM, nO, nD, nK, N };
    static constexpr int kCap[4][2] { { nP, nT }, { nF, -1 }, { nW, nM }, { nK, nD } };
    void network()
    {
        double A[N][2 * N] {}; auto put = [&A] (int a, int b, double g) { A[a][a] += g; if (b >= 0) { A[b][b] += g; A[a][b] -= g; A[b][a] -= g; } };
        const double q = 2 * fs; gc[0] = 100e-9 * q; gc[1] = 10e-9 * q; gc[2] = 250e-12 * q; gc[3] = 100e-9 * q; for (int c = 0; c < 4; ++c) put (kCap[c][0], kCap[c][1], gc[c]);
        put (nP, -1, 1e-5); put (nK, -1, 1e-5); put (nO, -1, 1e-6);
        put (nT, nW, 1 / (20 + 50e3 * (1 - p.tone))); put (nW, nF, 1 / (20 + 50e3 * p.tone)); put (nM, nO, 1 / (20 + 250e3 * (1 - p.mixer))); put (nO, nD, 1 / (20 + 250e3 * p.mixer));
        for (int i = 0; i < N; ++i) A[i][N + i] = 1;
        for (int i = 0; i < N; ++i)      // positive definite: no pivoting
        {
            const double d = 1 / A[i][i]; for (int j = i; j < 2 * N; ++j) A[i][j] *= d;
            for (int r = 0; r < N; ++r) if (r != i) { const double f = A[r][i]; if (f != 0) for (int j = i; j < 2 * N; ++j) A[r][j] -= f * A[i][j]; }
        }
        for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) Z[i][j] = A[i][N + j];
        // what each capacitor and the output see of every current: the four capacitors, the two valves, the supply
        for (int o = 0; o < 5; ++o)
        {
            auto see = [&] (int j) { return o == 4 ? Z[nO][j] : Z[kCap[o][0]][j] - (kCap[o][1] >= 0 ? Z[kCap[o][1]][j] : 0.0); };
            for (int c = 0; c < 4; ++c) R[o][c] = see (kCap[c][0]) - (kCap[c][1] >= 0 ? see (kCap[c][1]) : 0.0);
            R[o][4] = see (nP); R[o][5] = see (nK);
        }
    }
    double last (double grid, double follower)
    {
        double p0 = Z[nP][nP] * kB * 1e-5, k0 = Z[nK][nP] * kB * 1e-5;
        for (int c = 0; c < 4; ++c) { const int m = kCap[c][0], n = kCap[c][1]; p0 += J[c] * (Z[nP][m] - (n >= 0 ? Z[nP][n] : 0.0)); k0 += J[c] * (Z[nK][m] - (n >= 0 ? Z[nK][n] : 0.0)); }
        double a1, b1, a2, b2, ia = 0, ib = 0; const double pp = Z[nP][nP], pk = Z[nP][nK], kk = Z[nK][nK];
        for (int n = 0; n < 20; ++n)
        {
            ia = fast::triode (grid - kr, vP - kr, a1, b1); ib = fast::triode (follower - vK, kB - vK, a2, b2); const double s = a2 + b2;
            const double f = vP - p0 + pp * ia - pk * ib, g = vK - k0 + pk * ia - kk * ib, fp = 1 + pp * b1, fk = pk * s, gp = pk * b1, gk = 1 + kk * s, det = fp * gk - fk * gp;
            const double sp = std::clamp ((f * gk - fk * g) / det, -40.0, 40.0), sk = std::clamp ((fp * g - gp * f) / det, -20.0, 20.0); vP -= sp; vK -= sk; if (std::abs (sp) + std::abs (sk) < 1e-6) break;
        }
        kr += (ia - kr / 1.5e3) / (6e-6 * fs); ia = kB * 1e-5 - ia; double v[5];
        for (int o = 0; o < 5; ++o) v[o] = R[o][0] * J[0] + R[o][1] * J[1] + R[o][2] * J[2] + R[o][3] * J[3] + R[o][4] * ia + R[o][5] * ib;
        for (int c = 0; c < 4; ++c) J[c] = 2 * gc[c] * v[c] - J[c];
        return v[4];
    }
    void tune()
    {
        const Params was = p; auto go = [this] (double& a, double b) { a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); };
        go (p.dwell, want.dwell); go (p.mixer, want.mixer); go (p.tone, want.tone); go (p.dry, want.dry);
        if (p.mixer != was.mixer || p.tone != was.tone) network();
    }
    Params p, want; SpringTank tank; OnePole inHp; unsigned tick = 0;
    double fs = 96000, slew = 0.03, cut = 0.01, shut = 1, wet = 0, pot = 0, g10n = 0, g2n = 0, load1 = 0, i1 = 0, k1 = 0, h1 = 0, g2 = 0, i2 = 0, k2 = 0, h2 = 0, n6 = 0;
    double vk = 25, vp = 285, drive = 0, im = 0, il = 0, ic = 0, uOld = 0, kr = 0, vP = 0, vK = 0, Z[N][N] {}, R[5][6] {}, gc[4] {}, J[4] {};
};
} // namespace decade
