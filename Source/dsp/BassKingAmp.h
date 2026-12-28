// BassKingAmp.h - Dynacord Bass-King I, whole circuit, from the factory drawing 2-0054 (12 Sept 1966).
// Forty watts from two EL34, a class-A-clean preamp and about 20 dB of feedback around the power amp.
//
//   INPUT I, II   two alike; each has its jacks through 100k -> V1a ECC808 (220k, long 19k6 cathode, bootstrapped leak: gain ~10)
//   VOLUME     1M log -> V1b ECC808 (33k, 680 unbypassed)
//   BASS/TREBLE of the channel: a passive Baxandall, 1M and 500k linear -> 560k into the mixer (47k)
//   V3a ECC808 -> 220k -> MASTER 100k log; the 220k of the echo return (V3b) hangs from the same node
//   V2a ECC83 -> second Baxandall for the whole amp: BASS 1M log, TREBLE 1M linear
//   V4a ECC83  cathode follower with a bootstrapped leak -> 1u, 470 -> two BZY87 back to back, the limiter:
//              they cut at about 0.7 V, some 4 dB over the level that gives full power -> trimmer
//   V4b ECC83 -> V5a ECC81 (feedback from the 16 ohm tap into its cathode) -> V5b ECC81 split load -> 2 x EL34
//   Silicon bridge, 100u, choke; 410 / 405 / 350 / 285 V, and 250 V held by two diodes for the channels
//
// V5a, V5b, both EL34, the transformer and the speaker are solved as one network: with this much feedback a
// sample of delay inside the loop would make it whistle. The stages before it are solved one after another.
// Chosen here, not on the drawing: transformer inductance and capacitance (its ratio follows from the printed
// 206 V and 25 V), choke, speaker load, limiter diode curve. The fixed bias is set for the printed 25 mA.
// Both inputs are the version with jacks (Bass-King I/US). ECHO feeds the red Echo-Hall socket (V2b, a follower);
// in it, as the manual suggests, an Echocord Mini (EchoMini.h) that comes back through V3b.
#pragma once
#include "EchoMini.h"
#include "FastTubes.h"        // the same valve equations, from tables
#include "SupremAmp.h"       // Net and the valves of the family

namespace decade
{
class BassKingAmp
{
public:
    struct Params
    {
        struct Channel { double volume = 0.5, bass = 0.5, treble = 0.5, echo = 0.0; bool on = false; } ch[2];     // knob travel 0..1
        double master = 0.5, mbass = 0.5, mtreble = 0.5;              // of the whole amp
        bool limiter = true;                                          // the BZY87 pair (false: as if cut out)
        bool standby = false;
        double echoMs = 210.0, echoRepeats = 0.4, echoWear = 0.2;     // the tape echo in the socket
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (30000.0, 0.42 * fs), 0.6);
        for (int c = 0; c < 2; ++c) gate[c] = cur.ch[c].on ? 1.0 : 0.0;
        gateStep = h / 0.01;
        echo.set (echoParams()); echo.prepare (fs);
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep;
        build(); reset();
    }
    void reset()
    {
        restore(); leak.reset();
        for (int c = 0; c < 2; ++c) { gate[c] = cur.ch[c].on ? 1.0 : 0.0; busy[c] = 0; }
        if (echoTail > 0) echo.reset();
        echoTail = 0; back = 0.0;
    }

    void setParams (const Params& p)
    {
        const Params old = cur;
        cur = p;
        if (fs <= 0.0) return;
        for (int c = 0; c < 2; ++c)
        {
            const auto &a = old.ch[c], &b = cur.ch[c];
            if (a.volume != b.volume) buildInput (c);
            if (a.bass != b.bass || a.treble != b.treble) buildTone (c);
        }
        if (old.master != cur.master) buildMaster();
        if (old.mbass != cur.mbass || old.mtreble != cur.mtreble) buildMasterTone();
        if (echoTail > 0 || cur.ch[0].echo > 0.0 || cur.ch[1].echo > 0.0) echo.set (echoParams());
    }

    // volts at the jack -> volts across an 8 ohm speaker
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.D)) { reset(); return 0.0; }
        return leak.process (v * kTap8);
    }

    double supply() const { return s.D; }
    double idleSupply() const { return idle.s.D; }

    struct Report { double D, S, P3, P2, v1ap, v1ak, v1bp, v1bk, v3p, v3k, v2p, v2k, v4k, y, v4bp, v4bk, v5p, v5k, invP, invK, g1, g2, i1, i2, out16, limiterIn; };
    Report report() const
    {
        return { s.D, s.S, s.P3, s.P2, ch[1].in.v[2], ch[1].in.v[1], ch[1].tone.v[0], ch[1].tone.v[1], mix.v[0], mix.v[1], mt.v[0], mt.v[1], mt.v[10], mt.v[13],
                 dr.v[0], dr.v[1], pw.v[1], pw.v[2], pw.v[4], pw.v[5], pw.v[9], pw.v[10], s.i1, s.i2, pw.v[12], mt.v[12] };
    }

private:
    static constexpr double kTurns = 206.0 / 25.0, kTap8 = 18.0 / 25.0;       // half primary : 16 ohm tap; 8 ohm tap
    static constexpr double P1 = 240.0;                                       // channel supply, held at 250 V before 4k7
    static constexpr double kReturnR = 220e3 + 92e3;                          // echo return stage, at rest
    static constexpr double kReturn = 1.0;                                    // V3b's gain and the level control of the echo
    static constexpr double kTrim = 0.667;                                    // 300 mV -> 200 mV, as printed

    struct State
    {
        double D = 410, S = 405, P3 = 350, P2 = 285, iCh = 0.022, i1 = 0.025, i2 = 0.025, is = 0.006, bias = -37;
        double bleed3 = 0, bleed2 = 0;
        double iLm = 0, iLe = 0, iLr = 0;
    } s;

    struct Channel
    {
        suprem::Net<9, 4, 6> in;      // jack ... V1b's grid
        suprem::Net<10, 3, 7> tone;   // V1b, BASS, TREBLE, mixer
    } ch[2];
    suprem::Net<7, 3, 5> mix;         // V3a, MASTER ... V2a's grid
    suprem::Net<14, 5, 9> mt;         // V2a, master tone, follower, limiter
    suprem::Net<3, 2, 2> dr;          // V4b
    suprem::Net<15, 9, 11> pw;        // V5, EL34, transformer, speaker

    struct Snapshot
    {
        State s; decltype (Channel::in.get()) a; decltype (Channel::tone.get()) b; decltype (mix.get()) c; decltype (mt.get()) d; decltype (dr.get()) e; decltype (pw.get()) f;
    } idle {};
    // the snapshot keeps voltages; with nothing moving, a capacitor's memory is just its conductance times its voltage
    void restore()
    {
        s = idle.s; for (int c = 0; c < 2; ++c) rest (c);
        mix.set (idle.c); mt.set (idle.d); dr.set (idle.e); pw.set (idle.f);
        recharge();
    }
    template <typename N> static void charge (N& n)
    {
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }
    void rest (int c) { ch[c].in.set (idle.a); ch[c].tone.set (idle.b); charge (ch[c].in); charge (ch[c].tone); }
    void recharge() { for (auto& c : ch) { charge (c.in); charge (c.tone); } charge (mix); charge (mt); charge (dr); charge (pw); }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; };
        for (auto& c : ch)
        {
        auto& in = c.in; auto& tone = c.tone; in.tolerance = tone.tolerance = 0.005;
        // 0 grid, 1 cathode, 2 plate, 3 leak / cathode resistor joint, 4 foot of C2, 5 VOLUME top, 6 wiper, 7 next grid, 8 after the jacks
        act (in, { 0, 1, 2, 7 });
        mt.iterations = 40; pw.tolerance = 0.02;
        mix.tolerance = mt.tolerance = dr.tolerance = 0.005;     // the last step is followed to first order
        in.cap (8, 0, 0.22e-6); in.cap (1, 4, 25e-6); in.cap (2, 5, 33e-9); in.cap (6, 7, 33e-9); in.cap (0, -1, 30e-12); in.cap (7, -1, 40e-12);
        // 0 plate, 1 cathode, 2 after C5, 3 / 4 ends of TREBLE, 5 its wiper, 6 / 7 ends of BASS, 8 its wiper, 9 mixer
        act (tone, { 0, 1, 9 });
        tone.cap (0, 2, 0.1e-6); tone.cap (2, 3, 390e-12); tone.cap (4, -1, 1800e-12); tone.cap (6, 8, 1800e-12); tone.cap (8, 7, 8200e-12); tone.cap (9, -1, 60e-12);
        }
        // 0 plate, 1 cathode, 2 after C102, 3 MASTER top, 4 wiper, 5 next grid, 6 echo return
        act (mix, { 0, 1, 5 });
        mix.cap (0, 2, 33e-9); mix.cap (4, 5, 10e-9); mix.cap (6, -1, 33e-9); mix.cap (5, -1, 60e-12); mix.cap (0, -1, 20e-12);
        // 0 plate, 1 cathode, 2 after C106, 3 / 4 ends of TREBLE, 5 its wiper, 6 / 7 ends of BASS, 8 its wiper,
        // 9 follower grid, 10 its cathode, 11 joint, 12 after C112, 13 limiter
        act (mt, { 0, 1, 9, 10, 13 });
        mt.cap (0, 2, 0.22e-6); mt.cap (2, 3, 150e-12); mt.cap (4, -1, 2200e-12); mt.cap (6, 8, 2200e-12); mt.cap (8, 7, 22e-9);
        mt.cap (5, 9, 22e-9); mt.cap (10, 12, 1e-6); mt.cap (0, -1, 20e-12); mt.cap (9, -1, 10e-12);
        // 0 plate, 1 cathode, 2 after C114
        act (dr, { 0, 1 });
        dr.cap (0, 2, 33e-9); dr.cap (0, -1, 20e-12);
        // 0 V5a grid, 1 plate, 2 cathode, 3 V5b grid, 4 plate, 5 cathode, 6 foot of its 680, 7 / 8 after C301 / C302,
        // 9 / 10 EL34 grids, 11 top of C116, 12 the 16 ohm tap, 13 / 14 inside the speaker
        act (pw, { 0, 1, 2, 3, 4, 5, 9, 10, 12 });
        pw.cap (1, 0, 10e-12 + 1.6e-12); pw.cap (1, 3, 33e-9); pw.cap (4, 7, 0.1e-6); pw.cap (6, 8, 0.1e-6); pw.cap (11, -1, 100e-6);
        pw.cap (12, 2, 680e-12); pw.cap (9, -1, 30e-12); pw.cap (10, -1, 30e-12); pw.cap (12, -1, 3.5e-9 * kTurns * kTurns); pw.cap (14, -1, kCr); pw.cap (1, -1, 5e-12);
        for (auto& x : pw.step) x = 25.0;
        pw.step[8] = 6.0; pw.iterations = 60;            // the tap moves eight times less than the plates
        for (auto& c : pw.caps) c.trap = false;          // the loop likes the damping
    }

    static double lin (double k) { return std::clamp (k, 0.0, 1.0); }
    void buildInput (int c)
    {
        auto& in = ch[c].in;
        const double v = mahaffay::aTaper (cur.ch[c].volume);
        in.begin (h);
        in.res (8, -1, 200e3); in.res (8, -1, 100e3);        // the other jack; the source through its 100k
        in.res (0, 3, 100e3); in.res (1, 3, 1.6e3); in.res (3, -1, 18e3); in.res (4, -1, 22e3); in.res (2, -1, 220e3);
        in.res (5, 6, 1e6 * (1 - v)); in.res (6, -1, 1e6 * v); in.res (7, -1, 1e6);
        in.build();
    }
    void buildTone (int c)
    {
        auto& tone = ch[c].tone;
        const double t = lin (cur.ch[c].treble), b = lin (cur.ch[c].bass);
        tone.begin (h);
        tone.res (0, -1, 33e3); tone.res (1, -1, 680.0);
        tone.res (3, 5, 500e3 * (1 - t)); tone.res (5, 4, 500e3 * t);
        tone.res (2, 6, 100e3); tone.res (6, 8, 1e6 * (1 - b)); tone.res (8, 7, 1e6 * b); tone.res (7, -1, 12e3); tone.res (8, 5, 100e3);
        tone.res (5, -1, 1e6); tone.res (5, 9, 560e3); tone.res (9, -1, 47e3); tone.res (9, -1, 620e3);     // echo pot; the other channel
        tone.build();
    }
    void buildMaster()
    {
        const double m = mahaffay::aTaper (cur.master);
        mix.begin (h);
        mix.res (0, -1, 150e3); mix.res (1, -1, 1.8e3); mix.res (2, 3, 220e3); mix.res (3, 6, kReturnR);
        mix.res (3, 4, 100e3 * (1 - m)); mix.res (4, -1, 100e3 * m); mix.res (5, -1, 1e6);
        mix.build();
    }
    void buildMasterTone()
    {
        const double t = lin (cur.mtreble), b = mahaffay::aTaper (cur.mbass);
        mt.begin (h);
        mt.res (0, -1, 220e3); mt.res (1, -1, 1.8e3);
        mt.res (3, 5, 1e6 * (1 - t)); mt.res (5, 4, 1e6 * t);
        mt.res (2, 6, 100e3); mt.res (6, 8, 1e6 * (1 - b)); mt.res (8, 7, 1e6 * b); mt.res (7, -1, 10e3); mt.res (8, 5, 100e3);
        mt.res (9, 11, 150e3); mt.res (10, 11, 560.0); mt.res (11, -1, 10e3); mt.res (12, 13, 470.0); mt.res (13, -1, 4.7e3);
        mt.build();
    }
    // speaker as seen from the 16 ohm tap: Re + (Le || Rle) + cone resonance (50 Hz)
    static constexpr double Re = 12.8, Le = 1.2e-3, Rle = 48.0, Rr = 52.0, kCr = 200e-6, Lr = 50e-3;
    static constexpr double kLm = 14.0 / (kTurns * kTurns);
    void buildPower()
    {
        dr.begin (h); dr.res (0, -1, 115e3); dr.res (1, -1, 560.0); dr.res (2, -1, 100e3); dr.build();       // R129 seen from this side
        auto& n = pw; n.begin (h);
        n.res (0, -1, 100e3); n.res (0, -1, 680e3); n.res (1, -1, 220e3); n.res (2, 11, 820.0); n.res (2, 12, 2.2e3);
        n.res (3, 6, 220e3); n.res (4, -1, 18e3); n.res (5, 6, 680.0); n.res (6, -1, 18e3);
        n.res (7, -1, 220e3); n.res (8, -1, 220e3); n.res (7, 9, 15e3); n.res (8, 10, 15e3);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        con (12, 13, 1.0 / Re); con (13, 14, 1.0 / Rle + h / Le); con (14, -1, 1.0 / Rr + h / Lr); con (12, -1, h / kLm);
        n.build();
    }
    void build() { for (int c = 0; c < 2; ++c) { buildInput (c); buildTone (c); } buildMaster(); buildMasterTone(); buildPower(); }

    // idle point: long steps first (every capacitor is implicit, so they are safe), bias trimmed for 25 mA, then the real step
    void initial()
    {
        const double keep = h;
        s = State();
        for (auto& c : ch) { c.in.guess ({ 9, 9.8, 120, 9, 0, 0, 0, 0, 0 });
        c.tone.guess ({ 190, 1.0 }); }
        mix.guess ({ 170, 1.2 }); mt.guess ({ 140, 1.1, 0, 0, 0, 0, 0, 0, 0, 34, 36, 34 });
        dr.guess ({ 160, 0.9 }); pw.guess ({ 0, 150, 2.7, 83, 320, 85, 82, -37, -37, -37, -37, 0 });
        settling = true;
        for (double step : { 1.0e-4, 2.0e-3, 2.0e-2 })
        {
            h = step; build(); recharge();
            for (int i = 0; i < 250; ++i) tick (0.0);
        }
        h = keep; build(); recharge();
        for (int i = 0; i < 400; ++i) tick (0.0);
        settling = false;
        idle = { s, ch[1].in.get(), ch[1].tone.get(), mix.get(), mt.get(), dr.get(), pw.get() };
    }

    // EL34 (Koren), plate and screen current with the derivatives of the plate current
    struct Pent { double ip, is, dg, dp; };
    static inline Pent el34 (double vg, double vs, double vp)
    {
        static constexpr double mu = 11.0, ex = 1.35, kg1 = 650.0, kg2 = 4200.0, kp = 60.0, kvb = 24.0;
        if (vs < 1.0) return { 0, 0, 0, 0 };
        const auto& T = fast::tables;
        const double a = kp * (1.0 / mu + vg / vs);
        double sat = 0.0, dsat = 0.0;
        if (a > -30.0)
        {
            double sig; const double L = T.softplus (a, sig), e = vs / kp * L, p = T.p35 (e);
            sat = 2.0 / kg1 * p * e; dsat = 2.0 * ex / kg1 * p * sig;
        }
        const double es = vs / mu + vg, v = vp > 0.0 ? vp : 0.0, t = T.plate.at (std::min (v / (v + kvb), 0.999999) * 512.0);
        return { sat * t, (es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0) + 0.35 * sat * (1.5707963 - t), dsat * t, vp > -3.0 ? sat * kvb / (kvb * kvb + v * v) : 0.0 };
    }

    static inline double ecc83 (double vgk, double vpk, double& dg, double& dp) { return fast::triode (vgk, vpk, dg, dp); }
    static inline double ecc81 (double vgk, double vpk, double& dg, double& dp)
    {
        static constexpr auto t = city::ECC81;
        dg = dp = 0.0;
        if (vpk <= 1.0e-6) return 0.0;
        const double is = 1.0 / std::sqrt (t.kvb + vpk * vpk), a = t.kp * (1.0 / t.mu + vgk * is);
        if (a < -30.0) return 0.0;
        double sig; const double L = fast::tables.softplus (a, sig), e = vpk * L * (1.0 / t.kp), pw = fast::tables.p35 (e), dIde = 2.0 * t.ex / t.kg1 * pw;
        dg = dIde * vpk * sig * is;
        dp = dIde * (L * (1.0 / t.kp) - sig * vgk * vpk * vpk * is * is * is);
        return 2.0 / t.kg1 * pw * e;
    }
    // an ECC83 whose grid is known from the stage before
    template <int A> static inline void triode (const double* u, double* i, double (&d)[A][A], int p, int k, double vg)
    {
        double gg, gp; const double I = ecc83 (vg - u[k], u[p] - u[k], gg, gp);
        i[p] += I; d[p][p] += gp; d[p][k] -= gg + gp;
        i[k] -= I; d[k][p] -= gp; d[k][k] += gg + gp;
    }

    // a triode between three active nodes, grid current included
    template <int A, typename Tube> static inline void valve (Tube&& tube, const double* u, double* i, double (&d)[A][A], int g, int p, int k)
    {
        double gg, gp, dg;
        const double I = tube (u[g] - u[k], u[p] - u[k], gg, gp), G = mahaffay::gridD (u[g] - u[k], dg);
        i[p] += I; d[p][p] += gp; d[p][g] += gg; d[p][k] -= gg + gp;
        i[g] += G; d[g][g] += dg; d[g][k] -= dg;
        i[k] -= I + G; d[k][p] -= gp; d[k][g] -= gg + dg; d[k][k] += gg + gp + dg;
    }

    EchoMini::Params echoParams() const
    {
        EchoMini::Params e;
        e.vol1 = 0.6; e.tone = 0.5; e.strength = 1.0; e.dry = 0.0; e.duration = cur.echoRepeats; e.timeMs = cur.echoMs;
        e.wear = cur.echoWear; e.wow = 0.15 + 0.5 * cur.echoWear; e.hiss = 0.0;
        return e;
    }
    // V2b (a follower, about 0.9) -> the red socket -> the echo -> V3b, upside down like V3a's own output
    inline void echoBox (double send)
    {
        if (cur.ch[0].echo > 0.0 || cur.ch[1].echo > 0.0) echoTail = (int) (12.0 * fs);
        else if (echoTail <= 0) { back = 0.0; return; }
        else if (--echoTail == 0) { echo.reset(); back = 0.0; return; }
        const double a[2] { 0.9 * send, 0.9 * send }, none[2] {}; double y[2];
        echo.process (a, none, y);
        back = kReturn * y[0];
    }

    inline double tick (double vin)
    {
        using suprem::grid; using suprem::gridD;
        double g3 = 0.0, send = 0.0; const double vk3 = mix.v[1];
        for (int c = 0; c < 2; ++c)
        {
            gate[c] = std::clamp (gate[c] + (cur.ch[c].on ? gateStep : -gateStep), 0.0, 1.0);
            if (gate[c] <= 0.0 && ! settling) { if (busy[c] <= 0) continue; if (--busy[c] == 0) { rest (c); continue; } }      // an input nobody uses costs nothing
            else busy[c] = (int) (0.5 * fs);
            auto& in = ch[c].in; auto& tone = ch[c].tone;
            in.start(); in.J[8] += gate[c] * vin / 100e3; in.J[2] += P1 / 220e3;
            const double vk1 = tone.v[1];
            in.solve ([&] (const double* u, double* i, double (&d)[4][4]) { valve (ecc83, u, i, d, 0, 2, 1); grid (u, i, d, 3, vk1); });
            const double g1b = in.u[3];
            tone.start(); tone.J[0] += P1 / 33e3;
            tone.solve ([&] (const double* u, double* i, double (&d)[3][3]) { BassKingAmp::triode (u, i, d, 0, 1, g1b); grid (u, i, d, 2, vk3); });
            g3 += tone.u[2];                                                    // each already loaded by the other's 620k
            if (cur.ch[c].echo > 0.0) { const double a = mahaffay::aTaper (cur.ch[c].echo); send += tone.v[5] * a / (4.13 + 3.13 * a * (1 - a)); }
        }
        if (! settling) echoBox (send);

        const double vk2 = mt.v[1];
        mix.start(); mix.J[0] += s.P2 / 150e3; mix.J[3] += back / kReturnR;
        mix.solve ([&] (const double* u, double* i, double (&d)[3][3]) { BassKingAmp::triode (u, i, d, 0, 1, g3); grid (u, i, d, 2, vk2); });

        const double g2 = mix.u[2]; const bool lim = cur.limiter;
        mt.start(); mt.J[0] += s.P2 / 220e3; const double p3 = s.P3;
        mt.solve ([&] (const double* u, double* i, double (&d)[5][5])
        {
            BassKingAmp::triode (u, i, d, 0, 1, g2);
            double gg, gp, dg;
            const double I = ecc83 (u[2] - u[3], p3 - u[3], gg, gp), G = gridD (u[2] - u[3], dg);
            i[2] += G; d[2][2] += dg; d[2][3] -= dg;
            i[3] -= I + G; d[3][2] -= gg + dg; d[3][3] += gg + gp + dg;
            if (lim)
            {
                static constexpr double Is = 3.6e-11, vt = 0.04;        // 0.75 V at 5 mA
                const double x = u[4] / vt, c = std::clamp (x, -22.0, 22.0), e = std::exp (c), ei = 1.0 / e, g = Is * (e + ei);
                i[4] += Is * (e - ei) + g * (x - c); d[4][4] += g / vt;        // a straight line beyond 0.13 A
            }
        });

        const double g4 = kTrim * mt.v[13];
        dr.start(); dr.J[0] += s.P3 / 115e3; dr.J[2] += pw.v[0] / 100e3;
        dr.solve ([&] (const double* u, double* i, double (&d)[2][2]) { BassKingAmp::triode (u, i, d, 0, 1, g4); });

        auto& n = pw; n.start();
        n.J[0] += dr.v[2] / 100e3; n.J[1] += s.S / 220e3; n.J[4] += s.S / 18e3;
        n.J[7] += s.bias / 220e3; n.J[8] += s.bias / 220e3;
        n.J[12] -= s.iLm; n.J[13] -= s.iLe; n.J[14] += s.iLe - s.iLr;
        const double vs = s.S - 820.0 * s.is, D = s.D;
        Pent a {}, b {};
        n.solve ([&] (const double* u, double* i, double (&d)[9][9])
        {
            valve (ecc81, u, i, d, 0, 1, 2);
            valve (ecc81, u, i, d, 3, 4, 5);
            grid (u, i, d, 6, 0.0); grid (u, i, d, 7, 0.0);
            a = el34 (u[6], vs, D - kTurns * u[8]); b = el34 (u[7], vs, D + kTurns * u[8]);
            i[8] -= kTurns * (a.ip - b.ip);
            d[8][6] -= kTurns * a.dg; d[8][7] += kTurns * b.dg; d[8][8] += kTurns * kTurns * (a.dp + b.dp);
        });
        s.iLm += h / kLm * n.v[12]; s.iLe += h / Le * (n.v[13] - n.v[14]); s.iLr += h / Lr * n.v[14];
        s.i1 = a.ip; s.i2 = b.ip; s.is = a.is + b.is;

        // supply: bridge -> 100u (plates) -> choke -> 50u (screens, V5) -> 5k1 -> 50u (V4) -> 10k -> 32u (V2, V3)
        const double i5 = (s.S - n.v[1]) / 220e3 + (s.S - n.v[4]) / 18e3, iS3 = (s.S - s.P3) / 5.1e3, i32 = (s.P3 - s.P2) / 10e3;
        const double i4 = mt.v[11] / 10e3 + (s.P3 - dr.v[0]) / 115e3, i2 = (s.P2 - mix.v[0]) / 150e3 * 2.0 + (s.P2 - mt.v[0]) / 220e3 + 0.0005;
        if (settling)       // hold the printed voltages, note what the rest must draw, and turn the bias trimmers
        {
            s.bleed3 = iS3 - i4 - i32; s.bleed2 = i32 - i2; s.iCh = i5 + iS3 + s.is;
            s.bias += std::clamp (0.02 * (0.025 - 0.5 * (a.ip + b.ip)) * 1000.0, -0.05, 0.05);
            rawV = 410.0 + kRect * (a.ip + b.ip + s.iCh);
            chokeR = 5.0 / s.iCh;
            return n.v[12];
        }
        const double iRect = cur.standby ? 0.0 : std::max (0.0, (rawV - s.D) / kRect);
        s.D += h / 100e-6 * (iRect - a.ip - b.ip - s.iCh);
        s.iCh = std::max (0.0, s.iCh + h / 4.0 * (s.D - s.S - chokeR * s.iCh));
        s.S += h / 50e-6 * (s.iCh - i5 - iS3 - s.is);
        s.P3 += h / 50e-6 * (iS3 - i4 - i32 - s.bleed3);
        s.P2 += h / 32e-6 * (i32 - i2 - s.bleed2);
        return n.v[12];
    }

    static constexpr double kRect = 170.0;       // silicon bridge, windings, and the short time it conducts
    double fs = 0.0, h = 1.0 / 96000.0, rawV = 424.0, chokeR = 230.0;
    bool settling = false;
    double gate[2] {}, gateStep = 0.001, back = 0.0;
    int busy[2] {}, echoTail = 0;
    Params cur;
    Biquad leak;
    EchoMini echo;
};
} // namespace decade
