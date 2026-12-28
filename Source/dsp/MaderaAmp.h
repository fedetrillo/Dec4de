// MaderaAmp.h - M4DER4 1000: a Spanish two-channel head of the sixties with spring reverb and tremolo, two EL34 on 630 V.
// Whole circuit, from the maker's service drawing of the "V.R." model.
//
//   CHANNEL I     82k + 82k -> ECC83 (100k / 820) straight into a cathode follower (100k) -> 47k, 270p, 22n, 22n with
//                 AGUDOS 200k, GRAVES 1M, MEDIOS 20k -> 22n -> VOLUMEN 1M (BRILLANTE: 270p) -> V2 (100k / 1k5 || 25u)
//                 -> 22n, 470k -> mixer. The foot of V2's cathode stands on 330 ohm, where the feedback comes in
//   CHANNEL II    82k + 82k -> ECC83 (100k / 1k8 || 25u) -> 270p, 47k, 220n, 47n with AGUDOS 200k, GRAVES 200k, 10k
//                 -> VOLUMEN 1M (BRILLANTE: 270p) -> ECC83 (100k / 1k8 || 25u) -> 1n -> 2M || 16p -> 220k
//                 -> ECC83 (100k / 2k2 || 25u) -> .1 -> 220k -> mixer
//     reverb      from behind the 1n: ENVIO 500k -> ECL80, triode and pentode -> springs -> ECC83 -> 3n3 -> NIVEL 200k
//                 -> 220k -> the grid after the 2M
//     tremolo     phase-shift oscillator (3x 10n, VELOCIDAD 1M + 470k) -> ECC83 -> a neon lamp that shines on an LDR; it
//                 grounds the wiper of INTENSIDAD, 50k, across the output of the channel
//   power         22n -> ECC83 long-tailed pair (470 / 10k, 82k / 100k) -> .1, 330k + 500k trimmer -> 1k5 -> 2x EL34,
//                 10 ohm in each cathode, 100 ohm in each screen, -31.5 V; 220k from the other half of the secondary back
//                 to the 330 ohm of channel I's V2. PRESENCIA 1k + 1u shunts it
//   supply        silicon bridge, 630 V for the plates; 300 V for the screens from a regulator (EL84 and half an ECC83)
//
// V2, the pair, both EL34, the transformer and the speaker are solved as one network, feedback included; what comes
// before is solved stage by stage. Channel II goes in behind V2, so for it the feedback works the same way round.
// Three stages against two: the channels reach the mixer upside down to each other, as on the real amp. `flip` turns I over.
//
// Where the drawing is not followed to the letter:
//  - channel I's tone controls: it says 470K for the slope resistor and hangs the foot of AGUDOS from the wiper of
//    MEDIOS. Built like that, GRAVES moves nothing (under 4 dB) and there is no bass. With 47k, as in channel II, and
//    the foot of AGUDOS on GRAVES it is the usual network with these very values, so that is what is here.
//  - its BRILLANTE capacitor says 270K; 270 (pF) as in channel II.
// Not on the drawing, chosen here: transformer (7k plate to plate, about 100 W, equal halves in the secondary), its
// inductance and strays, supply resistance, how hard the regulator can pull, the springs and their level, the neon and
// the LDR (5k at its brightest), the speaker's impedance, pot tapers, guitar source.
#pragma once
#include "CommanderAmp.h"        // Loop, the EL34, SpringTank

namespace decade
{
namespace madera
{
    // suprem::Net solved for the currents of its valves instead of the voltages of its nodes. Each port is one current: it
    // leaves the network at one node and may come back at another. A grid that draws nothing drops out, so the Newton step
    // is mostly 1 to 4 unknowns instead of up to 9; the steps, and so the result, are the same.
    template <int N, int A, int NC, int R> struct Ports : suprem::Net<N, A, NC>
    {
        struct Port { int from, to; double gain; int at[3]; } port[R] {};      // at: the active nodes its current depends on
        double reach[A] {};                 // above 0: a step is shortened as a whole when any voltage would jump further than this
        double W[R][A] {}, Y[R][N] {};      // what 1 A through a port does to the active nodes, and to all of them
        struct Work { double i[R] {}, q[R][3] {}; };      // currents, and how they follow the nodes in at

        void build()
        {
            auto& t = *this; suprem::Net<N, A, NC>::build();
            for (int r = 0; r < R; ++r)
            {
                const auto& p = port[r]; const int f = p.from >= 0 ? t.active[p.from] : -1, b = p.to >= 0 ? t.active[p.to] : -1;
                for (int n = 0; n < N; ++n) Y[r][n] = p.gain * ((f >= 0 ? t.Z[n][f] : 0.0) - (b >= 0 ? t.Z[n][b] : 0.0));
                for (int a = 0; a < A; ++a) W[r][a] = Y[r][t.active[a]];
            }
        }

        template <typename Dev> inline void solve (Dev&& dev)
        {
            auto& t = *this;
            for (int c = 0; c < t.nc; ++c) { const auto& k = t.caps[c]; t.J[k.a] += t.capJ[c]; if (k.b >= 0) t.J[k.b] -= t.capJ[c]; }
            double open[N] {}, u0[A], i[R] {};
            for (int j = 0; j < N; ++j) if (const double g = t.J[j]; g != 0.0) for (int r = 0; r < N; ++r) open[r] += t.Z[j][r] * g;      // Z is symmetric
            for (int a = 0; a < A; ++a) u0[a] = open[t.active[a]];
            const bool whole = reach[0] > 0.0; const int most = whole ? 60 : t.iterations;
            for (int it = 0; it < most; ++it)
            {
                Work w; dev (t.u, w);
                double x[A], S[R][R + 1], y[R]; int live[R], n = 0;
                for (int a = 0; a < A; ++a) x[a] = t.u[a] - u0[a];
                for (int r = 0; r < R; ++r)
                {
                    if (w.i[r] == 0.0 && w.q[r][0] == 0.0 && w.q[r][1] == 0.0 && w.q[r][2] == 0.0) continue;
                    live[n++] = r; for (int a = 0; a < A; ++a) x[a] += W[r][a] * w.i[r];
                }
                for (int r = 0; r < n; ++r)
                {
                    const double* q = w.q[live[r]]; const int* at = port[live[r]].at;
                    for (int c = 0; c < n; ++c) { const double* z = W[live[c]]; S[r][c] = (r == c ? 1.0 : 0.0) + q[0] * z[at[0]] + q[1] * z[at[1]] + q[2] * z[at[2]]; }
                    S[r][n] = q[0] * x[at[0]] + q[1] * x[at[1]] + q[2] * x[at[2]];
                }
                for (int a = 0; a < n; ++a)
                {
                    int piv = a; for (int r = a + 1; r < n; ++r) if (std::abs (S[r][a]) > std::abs (S[piv][a])) piv = r;
                    if (piv != a) for (int c = a; c <= n; ++c) std::swap (S[a][c], S[piv][c]);
                    const double p = 1.0 / S[a][a];
                    for (int r = a + 1; r < n; ++r) { const double f = S[r][a] * p; for (int c = a + 1; c <= n; ++c) S[r][c] -= f * S[a][c]; }
                }
                for (int a = n - 1; a >= 0; --a) { double v = S[a][n]; for (int c = a + 1; c < n; ++c) v -= S[a][c] * y[c]; y[a] = v / S[a][a]; }
                for (int r = 0; r < n; ++r) for (int a = 0; a < A; ++a) x[a] -= W[live[r]][a] * y[r];

                double mx = 0.0; for (int a = 0; a < A; ++a) mx = std::max (mx, std::abs (x[a]));
                if (whole)
                {
                    double big = 0.0; for (int a = 0; a < A; ++a) big = std::max (big, std::abs (x[a]) / reach[a]);
                    const double k = big > 1.0 ? 1.0 / big : 1.0; for (int a = 0; a < A; ++a) t.u[a] -= k * x[a];
                }
                else for (int a = 0; a < A; ++a) t.u[a] -= std::clamp (x[a], -t.step[a], t.step[a]) * (it < 14 ? 1.0 : 0.4);
                if (mx < t.tolerance || it == most - 1)       // the currents follow the last step linearly
                {
                    for (int r = 0; r < R; ++r) i[r] = w.i[r];
                    if (mx < t.tolerance || ! whole) for (int r = 0; r < n; ++r) { const int l = live[r]; for (int e = 0; e < 3; ++e) i[l] -= w.q[l][e] * x[port[l].at[e]]; }
                    break;
                }
            }
            for (int r = 0; r < R; ++r) if (i[r] != 0.0) for (int k = 0; k < N; ++k) open[k] -= Y[r][k] * i[r];
            for (int r = 0; r < N; ++r) t.v[r] = open[r];
            for (int c = 0; c < t.nc; ++c)
            {
                const auto& k = t.caps[c];
                const double vv = t.v[k.a] - (k.b >= 0 ? t.v[k.b] : 0.0);
                t.capJ[c] = k.trap ? 2.0 * k.G * vv - t.capJ[c] : k.G * vv;
            }
        }
    };
    // stamps: a triode's plate current in port r (at: plate, cathode, grid), its grid's in the next one (grid, cathode)
    template <typename W> static inline void plate (const double* u, W& w, int r, int p, int k, double vg)      // the grid is known from outside
    {
        double gg, gp; w.i[r] = fast::triode (vg - u[k], u[p] - u[k], gg, gp); w.q[r][0] = gp; w.q[r][1] = -gg - gp;
    }
    template <typename W> static inline void valve (const double* u, W& w, int r, int g, int p, int k)
    {
        double gg, gp, dg;
        w.i[r] = fast::triode (u[g] - u[k], u[p] - u[k], gg, gp); w.q[r][0] = gp; w.q[r][1] = -gg - gp; w.q[r][2] = gg;
        w.i[r + 1] = mahaffay::gridD (u[g] - u[k], dg); w.q[r + 1][0] = dg; w.q[r + 1][1] = -dg;
    }
    template <typename W> static inline void grid (const double* u, W& w, int r, int g, double vk)
    {
        double dg; w.i[r] = mahaffay::gridD (u[g] - vk, dg); w.q[r][0] = dg;
    }
}

class MaderaAmp
{
public:
    struct Params
    {
        struct Channel { double volume = 0.5, bass = 0.5, treble = 0.5; bool on = false, low = false, bright = false; } ch[2];     // travel 0..1; low: jack 2
        double middle = 0.5, presence = 0.5, send = 0.5, reverb = 0.0, speed = 0.5, intensity = 0.0;
        double syncHz = 0.0;                      // above 0: the DAW's tempo sets the tremolo rate, not VELOCIDAD
        bool flip = false, standby = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (30000.0, 0.42 * fs), 0.6);
        tank.prepare (fs);
        gateStep = h / 0.01;
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep;
        build(); setSpeed(); reset();
    }
    void reset()
    {
        const double ph = s.phase; s = idle.s; s.phase = ph;
        in1.set (idle.a); charge (in1); restTwo();
        pw.set (idle.f);
        { const double p = std::clamp (cur.presence, 0.0, 1.0); pw.v[3] = pw.v[2] * (5.0 + 990.0 * p) * 1e-3; }      // PRESENCIA's 1u, where the knob is now
        charge (pw); leak.reset(); tank.reset(); tail = 0;
        for (int c = 0; c < 2; ++c) { gate[c] = target (c); busy[c] = 0; }
    }
    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p; send = mahaffay::aTaper (p.send);
        if (p.speed != o.speed || p.syncHz != o.syncHz) setSpeed();
        if (fs <= 0.0) return;
        auto moved = [] (const Params::Channel& a, const Params::Channel& b) { return a.volume != b.volume || a.bass != b.bass || a.treble != b.treble || a.bright != b.bright; };
        if (moved (o.ch[0], p.ch[0]) || o.middle != p.middle) buildOne();
        if (moved (o.ch[1], p.ch[1])) buildTwo();
        if (o.intensity != p.intensity) buildLast();
        if (o.presence != p.presence) buildPower();
    }
    // pull the tremolo towards a position in its cycle (0 = the loudest point), a bit per call
    void steerTremolo (double cycle, double amount)
    {
        const double d = cycle - s.phase;
        s.phase += amount * (d - std::round (d)); s.phase -= std::floor (s.phase);
    }

    // volts at the jack -> volts across an 8 ohm speaker
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.A) || ! std::isfinite (s.B)) { reset(); return 0.0; }
        return leak.process (v);
    }

    double supply() const { return s.A; }
    double tremoloRate() const { return rate; }
    double glow() const { return s.light; }                  // the neon lamp, 0..1
    struct Report { double A, B, C, D, E, v1p, v1k, cf, v2p, v2k, w1p, w1k, w2p, w2k, w3p, w3k, pk, pA, pB, g, i1, i2, node, spk, mix; };
    Report report() const
    {
        return { s.A, s.B, s.C, s.D, s.E, in1.v[2], in1.v[1], in1.v[3], pw.v[0], pw.v[1], in2.v[0], in2.v[1], mid.v[0], mid.v[1], last.v[0], last.v[1],
                 pw.v[9], pw.v[10], pw.v[11], pw.v[14], s.i1, s.i2, mid.v[3], pw.v[16], pw.v[5] };
    }
    double feedback = 1.0;                                    // for the tests

private:
    static constexpr double kTurns = 14.8;                    // half primary : 8 ohm winding = sqrt (7000 / 8) / 2
    static constexpr double kBias = -31.5, kRs = 110.0, kReg = 60.0;
    static constexpr double kTank = 0.0035;                   // volts at the recovery valve's grid with the ECL80 flat out
    static constexpr double kLit = 1.0 / 5.0e3;

    struct State
    {
        double A = 630, B = 300, C = 285, D = 245, E = 227, i1 = 0.016, i2 = 0.016, is1 = 0.003, is2 = 0.003;
        double bleedB = 0, bleedC = 0, bleedD = 0, bleedE = 0;
        double iLm = 0, iLe = 0, iLr = 0, ret = 0, hpIn = 0, hpOut = 0, phase = 0, light = 0, cell = 1e-7;
    } s;

    madera::Ports<12, 5, 9, 5> in1;         // channel I up to V2's grid
    madera::Ports<9, 4, 8, 3> in2;          // channel II: first valve, tone controls, VOLUMEN
    madera::Ports<4, 3, 5, 2> mid;          // its second valve, the 1n and the 2M
    madera::Ports<4, 3, 3, 2> last;         // its third, with INTENSIDAD and the LDR
    madera::Ports<2, 1, 1, 1> drv;          // the triode of the ECL80
    madera::Ports<19, 9, 17, 7> pw;    // V2 ... the speaker

    struct Snapshot { State s; decltype (in1.get()) a; decltype (in2.get()) b; decltype (mid.get()) c; decltype (last.get()) d; decltype (drv.get()) e; decltype (pw.get()) f; } idle {};

    // the snapshot keeps voltages; at rest a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n)
    {
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }
    void recharge() { charge (in1); charge (in2); charge (mid); charge (last); charge (drv); charge (pw); }
    void restTwo()
    {
        in2.set (idle.b); charge (in2); mid.set (idle.c); charge (mid); last.set (idle.d); charge (last); drv.set (idle.e); charge (drv);
        s.ret = s.hpIn = s.hpOut = 0.0;
    }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; n.tolerance = 0.005; };
        struct P { int from, to, a, b, c; };                // counted among the active nodes; -1: ground
        auto ports = [] (auto& n, std::initializer_list<P> l) { int i = 0; for (auto x : l) n.port[i++] = { x.from, x.to, 1.0, { x.a, x.b, x.c } }; };
        // 0 grid, 1 cathode, 2 plate, 3 the follower's cathode, 4 after the 47k, 5 GRAVES wiper = AGUDOS foot, 6 MEDIOS top, 7 its wiper,
        // 8 AGUDOS top, 9 its wiper, 10 VOLUMEN top, 11 V2's grid
        act (in1, { 0, 1, 2, 3, 11 }); in1.iterations = 30;
        ports (in1, { { 2, 1, 2, 1, 0 }, { 0, 1, 0, 1, 0 }, { -1, 3, 2, 3, 0 }, { 2, 3, 2, 3, 0 }, { 4, -1, 4, 0, 0 } });
        in1.cap (10, 11, 1e-15); in1.cap (0, 2, 1.7e-12); in1.cap (3, 8, 270e-12); in1.cap (4, 5, 22e-9); in1.cap (4, 7, 22e-9); in1.cap (9, 10, 22e-9);
        in1.cap (11, -1, 100e-12); in1.cap (2, -1, 12e-12); in1.cap (0, -1, 20e-12);
        // 0 plate, 1 cathode, 2 after the 47k, 3 AGUDOS top, 4 its wiper = VOLUMEN top, 5 AGUDOS foot = GRAVES top, 6 GRAVES foot, 7 next grid, 8 grid
        act (in2, { 8, 0, 1, 7 }); ports (in2, { { 1, 2, 1, 2, 0 }, { 0, 2, 0, 2, 0 }, { 3, -1, 3, 0, 0 } });
        in2.cap (4, 7, 1e-15); in2.cap (0, 8, 1.7e-12); in2.cap (1, -1, 25e-6); in2.cap (0, 3, 270e-12); in2.cap (2, 5, 0.22e-6); in2.cap (2, 6, 0.047e-6); in2.cap (7, -1, 110e-12); in2.cap (8, -1, 20e-12);
        // 0 plate, 1 cathode, 2 after the 1n = ENVIO top, 3 the third grid
        act (mid, { 0, 1, 3 }); ports (mid, { { 0, 1, 0, 1, 0 }, { 2, -1, 2, 0, 0 } });
        mid.cap (0, 2, 1e-9); mid.cap (2, 3, 16e-12); mid.cap (1, -1, 25e-6); mid.cap (3, -1, 110e-12); mid.cap (0, -1, 12e-12);
        // 0 plate, 1 cathode, 2 after the .1, 3 INTENSIDAD wiper
        act (last, { 0, 1, 3 }); ports (last, { { 0, 1, 0, 1, 0 }, { 2, -1, 2, 0, 0 } }); last.cap (0, 2, 0.1e-6); last.cap (1, -1, 25e-6); last.cap (0, -1, 20e-12);
        act (drv, { 0 }); ports (drv, { { 0, -1, 0, 0, 0 } }); drv.cap (0, 1, 0.1e-6);
        // 0 V2 plate, 1 its cathode, 2 the 330 ohm, 3 PRESENCIA wiper, 4 after V2's 22n, 5 mixer, 6 grid A, 7 joint under the 470, 8 grid B,
        // 9 cathodes, 10 plate A, 11 plate B, 12 / 13 after the .1, 14 / 15 EL34 grids, 16 the speaker, 17 / 18 inside it
        act (pw, { 0, 1, 6, 9, 10, 11, 14, 15, 16 });
        ports (pw, { { 0, 1, 0, 1, 0 }, { 4, 3, 4, 3, 2 }, { 2, 3, 2, 3, 0 }, { 5, 3, 5, 3, 0 }, { 6, -1, 6, 0, 0 }, { 7, -1, 7, 0, 0 }, { 8, -1, 6, 7, 8 } }); pw.port[6].gain = kTurns;
        { int i = 0; for (double x : { 60.0, 4.0, 40.0, 40.0, 60.0, 60.0, 20.0, 20.0, 6.0 }) pw.reach[i++] = x; }
        pw.tolerance = 0.02;                              // the last step is followed to first order
        pw.cap (1, 2, 25e-6); pw.cap (3, -1, 1e-6); pw.cap (0, 4, 22e-9); pw.cap (5, 6, 22e-9); pw.cap (8, -1, 0.1e-6); pw.cap (10, 12, 0.1e-6); pw.cap (11, 13, 0.1e-6);
        pw.cap (6, 10, 1.7e-12); pw.cap (11, 8, 1.7e-12); pw.cap (10, -1, 10e-12); pw.cap (11, -1, 10e-12); pw.cap (0, -1, 12e-12); pw.cap (14, -1, 50e-12); pw.cap (15, -1, 50e-12);
        pw.cap (16, -1, 0.7e-9 * 4.0 * kTurns * kTurns); pw.cap (18, -1, kCr); pw.cap (5, -1, 60e-12);
        for (auto& c : pw.caps) c.trap = c.C < 100e-12;   // the strays trapezoidal, the rest likes the damping
    }

    void build() { buildOne(); buildTwo(); buildMid(); buildLast(); buildPower(); }
    void buildOne()
    {
        auto& n = in1; const auto& p = cur.ch[0];
        const double t = std::clamp (p.treble, 0.0, 1.0), b = mahaffay::aTaper (p.bass), m = std::clamp (cur.middle, 0.0, 1.0), v = mahaffay::aTaper (p.volume);
        n.begin (h); n.caps[0].C = p.bright ? 270e-12 : 1e-15;
        n.res (0, -1, 41e3); n.res (0, -1, 1e6); n.res (1, -1, 820.0); n.res (2, -1, 100e3); n.res (3, -1, 100e3); n.res (3, 4, 47e3);
        n.res (5, 6, 1e6 * b); n.res (6, 7, 20e3 * (1 - m)); n.res (7, -1, 20e3 * m);
        n.res (8, 9, 200e3 * (1 - t)); n.res (9, 5, 200e3 * t); n.res (10, 11, 1e6 * (1 - v)); n.res (11, -1, 1e6 * v);
        n.build();
    }
    void buildTwo()
    {
        auto& n = in2; const auto& p = cur.ch[1];
        const double t = std::clamp (p.treble, 0.0, 1.0), b = mahaffay::aTaper (p.bass), v = mahaffay::aTaper (p.volume);
        n.begin (h); n.caps[0].C = p.bright ? 270e-12 : 1e-15;
        n.res (8, -1, 41e3); n.res (8, -1, 1e6); n.res (0, -1, 100e3); n.res (1, -1, 1.8e3); n.res (0, 2, 47e3);
        n.res (3, 4, 200e3 * (1 - t)); n.res (4, 5, 200e3 * t); n.res (5, 6, 200e3 * b); n.res (6, -1, 10e3);
        n.res (4, 7, 1e6 * (1 - v)); n.res (7, -1, 1e6 * v);
        n.build();
    }
    void buildMid()
    {
        mid.begin (h); mid.res (0, -1, 100e3); mid.res (1, -1, 1.8e3); mid.res (2, -1, 500e3); mid.res (2, 3, 2e6); mid.res (3, -1, 220e3); mid.res (3, -1, 220e3); mid.build();
        drv.begin (h); drv.res (0, -1, 100e3); drv.res (1, -1, 470e3); drv.build();
    }
    void buildLast()
    {
        const double x = 1.0 - mahaffay::aTaper (1.0 - cur.intensity);      // reverse log: on a linear pot it all happens past 8
        last.begin (h); last.res (0, -1, 100e3); last.res (1, -1, 2.2e3); last.res (2, 3, 50e3 * (1 - x)); last.res (3, -1, 50e3 * x); last.res (2, -1, 220e3); last.build();
    }
    // the speaker, 8 ohm: Re + (Le || Rle) + resonance at 74 Hz
    static constexpr double Re = 6.8, Le = 0.6e-3, Rle = 24.0, Rr = 26.0, kCr = 230e-6, Lr = 20e-3, kLm = 60e-3, kGf = 1.0 / 220e3;
    void buildPower()
    {
        auto& n = pw; n.begin (h); const double p = std::clamp (cur.presence, 0.0, 1.0);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        n.res (0, -1, 100e3); n.res (1, 2, 1.5e3); n.res (2, -1, 330.0); con (2, 3, 1.0 / (5.0 + 990.0 * (1 - p))); con (3, -1, 1.0 / (5.0 + 990.0 * p));
        n.res (4, 5, 470e3); n.res (5, -1, 220e3); n.res (6, 7, 1e6); n.res (8, 7, 1e6); n.res (9, 7, 470.0); n.res (7, -1, 10e3);
        n.res (10, -1, 82e3); n.res (11, -1, 100e3); n.res (12, -1, 580e3); n.res (13, -1, 580e3); n.res (12, 14, 1.5e3); n.res (13, 15, 1.5e3);
        // the feedback winding gives the speaker's voltage turned over
        const double g = kGf * feedback; n.M[2][2] += g; n.M[16][16] += g; n.M[2][16] += g; n.M[16][2] += g;
        con (16, 17, 1.0 / Re); con (17, 18, 1.0 / Rle + h / Le); con (18, -1, 1.0 / Rr + h / Lr); con (16, -1, h / kLm);
        n.build();
    }

    // idle point: long steps first (every capacitor is implicit, so they are safe), then the real one
    void initial()
    {
        const double keep = h;
        s = State();
        in1.guess ({ 0, 0.95, 110, 111, 0, 0, 0, 0, 0, 0, 0, 0 }); in2.guess ({ 150, 1.2, 150, 0, 0, 0, 0, 0, 0 });
        mid.guess ({ 150, 1.2, 0, 0 }); last.guess ({ 160, 1.3, 0, 0 }); drv.guess ({ 130, 0 });
        pw.guess ({ 188, 1.5, 0.15, 0, 0, 0, 24, 24, 24, 25, 185, 170, -31.5, -31.5, -31.5, -31.5, 0, 0, 0 });
        settling = true;
        for (double step : { 1.0e-4, 2.0e-3, 2.0e-2 }) { h = step; build(); recharge(); for (int i = 0; i < 300; ++i) tick (0.0); }
        h = keep; build(); s.iLm = s.iLe = s.iLr = 0.0; recharge();
        for (int i = 0, n = (int) (0.06 * fs); i < n; ++i) tick (0.0);
        settling = false;
        idle = { s, in1.get(), in2.get(), mid.get(), last.get(), drv.get(), pw.get() };
    }

    // the EL34 of the family; with its plate pulled below the cathode it goes on
    // as the resistor it is there (what a flyback diode does): a flat stretch would have the solver jump across it for ever
    static inline commander::Pent el34 (double vg, double vs, double vp)
    {
        if (vp >= 0.0) return commander::el34 (vg, vs, vp);
        auto p = commander::el34 (vg, vs, 0.0);
        p.ip = p.dp * vp;
        return p;
    }

    double target (int c) const { return ! cur.ch[c].on ? 0.0 : (cur.ch[c].low ? 0.5 : 1.0) * (c == 0 && cur.flip ? -1.0 : 1.0); }

    // VELOCIDAD: where the three sections turn the phase over (R1 = 470k + 1M, then 1M and 1M; 10n each)
    void setSpeed()
    {
        if (cur.syncHz > 0.0) { rate = cur.syncHz; return; }
        const double g1 = 1.0 / (470e3 + 1e6 * (1.0 - std::clamp (cur.speed, 0.0, 1.0))), g = 1e-6;
        rate = std::sqrt (g1 * g * g / (g1 + 5.0 * g)) / (6.283185307179586 * 10e-9);      // 5.5 ... 8.7 Hz
    }

    // the neon is dark for more than half of the cycle and strikes at once; the cell is quick to see light, slow to forget it
    inline void tremolo()
    {
        s.phase += h * rate; if (s.phase >= 1.0) s.phase -= 1.0;
        const double x = -std::cos (6.283185307179586 * s.phase) - 0.15;
        s.light = x > 0.0 ? 0.55 + 0.45 * x * (1.0 / 0.85) : 0.0;
        const double goal = kLit * s.light + 1.0e-7;
        s.cell += (goal - s.cell) * h * (goal > s.cell ? 1.0 / 0.010 : 1.0 / 0.035);
    }

    // ENVIO -> ECL80 -> springs -> ECC83 -> 3n3 -> NIVEL: volts on top of NIVEL
    inline double springs (double top)
    {
        const double g = top * send - kEclBias;
        drv.start(); drv.J[0] += s.D / 100e3;
        drv.solve ([&] (const double* u, auto& w)
        {
            static constexpr city::TubeModel ecl80 { 20.0, 1.35, 1500.0, 90.0, 300.0 };
            double gg, gp; w.i[0] = mahaffay::korenD (ecl80, g, u[0], gg, gp); w.q[0][0] = gp;
        });
        // the pentode swings its 17 mA down to nothing, and a bit further up until its grid conducts
        const double x = drv.v[1] * (1.0 / kEclBias), y = x < 0.0 ? std::tanh (x) : 1.2 * std::tanh (x * (1.0 / 1.2));
        const double w = 55.0 * kTank * tank.process (y);
        const double a = 1.0 / (1.0 + h / (3.3e-9 * 238e3));
        s.hpOut = a * (s.hpOut + w - s.hpIn); s.hpIn = w;
        return s.hpOut * (200.0 / 238.0);
    }
    static constexpr double kEclBias = 4.5;

    inline double tick (double vin)
    {
        using madera::plate; using madera::valve; using madera::grid;
        for (int c = 0; c < 2; ++c)
        {
            gate[c] += std::clamp (target (c) - gate[c], -gateStep, gateStep);
        }
        const auto resting = [&] (int c, double hold)          // a channel nobody uses costs nothing once it has gone quiet
        {
            if (cur.ch[c].on || gate[c] != 0.0 || settling) { busy[c] = (int) (hold * fs); return false; }
            if (busy[c] <= 0) return true;
            if (--busy[c] > 0) return false;
            if (c == 0) { in1.set (idle.a); charge (in1); } else restTwo();
            return true;
        };

        const double E = s.E;
        if (! resting (0, 0.5))
        {
            const double vk2 = pw.v[1];
            in1.start(); in1.J[0] += gate[0] * vin / 41e3; in1.J[2] += E / 100e3;
            in1.solve ([&] (const double* u, auto& w)
            {
                valve (u, w, 0, 0, 2, 1);
                double gg, gp, dg;                              // the follower
                w.i[2] = fast::triode (u[2] - u[3], E - u[3], gg, gp); w.q[2][0] = gg; w.q[2][1] = -gg - gp;
                w.i[3] = mahaffay::gridD (u[2] - u[3], dg); w.q[3][0] = dg; w.q[3][1] = -dg;
                grid (u, w, 4, 4, vk2);
            });
        }
        tremolo();
        const bool wet = cur.reverb > 0.001;
        if (! resting (1, wet ? 5.0 : 0.5))
        {
            const double vk2 = mid.v[1], vk3 = last.v[1];
            in2.start(); in2.J[8] += gate[1] * vin / 41e3; in2.J[0] += E / 100e3;
            in2.solve ([&] (const double* u, auto& w) { valve (u, w, 0, 0, 1, 2); grid (u, w, 2, 3, vk2); });
            const double g2 = in2.v[7], r = std::clamp (cur.reverb, 0.0, 1.0);
            mid.start(); mid.J[0] += E / 100e3; mid.J[3] += s.ret * r / (220e3 + 200e3 * r * (1.0 - r));
            mid.solve ([&] (const double* u, auto& w) { plate (u, w, 0, 0, 1, g2); grid (u, w, 1, 2, vk3); });
            if (wet) tail = (int) (0.2 * fs); else if (tail > 0 && --tail == 0) { tank.reset(); s.ret = s.hpIn = s.hpOut = 0.0; }
            if (tail > 0) s.ret = springs (mid.v[2]);
            const double g3 = mid.v[3], cell = s.cell;
            last.start(); last.J[0] += E / 100e3; last.J[2] += pw.v[5] / 220e3;
            last.solve ([&] (const double* u, auto& w) { plate (u, w, 0, 0, 1, g3); w.i[1] = cell * u[2]; w.q[1][0] = cell; });
        }

        auto& n = pw; const double g2 = in1.v[11], A = s.A, B = s.B;
        n.start();
        n.J[0] += s.D / 100e3; n.J[5] += last.v[2] / 220e3; n.J[10] += s.C / 82e3; n.J[11] += s.C / 100e3; n.J[12] += kBias / 580e3; n.J[13] += kBias / 580e3;
        { double dg; n.J[8] -= std::min (mahaffay::gridD (n.v[8] - n.v[9], dg), 2e-4); }       // grid B is held by its .1: a sample late does no harm
        n.J[16] -= s.iLm; n.J[17] -= s.iLe; n.J[18] += s.iLe - s.iLr;
        const double k1 = 10.0 * (s.i1 + s.is1), k2 = 10.0 * (s.i2 + s.is2), vs1 = B - 100.0 * s.is1 - k1, vs2 = B - 100.0 * s.is2 - k2;    // small resistors, from the sample before
        commander::Pent a {}, b {};
        n.solve ([&] (const double* u, auto& w)
        {
            // active: 0 V2 plate, 1 its cathode, 2 grid A, 3 cathodes, 4 plate A, 5 plate B, 6 / 7 EL34 grids, 8 the speaker
            plate (u, w, 0, 0, 1, g2); valve (u, w, 1, 2, 4, 3); plate (u, w, 3, 5, 3, n.v[8]);
            grid (u, w, 4, 6, k1); grid (u, w, 5, 7, k2);
            a = el34 (u[6] - k1, vs1, A - k1 + kTurns * u[8]); b = el34 (u[7] - k2, vs2, A - k2 - kTurns * u[8]);
            w.i[6] = a.ip - b.ip; w.q[6][0] = a.dg; w.q[6][1] = -b.dg; w.q[6][2] = kTurns * (a.dp + b.dp);
        });
        s.iLm += h / kLm * n.v[16]; s.iLe += h / Le * (n.v[17] - n.v[18]); s.iLr += h / Lr * n.v[18];
        s.i1 = a.ip; s.i2 = b.ip; s.is1 += 0.5 * (a.is - s.is1); s.is2 += 0.5 * (b.is - s.is2);

        // supply: bridge, 100u -> plates; regulator, 100u -> screens -> 7k5, 100u -> pair -> 50k, 50u -> V2, ECL80; plates -> 100k, 32u -> the ECC83s
        const double iBC = (s.B - s.C) / 7.5e3, iCD = (s.C - s.D) / 50e3, iAE = (s.A - s.E) / 100e3;
        const double iC = (s.C - n.v[10]) / 82e3 + (s.C - n.v[11]) / 100e3, iD = (s.D - n.v[0]) / 100e3;
        const double iE = (E - in1.v[2]) / 100e3 + in1.v[3] / 100e3 + (3.0 * E - in2.v[0] - mid.v[0] - last.v[0]) / 100e3;
        const double iP = a.ip + b.ip, iS = s.is1 + s.is2;
        if (settling)      // hold the printed voltages, and note what the rest must draw
        {
            s.bleedC = iBC - iCD - iC; s.bleedD = iCD - iD; s.bleedE = iAE - iE; s.bleedB = 0.0;
            regV = 300.0 + kReg * (iBC + iS); rawV = 630.0 + kRs * (iP + iS + iBC + iAE);
            return n.v[16];
        }
        const double iB = std::clamp ((regV - s.B) / kReg, 0.0, 0.10) * std::clamp ((s.A - s.B) / 40.0, 0.0, 1.0);
        const double iRaw = cur.standby ? 0.0 : std::max (0.0, (rawV - s.A) / kRs);
        s.A += h / 100e-6 * (iRaw - iP - iB - iAE - (cur.standby ? s.A / 400.0 : 0.0));
        s.B += h / 100e-6 * (iB - iS - iBC);
        s.C += h / 100e-6 * (iBC - iCD - iC - s.bleedC * s.C / 285.0);
        s.D += h / 50e-6 * (iCD - iD - s.bleedD * s.D / 245.0);
        s.E += h / 32e-6 * (iAE - iE - s.bleedE * s.E / 227.0);
        return n.v[16];
    }

    double send = 0.0;                                        // ENVIO after its taper
    double fs = 0.0, h = 1.0 / 96000.0, rawV = 640.0, regV = 301.0, rate = 7.0;
    bool settling = false;
    double gate[2] {}, gateStep = 0.001;
    int busy[2] {}, tail = 0;
    Params cur;
    Biquad leak;
    SpringTank tank;
};
} // namespace decade
