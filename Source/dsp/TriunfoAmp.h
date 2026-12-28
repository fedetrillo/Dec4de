// TriunfoAmp.h - TR1UNF0 3D: a British 10 W combo of about 1962 with reverb and tremolo, two EL84 into three elliptical
// speakers. Whole circuit, from the maker's drawing 2184/2.
//
//   V1a   56k from each jack -> ECC83 (220k / 2k7 || 2u) -> 5n -> VOLUME 1M. TONE 500k: its wiper sits on top of VOLUME, one end
//         goes to VOLUME's wiper through 2n (highs jump the volume), the other to ground through 10n (highs are lost)
//   V1b   2M7 || 500p, 1M -> grid, 470k to V1a's cathode -> ECC83 (100k / 2k7 || 25u) -> 820p -> the pair
//   reverb   VOLUME's wiper -> 5n, 470k -> ECC83 (220k / 1k5 || 25u) -> 5n -> a high impedance reverb unit -> REVERB 1M ->
//         ECC83 (100k / 1k5) -> 500p -> 1M preset, 1n on its wiper -> 1M -> ECC83 (100k, cathode on the ground) -> 820p -> the
//         pair. The two 820p meet on one grid, so each valve loads the other: solved together
//   pair  ECC83, 68k / 150k, 1k and 68k under the cathodes, 1M from either grid to the joint. No capacitor holds the second
//         grid still, it rides along with the joint: the second valve hears the first through the 1k alone. That is
//         why its plate resistor is more than twice as big, and with those values both sides do match - at a gain of just 1.7.
//         220p from the first plate to ground
//   power  5n, 1k, 330k -> 2x EL84, 125 ohm || 50u for both, 100 ohm in each screen; transformer; no feedback at all
//   tremolo  phase shift oscillator, ECC83 (220k / 2k7 || 25u): 30n, 56k + SPEED 1M; 20n, 560k; 10n, 2M7. From its plate .1 and
//         220k to DEPTH, 100k, whose wiper is where both 330k end: it moves the bias of the EL84s. The footswitch opens SPEED's leg
//   supply  EZ81, 290 V a side, 16u -> 250 ohm, 16u (plates, screens) -> 10k, 16u (pair, oscillator, send) -> 4k7, 16u (the rest)
//
// Read differently from what is written: the resistor from the last reverb valve's plate back to the first one's cathode says
// 2.7K. That would leave the plate at 10 V and the valve before it shut; 2M7, the value used twice elsewhere, works.
// Not on the drawing, chosen here: transformer (8k plate to plate, as the EL84 data sheet asks for), rectifier curve,
// the reverb unit (a short pair of springs between two crystals, 1n5 each) and its level, the preset (at 6), pot tapers, the speakers' impedance.
#pragma once
#include "MaderaAmp.h"        // Ports, SpringTank, the valves

namespace decade
{
namespace triunfo
{
    // EL84, the EL34's equations. Fitted to the data sheet: 250 V, -7.3 V: 48 + 5.5 mA, 11.3 mA/V; a pair at 300 V on 130 ohm: 2 x (36 + 4) mA
    inline commander::Pent el84 (double vg, double vs, double vp)
    {
        static constexpr double mu = 19.5, ex = 1.35, kg1 = 620.0, kg2 = 2970.0, kp = 110.0, kvb = 24.0;
        commander::Pent r { 0, 0, 0, 0 };
        if (vs < 1.0) return r;
        const double a = kp * (1.0 / mu + vg / vs);
        if (a < -30.0) return r;
        double sig; const double L = fast::tables.softplus (a, sig);
        const double e1 = vs * L * (1.0 / kp), pw = fast::tables.p35 (e1), sat = 2.0 / kg1 * pw * e1;
        const double v = std::clamp (vp, 0.0, 5000.0), t = fast::tables.plate.at (v / (v + kvb) * 512.0);
        const double es = vs / mu + vg;
        r.ip = sat * t; r.dg = 2.0 * ex / kg1 * pw * sig * t;
        if (vp >= 0.0) r.dp = sat * kvb / (kvb * kvb + v * v);
        else { r.dp = sat / kvb; r.ip = r.dp * vp; }              // below the cathode: on as the resistor it is there, no flat stretch
        r.is = (es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0) + 0.35 * sat * (1.5707963 - t);
        return r;
    }
    // The last reverb valve has nothing but its own grid current to bias it, through 1M: here the first tenths of a microamp count.
    // 0.3 uA at -0.55 V, e times more every 0.1 V; a straight line from -0.1 V up. The grid settles near half a volt below the
    // cathode and is no light load there: weak echoes lose more than strong ones
    inline double contact (double v, double& d)
    {
        static constexpr double top = 2.7e-5;                        // at -0.1 V
        if (v > -0.1) { d = top * 10.0; return top * (1.0 + 10.0 * (v + 0.1)); }
        const double i = 0.3e-6 * std::exp ((v + 0.55) * 10.0); d = 10.0 * i; return i;
    }
}

class TriunfoAmp
{
public:
    struct Params
    {
        double volume = 0.5, tone = 0.5, reverb = 0.0, speed = 0.5, depth = 0.0;     // travel 0..1
        double syncHz = 0.0;                      // above 0: the DAW's tempo sets the tremolo rate, not SPEED
        bool low = false;                         // jack 2: half the level
        bool tremolo = true;                      // the footswitch
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (28000.0, 0.42 * fs), 0.6);
        tank.prepare (fs, 0.94, 0.85);
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep; build(); buildLfo(); wake(); reset();
    }
    void reset()
    {
        s = idle.s; pre.set (idle.a); charge (pre); pw.set (idle.d); charge (pw); restReverb();
        leak.reset(); tail = 0; level = jack(); eye = 0.0;
        bias = lfoNow = lfoTop();
    }
    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        scale = p.syncHz > 0.0 ? std::clamp (p.syncHz / free, 0.01, 6.0) : 1.0;
        if (p.volume != o.volume || p.tone != o.tone || p.low != o.low) buildPre();
        if (p.speed != o.speed || p.tremolo != o.tremolo || (p.syncHz > 0.0) != (o.syncHz > 0.0)) buildLfo();
        if (p.tremolo && ! o.tremolo) wake();
        if (p.depth != o.depth) buildPower();
    }
    // hold the tremolo to a position in its cycle (0 = the loudest point): it runs a bit faster or slower until it is there
    void steerTremolo (double cycle) { const double d = cycle - phase(); lean = std::clamp (3.0 * (d - std::round (d)), -0.5, 0.5); }
    void freeTremolo() { lean = 0.0; }

    // volts at the jack -> volts across an 8 ohm speaker
    inline double process (double vin)
    {
        lfoT += scale * (1.0 + lean) * kLfoRate * h;
        while (lfoT >= 1.0) { lfoT -= 1.0; stepLfo(); bias = lfoNow; lfoNow = lfoTop(); }
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.A) || ! std::isfinite (s.R)) { reset(); return 0.0; }
        eye = std::max (std::abs (v) * (1.0 / 12.0), eye * (1.0 - 12.0 * h));
        return leak.process (v);
    }

    double supply() const { return s.A; }
    double level01() const { return eye; }                    // 1 = as far as the output stage goes
    double glow() const { return std::clamp (0.5 + lfoNow * (1.0 / 45.0), 0.0, 1.0); }
    double freeRate() const { return free; }                  // of the oscillator with SPEED half way
    double phase() const { return std::fmod (count * rateNow / kLfoRate - crest + 1.0, 1.0); }
    struct Report { double R, A, B, C, p1, k1, p2, k2, p3, k3, p3b, pk, joint, pA, pB, k, i1, i2, is, send, g2, wiper, gA, gB, node, bias; };
    Report report() const
    {
        return { s.R, s.A, s.B, s.C, pre.v[2], pre.v[1], pw.v[0], s.k2, rev.v[0], rev.v[1], pw.v[1], pw.v[3], pw.v[4], pw.v[6], pw.v[7], s.k,
                 s.i1, s.i2, s.is1 + s.is2, snd.v[0], pre.v[8], pre.v[4], pw.v[10], pw.v[11], pw.v[2], lfoNow };
    }

private:
    static constexpr double kTurns = 15.8;                    // half primary : 8 ohm winding = sqrt (8000 / 8) / 2
    static constexpr double kPeak = 410.0, kEz = 1.26e-4;     // 290 V rms; the rectifier with its winding: 330 V at 90 mA
    static constexpr double kTank = 1.2e-2;                   // volts out of the second crystal for a volt into the first
    static constexpr double kPreset = 0.6;
    static constexpr double kMiller = 88e-12;                 // V1b and the last reverb valve seen from their grids: their plates are loaded by the two 820p
    static constexpr double kLfoRate = 4000.0;

    struct State
    {
        double R = 330, A = 310, B = 270, C = 255, k2 = 1.3, k = 10.5, i1 = 0.036, i2 = 0.036, is1 = 0.004, is2 = 0.004;
        double iLm = 0, iLe = 0, vLe = 0, iLr = 0, hpIn = 0, hpOut = 0;
    } s;

    madera::Ports<10, 5, 9, 4> pre;         // V1a up to V1b's grid and the send's
    madera::Ports<3, 2, 3, 1> snd;          // the send valve and the first crystal
    madera::Ports<5, 3, 3, 2> rev;          // the first recovery valve, up to the second one's grid
    madera::Ports<16, 10, 18, 9> pw;        // V1b and the second recovery valve ... the speaker
    madera::Ports<6, 3, 6, 2> osc;          // the tremolo's oscillator, at a rate of its own

    struct Snapshot { State s; decltype (pre.get()) a; decltype (snd.get()) b; decltype (rev.get()) c; decltype (pw.get()) d; } idle {};

    // the snapshot keeps voltages; at rest a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n) { for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0)); }
    void restReverb() { snd.set (idle.b); charge (snd); rev.set (idle.c); charge (rev); tank.reset(); s.hpIn = s.hpOut = 0.0; }
    double jack() const { return cur.low ? 0.5 : 1.0 / 1.056; }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; n.tolerance = 0.003; };
        struct P { int from, to, a, b, c; };                // counted among the active nodes; -1: ground
        auto ports = [] (auto& n, std::initializer_list<P> l) { int i = 0; for (auto x : l) n.port[i++] = { x.from, x.to, 1.0, { x.a, x.b, x.c } }; };
        // 0 grid, 1 cathode, 2 plate, 3 VOLUME top = TONE wiper, 4 VOLUME wiper, 5 TONE's bright end, 6 its dark end, 7 after the 500p, 8 V1b's grid, 9 the send's
        act (pre, { 0, 1, 2, 8, 9 }); pre.iterations = 30;
        ports (pre, { { 2, 1, 2, 1, 0 }, { 0, 1, 0, 1, 0 }, { 3, -1, 3, 0, 0 }, { 4, -1, 4, 0, 0 } });
        pre.cap (0, 2, 1.7e-12); pre.cap (0, -1, 15e-12); pre.cap (1, -1, 2e-6); pre.cap (2, 3, 5e-9); pre.cap (5, 4, 2e-9); pre.cap (6, -1, 10e-9); pre.cap (4, 7, 500e-12); pre.cap (8, -1, kMiller);
        pre.cap (4, 9, 5e-9);                             // its grid's own capacitance is nothing next to this
        // 0 plate, 1 cathode, 2 the crystal
        act (snd, { 0, 1 }); ports (snd, { { 0, 1, 0, 1, 0 } }); snd.cap (0, 2, 5e-9); snd.cap (1, -1, 25e-6); snd.cap (2, -1, 1.7e-9);
        // 0 plate, 1 cathode, 2 top of the preset, 3 its wiper, 4 the next grid
        act (rev, { 0, 1, 4 }); ports (rev, { { 0, 1, 0, 1, 0 }, { 2, -1, 2, 0, 0 } }); rev.cap (0, 2, 500e-12); rev.cap (3, -1, 1e-9); rev.cap (4, -1, kMiller);
        // 0 V1b's plate, 1 the recovery's, 2 grid A, 3 cathodes, 4 the joint, 5 grid B, 6 / 7 plates A and B, 8 / 9 after the 5n, 10 / 11 the EL84 grids,
        // 12 DEPTH's wiper, 13 the speaker, 14 / 15 inside it
        act (pw, { 0, 1, 2, 3, 5, 6, 7, 10, 11, 13 });
        ports (pw, { { 0, -1, 0, 0, 0 }, { 1, -1, 1, 0, 0 }, { 5, 3, 5, 3, 2 }, { 2, 3, 2, 3, 0 }, { 6, 3, 6, 3, 4 }, { 4, 3, 4, 3, 0 }, { 7, -1, 7, 0, 0 }, { 8, -1, 8, 0, 0 }, { 9, -1, 7, 8, 9 } });
        pw.port[8].gain = kTurns;
        { int i = 0; for (double x : { 60.0, 60.0, 30.0, 30.0, 30.0, 60.0, 60.0, 12.0, 12.0, 4.0 }) pw.reach[i++] = x; }
        pw.tolerance = 0.01;                              // the last step is followed to first order
        pw.cap (0, 2, 820e-12); pw.cap (1, 2, 820e-12); pw.cap (6, -1, 220e-12); pw.cap (6, 8, 5e-9); pw.cap (7, 9, 5e-9); pw.cap (2, 6, 1.7e-12); pw.cap (5, 7, 1.7e-12);
        pw.cap (2, 3, 1.6e-12); pw.cap (5, 3, 1.6e-12); pw.cap (2, -1, 10e-12); pw.cap (5, -1, 5e-12); pw.cap (0, -1, 12e-12); pw.cap (1, -1, 12e-12); pw.cap (7, -1, 12e-12);
        pw.cap (10, -1, 25e-12); pw.cap (11, -1, 25e-12); pw.cap (13, -1, 0.3e-9 * 4.0 * kTurns * kTurns); pw.cap (15, -1, kCr);
        for (auto& c : pw.caps) c.trap = c.C < 1e-9;
        // 0 plate, 1 cathode, 2 / 3 between the capacitors, 4 grid, 5 after the .1
        act (osc, { 0, 1, 4 }); ports (osc, { { 0, 1, 0, 1, 2 }, { 2, 1, 2, 1, 0 } }); osc.iterations = 30; osc.tolerance = 0.002;
        osc.cap (0, 2, 30e-9); osc.cap (2, 3, 20e-9); osc.cap (3, 4, 10e-9); osc.cap (1, -1, 25e-6); osc.cap (0, 5, 0.1e-6); osc.cap (4, -1, 100e-12);
    }

    void build() { buildPre(); buildReverb(); buildPower(); }
    void buildPre()
    {
        auto& n = pre; const double v = mahaffay::aTaper (cur.volume), t = mahaffay::aTaper (cur.tone);      // on a linear pot TONE does all of its work below 1
        n.begin (h); rIn = cur.low ? 28e3 : 56e3 * 1.0 / 1.056;
        n.res (0, -1, rIn); n.res (1, -1, 2.7e3); n.res (1, 8, 470e3); n.res (2, -1, 220e3); n.res (3, 4, 1e6 * (1 - v)); n.res (4, -1, 1e6 * v);
        n.res (3, 5, 500e3 * (1 - t)); n.res (3, 6, 500e3 * t); n.res (4, 7, 2.7e6); n.res (7, 8, 1e6); n.res (9, -1, 470e3);
        n.build();
    }
    void buildReverb()
    {
        snd.begin (h); snd.res (0, -1, 220e3); snd.res (1, -1, 1.5e3); snd.res (2, -1, 5e6); snd.build();
        rev.begin (h); rev.res (0, -1, 100e3); rev.res (1, -1, 1.5e3); rev.res (1, -1, 2.7e6); rev.res (2, 3, 1e6 * (1 - kPreset)); rev.res (3, -1, 1e6 * kPreset); rev.res (3, 4, 1e6); rev.build();
    }
    // three 10 x 6" ellipticals taken as one of 8 ohm: Re + (Le || Rle) + resonance at 95 Hz
    static constexpr double Re = 6.6, Le = 0.5e-3, Rle = 20.0, Rr = 30.0, kCr = 130e-6, Lr = 21.6e-3, kLm = 25e-3;
    void buildPower()
    {
        auto& n = pw; n.begin (h);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        const double x = std::clamp (cur.depth, 0.0, 1.0), below = 100e3 * x, above = 320e3 - below;
        rBias = std::max (50.0, below * above / 320e3); gBias = below / 320e3 / rBias;
        n.res (0, -1, 100e3); n.res (1, -1, 100e3); n.res (1, -1, 2.7e6); n.res (2, 4, 1e6); n.res (5, 4, 1e6); n.res (3, 4, 1e3); n.res (4, -1, 68e3); n.res (6, -1, 68e3); n.res (7, -1, 150e3);
        n.res (8, 10, 1e3); n.res (9, 11, 1e3); n.res (10, 12, 330e3); n.res (11, 12, 330e3); n.res (12, -1, rBias);
        con (13, 14, 1.0 / Re); con (14, 15, 1.0 / Rle + 0.5 * h / Le); con (15, -1, 1.0 / Rr + h / Lr); con (13, -1, h / kLm);
        n.build();
    }

    // everything finds its own idle point: a long step first (the networks are implicit, so it is safe), then the real one
    void initial()
    {
        const double keep = h; s = State();
        pre.guess ({ 0, 1.1, 130, 0, 0, 0, 0, 0, 1.0, 0 }); snd.guess ({ 130, 0.9, 0 }); rev.guess ({ 160, 1.4, 0, 0, -0.5 });
        pw.guess ({ 150, 100, 60, 61.5, 60, 60, 190, 130, 0, 0, 0, 0, 0, 0, 0, 0 });
        bias = lfoNow = 0.0;
        osc.guess ({ 150, 1.2, 0, 0, 0, 0 }); buildLfo(); wake();
        h = 1.0e-3; build(); charge (pre); charge (snd); charge (rev); charge (pw); level = 0.0;
        for (int i = 0; i < 1500; ++i) { tick (0.0); reverb (0.0); for (int k = 0; k < 4; ++k) stepLfo(); }
        h = keep; build(); s.iLm = s.iLe = s.vLe = s.iLr = 0.0; charge (pre); charge (snd); charge (rev); charge (pw);
        for (int i = 0, n = (int) (0.08 * fs); i < n; ++i) { tick (0.0); reverb (0.0); lfoT += kLfoRate * h; if (lfoT >= 1.0) { lfoT -= 1.0; stepLfo(); } }
        lfoT = 0.0;
        idle = { s, pre.get(), snd.get(), rev.get(), pw.get() };
        measure();
    }

    // ---- the oscillator
    double lfoTop() const { return osc.v[5]; }                // before the 220k
    double speedNow() const { return cur.syncHz > 0.0 ? 0.5 : cur.speed; }
    void buildLfo()
    {
        auto& n = osc; const bool first = n.capJ[0] == 0.0; n.begin (1.0 / kLfoRate);
        n.res (0, -1, 220e3); n.res (1, -1, 2.7e3); n.res (2, -1, cur.tremolo ? 56e3 + 1e6 * (1.0 - std::clamp (speedNow(), 0.0, 1.0)) : 1e12); n.res (3, -1, 560e3); n.res (4, -1, 2.7e6); n.res (5, -1, 320e3);
        n.build(); if (first) charge (n);
    }
    void wake() { if (cur.tremolo) osc.capJ[3] *= 0.9; }      // the click of the switch: it starts from this, not from nothing
    inline void stepLfo()
    {
        osc.start(); osc.J[0] += s.B / 220e3;
        osc.solve ([] (const double* u, auto& w) { madera::valve (u, w, 0, 2, 0, 1); });
        const double v = osc.v[5];
        mean += (v - mean) * (0.3 / kLfoRate); count += 1.0;
        if (v >= mean && last < 0.0 && count > 0.02 * kLfoRate) { rateNow = kLfoRate / count; count = 0.0; }
        last = v - mean;
    }
    void measure()
    {
        for (int i = 0; i < 24000; ++i) stepLfo();
        while (count != 0.0) stepLfo();
        int n = 0, top = 0, turns = 0; double high = -999.0;
        while (turns < 10 && n < 40000) { stepLfo(); ++n; if (turns == 0 && osc.v[5] > high) { high = osc.v[5]; top = n; } if (count == 0.0) ++turns; }
        free = rateNow = turns * kLfoRate / n; crest = top * free / kLfoRate;
    }

    // VOLUME's wiper after the 5n -> the grid behind the preset
    inline void reverb (double g)
    {
        snd.start(); snd.J[0] += s.B / 220e3; snd.solve ([&] (const double* u, auto& w) { madera::plate (u, w, 0, 0, 1, g); });
        const double w = kTank * tank.process (snd.v[2]);
        const double a = 1.0 / (1.0 + h / (1.7e-9 * 1e6)); s.hpOut = a * (s.hpOut + w - s.hpIn); s.hpIn = w;      // the second crystal across REVERB
        const double g3 = s.hpOut * mahaffay::aTaper (cur.reverb);
        rev.start(); rev.J[0] += s.C / 100e3; rev.J[1] += pw.v[1] / 2.7e6;
        rev.solve ([&] (const double* u, auto& w) { madera::plate (u, w, 0, 0, 1, g3); double dg; w.i[1] = triunfo::contact (u[2], dg); w.q[1][0] = dg; });
    }

    inline double tick (double vin)
    {
        using madera::plate; using madera::valve; using madera::grid;
        level += std::clamp (jack() - level, -100.0 * h, 100.0 * h);
        const double k2 = s.k2, k4 = snd.v[1];
        pre.start(); pre.J[0] += level * vin / rIn; pre.J[2] += s.C / 220e3;
        pre.solve ([&] (const double* u, auto& w) { valve (u, w, 0, 0, 2, 1); grid (u, w, 2, 3, k2); grid (u, w, 3, 4, k4); });
        if (cur.reverb > 0.001) tail = (int) (0.2 * fs); else if (tail > 0 && --tail == 0) restReverb();
        if (tail > 0) reverb (pre.v[9]);

        auto& n = pw; const double g2 = pre.v[8], g3 = rev.v[4], A = s.A, B = s.B, C = s.C, K = s.k;
        n.start();
        n.J[0] += C / 100e3; n.J[1] += C / 100e3; n.J[6] += B / 68e3; n.J[7] += B / 150e3; n.J[12] += gBias * (bias + lfoT * (lfoNow - bias));
        { const double iL = s.iLe + 0.5 * h / Le * s.vLe; n.J[13] -= s.iLm; n.J[14] -= iL; n.J[15] += iL - s.iLr; }
        const double vs1 = A - 100.0 * s.is1 - K, vs2 = A - 100.0 * s.is2 - K;      // small resistors, from the sample before
        commander::Pent a {}, b {}; double i2 = 0.0;
        n.solve ([&] (const double* u, auto& w)
        {
            // active: 0 V1b's plate, 1 the recovery's, 2 grid A, 3 cathodes, 4 grid B, 5 / 6 plates, 7 / 8 EL84 grids, 9 the speaker
            double gg, gp;
            i2 = w.i[0] = fast::triode (g2 - k2, u[0] - k2, gg, gp); w.q[0][0] = gp;
            w.i[1] = fast::triode (g3, u[1], gg, gp); w.q[1][0] = gp;
            valve (u, w, 2, 2, 5, 3); valve (u, w, 4, 4, 6, 3); grid (u, w, 6, 7, K); grid (u, w, 7, 8, K);
            a = triunfo::el84 (u[7] - K, vs1, A - K + kTurns * u[9]); b = triunfo::el84 (u[8] - K, vs2, A - K - kTurns * u[9]);
            w.i[8] = a.ip - b.ip; w.q[8][0] = a.dg; w.q[8][1] = -b.dg; w.q[8][2] = kTurns * (a.dp + b.dp);
        });
        s.iLm += h / kLm * n.v[13]; { const double v = n.v[14] - n.v[15]; s.iLe += 0.5 * h / Le * (v + s.vLe); s.vLe = v; } s.iLr += h / Lr * n.v[15];
        s.i1 = a.ip; s.i2 = b.ip; s.is1 += 0.5 * (a.is - s.is1); s.is2 += 0.5 * (b.is - s.is2);
        s.k2 += h / 25e-6 * (i2 - k2 / 2.7e3);
        s.k += h / 50e-6 * (a.ip + b.ip + s.is1 + s.is2 - K / 125.0);

        const double iRA = (s.R - s.A) / 250.0, iAB = (s.A - s.B) / 10e3, iBC = (s.B - s.C) / 4.7e3, x = std::max (0.0, kPeak - s.R);
        s.R += h / 16e-6 * (kEz * x * std::sqrt (x) - iRA);
        s.A += h / 16e-6 * (iRA - iAB - a.ip - b.ip - s.is1 - s.is2);
        s.B += h / 16e-6 * (iAB - iBC - (B - n.v[6]) / 68e3 - (B - n.v[7]) / 150e3 - (2.0 * B - snd.v[0] - osc.v[0]) / 220e3);
        s.C += h / 16e-6 * (iBC - (C - pre.v[2]) / 220e3 - (3.0 * C - n.v[0] - n.v[1] - rev.v[0]) / 100e3);
        return n.v[13];
    }

    double fs = 0.0, h = 1.0 / 96000.0, rIn = 53e3, rBias = 50.0, gBias = 0.0, level = 1.0, eye = 0.0;
    double bias = 0.0, lfoNow = 0.0, lfoT = 0.0, scale = 1.0, lean = 0.0, free = 6.0, rateNow = 6.0, crest = 0.25, mean = 0.0, last = 0.0, count = 0.0;
    int tail = 0;
    Params cur;
    Biquad leak;
    SpringTank tank;
};

// the three ellipticals in their open-backed box
class TriunfoSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 78.0, 0.95);
        f[1].setPeak (fs, 135.0, 0.8, 4.5);
        f[2].setPeak (fs, 420.0, 0.9, -2.5);        // what the open back takes away
        f[3].setPeak (fs, 1500.0, 1.0, 2.0);
        f[4].setPeak (fs, 3000.0, 1.3, 3.5);        // small stiff cones, wide apart
        f[5].setLowPass (fs, 5000.0, 0.8);
        f[6].setLowPass (fs, 7500.0, 0.6);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[7];
};
} // namespace decade
