// ColiseumAmp.h - American transistor bass amp of the seventies, some 300 W into 2 ohm. Whole circuit, from the maker's
// own drawings: preamp 32-2006 (August 1975), power amp 32-2018 and supply. No valve, no op-amp, no output transformer.
//
//   INPUT 1 -> 47k + 47k side by side -> gate of a 2N4304 FET (150k to ground). INPUT 2 halves it: its 47k faces the other's
//   -> FET + 2N4250 PNP in a loop, 15k back to the source, 23x at most.  The foot of the loop, 680 ohm:
//        NORM: 470n beside 470 ohm + 10u (13x flat, 23x on top)     BRITE: the 470n alone (nothing left of the bass)
//   -> VOLUME, first half: 50k log, 39k from its top to its wiper
//   -> four BC107, each one a band of its own (22k in, 220k and a capacitor back), all from the same wiper:
//        LO BASS around 30 Hz, HI BASS 120 Hz, MID 500 Hz (HI: 700 Hz, and thinner), TREBLE 1 to 10 kHz (HI: higher)
//      -> a 25k pot each, 8k2 -> one BC107 that adds them up. All four at zero is silence.
//   -> VOLUME, second half, on the same shaft, wired like the first
//   -> power amp: 3k3, 100n, 22k; NPN pair on a current source, 2N4888, drivers, 3 + 3 2N3773. Gain 1 + 10k / 330 = 31,
//      with 10u at the foot. Emitter resistors watched by two transistors that hold the current when the speaker
//      asks for too much at too few volts.
//   Supply: +/- 50 V, 6900u a side, unregulated; +30, +23 and -15 V for the preamp
//
// The FET pair is one network, everything from its output to the power amp's input another; the second loads the first with
// a sample of delay (its output is some tens of ohms). The power amp's loop is fast, so inside its rails it is taken as exact.
// Read or chosen here: C115, whose value is cut off on the drawing (".0"), is 10n as its twin in MID; FET at 5 mA / -3 V,
// BC107B at a gain of 290, winding resistance (for 320 W into 2 ohm), taper of the pots, impedance of the 4 ohm 15".
#pragma once
#include "SupremAmp.h"       // Net

namespace decade
{
class ColiseumAmp
{
public:
    struct Params
    {
        double volume = 0.5, lobass = 0.5, hibass = 0.5, mid = 0.5, treble = 0.5;     // knob travel 0..1
        bool brite = false, midHi = false, trebleHi = false, input2 = false;
        bool operator== (const Params& o) const
        {
            return volume == o.volume && lobass == o.lobass && hibass == o.hibass && mid == o.mid && treble == o.treble
                && brite == o.brite && midHi == o.midHi && trebleHi == o.trebleHi && input2 == o.input2;
        }
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep;
        buildFront(); buildBands(); buildSpeaker(); reset();
    }
    void reset() { s = idle; front.set (idleFront); bands.set (idleBands); std::copy (idleVolts, idleVolts + Compact::NC, volts); recharge (front); rechargeBands(); std::copy (bands.u, bands.u + Compact::NA, before); }
    void setParams (const Params& p)
    {
        if (p == cur) return;
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (o.brite != p.brite || o.input2 != p.input2) buildFront();
        Params q = p; q.brite = o.brite; q.input2 = o.input2;
        if (! (q == o)) buildBands();
    }
    void setSpeaker (double parallel) { cabs = parallel; buildSpeaker(); }       // 1 = one cab of 4 ohm, 2 = two of them

    // volts at the jack -> volts across the speaker
    inline double process (double vin)
    {
        const double y = powerAmp (preamp (vin));
        if (! std::isfinite (y) || ! std::isfinite (s.vp + s.vn + s.load + front.v[S1] + collectors[4])) { reset(); return 0.0; }
        return y;
    }

    double rails() const { return 0.5 * (s.vp + s.vn); }

    struct Report { double source, first, c[5], drive, vp, vn, out; bool held; };
    Report report() const
    {
        return { front.v[S1], front.v[O], { collectors[0], collectors[1], collectors[2], collectors[3], collectors[4] }, drive, s.vp, s.vn, s.out, held };
    }

private:
    enum FrontNode { G1, S1, D1, O, FT, FB, LC, kFront };                       // gate, source, PNP base, output, foot of the loop
    enum BandNode { IN, TOP, BUS, A3, M3, B3, C3, P3, A4, M4, B4, C4, P4, A5, M5, B5, C5, P5, L5, H5, A6, T6, U6, B6, C6, P6,
                    W3, W4, W5, W6, SUM, B7, C7, E7, V7, WV, PA, PIN, kBands };
    suprem::Net<kFront, 4, 6> front;
    suprem::Net<kBands, 10, 24> bands;
    decltype (front.get()) idleFront {};
    decltype (bands.get()) idleBands {};       // of this one only its matrices, u and capJ are used: see Compact

    // The same network as `bands`, boiled down to what a sample needs: only the capacitors and the transistors are left, all the
    // plain nodes in between are folded into the matrices. Same sums, a third of the work.
    struct Compact
    {
        static constexpr int NC = 21, NA = 10, ND = NC + 2;            // drives: what the capacitors hold, the input, the supplies
        alignas (16) double fromDrive[ND][NC + NA + 2], fromDevice[NA][NC + NA + 2];      // -> capacitor volts, device volts, PIN, IN
        double Zaa[NA][NA], G[NC], step[NA]; bool trap[NC];

        template <class N, class Supply> void build (const N& n, Supply&& supply)
        {
            auto out = [&] (double (&row)[NC + NA + 2], auto&& z)      // z (node) = volts there per amp of drive
            {
                for (int c = 0; c < NC; ++c) row[c] = z (n.caps[c].a) - (n.caps[c].b >= 0 ? z (n.caps[c].b) : 0.0);
                for (int a = 0; a < NA; ++a) row[NC + a] = z (n.active[a]);
                row[NC + NA] = z (PIN); row[NC + NA + 1] = z (IN);
            };
            for (int c = 0; c < NC; ++c)
            {
                const auto& k = n.caps[c]; G[c] = k.G; trap[c] = k.trap;
                out (fromDrive[c], [&] (int x) { return n.Z[x][k.a] - (k.b >= 0 ? n.Z[x][k.b] : 0.0); });
            }
            out (fromDrive[NC], [&] (int x) { return n.Z[x][IN]; });
            double J[kBands] {}; supply (J);
            out (fromDrive[NC + 1], [&] (int x) { double v = 0.0; for (int j = 0; j < kBands; ++j) v += n.Z[x][j] * J[j]; return v; });
            for (int a = 0; a < NA; ++a) { out (fromDevice[a], [&] (int x) { return n.Z[x][n.active[a]]; }); step[a] = n.step[a]; for (int b = 0; b < NA; ++b) Zaa[a][b] = n.Zaa[a][b]; }
        }
    } fast;

    struct State
    {
        double vp = 50, vn = 50, phase = 0, foot = 0;      // the rails; the mains, in turns; across the 10u of the feedback
        double iLe = 0, iLr = 0, vCr = 0, out = 0;         // the speaker
        double load = 0;                                   // what the second network took from the first
    } s, idle;

    template <class N> static void recharge (N& n)
    {
        // what a capacitor remembers of a resting circuit is its conductance times its voltage
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }

    void rechargeBands() { for (int c = 0; c < Compact::NC; ++c) bands.capJ[c] = fast.G[c] * volts[c]; }

    void wire()
    {
        int i = 0; for (int x : { G1, S1, D1, O }) front.active[i++] = x;
        front.nc = 0; front.tolerance = 0.0005; front.iterations = 40; front.step[1] = front.step[2] = 0.5; front.step[0] = 2.0;
        front.cap (D1, O, 100e-12); front.cap (LC, O, 1e-9); front.cap (FT, -1, 0.47e-6); front.cap (FT, FB, 10e-6); front.cap (G1, -1, 10e-12);

        i = 0; for (int x : { B3, C3, B4, C4, B5, C5, B6, C6, B7, C7 }) { bands.step[i] = (i & 1) ? 60.0 : 0.1; bands.active[i++] = x; }
        auto& n = bands; n.nc = 0; n.tolerance = 0.0005; n.iterations = 40;
        n.cap (IN, TOP, 0.47e-6);
        n.cap (A3, C3, 22e-9); n.cap (M3, B3, 0.22e-6); n.cap (C3, P3, 2e-6);
        n.cap (A4, C4, 5e-9); n.cap (M4, B4, 47e-9); n.cap (C4, P4, 0.47e-6);
        n.cap (A5, C5, 1e-9); n.cap (A5, L5, 1e-9); n.cap (M5, B5, 10e-9); n.cap (C5, P5, 47e-9); n.cap (C5, H5, 0.47e-6);
        n.cap (A6, C6, 200e-12); n.cap (T6, -1, 1.5e-9); n.cap (T6, U6, 5e-9); n.cap (U6, B6, 10e-9); n.cap (C6, P6, 47e-9);
        n.cap (SUM, B7, 2e-6); n.cap (B7, C7, 100e-12); n.cap (C7, E7, 2e-6);
        n.cap (PA, PIN, 0.1e-6);
    }
    void buildFront()
    {
        auto& n = front; n.begin (h);
        srcG = cur.input2 ? 1.0 / 47e3 : 2.0 / 47e3;           // with INPUT 2 alone the other 47k goes to ground
        n.M[G1][G1] += 2.0 / 47e3; n.res (G1, -1, 150e3);
        n.res (D1, -1, 680); n.res (S1, O, 15e3); n.res (S1, -1, 15e3); n.res (S1, LC, 150); n.res (S1, FT, 680);
        n.res (FB, -1, cur.brite ? 100470.0 : 470.0); n.res (O, -1, 5.6e3);
        n.build();
    }
    void buildBands()
    {
        auto& n = bands; n.begin (h);
        n.res (IN, -1, kLink);
        const double t = mahaffay::aTaper (cur.volume);
        auto volume = [&] (int top, int wiper) { n.res (top, wiper, 50e3 * (1 - t)); n.res (top, wiper, 39e3); n.res (wiper, -1, 50e3 * t); };
        volume (TOP, BUS);
        auto stage = [&] (int b, int c) { n.res (c, -1, 10e3); n.res (c, b, 220e3); n.res (b, -1, 470e3); };
        n.res (BUS, A3, 22e3); n.res (A3, M3, 3.3e3); stage (B3, C3);
        n.res (BUS, A4, 33e3); n.res (A4, M4, 3.3e3); stage (B4, C4);
        n.res (BUS, A5, 22e3); n.res (A5, M5, 3.3e3); stage (B5, C5);
        n.res (L5, C5, cur.midHi ? 2.2e6 : 50.0); n.res (H5, P5, cur.midHi ? 2.2e6 : 50.0);
        n.res (BUS, A6, cur.trebleHi ? 7.5e3 : 15e3); n.res (A6, T6, 3.3e3); n.res (U6, -1, 47e3); stage (B6, C6);
        n.res (T6, U6, cur.trebleHi ? 1e9 : 50.0);
        auto pot = [&] (int p, int w, double k) { n.res (p, w, 25e3 * (1 - k)); n.res (w, -1, 25e3 * k); n.res (w, SUM, 8.2e3); };
        pot (P3, W3, cur.lobass); pot (P4, W4, cur.hibass); pot (P5, W5, cur.mid); pot (P6, W6, cur.treble);
        n.res (C7, -1, 8.2e3); n.res (C7, B7, 47e3); n.res (B7, -1, 100e3);
        n.res (E7, V7, 470); volume (V7, WV);
        n.res (WV, PA, 3.3e3); n.res (PIN, -1, 22e3);
        n.build();
        fast.build (n, supplies);
    }

    // a 15" of 4 ohm: Re + (Le || Rle) + cone resonance at 50 Hz
    static constexpr double Re = 3.3, Le = 0.8e-3, Rle = 14.0, Rr = 20.0, Lr = 11.4e-3, Cr = 889e-6;
    double spkG = 0.0, zLe = 0.0, zR = 0.0, cabs = 1.0;
    void buildSpeaker() { zLe = 1.0 / (1.0 / Rle + h / Le); zR = 1.0 / (1.0 / Rr + h / Lr + Cr / h); spkG = 1.0 / (Re + zLe + zR); }

    // idle point: long steps first (every capacitor is implicit, so they are safe), then the real one
    void initial()
    {
        const double keep = h;
        s = State();
        front.guess ({ 0, 1.7, 22.4, 4, 1.7, 0, 1.7 });
        bands.guess ({ 4, 0, 0,  0, 0, 0.6, 9, 0,  0, 0, 0.6, 9, 0,  0, 0, 0.6, 9, 0, 9, 0,  0, 0, 0, 0.6, 9, 0,  0, 0, 0, 0,  0, 0.6, 8, 0, 0, 0, 0, 0 });
        for (int c = 0; c < Compact::NC; ++c) volts[c] = bands.v[bands.caps[c].a] - (bands.caps[c].b >= 0 ? bands.v[bands.caps[c].b] : 0.0);
        for (double step : { 1.0e-4, 5.0e-3, 5.0e-2 })
        {
            h = step; buildFront(); buildBands(); recharge (front); rechargeBands();
            for (int i = 0; i < 200; ++i) preamp (0.0);
        }
        h = keep; buildFront(); buildBands(); recharge (front); rechargeBands();
        for (int i = 0; i < 200; ++i) preamp (0.0);
        idleFront = front.get(); idleBands = bands.get(); std::copy (volts, volts + Compact::NC, idleVolts);
        buildSpeaker();
        for (int i = 0; i < (int) (0.5 * fs); ++i) powerAmp (0.0);      // the rails find their ripple
        idle = s;
    }

    static constexpr double vt = 0.02585;
    static inline double expo (double v, double& g)      // straight on beyond 0.8 V, which no junction here reaches
    {
        const double x = v / vt, c = std::min (x, 31.0);
        if (c < -40.0) { g = 0.0; return 0.0; }
        const double e = std::exp (c); g = e / vt;
        return e * (1.0 + x - c);
    }
    // BC107B with its emitter on the ground
    template <int A> static inline void bc107 (const double* u, double* i, double (&d)[A][A], int b)
    {
        static constexpr double Is = 1.5e-14, bf = 1.0 / 290.0, br = 1.0 / 4.0;
        const int c = b + 1;
        double gf, gr; const double f = Is * expo (u[b], gf), r = Is * expo (u[b] - u[c], gr); gf *= Is; gr *= Is;
        i[c] += f - r * (1.0 + br); d[c][b] += gf - gr * (1.0 + br); d[c][c] += gr * (1.0 + br);
        i[b] += f * bf + r * br; d[b][b] += gf * bf + gr * br; d[b][c] -= gr * br;
    }

    inline double preamp (double vin)
    {
        auto& a = front; a.start();
        a.J[G1] += vin * srcG; a.J[D1] += 23.0 / 680.0; a.J[S1] -= 15.0 / 15e3; a.J[O] -= 15.0 / 5.6e3 + s.load;
        a.solve ([] (const double* u, double* i, double (&d)[4][4])
        {
            // the FET, either way round, and its gate
            static constexpr double k = 5.0e-3 / 9.0, vp = 3.0;
            const double vds = u[2] - u[1], hi = vds >= 0 ? u[1] : u[2], on = std::max (0.0, u[0] - hi + vp), x = std::abs (vds);
            double I, gm, go;
            if (x < on) { I = k * x * (2 * on - x); gm = 2 * k * x; go = 2 * k * (on - x); } else { I = k * on * on; gm = 2 * k * on; go = 0; }
            const double lam = 0.01, m = 1 + lam * x; go = go * m + I * lam + 1e-9; I *= m; gm *= m;
            const double sg = vds >= 0 ? 1.0 : -1.0; I *= sg;
            const int lo = vds >= 0 ? 1 : 2;                      // the end that acts as the source
            i[2] += I; i[1] -= I;
            d[2][2] += go; d[2][1] -= go; d[1][2] -= go; d[1][1] += go;
            d[2][0] += sg * gm; d[2][lo] -= sg * gm; d[1][0] -= sg * gm; d[1][lo] += sg * gm;
            double g; const double q = 1e-14 * expo (u[0] - u[1], g); g *= 1e-14;
            i[0] += q; i[1] -= q; d[0][0] += g; d[0][1] -= g; d[1][0] -= g; d[1][1] += g;
            // 2N4250, emitter on the +23 V
            static constexpr double Is = 1.0e-14, bf = 1.0 / 250.0, br = 1.0 / 4.0;
            double gf, gr; const double f = Is * expo (23.0 - u[2], gf), r = Is * expo (u[3] - u[2], gr); gf *= Is; gr *= Is;
            i[3] -= f - r * (1 + br); d[3][2] += gf - gr * (1 + br); d[3][3] += gr * (1 + br);
            i[2] -= f * bf + r * br; d[2][2] += gf * bf + gr * br; d[2][3] -= gr * br;
        });

        return adder (a.v[O]);
    }

    static void supplies (double* J)
    {
        for (int c : { C3, C4, C5, C6 }) J[c] += 30.0 / 10e3;
        for (int b : { B3, B4, B5, B6 }) J[b] -= 15.0 / 470e3;
        J[C7] += 30.0 / 8.2e3; J[B7] -= 15.0 / 100e3;
    }
    // the volume, the four bands and the transistor that adds them up: volts in -> volts at the power amp
    inline double adder (double vin)
    {
        static constexpr int NC = Compact::NC, NA = Compact::NA, W = NC + NA + 2;
        auto& n = bands; const auto& f = fast;
        alignas (16) double y[W];
        for (int k = 0; k < W; ++k) y[k] = f.fromDrive[NC][k] * (vin / kLink) + f.fromDrive[NC + 1][k];
        for (int c = 0; c < NC; ++c) { const double q = n.capJ[c]; for (int k = 0; k < W; ++k) y[k] += f.fromDrive[c][k] * q; }

        double* u = n.u; double i[NA] {};
        for (int a = 0; a < NA; ++a) { const double was = u[a]; u[a] += std::clamp (was - before[a], -0.5 * f.step[a], 0.5 * f.step[a]); before[a] = was; }      // a first guess: on as it was going
        for (int it = 0; it < 40; ++it)
        {
            double g[NA][2];                         // each transistor only sees its own base and collector
            double K[NA][NA + 1];
            for (int q = 0; q < NA; q += 2)
            {
                double ii[2] {}, d[2][2] {}; bc107 (u + q, ii, d, 0);
                i[q] = ii[0]; i[q + 1] = ii[1]; g[q][0] = d[0][0]; g[q][1] = d[0][1]; g[q + 1][0] = d[1][0]; g[q + 1][1] = d[1][1];
            }
            for (int a = 0; a < NA; ++a)
            {
                double r = u[a] - y[NC + a];
                for (int q = 0; q < NA; q += 2)
                {
                    const double zb = f.Zaa[a][q], zc = f.Zaa[a][q + 1];
                    r += zb * i[q] + zc * i[q + 1];
                    K[a][q] = zb * g[q][0] + zc * g[q + 1][0]; K[a][q + 1] = zb * g[q][1] + zc * g[q + 1][1];
                }
                K[a][a] += 1.0; K[a][NA] = r;
            }
            for (int a = 0; a < NA; ++a)         // resistors against transistors: no pivoting needed
            {
                const double p = 1.0 / K[a][a];
                for (int r = a + 1; r < NA; ++r) { const double m = K[r][a] * p; for (int c = a + 1; c <= NA; ++c) K[r][c] -= m * K[a][c]; }
            }
            double x[NA], mx = 0.0;
            for (int a = NA - 1; a >= 0; --a) { double t = K[a][NA]; for (int c = a + 1; c < NA; ++c) t -= K[a][c] * x[c]; x[a] = t / K[a][a]; }
            for (int a = 0; a < NA; ++a) { u[a] -= std::clamp (x[a], -f.step[a], f.step[a]) * (it < 14 ? 1.0 : 0.4); mx = std::max (mx, std::abs (x[a])); }
            if (mx < 5.0e-4 || it == 39)             // converged: the currents follow the last step linearly
            {
                for (int q = 0; q < NA; q += 2) for (int e = q; e < q + 2; ++e) i[e] -= g[e][0] * x[q] + g[e][1] * x[q + 1];
                break;
            }
        }
        for (int a = 0; a < NA; ++a) { const double q = i[a]; for (int k = 0; k < W; ++k) y[k] -= f.fromDevice[a][k] * q; }
        for (int c = 0; c < NC; ++c) { volts[c] = y[c]; n.capJ[c] = f.trap[c] ? 2.0 * f.G[c] * y[c] - n.capJ[c] : f.G[c] * y[c]; }
        s.load = (vin - y[NC + NA + 1]) / kLink;
        for (int k = 0; k < 5; ++k) collectors[k] = u[2 * k + 1];
        return drive = y[NC + NA];
    }

    inline double powerAmp (double v)
    {
        // the speaker as a conductance and a current
        const double e = -zLe * s.iLe, r = zR * (Cr / h * s.vCr - s.iLr), G = spkG * cabs, i0 = -(e + r) * G;
        const double want = v + kRf * (v - s.foot) / kRg;
        auto limit = [&] (double rail) { return (rail - kRe * i0) / (1.0 + kRe * G); };
        double hi = std::max (0.0, limit (s.vp - kDrop)), lo = std::min (0.0, limit (-(s.vn - kDrop)));
        // the watchdogs: 8.5 A at no volts, more the further the output is from the ground on their own side
        const double topI = (kHold - i0) / (G - kFold), lowI = (-kHold - i0) / (G - kFold);
        held = false;
        if (G > kFold) { if (topI < hi) { held = want > topI; hi = topI; } if (lowI > lo) { held = held || want < lowI; lo = lowI; } }
        const double y = knee (want, lo, hi);
        s.foot += h / 10e-6 * (y - s.foot) / (kRf + kRg);

        const double i = (i0 + y * G) / cabs, vL = zLe * (i - s.iLe), vR = zR * i + r;      // one cab's current
        s.iLe += h / Le * vL; s.iLr += h / Lr * vR; s.vCr = vR;
        s.out = y;

        // mains -> bridge -> 6900u a side
        s.phase += 60.0 * h; if (s.phase >= 1.0) s.phase -= 1.0;
        const double w = kPeak * std::abs (std::sin (6.283185307179586 * s.phase)), io = i * cabs;
        s.vp = std::max (0.0, s.vp + h / 6900e-6 * (std::max (0.0, (w - s.vp) / kWind) - kIdle - std::max (0.0, io)));
        s.vn = std::max (0.0, s.vn + h / 6900e-6 * (std::max (0.0, (w - s.vn) / kWind) - kIdle - std::max (0.0, -io)));
        return y;
    }
    // straight until the last half volt under each limit
    static inline double knee (double x, double lo, double hi)
    {
        static constexpr double k = 0.5;
        auto top = [] (double d) { return d >= k ? 0.0 : d <= -k ? d : -(k - d) * (k - d) / (4.0 * k); };    // d = room left
        const double mid = lo > hi ? 0.0 : 0.5 * (lo + hi);
        return x > mid ? x + top (hi - x) : x - top (x - lo);
    }

    static constexpr double kLink = 50.0;                  // between the two networks
    static constexpr double kRf = 10e3, kRg = 330.0;
    static constexpr double kRe = 0.11;                    // three 0.33 ohm side by side
    static constexpr double kDrop = 2.4;                   // three junctions and a saturated 2N4888 (or driver, below)
    static constexpr double kHold = 8.5, kFold = 0.62;     // amps, and amps a volt: 0.6 V over 270 / 420 of an emitter resistor, and the 2k2
    static constexpr double kPeak = 51.0, kWind = 0.62;    // of one half of the winding, diodes taken off
    static constexpr double kIdle = 0.10;
    double fs = 0.0, h = 1.0 / 96000.0, srcG = 2.0 / 47e3;
    double volts[Compact::NC] {}, idleVolts[Compact::NC] {}, collectors[5] {}, before[Compact::NA] {}, drive = 0.0;       // across each capacitor of the bands
    bool held = false;
    Params cur;
};
} // namespace decade
