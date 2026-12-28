// Gold100Amp.h - G0LD 100: a German four-input mixer head of 1966 in a gold steel case, four ECC83 in front of a 2N3055
// output stage with a transformer. Whole circuit, from the maker's drawing "M 100".
//
//   inputs 1-4   22n, 100k -> ECC83 (22k / 2k2 || 10u, 1M) -> 10n -> 100k -> VOLUME 500k, the way it is drawn:
//                TONE 2M S with its wiper on the ground, 22k from before the 100k (lows are lost) at one end, 2n2 from after it
//                (highs are lost) at the other. Each VOLUME -> 1M -> bus
//   V3a          ECC83 (47k / 2k2, no capacitor) -> 22n -> 220k
//   V4a          ECC83 (220k / 2k2 || 10u) -> .1 -> BASS 1M (100k, 2n2 / 33n, 2k2) and TREBLE 500k (150p / 1n5), passive, joined by 220k + 220k
//                -> 1M preset || 47p -> master VOLUME 1M || 100p -> V4b ECC83 (220k / 2k2, no capacitor) -> .1 -> 10k / 22k
//   power        T1 PNP -> T2 (330 || 100u, 100p back to its base, bootstrapped load) -> three diodes -> quasi-complementary
//                2N2102 + 2N3055 / 2N4036 + 2N3055, each driver behind 680 ohm || a diode -> 1000u -> the 3.5 ohm tap of an
//                autotransformer. 1k and 33 ohm + 50u back to T1's emitter: 30 dB of gain, less and less below 100 Hz
//   supply       75 V single; 73 V behind 68 ohm for the drivers. 240 and 170 V for the valves, held
//
// T1 ... T6, the diodes, the bootstraps, the 1000u and the speaker are one network, feedback included, solved at once; the
// valves are solved in three groups in front of it.
// Left out: the echo and tape sockets (nothing plugged in: their resistors stay on the bus), the mute switch on the master
// VOLUME and the protection, a unijunction that shuts the input when the current through 0.15 ohm gets too high and
// stays so until the switch is pulled. `overload()` says how close to its limits the output stage is, for the lamp.
// Not on the drawing, chosen here: transistor and diode curves; R3 (for the printed 39 V at the output); R92 (for the printed 60 mV);
// source resistance of the supply (6 ohm); the transformer's inductance; pot tapers where only "S" or "+log" is written; an
// 8 ohm speaker on the 8 ohm tap.
#pragma once
#include "MaderaAmp.h"        // Ports, the valves

namespace decade
{
namespace gold100
{
    static constexpr double Vt = 0.0259;
    // I = Is (exp (v / nVt) - 1), linear from vmax on
    inline double diode (double v, double Is, double nVt, double& g)
    {
        const double e = Is * std::exp (std::max (v, -1.0) / nVt); g = e / nVt; return e - Is;
    }
    inline double limit (double x, double old, double nVt, double crit)      // a junction may only climb a few nVt per step once it conducts
    {
        if (x > crit && std::abs (x - old) > 2.0 * nVt)
        {
            if (old > 0.0) { const double a = 1.0 + (x - old) / nVt; return a > 0.0 ? old + nVt * std::log (a) : crit; }
            return crit;
        }
        return x;
    }
    static constexpr double kDIs = 1.8e-8, kDn = 0.045;        // BYY31: 0.7 V at 100 mA
    inline double beta (double i) { return 70.0 / (1.0 + i / 5.0); }      // 2N3055
    // 680 ohm || diode
    inline double drop (double i)
    {
        double a = 0.0, b = 2.0;
        for (int k = 0; k < 50; ++k) { const double m = 0.5 * (a + b); (m / 680.0 + kDIs * (std::exp (m / kDn) - 1.0) < i ? a : b) = m; }
        return 0.5 * (a + b);
    }

    // One half of the output stage, driver and 2N3055 together: its current and the one its driver's base takes, against the
    // drive between that base and the output. With no room left to the rail the current stops and the base takes more
    struct Half
    {
        static constexpr int kN = 2048; static constexpr double lo = -0.5, step = 0.005, kStarved = 0.02;
        double g[kN + 1], b[kN + 1]; const double offset, Gs;
        Half (bool upper, double off, double rs) : offset (off), Gs (1.0 / rs)
        {
            for (int k = 0; k <= kN; ++k)
            {
                const double w = lo + step * k; double a = -34.0, c = 4.0;
                for (int it = 0; it < 50; ++it) { const double m = 0.5 * (a + c); (volts (std::exp (m), upper) > w ? c : a) = m; }
                g[k] = std::exp (0.5 * (a + c)); b[k] = g[k] / beta (g[k]) / 80.0;
            }
        }
        static double volts (double i, bool upper)
        {
            const double ib = i / beta (i), v = Vt * std::log (ib / 9.0e-14) + drop (ib);
            return upper ? v + Vt * std::log (i / 1.8e-12) + 0.05 * i : v;
        }
        inline void at (double w, double room, double& i, double& dw, double& dr, double& ib, double& dib) const
        {
            const double x = std::min (kN - 0.001, std::max (0.0, (w - lo) * (1.0 / step))); const int k = (int) x; const double f = x - k;      // in this order a NaN lands on 0
            const double i0 = g[k] + f * (g[k + 1] - g[k]), d0 = (g[k + 1] - g[k]) * (1.0 / step);
            const double b0 = b[k] + f * (b[k + 1] - b[k]), db = (b[k + 1] - b[k]) * (1.0 / step);
            const double x0 = room - offset, sq = std::sqrt (x0 * x0 + 0.04), s = 0.5 * Gs * (x0 + sq) + 1e-6, q = i0 / s, q4 = q * q * q * q, r = 1.0 / std::sqrt (std::sqrt (1.0 + q4)), r5 = r / (1.0 + q4);
            i = i0 * r; dw = d0 * r5; dr = q4 * q * r5 * 0.5 * Gs * (1.0 + x0 / sq);
            ib = b0 + (i0 - i) * kStarved; dib = db + (d0 - dw) * kStarved;
        }
    };
    struct Halves { Half up { true, 1.7, 0.25 }, down { false, 1.7, 0.45 }; };      // below there is a lamp in the driver's collector as well
    inline const Halves& halves() { static const Halves h; return h; }
    inline double sTaper (double k) { k = std::clamp (k, 0.0, 1.0); return k < 0.5 ? 0.5 * mahaffay::aTaper (2.0 * k) : 1.0 - 0.5 * mahaffay::aTaper (2.0 - 2.0 * k); }
}

class Gold100Amp
{
public:
    static constexpr int kInputs = 4;
    struct Params
    {
        struct Input { double volume = 0.5, tone = 0.5; bool on = false; } in[kInputs];      // travel 0..1; tone: 0 = highs cut, 1 = lows cut
        double treble = 0.5, bass = 0.5, volume = 0.5;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; gold100::halves(); leak.setLowPass (fs, std::min (30000.0, 0.42 * fs), 0.6); wire();
        const Params keep = cur; cur = Params();
        // everything finds its own idle point: long steps first (the networks are implicit, so it is safe), then the real one
        for (auto& c : ch) c.guess ({ 0, 1.1, 145, 0, 0, 0, 0, 0, 0, 0 });
        mix.guess ({ 0, 1.2, 150, 0 }); eq.guess ({ 1.1, 130, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.1, 130, 0, 0, 0 });
        p = Power(); h = 2.0e-3; build(); chargeAll();
        for (int i = 0; i < 1500; ++i) idleTick();
        for (double to : { 2.0e-4, 2.0e-5, 1.0 / fs })
        {
            h = to; build(); chargeAll();
            for (int i = 0; i < 1500; ++i) idleTick();
        }
        for (int c = 0; c < kInputs; ++c) idle.c[c] = ch[c].get();
        idle.m = mix.get(); idle.e = eq.get(); idle.p = p;
        cur = keep; build(); reset();
    }
    void reset()
    {
        for (int c = 0; c < kInputs; ++c) { ch[c].set (idle.c[c]); charge (ch[c]); level[c] = cur.in[c].on ? 1.0 : 0.0; run[c] = 0; }
        mix.set (idle.m); charge (mix); eq.set (idle.e); charge (eq); p = idle.p; leak.reset(); eye = 0.0; busWas = 0.0;
    }
    // call at block rate (about every 32 host samples)
    void setParams (const Params& n)
    {
        const Params o = cur; cur = n;
        if (fs <= 0.0) return;
        for (int c = 0; c < kInputs; ++c) if (n.in[c].volume != o.in[c].volume || n.in[c].tone != o.in[c].tone) buildInput (c);
        if (n.treble != o.treble || n.bass != o.bass || n.volume != o.volume) buildTone();
    }

    // volts at the jacks -> volts across an 8 ohm speaker
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (p.B) || ! std::isfinite (busWas)) { reset(); return 0.0; }
        eye = std::max (std::abs (v) * (1.0 / kFull), eye * (1.0 - 12.0 * h));
        return leak.process (v);
    }
    double supply() const { return p.B; }
    double overload() const { return eye; }                   // 1 = as far as the output stage goes
    struct Report { double p1, k1, p3, k3, p4, k4, p5, k5, b1, e1, b2, e2, c2, d, bs, out, X, V60, V73, B, bus, g3, g4, o, idle; int worst, missed; };
    Report report() const
    {
        const auto& u = p.u;
        return { ch[0].v[2], ch[0].v[1], mix.v[2], mix.v[1], eq.v[1], eq.v[0], eq.v[13], eq.v[12], u[0], u[1], u[2], p.e2, u[3], u[4], u[5], u[6], u[7], p.V60, p.V73, p.B,
                 mix.v[0], mix.v[3], eq.v[11], eq.v[14], p.iu, worst, missed };
    }
    double powerOnly (double v) { return power (v); }         // for the tests: from the input of the output stage

private:
    static constexpr double kFull = 39.0, B1 = 240.0, B2 = 170.0, kR3 = 19.6e3, kPreset = 0.75;

    madera::Ports<10, 3, 9, 2> ch[kInputs];
    madera::Ports<4, 4, 4, 3> mix;
    madera::Ports<17, 5, 13, 3> eq;
    struct Power
    {
        // T1's base and emitter, T2's base and collector (T3's base), T4's base, the bootstrapped point, the output, the bias divider
        double u[8] { 31.0, 32.0, 4.6, 38.0, 40.0, 70.0, 39.0, 31.0 };
        double v1 = 31.0, v2 = 31.0, v3 = 32.0, v10 = 1.0, v11 = 31.0, v4 = -33.0, e2 = 4.0, V60 = 60.0, V73 = 73.0, B = 75.0;
        double iu = 0.005, was = 0.0;
        double v9 = 39.0, iLm = 0, iLe = 0, vRes = 0, iLr = 0;
    } p;
    struct { decltype (ch[0].get()) c[kInputs]; decltype (mix.get()) m; decltype (eq.get()) e; Power p; } idle {};

    // the snapshot keeps voltages; at rest a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n) { for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0)); }
    void chargeAll() { for (auto& c : ch) charge (c); charge (mix); charge (eq); }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; n.tolerance = 0.002; n.iterations = 30; };
        struct P { int from, to, a, b, c; };                  // counted among the active nodes; -1: ground
        auto ports = [] (auto& n, std::initializer_list<P> l) { int i = 0; for (auto x : l) n.port[i++] = { x.from, x.to, 1.0, { x.a, x.b, x.c } }; };
        // 0 grid, 1 cathode, 2 plate, 3 after the 10n, 4 VOLUME's top, 5 TONE's end for the lows, 6 the one for the highs, 7 VOLUME's wiper, 8 the jack, 9 after the 22n
        for (auto& n : ch)
        {
            act (n, { 0, 1, 2 }); ports (n, { { 2, 1, 2, 1, 0 }, { 0, 1, 0, 1, 0 } });
            n.cap (8, 9, 22e-9); n.cap (0, 2, 1.7e-12); n.cap (0, -1, 12e-12); n.cap (1, -1, 10e-6); n.cap (2, 3, 10e-9); n.cap (4, 6, 2.2e-9); n.cap (7, -1, 15e-12); n.cap (2, -1, 10e-12);
        }
        // 0 bus = V3a's grid, 1 cathode, 2 plate, 3 V4a's grid
        act (mix, { 0, 1, 2, 3 }); ports (mix, { { 2, 1, 2, 1, 0 }, { 0, 1, 0, 1, 0 }, { 3, -1, 3, 0, 0 } });
        mix.cap (0, 2, 1.7e-12); mix.cap (0, -1, 25e-12); mix.cap (2, 3, 22e-9); mix.cap (3, -1, 105e-12);      // V4a seen from its grid: 50 times its 1.7p
        // V4a: 0 cathode, 1 plate; 2 after the .1, BASS 3 top 4 wiper 5 bottom, 6 the joint, TREBLE 7 top 8 wiper 9 bottom, 10 the preset's wiper,
        // 11 master VOLUME's wiper = V4b's grid, 12 cathode, 13 plate, 14 the socket of the output stage, 15 after the second .1, 16 behind the output stage's own
        act (eq, { 0, 1, 11, 12, 13 }); ports (eq, { { 1, 0, 1, 0, 0 }, { 4, 3, 4, 3, 2 }, { 2, 3, 2, 3, 0 } });
        eq.cap (0, -1, 10e-6); eq.cap (1, 2, 0.1e-6); eq.cap (3, 4, 2.2e-9); eq.cap (4, 5, 33e-9); eq.cap (2, 7, 150e-12); eq.cap (9, -1, 1.5e-9); eq.cap (6, 10, 47e-12); eq.cap (10, 11, 100e-12);
        eq.cap (11, 13, 1.7e-12); eq.cap (11, -1, 12e-12); eq.cap (13, 15, 0.1e-6); eq.cap (14, 16, 0.1e-6); eq.cap (16, -1, 1.0e-9);
    }

    void build() { for (int c = 0; c < kInputs; ++c) buildInput (c); buildMix(); buildTone(); buildPower(); }
    void buildInput (int c)
    {
        auto& n = ch[c]; const double v = std::clamp (cur.in[c].volume, 0.0, 1.0), t = gold100::sTaper (cur.in[c].tone);
        n.begin (h);
        n.res (8, -1, 50.0); n.res (9, 0, 100e3); n.res (0, -1, 1e6); n.res (1, -1, 2.2e3); n.res (2, -1, 22e3); n.res (3, 4, 100e3); n.res (3, 5, 22e3);
        n.res (5, -1, 2e6 * (1 - t)); n.res (6, -1, 2e6 * t); n.res (4, 7, 500e3 * (1 - v)); n.res (7, -1, 500e3 * v); n.res (7, -1, 1e6);
        n.build();
    }
    void buildMix()
    {
        mix.begin (h);
        for (int c = 0; c < kInputs; ++c) mix.res (0, -1, 1e6);
        mix.res (0, -1, 1.068e6); mix.res (0, -1, 1.0125e6);          // the tape socket's divider, the echo return's preset
        mix.res (1, -1, 2.2e3); mix.res (2, -1, 47e3); mix.res (3, -1, 220e3); mix.res (3, -1, 1.1e6); mix.build();
    }
    void buildTone()
    {
        auto& n = eq; const double b = mahaffay::aTaper (cur.bass), t = mahaffay::aTaper (cur.treble), v = mahaffay::aTaper (cur.volume);
        n.begin (h);
        n.res (0, -1, 2.2e3); n.res (1, -1, 220e3); n.res (2, 3, 100e3); n.res (3, 4, 1e6 * (1 - b)); n.res (4, 5, 1e6 * b); n.res (5, -1, 2.2e3); n.res (4, 6, 220e3);
        n.res (7, 8, 500e3 * (1 - t)); n.res (8, 9, 500e3 * t); n.res (8, 6, 220e3);
        n.res (6, 10, 1e6 * (1 - kPreset)); n.res (10, -1, 1e6 * kPreset); n.res (10, 11, 1e6 * (1 - v)); n.res (11, -1, 1e6 * v);
        n.res (12, -1, 2.2e3); n.res (13, -1, 220e3); n.res (15, 14, 10e3); n.res (14, -1, 22e3); n.res (16, -1, 150e3);
        n.build();
    }

    // two 12" taken as one of 8 ohm, seen from the 3.5 ohm tap: Re + (Le || Rle) + resonance at 85 Hz
    static constexpr double kTap = 3.5 / 8.0, Re = 6.6 * kTap, Le = 0.5e-3 * kTap, Rle = 20.0 * kTap, Rr = 35.0 * kTap, Cr = 250e-6 / kTap, Lr = 14.0e-3 * kTap, Lm = 0.12;
    double K[8][8] {}, z1 = 0, z2 = 0, Ys = 0, Yn = 0, Yo = 0, g33 = 0;
    void buildPower()
    {
        for (auto& r : K) for (auto& x : r) x = 0.0;
        auto g = [this] (int a, int b, double y) { K[a][a] += y; if (b >= 0) { K[b][b] += y; K[a][b] -= y; K[b][a] -= y; } };
        g33 = 1.0 / (33.0 + h / 50e-6);
        g (0, -1, 0.1e-6 / h); g (0, -1, 1.0e-9 / h); g (0, 7, 1e-4); g (1, 6, 1e-3); g (1, -1, g33); g (1, 7, 10e-6 / h); g (2, -1, 1.0 / 680.0); g (2, 3, 100e-12 / h);
        g (4, 5, 1.0 / 2.2e3); g (5, -1, 1.0 / 470.0); g (5, 6, 100e-6 / h); g (7, -1, 1.0 / 22e3); g (7, -1, 1.0 / kR3);
        z1 = 1.0 / (1.0 / Rle + h / Le); z2 = 1.0 / (1.0 / Rr + Cr / h + h / Lr); Ys = 1.0 / (Re + z1 + z2); Yn = Ys + h / Lm; Yo = Yn / (1.0 + h / 1000e-6 * Yn);
        g (6, -1, Yo);
    }

    void idleTick() { for (int c = 0; c < kInputs; ++c) input (c, 0.0); chain (0.0); }
    inline double input (int c, double v)
    {
        auto& n = ch[c]; n.start(); n.J[8] += v / 50.0; n.J[2] += B2 / 22e3; n.J[7] += busWas * 1e-6;
        n.solve ([] (const double* u, auto& w) { madera::valve (u, w, 0, 0, 2, 1); });
        return n.v[7];
    }
    inline double tick (double vin)
    {
        double bus = 0.0;
        for (int c = 0; c < kInputs; ++c)
        {
            level[c] += std::clamp ((cur.in[c].on ? 1.0 : 0.0) - level[c], -150.0 * h, 150.0 * h);
            if (level[c] > 0.0) run[c] = (int) (0.3 * fs); else if (run[c] > 0) --run[c]; else continue;      // nothing plugged in: it rests
            bus += input (c, level[c] * vin);
        }
        return chain (bus);
    }
    inline double chain (double bus)
    {
        using madera::valve; using madera::grid;
        const double k4 = eq.v[0];
        mix.start(); mix.J[0] += bus * 1e-6; mix.J[2] += B2 / 47e3;
        mix.solve ([&] (const double* u, auto& w) { valve (u, w, 0, 0, 2, 1); grid (u, w, 2, 3, k4); });
        busWas = mix.v[0]; const double g4 = mix.v[3];
        eq.start(); eq.J[1] += B1 / 220e3; eq.J[13] += B1 / 220e3;
        eq.solve ([&] (const double* u, auto& w) { madera::plate (u, w, 0, 1, 0, g4); valve (u, w, 1, 2, 4, 3); });
        return power (eq.v[14]);
    }

    // the output stage: nodal equations, Newton. J: what flows into each node; iu, i2: the upper half's current and T2's emitter's
    static constexpr int kParts = 8;
    bool solve (const double* J, double& iu, double& i2, int most)
    {
        using namespace gold100;
        static constexpr double Is1 = 1.0e-14, Is2 = 2.0e-14, ib1 = 1.0 / 100.0, ib2 = 1.0 / 120.0, ibr = 1.0 / 4.0, nD = 3.0 * kDn;
        const auto& H = halves(); auto& u = p.u; const auto& s = p; double il;
        for (int it = 0; it < most; ++it)
        {
            worst = std::max (worst, it + 1);
            double A[8][9];
            for (int r = 0; r < 8; ++r) { double f = -J[r]; for (int c = 0; c < 8; ++c) { A[r][c] = K[r][c]; f += K[r][c] * u[c]; } A[r][8] = f; }
            double g, gc; double i = diode (u[1] - u[0], Is1, Vt, g);                                   // T1, PNP: into the emitter, out of base and collector
            A[1][8] += i * (1 + ib1); A[1][1] += g * (1 + ib1); A[1][0] -= g * (1 + ib1);
            A[0][8] -= i * ib1; A[0][1] -= g * ib1; A[0][0] += g * ib1; A[2][8] -= i; A[2][1] -= g; A[2][0] += g;
            i = diode (u[2] - s.e2, Is2, Vt, g); const double r = diode (u[2] - u[3], Is2, Vt, gc);     // T2
            i2 = i - r * (1 + ibr) + i * ib2 + r * ibr;
            A[3][8] += i - r * (1 + ibr); A[3][2] += g - gc * (1 + ibr); A[3][3] += gc * (1 + ibr);
            A[2][8] += i * ib2 + r * ibr; A[2][2] += g * ib2 + gc * ibr; A[2][3] -= gc * ibr;
            i = diode (u[4] - u[3], kDIs, nD, g);                                                       // the three diodes
            A[4][8] += i; A[4][4] += g; A[4][3] -= g; A[3][8] -= i; A[3][4] -= g; A[3][3] += g;
            double dw, dr, b, db;                                                                       // the output
            H.up.at (u[4] - u[6], s.V73 - u[6], iu, dw, dr, b, db);
            A[6][8] -= iu; A[6][4] -= dw; A[6][6] += dw + dr; A[4][8] += b; A[4][4] += db; A[4][6] += Half::kStarved * dr - db;
            H.down.at (u[6] - u[3], u[6], il, dw, dr, b, db);
            A[6][8] += il; A[6][3] -= dw; A[6][6] += dw + dr; A[3][8] -= b; A[3][6] += Half::kStarved * dr - db; A[3][3] += db;
            if (const double k = u[6] < -0.7 ? u[6] + 0.7 : u[6] > s.B + 0.7 ? u[6] - s.B - 0.7 : 0.0; k != 0.0) { A[6][6] += 2.0; A[6][8] += 2.0 * k; }      // past a rail the pair conducts backwards
            if (const double k = u[4] - s.V73 - 0.6; k > 0.0) { A[4][4] += 0.1; A[4][8] += 0.1 * k; }

            for (int a = 0; a < 8; ++a)
            {
                int piv = a; for (int q = a + 1; q < 8; ++q) if (std::abs (A[q][a]) > std::abs (A[piv][a])) piv = q;
                if (piv != a) for (int c = a; c < 9; ++c) std::swap (A[a][c], A[piv][c]);
                const double inv = 1.0 / A[a][a];
                for (int q = a + 1; q < 8; ++q) if (A[q][a] != 0.0) { const double f = A[q][a] * inv; for (int c = a + 1; c < 9; ++c) A[q][c] -= f * A[a][c]; }
            }
            double x[8], big = 0.0;
            for (int a = 7; a >= 0; --a) { double v = A[a][8]; for (int c = a + 1; c < 8; ++c) v -= A[a][c] * x[c]; x[a] = v / A[a][a]; }
            for (double v : x) big = std::max (big, std::abs (v));
            // a step is shortened as a whole when a junction would be thrown wide open
            double k = std::min (it < 16 ? 1.0 : it < 32 ? 0.6 : 0.3, 20.0 / big);
            auto junction = [&k] (double now, double to, double nVt, double crit) { if (to > crit) if (const double l = limit (to, now, nVt, crit); l < to) k = std::min (k, std::max (1.0e-4, (l - now) / (to - now))); };
            junction (u[1] - u[0], u[1] - x[1] - u[0] + x[0], Vt, 0.6); junction (u[2] - s.e2, u[2] - x[2] - s.e2, Vt, 0.6);
            junction (u[2] - u[3], u[2] - x[2] - u[3] + x[3], Vt, 0.6); junction (u[4] - u[3], u[4] - x[4] - u[3] + x[3], nD, 1.75);
            junction (u[4] - u[6], u[4] - x[4] - u[6] + x[6], 0.1, 0.9); junction (u[6] - u[3], u[6] - x[6] - u[3] + x[3], 0.1, 0.9);
            for (int a = 0; a < 8; ++a) u[a] -= k * x[a];
            if (big < 1.0e-5) return true;
        }
        return false;
    }

    // the socket of the output stage -> the speaker's tap
    inline double power (double vin)
    {
        using namespace gold100;
        auto& u = p.u; auto& s = p; double last[8]; std::copy (std::begin (u), std::end (u), last);
        const double Vh = -s.iLe * z1 + (Cr / h * s.vRes - s.iLr) * z2, k9 = 1.0 / (1.0 + h / 1000e-6 * Yn);
        double J[8];
        J[0] = 0.1e-6 / h * (vin + s.v1) + 1.0e-9 / h * s.v2; J[1] = g33 * s.v3 + 10e-6 / h * s.v10; J[7] = s.V60 / kR3 - 10e-6 / h * s.v10;
        J[2] = 100e-12 / h * s.v4; J[3] = -J[2]; J[4] = 0.0; J[5] = s.V73 / 470.0 + 100e-6 / h * s.v11;
        J[6] = -100e-6 / h * s.v11 + Yo * s.v9 + k9 * (Ys * Vh - s.iLm);
        double iu = 0, i2 = 0;
        if (! solve (J, iu, i2, 24))
        {
            // too far from the sample before: there again, following the input in small steps
            const double to = J[0], from = to - 0.1e-6 / h * (vin - s.was); std::copy (std::begin (last), std::end (last), u);
            for (int k = 1; k <= kParts; ++k) { J[0] = from + (to - from) * k / kParts; const bool there = solve (J, iu, i2, 60); if (k == kParts && ! there) ++missed; }
        }
        s.was = vin;
        // the slow ones
        const double i9 = Yo * (u[6] - s.v9) + k9 * (s.iLm - Ys * Vh); s.v9 += h / 1000e-6 * i9;
        const double vs = u[6] - s.v9; s.iLm += h / Lm * vs; const double ic = Ys * (vs - Vh);
        s.iLe += h / Le * z1 * (ic - s.iLe); const double vr = z2 * (ic + Cr / h * s.vRes - s.iLr); s.vRes = vr; s.iLr += h / Lr * vr;
        s.v1 = u[0] - vin; s.v2 = u[0]; s.v3 += h / 50e-6 * g33 * (u[1] - s.v3); s.v10 = u[1] - u[7]; s.v11 = u[5] - u[6]; s.v4 = u[2] - u[3];
        s.e2 += h / 100e-6 * (i2 - s.e2 / 330.0) / (1.0 + h / (100e-6 * 330.0));
        s.iu = iu; const double drv = iu / (1.0 + beta (iu)), i68 = (s.B - s.V73) / 68.0;
        s.V60 += h / 10e-6 * ((s.V73 - s.V60) / 10e3 - (s.V60 - u[7]) / kR3) / (1.0 + h / 10e-6 * (1e-4 + 1.0 / kR3));
        s.V73 += h / 100e-6 * (i68 - drv - (s.V73 - u[5]) / 470.0 - (s.V73 - s.V60) / 10e3) / (1.0 + h / 100e-6 * (1.0 / 68.0 + 1.0 / 470.0));
        s.B += h / 2500e-6 * ((75.2 - s.B) / 6.0 - i68 - (iu - drv)) / (1.0 + h / 2500e-6 / 6.0);
        return vs * 1.5118579;          // sqrt (8 / 3.5): up to the speaker's tap
    }

    double fs = 0.0, h = 1.0 / 96000.0, eye = 0.0, busWas = 0.0, level[kInputs] {};
    int run[kInputs] {}, worst = 0, missed = 0;
    Params cur;
    Biquad leak;
};
} // namespace decade
