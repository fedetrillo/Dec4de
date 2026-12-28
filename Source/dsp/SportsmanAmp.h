// SportsmanAmp.h - SP0RTSM4N: a two-channel, 2x 6L6, 2x12" valve amp with tremolo and spring reverb, whole
// circuit, from the S6698 schematic.
//
//   Both inputs   HIGH: 5n into 470k || 100k (the empty LOW jack grounds its 100k): a treble input
//                 LOW:  100k straight to the grid: full range
//   STANDARD      V1b (270k, 2k2 || 1u) -> 100n -> VOLUME 500k -> dark path 150k/3n3, 680k/1n and bright path
//                 3n3/68k, 500p/1M, faded by TONE 500k -> 470k || 500p -> 470k to ground, 470k -> V4b's grid
//   TREM-REVERB   V2b (270k, 2k2 || 35u) -> 20n, 470k || 500p -> VOLUME B 500k -> 270k (+ 100k, 3n3 to ground)
//                 -> dark 150k/10n and bright 3n3/100k paths, TONE 500k -> 100k -> V4a's grid
//     reverb      VOLUME B's wiper -> 2M2 -> V3 (both halves, 200 ohm || 1u) -> transformer -> spring tank
//                 -> INTENSITY 50k -> 10k -> V4a's grid (it also loads the dry signal, as drawn)
//     tremolo     V1a phase-shift oscillator (SPEED) -> INTENSITY -> V2a, whose cathode is V4a's: it swings
//                 V4a's bias, so dry sound and reverb tails breathe together
//                 V4a -> 10n, 220k, 10n -> VOLUME A 500k (same shaft as B) -> 220k -> V4b's grid
//   V4b           100k, 1k5 unbypassed -> 20n, 270k / 100k (STANDBY grounds this point) -> V5a
//   V5a, V5b      270k, 2k2 / 3k9 unbypassed; V5b is the "paraphase" inverter fed from 270k / 12k
//   V6, V7        6L6 push-pull on a shared, unbypassed 200 ohm resistor; no negative feedback
//   SUPPLY        silicon bridge -> D 20u (plates) -> 1k -> C 30u (screens) -> 1k -> G 20u -> 4k7 -> F 10u
//                 (tremolo) -> 4k7 -> E 30u (preamps); G -> 1k -> H 20u (reverb driver)
//
// STANDARD turns the signal over once and TREM-REVERB twice before they meet: plugged into both, they partly
// cancel, as in the amp. Params::flip turns the STANDARD input over so that they add.
//
// Every valve is a Koren model with grid current, solved with the network around it. Not on the drawing, chosen
// here: output transformer 5000:4 with 12 H per half, reverb transformer 5:1, valve input capacitances, guitar
// source 10k, the speakers' impedance curve, the tank (SpringTank.h), pot tapers (audio; the two halves of the
// ganged VOLUME are milder, so that together they turn like one audio pot). The voltages written on the
// drawing need about 25 mA more through its supply resistors than its valves can draw; that current is added
// as a plain load (kExtra), so that the preamps run at the voltages on the drawing.
#pragma once
#include "ThunderAmp.h"
#include "FastTubes.h"
#include "SpringTank.h"

namespace decade
{
namespace sportsman
{
    using namespace thunder;

    // A linear RC network seen from its ports: S injected currents, O voltages read, K capacitors (trapezoidal).
    template <int N, int K, int S, int O>
    struct Net
    {
        struct Cap { int a, b; double C; };
        double G[N][N], M[K][K], P[K][S], R[O][K], D[O][S], gc[K];
        double y[O], j[S] {};

        void clear() { for (auto& r : G) for (auto& x : r) x = 0.0; }
        void res (int a, int b, double r)
        {
            const double g = 1.0 / std::max (r, 50.0);
            G[a][a] += g; if (b >= 0) { G[b][b] += g; G[a][b] -= g; G[b][a] -= g; }
        }
        // src[s] = the node source s goes into; both[s] = a second node getting the same current, or -1
        void build (const Cap (&caps)[K], const int (&src)[S], const int (&both)[S], const int (&out)[O], double h)
        {
            for (int c = 0; c < K; ++c) { gc[c] = 2.0 * caps[c].C / h; res (caps[c].a, caps[c].b, 1.0 / gc[c]); fix (caps[c], gc[c]); }
            double A[N][2 * N] {};
            for (int i = 0; i < N; ++i) { for (int k = 0; k < N; ++k) A[i][k] = G[i][k]; A[i][N + i] = 1.0; }
            for (int i = 0; i < N; ++i)      // symmetric positive definite: no pivoting needed
            {
                const double p = 1.0 / A[i][i];
                for (int k = i; k < 2 * N; ++k) A[i][k] *= p;
                for (int r = 0; r < N; ++r) if (r != i) { const double f = A[r][i]; if (f != 0.0) for (int k = i; k < 2 * N; ++k) A[r][k] -= f * A[i][k]; }
            }
            auto Z = [&] (int a, int b) { return a < 0 || b < 0 ? 0.0 : A[a][N + b]; };
            for (int c = 0; c < K; ++c)
            {
                for (int d = 0; d < K; ++d) M[c][d] = Z (caps[c].a, caps[d].a) - Z (caps[c].b, caps[d].a) - Z (caps[c].a, caps[d].b) + Z (caps[c].b, caps[d].b);
                for (int s = 0; s < S; ++s) P[c][s] = Z (caps[c].a, src[s]) - Z (caps[c].b, src[s]) + Z (caps[c].a, both[s]) - Z (caps[c].b, both[s]);
            }
            for (int o = 0; o < O; ++o)
            {
                for (int d = 0; d < K; ++d) R[o][d] = Z (out[o], caps[d].a) - Z (out[o], caps[d].b);
                for (int s = 0; s < S; ++s) D[o][s] = Z (out[o], src[s]) + Z (out[o], both[s]);
            }
        }
        // voltages the capacitors alone would give
        inline void open (const double* q) { for (int o = 0; o < O; ++o) { double v = 0.0; for (int c = 0; c < K; ++c) v += R[o][c] * q[c]; y[o] = v; } }
        // output o with every port current except number `skip`
        inline double seen (int o, int skip) const { double v = y[o]; for (int s = 0; s < S; ++s) if (s != skip) v += D[o][s] * j[s]; return v; }
        inline double out (int o) const { return seen (o, -1); }
        inline void advance (double* q) const
        {
            double v[K];
            for (int c = 0; c < K; ++c) { v[c] = 0.0; for (int s = 0; s < S; ++s) v[c] += P[c][s] * j[s]; }
            for (int d = 0; d < K; ++d) { const double x = q[d]; for (int c = 0; c < K; ++c) v[c] += M[d][c] * x; }      // M is symmetric
            for (int c = 0; c < K; ++c) q[c] = 2.0 * gc[c] * v[c] - q[c];
        }
    private:
        // res() limits resistances to 50 ohm; big capacitors go below that
        void fix (const Cap& c, double g) { const double d = g - 1.0 / std::max (1.0 / g, 50.0); if (d > 0.0) { G[c.a][c.a] += d; if (c.b >= 0) { G[c.b][c.b] += d; G[c.a][c.b] -= d; G[c.b][c.a] -= d; } } }
    };

    // Plate current of a triode: grid at vg, cathode at vk + I Rk, plate at open - Z I. Newton kept inside a
    // bracket that always holds the answer (0 .. the current that would bring the plate down to the cathode).
    inline double triode (double& I, double vg, double vk, double Rk, double open, double Z, double n = 1.0)
    {
        double lo = 0.0, hi = (open - vk) / (Z + Rk);
        if (hi <= 0.0) return I = 0.0;
        I = std::clamp (I, lo, hi);
        for (int it = 0; it < 24; ++it)
        {
            double gg, gp;
            const double k = vk + I * Rk, f = I - n * fast::triode (vg - k, open - Z * I - k, gg, gp);
            (f > 0.0 ? hi : lo) = I;
            double x = I - f / (1.0 + n * (gg * Rk + gp * (Z + Rk)));
            if (x < lo || x > hi) x = 0.5 * (lo + hi);
            const double d = x - I;
            I = x;
            if (std::abs (d) < 3e-7) break;       // the next Newton step would be far below this
        }
        return I;
    }
    // current into a grid behind an impedance Z that would sit at `open`; vk is the cathode
    inline double gridCurrent (double open, double Z, double vk)
    {
        if (open - vk <= -0.25) return 0.0;
        double lo = vk - 0.25, hi = open, u = std::min (open, vk + 0.5), d;
        for (int it = 0; it < 24; ++it)
        {
            const double i = gridD (u - vk, d), f = u + Z * i - open;
            (f > 0.0 ? hi : lo) = u;
            double x = u - f / (1.0 + Z * d);
            if (x < lo || x > hi) x = 0.5 * (lo + hi);
            const double e = x - u;
            u = x;
            if (std::abs (e) < 1e-4) break;
        }
        return gridD (u - vk, d);
    }

    // Triode with its plate load, unbypassed, driving a coupling cap into: Rl to ground, and Rs into a 6L6 grid (as thunder::Driver).
    struct Driver
    {
        double Rp = 270e3, Rk = 2.2e3, Rl = 282e3, Rs = 47e3, Cc = 20e-9;
        double ip = 0.5e-3, vk = 1.5, vc = 170.0, u = 0.0, t = 0.0, vp = 170.0;

        inline void process (double vg, double B, double vkNext, double h)
        {
            const double Gc = Cc / h, D = 1.0 / Rp + Gc;
            double I = ip, U = u;
            for (int it = 0; it < 14; ++it)
            {
                double dig; const double ig = gridD (U - vkNext, dig);
                const double T = U + Rs * ig, dT = 1.0 + Rs * dig;
                const double i1 = T / Rl + ig, di1 = dT / Rl + dig;
                const double Vk = I * Rk;
                const double Vp = (B / Rp + (T + vc) * Gc - I) / D;
                double gg, gp;
                const double ia = fast::triode (vg - Vk, Vp - Vk, gg, gp);
                const double f1 = I - ia, f2 = (Vp - T - vc) * Gc - i1;
                const double pI = -1.0 / D, pU = dT * Gc / D;
                const double a11 = 1.0 + gg * Rk - gp * (pI - Rk), a12 = -gp * pU;
                const double a21 = pI * Gc, a22 = (pU - dT) * Gc - di1;
                const double det = a11 * a22 - a12 * a21;
                const double dI = (f1 * a22 - f2 * a12) / det;
                const double dU = std::clamp ((a11 * f2 - a21 * f1) / det, -40.0, 40.0);
                I = std::max (0.0, I - dI); U -= dU;
                if (std::abs (dI) < 1e-7 && std::abs (dU) < 1e-3) break;
            }
            double dig; const double ig = gridD (U - vkNext, dig);
            ip = I; u = U; t = U + Rs * ig;
            vp = (B / Rp + (t + vc) * Gc - I) / D;
            vc = vp - t;
            vk = I * Rk;
        }
    };
}

class SportsmanAmp
{
public:
    struct Params
    {
        double stdVolume = 0.5, stdTone = 0.5, volume = 0.5, tone = 0.5, speed = 0.5, intensity = 0.0, reverb = 0.0;  // travel 0..1
        bool stdIn = false, fxIn = true;           // which channels the guitar is plugged into
        bool stdHigh = false, fxHigh = false;      // HIGH (treble) jack instead of LOW
        bool flip = false;                         // turn the STANDARD input over
        bool tremOn = true, reverbOn = true;       // the two footswitches
        bool standby = false;                      // as drawn: grounds the signal, the valves stay on
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        sbyR = cur.standby ? 5.0 : kOpen;
        buildFx(); buildMix(); buildDriver(); buildLfo();
        leak.setLowPass (fs, std::min (14000.0, 0.4 * fs), 0.6);     // transformer capacitance
        tank.prepare (fs);
        s = State();
        s.v5a.Rk = 2.2e3; s.v5a.Rl = 282e3; s.v5a.vc = s.v5a.vp = 125.0;
        s.v5b.Rk = 3.9e3; s.v5b.Rl = 470e3; s.v5b.vc = s.v5b.vp = 150.0;
        settle();
        idle = s;
        leak.reset(); tank.reset();
    }

    void reset() { s = idle; leak.reset(); tank.reset(); }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (p.volume != o.volume || p.tone != o.tone || p.reverb != o.reverb) buildFx();
        if (p.volume != o.volume || p.stdVolume != o.stdVolume || p.stdTone != o.stdTone) buildMix();
        if (p.speed != o.speed || p.tremOn != o.tremOn) buildLfo();
        const double goal = p.standby ? 5.0 : kOpen;
        if (sbyR != goal) { sbyR = p.standby ? std::max (goal, sbyR * 0.6) : std::min (goal, sbyR / 0.6); buildDriver(); }
    }

    // guitar volts in -> speaker volts out (4 ohm secondary)
    inline double process (double vin)
    {
        using namespace sportsman;
        const double g1 = input (s.in1, cur.stdIn ? (cur.flip ? -vin : vin) : 0.0, cur.stdHigh, s.vk1);
        const double g2 = input (s.in2, cur.fxIn ? vin : 0.0, cur.fxHigh, s.vk2);

        // ---- tremolo, 16 times slower than the audio
        if (++s.tickN >= kTick) { s.tickN = 0; lfoTick(); }
        const double i2a = s.i2a;

        // ---- V2b, volume B, tone, reverb return -> V4a's grid; the wiper also drives V3
        const double emf = tank.process (cur.reverbOn ? s.tankI : 0.0) * kTank;
        fx.open (s.qf);
        fx.j[2] = s.E / 100e3; fx.j[3] = emf / 1500.0;
        fx.j[0] = -triode (s.i2, g2, s.vk2, 0.0, fx.seen (0, 0), fx.D[0][0]);
        fx.j[1] = -gridCurrent (fx.seen (1, 1), fx.D[1][1], s.vk4);
        fx.j[4] = -gridCurrent (fx.seen (2, 4), fx.D[2][4], s.vk3);
        const double g4 = fx.out (1), g3 = fx.out (2);
        s.vp2 = fx.out (0);
        fx.advance (s.qf);
        s.vk2 += h / 35e-6 * (s.i2 - s.vk2 / 2.2e3);

        // ---- reverb driver: primary inductance, the tank through 5:1, stray capacitance
        {
            static constexpr double n2 = 25.0, Lt = 0.23, Rt = 200.0, Lp = 18.0, Cs = 220e-12, Rp = 700.0;
            const double kt = 1.0 / (1.0 + h * Rt / Lt), Gt = kt * h / (n2 * Lt);
            const double Gg = h / Lp + Gt + Cs / h, I0 = s.iLp + kt * s.iLt - Cs / h * s.e3;
            triode (s.i3, g3, s.vk3, 0.0, s.H + I0 / Gg, Rp + 1.0 / Gg, 2.0);
            const double e = (s.i3 - I0) / Gg;
            s.iLp += h / Lp * e; s.iLt = kt * s.iLt + Gt * e; s.e3 = e;
            s.tankI = 5.0 * s.iLt;
            s.vk3 += h / 1e-6 * (s.i3 - s.vk3 / 200.0);
        }

        // ---- V4a and V1b into the mixing network, V4b's grid
        mix.open (s.qm);
        mix.j[3] = s.E / 100e3;
        mix.j[2] = -s.ig4b;
        mix.j[0] = -triode (s.i4a, g4, s.vk4, 0.0, mix.seen (0, 0), mix.D[0][0]);
        mix.j[1] = -triode (s.i1, g1, s.vk1, 0.0, mix.seen (1, 1), mix.D[1][1]);
        s.ig4b = gridCurrent (mix.seen (2, 2), mix.D[2][2], s.i4b * 1.5e3);
        mix.j[2] = -s.ig4b;
        const double g4b = mix.out (2);
        s.vp4a = mix.out (0); s.vp1 = mix.out (1);
        mix.advance (s.qm);
        s.vk4 += h / 35e-6 * (s.i4a + i2a - s.vk4 / 2.2e3);
        s.vk1 += h / 1e-6 * (s.i1 - s.vk1 / 2.2e3);

        // ---- V4b -> V5a (standby grounds its grid)
        drv.open (s.qd);
        drv.j[2] = s.E / 100e3; drv.j[1] = -s.ig5;
        drv.j[0] = -triode (s.i4b, g4b, 0.0, 1.5e3, drv.seen (0, 0), drv.D[0][0]);
        s.ig5 = gridCurrent (drv.seen (1, 1), drv.D[1][1], s.v5a.vk);
        drv.j[1] = -s.ig5;
        const double g5 = drv.out (1);
        s.vp4b = drv.out (0);
        drv.advance (s.qd);

        // ---- V5a drives V6 and, through 270k / 12k, the inverter V5b, which drives V7
        s.v5a.process (g5, s.E, s.vkP, h);
        double gb = s.v5a.t * (12.0 / 282.0);
        gb -= 11.5e3 * gridCurrent (gb, 11.5e3, s.v5b.vk);
        s.v5b.process (gb, s.E, s.vkP, h);
        const double spk = power (s.v5a.u, s.v5b.u);

        // ---- supply
        {
            const double iR = std::max (0.0, (kRaw - s.D) / kRsrc), iDC = (s.D - s.C) / 1e3, iCG = (s.C - s.G) / 1e3,
                         iGF = (s.G - s.F) / 4.7e3, iFE = (s.F - s.E) / 4.7e3, iGH = (s.G - s.H) / 1e3;
            const double iE = s.i2 + s.i4a + s.i1 + s.i4b + s.v5a.ip + s.v5b.ip;
            s.D += h / 20e-6 * (iR - s.i6 - s.i7 - iDC);
            s.C += h / 30e-6 * (iDC - s.is - iCG);
            s.G += h / 20e-6 * (iCG - iGF - iGH - kExtra);
            s.F += h / 10e-6 * (iGF - iFE - s.iosc - i2a);
            s.E += h / 30e-6 * (iFE - iE);
            s.H += h / 20e-6 * (iGH - s.i3);
        }
        if (! std::isfinite (spk) || ! std::isfinite (s.D) || ! std::isfinite (s.vk4)) { reset(); return 0.0; }
        return leak.process (spk);
    }

    struct Report { double D, C, G, F, E, H, v2p, v2k, v4ap, v4ak, v1p, v1k, v4bp, v4bk, v5ap, v5ak, v5bp, v5bk, vkP, i3, vk3, oscP, oscK, lfo, tankI; };
    Report report() const
    {
        return { s.D, s.C, s.G, s.F, s.E, s.H, s.vp2, s.vk2, s.vp4a, s.vk4, s.vp1, s.vk1, s.vp4b, s.i4b * 1.5e3, s.v5a.vp, s.v5a.vk, s.v5b.vp, s.v5b.vk,
                 s.vkP, s.i3, s.vk3, s.oscP, s.vkO, s.lfo, s.tankI };
    }
    double supply() const { return s.D; }
    double tremolo() const { return s.lfo; }      // V at the top of INTENSITY, for the lamp

private:
    static constexpr double kRaw = 452.0, kRsrc = 520.0, kExtra = 0.024;        // 320 V rms -> peak; 20u ripple and windings averaged
    static constexpr double kZ = 1250.0, kTurns = 17.68, kLh = 12.0, kRdc = 70.0; // half primary: 5000 / 4 : 4 ohm
    static constexpr double kOpen = 1e8, kTank = 0.75;                            // V at the pickup per A in the drive coil
    static constexpr int kTick = 16;

    struct In { double g = 0, vc = 0; };
    struct State
    {
        In in1, in2;
        double qf[8] {}, qm[11] {}, qd[2] {}, qo[6] {};
        double vk1 = 0.9, vk2 = 0.9, vk4 = 1.7, vk3 = 1.3, i1 = 4e-4, i2 = 4e-4, i4a = 3e-4, i4b = 1e-3, i3 = 6e-3, i2a = 5e-4;
        double vp1 = 90, vp2 = 90, vp4a = 170, vp4b = 170, ig4b = 0, ig5 = 0;
        double iLp = 6e-3, iLt = 0, e3 = 0, tankI = 0;
        double iosc = 4e-4, vkO = 0.9, oscP = 150, lfo = 0, igO = 0; int tickN = 0;
        sportsman::Driver v5a, v5b;
        double vkP = 23, e = 0, iLm = 0, i6 = 0.055, i7 = 0.055, is = 0.008;
        double vLe = 0, iLe = 0, vRes = 0, iLr = 0;       // speakers (reflected)
        double D = 370, C = 325, G = 285, F = 260, E = 243, H = 280;
    };

    // guitar (10k) -> jack -> grid
    inline double input (In& n, double v, bool high, double vk)
    {
        using namespace thunder;
        const double Gs = high ? 1.0 / (10e3 + h / 5e-9) : 1.0 / 110e3, Gl = high ? 1.0 / 82.456e3 : 1.0 / 470e3, Gm = 110e-12 / h;
        if (! high) n.vc = 0.0;
        double g = n.g;
        for (int it = 0; it < 8; ++it)
        {
            double d; const double ig = gridD (g - vk, d);
            const double dg = ((v - n.vc - g) * Gs - g * Gl - ig - Gm * (g - n.g)) / (Gs + Gl + d + Gm);
            g += dg;
            if (std::abs (dg) < 1e-7) break;
        }
        if (high) n.vc += (v - n.vc - g) * Gs * h / 5e-9;
        return n.g = g;
    }

    static double taper (double k) { return mahaffay::aTaper (k); }

    void buildFx()
    {
        // 0 V2b plate, 1 its decoupled supply, 2 after 20n, 3 VOLUME B top, 4 wiper, 5 tone feed, 6 100k-3n3, 7 dark, 8 bright,
        // 9 tone wiper, 10 V4a grid, 11 INTENSITY wiper, 12 its top (tank), 13 V3 grids
        const double v = std::sqrt (taper (cur.volume)), t = cur.tone, r = cur.reverb;
        fx.clear();
        fx.res (0, 1, 270e3); fx.res (1, -1, 100e3); fx.res (2, 3, 470e3);
        fx.res (3, 4, 500e3 * (1.0 - v)); fx.res (4, -1, 500e3 * v);
        fx.res (4, 5, 270e3); fx.res (5, 6, 100e3); fx.res (5, 7, 150e3); fx.res (8, -1, 100e3);
        fx.res (7, 9, 500e3 * t); fx.res (9, 8, 500e3 * (1.0 - t)); fx.res (9, 10, 100e3);
        fx.res (10, 11, 10e3); fx.res (12, 11, 50e3 * (1.0 - r)); fx.res (11, -1, 50e3 * r); fx.res (12, -1, 1500.0);
        fx.res (4, 13, 2.2e6);
        fx.build ({ { 1, -1, 50e-9 }, { 0, 2, 20e-9 }, { 2, 3, 500e-12 }, { 6, -1, 3.3e-9 }, { 7, -1, 10e-9 }, { 5, 8, 3.3e-9 }, { 10, -1, 120e-12 }, { 13, -1, 180e-12 } },
                  { 0, 10, 1, 12, 13 }, { -1, -1, -1, -1, -1 }, { 0, 10, 13 }, h);
    }

    void buildMix()
    {
        // 0 V4a plate, 1 its supply, 2 between the 10n, 3 VOLUME A top, 4 wiper, 5 V4b grid, 6 STANDARD mix point, 7 STANDARD tone wiper,
        // 8 dark end, 9 bright end, 10 150k-3n3, 11 3n3-68k, 12 VOLUME wiper, 13 its top, 14 V1b plate, 15 its supply
        const double v = std::sqrt (taper (cur.volume)), sv = taper (cur.stdVolume), t = cur.stdTone;
        mix.clear();
        mix.res (0, 1, 270e3); mix.res (1, -1, 100e3); mix.res (2, -1, 220e3);
        mix.res (3, 4, 500e3 * (1.0 - v)); mix.res (4, -1, 500e3 * v); mix.res (4, 5, 220e3);
        mix.res (5, 6, 470e3); mix.res (6, -1, 470e3); mix.res (6, 7, 470e3);
        mix.res (8, 7, 500e3 * t); mix.res (7, 9, 500e3 * (1.0 - t));
        mix.res (12, 10, 150e3); mix.res (10, 8, 680e3); mix.res (11, -1, 68e3); mix.res (9, -1, 1e6);
        mix.res (13, 12, 500e3 * (1.0 - sv)); mix.res (12, -1, 500e3 * sv);
        mix.res (14, 15, 270e3); mix.res (15, -1, 100e3);
        mix.build ({ { 1, -1, 50e-9 }, { 0, 2, 10e-9 }, { 2, 3, 10e-9 }, { 5, -1, 120e-12 }, { 6, 7, 500e-12 }, { 8, -1, 1e-9 }, { 10, -1, 3.3e-9 },
                     { 12, 11, 3.3e-9 }, { 11, 9, 500e-12 }, { 14, 13, 100e-9 }, { 15, -1, 50e-9 } },
                   { 0, 14, 5, 1 }, { -1, -1, -1, 15 }, { 0, 14, 5 }, h);
    }

    void buildDriver()
    {
        drv.clear();                 // 0 V4b plate, 1 after 20n, 2 V5a grid
        drv.res (0, -1, 100e3); drv.res (1, 2, 270e3); drv.res (2, -1, 100e3); drv.res (2, -1, sbyR);
        drv.build ({ { 0, 1, 20e-9 }, { 2, -1, 120e-12 } }, { 0, 2, 0 }, { -1, -1, -1 }, { 0, 2 }, h);
    }

    void buildLfo()
    {
        // 0 V1a plate, 1 speed, 2, 3 phase shift, 4 grid, 5 after 10n, 6 30n, 7 INTENSITY top
        osc.clear();
        osc.res (0, -1, 270e3); osc.res (1, -1, 100e3 + 500e3 * std::pow (1.0 - cur.speed, 1.6));
        osc.res (2, -1, 1e6); osc.res (3, -1, 1.5e6); osc.res (3, 4, 2.2e3); osc.res (5, 6, 2.2e6);
        osc.res (6, 7, cur.tremOn ? 6.8e6 : 1e11); osc.res (7, -1, 500e3);
        osc.build ({ { 0, 1, 30e-9 }, { 1, 2, 20e-9 }, { 2, 3, 10e-9 }, { 0, 5, 10e-9 }, { 6, -1, 30e-9 }, { 7, -1, 100e-9 } },
                   { 0, 4, 0 }, { -1, -1, -1 }, { 0, 4, 7 }, h * kTick);
    }

    void lfoTick()
    {
        using namespace sportsman;
        const double H = h * kTick;
        osc.open (s.qo);
        osc.j[2] = s.F / 270e3;
        osc.j[0] = 0.0; osc.j[1] = 0.0;
        // the phase-shift capacitors tie this valve's own grid to its plate, so both go in one equation (regula falsi)
        const double p0 = osc.out (0), g0 = osc.out (1);
        auto miss = [&] (double I)
        {
            const double g = g0 - osc.D[1][0] * I;
            s.igO = gridCurrent (g, osc.D[1][1], s.vkO);
            double gg, gp;
            return I - fast::triode (g - osc.D[1][1] * s.igO - s.vkO, p0 - osc.D[0][0] * I - osc.D[0][1] * s.igO - s.vkO, gg, gp);
        };
        double lo = 0.0, hi = 5e-3, fl = miss (lo), fh = hi, I = 0.0;
        if (fl < 0.0)
            for (int k = 0, side = 0; k < 40; ++k)
            {
                const double x = (lo * fh - hi * fl) / (fh - fl), f = miss (x);
                const bool done = std::abs (x - I) < 1e-9;
                I = x;
                if (done) break;
                if (f > 0.0) { hi = x; fh = f; if (side == 1) fl *= 0.5; side = 1; }
                else         { lo = x; fl = f; if (side == 2) fh *= 0.5; side = 2; }
            }
        s.iosc = I; osc.j[0] = -I; osc.j[1] = -s.igO;
        s.oscP = osc.out (0); s.lfo = osc.out (2);
        osc.advance (s.qo);
        s.vkO += H / 35e-6 * (s.iosc - s.vkO / 2.2e3);
        double gg, gp;
        s.i2a = fast::triode (cur.intensity * s.lfo - s.vk4, s.F - s.vk4, gg, gp);
    }

    // the two 6L6 against their shared cathode resistor, the transformer and the speakers' impedance (as in ThunderAmp)
    inline double power (double vg1, double vg2)
    {
        using namespace thunder;
        // two 8 ohm 12" in parallel as a Thevenin branch: Re + (Le || Rle) + (Lr || Cr || Rr), all times 1250 / 4
        static constexpr double k = kZ / 4.0;
        static constexpr double Re = 3.2 * k, Le = 0.38e-3 * k, Rle = 11.0 * k, Rr = 19.0 * k, Cr = 300e-6 / k, Lr = 9.2e-3 * k;   // ~96 Hz
        const double z1 = 1.0 / (1.0 / Rle + h / Le), h1 = -s.iLe * z1;
        const double z2 = 1.0 / (1.0 / Rr + Cr / h + h / Lr), h2 = (Cr / h * s.vRes - s.iLr) * z2;
        const double Gl = 1.0 / (Re + z1 + z2), Vh = h1 + h2;
        const double Gt = Gl + h / kLh, I0 = s.iLm - Vh * Gl;       // i6 - i7 = Gt e + I0
        double vk = s.vkP, e = s.e;
        Pent a, b;
        for (int it = 0; it < 16; ++it)
        {
            a = fast::sixL6 (vg1 - vk, s.C - vk, s.D - kRdc * s.i6 - e - vk);
            b = fast::sixL6 (vg2 - vk, s.C - vk, s.D - kRdc * s.i7 + e - vk);
            const double f1 = vk / 200.0 - (a.ip + b.ip + a.is + b.is);
            const double f2 = a.ip - b.ip - Gt * e - I0;
            const double dak = -(a.dg + a.ds + a.dp), dbk = -(b.dg + b.ds + b.dp);
            const double a11 = 1.0 / 200.0 - 1.15 * (dak + dbk), a12 = a.dp - b.dp;
            const double a21 = dak - dbk, a22 = -(a.dp + b.dp) - Gt;
            const double det = a11 * a22 - a12 * a21;
            const double dk = std::clamp ((f1 * a22 - f2 * a12) / det, -20.0, 20.0);
            const double de = std::clamp ((a11 * f2 - a21 * f1) / det, -120.0, 120.0);
            vk -= dk; e -= de;
            if (std::abs (dk) < 3e-3 && std::abs (de) < 2e-2) break;
        }
        s.vkP = vk; s.e = e; s.i6 = a.ip; s.i7 = b.ip; s.is = a.is + b.is;
        const double il = (e - Vh) * Gl;
        const double vLe = il * z1 + h1; s.iLe += h / Le * vLe;
        s.vRes = il * z2 + h2; s.iLr += h / Lr * s.vRes;
        s.iLm += h * e / kLh;
        return e / kTurns;
    }

    // run to the idle point with the slow capacitors sped up, then let the tremolo oscillator build up and rest
    void settle()
    {
        const Params keep = cur;
        cur.stdIn = cur.fxIn = false; cur.intensity = 0.0;
        const int n = (int) (0.5 * fs);
        for (int i = 0; i < n; ++i)
        {
            process (0.0);
            if (i > n * 3 / 4) continue;
            const double q = 20.0 * h, iE = s.i2 + s.i4a + s.i1 + s.i4b + s.v5a.ip + s.v5b.ip, iF = iE + s.iosc + s.i2a;
            s.H += q * (s.G - 1e3 * s.i3 - s.H); s.E += q * (s.F - 4.7e3 * iE - s.E); s.F += q * (s.G - 4.7e3 * iF - s.F);
            s.vk2 += q * (s.i2 * 2.2e3 - s.vk2); s.vk4 += q * ((s.i4a + s.i2a) * 2.2e3 - s.vk4); s.vkO += q * (s.iosc * 2.2e3 - s.vkO);
        }
        const double vk4 = s.vk4;
        for (int i = 0; i < (int) (4.0 * fs / kTick); ++i) { lfoTick(); s.vk4 = vk4; }
        cur = keep;
    }

    double fs = 0.0, h = 1.0 / 96000.0, sbyR = kOpen;
    sportsman::Net<14, 8, 5, 3> fx;
    sportsman::Net<16, 11, 4, 3> mix;
    sportsman::Net<3, 2, 3, 2> drv;
    sportsman::Net<8, 6, 3, 3> osc;
    Params cur;
    State s, idle;
    SpringTank tank;
    Biquad leak;
};

// The matching cabinet: two ceramic 12" in a closed box, close-miked between cone and edge.
// The bass resonance and the rising top are partly in the amp already (the load curve above).
class SportsmanSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 72.0, 0.8);
        f[1].setPeak (fs, 135.0, 0.9, 1.5);       // closed box, two cones
        f[2].setPeak (fs, 450.0, 0.7, 2.5);        // body
        f[3].setPeak (fs, 2200.0, 1.0, 2.0);      // 12" presence
        f[4].setPeak (fs, 3300.0, 2.5, 1.0);
        f[5].setLowPass (fs, 4300.0, 0.8);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};

} // namespace decade
