// AgudoAmp.h - TR3BØL 50: a British 50 W two-channel head of 1965, "treble and bass", two EL34. Whole circuit, from the
// maker's drawing 2475/2093 of the Mk II. No standby, no presence, no effects: three knobs a channel.
//
//   each channel   two jacks, 68k apiece, 1M -> ECC83 (220k) -> 47n -> tone -> VOLUME 1M -> ECC83 (220k)
//     tone         100k down to BASS (250k as a rheostat, 47n across it), 8k2 to ground; TREBLE 100k hangs from 220p at the top
//                  and stands on the foot of the 100k, its wiper feeds VOLUME. BASS down is flat and quiet: the middle is always lost
//     BASS         2k2 || 25u;  2k2 bare;           47n -> 470k -> the pair
//     NORMAL       1k5 || 25u;  2k2 || .1u (shelf); 500p -> 470k -> the pair: it is the treble channel, thin below 400 Hz
//   pair    ECC83, 82k / 100k, 820 + 6k8 + 4k7 under the cathodes, 1M from either grid, 100p from plate to plate
//   feedback  100k from the 7.5 ohm tap to the top of the 4k7, .1 across it: gone above some 350 Hz, so the highs run open.
//         The second grid stands on that point through another .1
//   power   47n, 220k -> 2x EL34 without stoppers, cathodes on ground, one 1k5 for both screens, fixed bias
//   bias    half wave, 180k, 50u || 39k: about 35k behind it, so when the grids draw current it drifts down, and takes seconds back
//   supply  GZ34 from 370 V a side, 32u -> choke, 32u (plates, screens) -> 27k, 16u (the pair) -> 27k, 16u for each channel
//
// The two channels are the same way up, so both can be played at once: with a lead from the second jack of one to the first
// of the other, which is what `both` does (the lead's 68k + 68k and their load included). Within a channel both jacks are alike.
//
// Not on the drawing, chosen here: transformer (3k5 plate to plate) and its strays, the choke (5 H, 60 ohm), the resistance of
// the rectifier and its winding (set for the printed 470 V), the speaker's impedance, pot tapers (VOLUME and BASS logarithmic).
#pragma once
#include "MaderaAmp.h"        // Ports, the ECC83

namespace decade
{
namespace agudo
{
    // EL34, the family's equations. Fitted to the drawing (460 V, 430 V behind the 1k5, -30 V: so 20 mA for the two screens) and to
    // the data sheet (425 V, 416 V, -38 V: 30 mA; 340 mA at the peaks). ds: how the screen current follows its voltage
    struct Pent { double ip, is, dg, dp, ds; };
    inline Pent el34 (double vg, double vs, double vp)
    {
        static constexpr double mu = 9.97, ex = 1.35, kg1 = 1428.0, kg2 = 4830.0, kp = 86.0, kvb = 17.5, share = 0.35;
        Pent r { 0, 0, 0, 0, 0 };
        if (vs < 1.0) return r;
        const double a = kp * (1.0 / mu + vg / vs);
        if (a < -30.0) return r;
        double sig; const double L = fast::tables.softplus (a, sig);
        const double e1 = vs * L * (1.0 / kp), pw = fast::tables.p35 (e1), sat = 2.0 / kg1 * pw * e1;
        const double v = std::clamp (vp, 0.0, 5000.0), t = fast::tables.plate.at (v / (v + kvb) * 512.0);
        const double es = vs / mu + vg, back = share * (1.5707963 - t);
        r.ip = sat * t; r.dg = 2.0 * ex / kg1 * pw * sig * t;
        if (vp >= 0.0) r.dp = sat * kvb / (kvb * kvb + v * v);
        else { r.dp = sat / kvb; r.ip = r.dp * vp; }              // below the cathode: on as the resistor it is there, no flat stretch
        r.is = back * sat;
        r.ds = back * 2.0 * ex / kg1 * pw * std::max (0.0, L * (1.0 / kp) - sig * vg / vs);
        if (es > 0.0) { const double q = std::sqrt (es) / kg2; r.is += es * q; r.ds += 1.5 * q / mu; }
        return r;
    }
}

class AgudoAmp
{
public:
    enum { bass = 0, normal = 1 };
    struct Params
    {
        struct Channel { double volume = 0.5, treble = 0.5, bass = 0.5; bool on = false; } ch[2];     // travel 0..1
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (28000.0, 0.42 * fs), 0.6);
        gateStep = h / 0.01;
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep; build(); reset();
    }
    void reset()
    {
        s = idle.s;
        for (int c = 0; c < 2; ++c) { rest (c); last[c].set (idle.b[c]); charge (last[c]); busy[c] = 0; gate[c] = target (c); }
        pw.set (idle.p); charge (pw); leak.reset();
    }
    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        const bool jacks = o.ch[0].on != p.ch[0].on || o.ch[1].on != p.ch[1].on;
        for (int c = 0; c < 2; ++c)
        {
            const auto &a = o.ch[c], &b = p.ch[c];
            if (jacks || a.volume != b.volume || a.treble != b.treble || a.bass != b.bass) buildPre (c);
        }
    }

    // volts at the jack -> volts across an 8 ohm speaker on the 7.5 ohm tap
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.A) || ! std::isfinite (s.R)) { reset(); return 0.0; }
        return leak.process (v);
    }

    double supply() const { return s.A; }
    struct Report { double R, A, B, C[2], p1[2], k1[2], p2[2], k2[2], pk, joint, pA, pB, bias, i1, i2, is, vs, gA, gB, node, spk; };
    Report report() const
    {
        Report r { s.R, s.A, s.B, { s.C[0], s.C[1] }, {}, {}, {}, {}, pw.v[3], pw.v[1], pw.v[4], pw.v[5], s.bias, s.i1, s.i2, s.is, s.vs, pw.v[6], pw.v[7], pw.v[0], pw.v[8] };
        for (int c = 0; c < 2; ++c) { r.p1[c] = pre[c].v[1]; r.k1[c] = pre[c].v[2]; r.p2[c] = last[c].v[0]; r.k2[c] = last[c].v[1]; }
        return r;
    }
    double feedback = 1.0;                                    // for the tests

private:
    static constexpr double kTurns = 10.8;                    // half primary : 7.5 ohm winding = sqrt (3500 / 7.5) / 2
    static constexpr double kBias = -30.0, kBiasR = 35e3;     // 39k || twice the 180k: the diode is on half of the time
    static constexpr double kRs = 330.0, kChoke = 5.0, kChokeR = 60.0, kScreen = 1.5e3;

    struct State
    {
        double R = 470, A = 460, B = 340, C[2] { 300, 300 }, iL = 0.165, bias = kBias, vs = 430, i1 = 0.064, i2 = 0.064, is = 0.02;
        double iLm = 0, iLe = 0, vLe = 0, iLr = 0;
    } s;

    madera::Ports<9, 4, 9, 3> pre[2];       // first valve, tone, VOLUME, the second one's grid
    madera::Ports<3, 2, 3, 1> last[2];      // second valve
    madera::Ports<12, 8, 16, 7> pw;         // the pair ... the speaker

    struct Snapshot { State s; decltype (pre[0].get()) a[2]; decltype (last[0].get()) b[2]; decltype (pw.get()) p; } idle {};

    // the snapshot keeps voltages; at rest a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n) { for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0)); }
    void rest (int c) { pre[c].set (idle.a[c]); charge (pre[c]); }
    double target (int c) const { return cur.ch[c].on ? 1.0 : 0.0; }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; n.tolerance = 0.003; };
        struct P { int from, to, a, b, c; };                // counted among the active nodes; -1: ground
        auto ports = [] (auto& n, std::initializer_list<P> l) { int i = 0; for (auto x : l) n.port[i++] = { x.from, x.to, 1.0, { x.a, x.b, x.c } }; };
        for (int c = 0; c < 2; ++c)
        {
            // 0 grid, 1 plate, 2 cathode, 3 after the 47n, 4 TREBLE top, 5 its wiper = VOLUME top, 6 its foot = BASS top, 7 BASS foot, 8 the next grid
            auto& n = pre[c]; act (n, { 0, 1, 2, 8 }); n.iterations = 30;
            ports (n, { { 1, 2, 1, 2, 0 }, { 0, 2, 0, 2, 0 }, { 3, -1, 3, 0, 0 } });
            n.cap (0, 1, 1.7e-12); n.cap (0, -1, 20e-12); n.cap (1, -1, 12e-12); n.cap (2, -1, 25e-6); n.cap (1, 3, 47e-9); n.cap (3, 4, 220e-12); n.cap (6, 7, 47e-9);
            n.cap (8, -1, c == bass ? 80e-12 : 133e-12);      // the second valve seen from its grid: a gain of about 36 bare, 68 where the .1 holds its cathode
            // 0 plate, 1 cathode, 2 after the capacitor
            auto& m = last[c]; act (m, { 0, 1 }); ports (m, { { 0, 1, 0, 1, 0 } });
            m.cap (0, 2, c == bass ? 47e-9 : 500e-12); m.cap (0, -1, 12e-12); if (c == normal) m.cap (1, -1, 0.1e-6);
        }
        // 0 grid A, 1 the joint under the 820, 2 grid B, 3 cathodes, 4 / 5 plates A and B, 6 / 7 EL34 grids, 8 the 7.5 ohm tap, 9 / 10 inside the speaker, 11 the 4k7
        act (pw, { 0, 2, 3, 4, 5, 6, 7, 8 });
        ports (pw, { { 3, 2, 3, 2, 0 }, { 0, 2, 0, 2, 0 }, { 4, 2, 4, 2, 1 }, { 1, 2, 1, 2, 0 }, { 5, -1, 5, 0, 0 }, { 6, -1, 6, 0, 0 }, { 7, -1, 5, 6, 7 } });
        pw.port[6].gain = kTurns;
        { int i = 0; for (double x : { 40.0, 40.0, 40.0, 60.0, 60.0, 20.0, 20.0, 6.0 }) pw.reach[i++] = x; }
        pw.tolerance = 0.01;                                  // the last step is followed to first order
        pw.cap (2, 11, 0.1e-6); pw.cap (11, -1, 0.1e-6); pw.cap (4, 5, 100e-12); pw.cap (4, 6, 47e-9); pw.cap (5, 7, 47e-9);
        pw.cap (0, 4, 1.7e-12); pw.cap (2, 5, 1.7e-12); pw.cap (0, -1, 20e-12); pw.cap (4, -1, 12e-12); pw.cap (5, -1, 12e-12); pw.cap (6, -1, 30e-12); pw.cap (7, -1, 30e-12);
        pw.cap (8, -1, 0.5e-9 * 4.0 * kTurns * kTurns); pw.cap (10, -1, kCr);
        for (auto& c : pw.caps) c.trap = c.C < 1e-9;
    }

    void build()
    {
        for (int c = 0; c < 2; ++c)
        {
            buildPre (c);
            auto& m = last[c]; m.begin (h); m.res (0, -1, 220e3); m.res (1, -1, 2.2e3); m.res (2, -1, 470e3); m.build();
        }
        buildPower();
    }
    void buildPre (int c)
    {
        auto& n = pre[c]; const auto& p = cur.ch[c];
        const double v = mahaffay::aTaper (p.volume), t = std::clamp (p.treble, 0.0, 1.0), b = mahaffay::aTaper (p.bass);
        // the guitar as the grid sees it: 68k against the other 68k and the 1M. With the lead, BASS also hangs on to NORMAL,
        // and NORMAL gets its share through three 68k in a row
        if (cur.ch[0].on && cur.ch[1].on)
        {
            const double far = 1.0 / (1e-6 + 1.0 / 1.136e6);  // what hangs on the second jack
            if (c == bass) { const double load = 68e3 + far; gain[c] = load / (load + 68e3); rIn[c] = gain[c] * 68e3; }
            else { const double g = 1e6 / 1.136e6, r = 136e3 * g + 68e3; gain[c] = g * 1.068e6 / (1.068e6 + r); rIn[c] = r * 1.068e6 / (1.068e6 + r); }
        }
        else { gain[c] = 1.068 / 1.136; rIn[c] = 68e3 * gain[c]; }
        n.begin (h);
        n.res (0, -1, rIn[c]); n.res (1, -1, 220e3); n.res (2, -1, c == bass ? 2.2e3 : 1.5e3);
        n.res (3, 6, 100e3); n.res (4, 5, 100e3 * (1 - t)); n.res (5, 6, 100e3 * t); n.res (6, 7, 250e3 * b); n.res (7, -1, 8.2e3);
        n.res (5, 8, 1e6 * (1 - v)); n.res (8, -1, 1e6 * v);
        n.build();
    }
    // the speaker, 8 ohm: Re + (Le || Rle) + resonance at 74 Hz
    static constexpr double Re = 6.8, Le = 0.6e-3, Rle = 24.0, Rr = 26.0, kCr = 230e-6, Lr = 20e-3, kLm = 60e-3;
    void buildPower()
    {
        auto& n = pw; n.begin (h);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        n.res (0, -1, 470e3); n.res (0, -1, 470e3); n.res (0, 1, 1e6); n.res (2, 1, 1e6); n.res (3, 1, 820.0); n.res (1, 11, 6.8e3); n.res (11, -1, 4.7e3);
        n.res (4, -1, 82e3); n.res (5, -1, 100e3); n.res (6, -1, 220e3); n.res (7, -1, 220e3); con (11, 8, feedback * 1e-5); con (11, -1, (1.0 - feedback) * 1e-5);
        con (8, 9, 1.0 / Re); con (9, 10, 1.0 / Rle + 0.5 * h / Le); con (10, -1, 1.0 / Rr + h / Lr); con (8, -1, h / kLm);
        n.build();
    }

    // idle point: long steps first (every capacitor is implicit, so they are safe), then the real one
    void initial()
    {
        const double keep = h; s = State();
        for (int c = 0; c < 2; ++c) { pre[c].guess ({ 0, 160, 1.4, 0, 0, 0, 0, 0, 0 }); last[c].guess ({ 160, 1.4, 0 }); }
        pw.guess ({ 23, 24, 23, 25, 245, 240, -30, -30, 0, 0, 0, 10 });
        for (double step : { 1.0e-4, 2.0e-3, 1.0e-2 }) { h = step; build(); recharge(); for (int i = 0; i < 400; ++i) tick (0.0); }
        h = keep; build(); s.iLm = s.iLe = s.vLe = s.iLr = 0.0; recharge();
        for (int i = 0, n = (int) (0.06 * fs); i < n; ++i) tick (0.0);
        idle.s = s; idle.p = pw.get();
        for (int c = 0; c < 2; ++c) { idle.a[c] = pre[c].get(); idle.b[c] = last[c].get(); }
    }
    void recharge() { for (int c = 0; c < 2; ++c) { charge (pre[c]); charge (last[c]); } charge (pw); }

    inline double tick (double vin)
    {
        using madera::plate; using madera::valve; using madera::grid;
        for (int c = 0; c < 2; ++c)
        {
            const double C = s.C[c]; auto& n = pre[c]; auto& m = last[c];
            gate[c] += std::clamp (target (c) - gate[c], -gateStep, gateStep);
            // the first valve of a channel nobody uses costs nothing once it has gone quiet; the second one stays, it loads the mixer
            bool run = true;
            if (gate[c] != 0.0 || h > 5e-5) busy[c] = (int) (0.5 * fs);
            else if (busy[c] <= 0) run = false;
            else if (--busy[c] == 0) { rest (c); run = false; }
            if (run)
            {
                const double vk = m.v[1];
                n.start(); n.J[0] += gate[c] * gain[c] * vin / rIn[c]; n.J[1] += C / 220e3;
                n.solve ([&] (const double* u, auto& w) { valve (u, w, 0, 0, 1, 2); grid (u, w, 2, 3, vk); });
            }
            const double g = n.v[8];
            m.start(); m.J[0] += C / 220e3; m.J[2] += pw.v[0] / 470e3;
            m.solve ([&] (const double* u, auto& w) { plate (u, w, 0, 0, 1, g); });
        }

        auto& n = pw; const double A = s.A, B = s.B, vs = s.vs;
        n.start();
        n.J[0] += (last[0].v[2] + last[1].v[2]) / 470e3; n.J[4] += B / 82e3; n.J[5] += B / 100e3; n.J[6] += s.bias / 220e3; n.J[7] += s.bias / 220e3;
        const double le = s.iLe + 0.5 * h / Le * s.vLe;       // the voice coil's inductance, trapezoidal
        n.J[8] -= s.iLm; n.J[9] -= le; n.J[10] += le - s.iLr;
        agudo::Pent a {}, b {};
        n.solve ([&] (const double* u, auto& w)
        {
            // active: 0 grid A, 1 grid B, 2 cathodes, 3 / 4 plates, 5 / 6 EL34 grids, 7 the tap
            valve (u, w, 0, 0, 3, 2); valve (u, w, 2, 1, 4, 2); grid (u, w, 4, 5, 0.0); grid (u, w, 5, 6, 0.0);
            a = agudo::el34 (u[5], vs, A + kTurns * u[7]); b = agudo::el34 (u[6], vs, A - kTurns * u[7]);
            w.i[6] = a.ip - b.ip; w.q[6][0] = a.dg; w.q[6][1] = -b.dg; w.q[6][2] = kTurns * (a.dp + b.dp);
        });
        s.iLm += h / kLm * n.v[8]; s.iLr += h / Lr * n.v[10];
        { const double v = n.v[9] - n.v[10]; s.iLe = le + 0.5 * h / Le * v; s.vLe = v; }
        s.i1 = a.ip; s.i2 = b.ip; s.is = a.is + b.is;
        s.vs = std::max (1.0, vs - (vs - A + kScreen * s.is) / (1.0 + kScreen * (a.ds + b.ds)));       // one Newton step per sample keeps up with it

        // supply: rectifier, 32u -> choke, 32u -> 27k, 16u -> 27k, 16u twice
        const double iB = (A - B) / 27e3; double iC = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            const double i = (B - s.C[c]) / 27e3, q = (s.C[c] - pre[c].v[1] + s.C[c] - last[c].v[0]) / 220e3;
            iC += i; s.C[c] = (s.C[c] + h / 16e-6 * (i - q + s.C[c] * kC)) / (1.0 + h / 16e-6 * kC);
        }
        s.B += h / 16e-6 * (iB - iC - (B - n.v[4]) / 82e3 - (B - n.v[5]) / 100e3);
        s.R += h / 32e-6 * (std::max (0.0, (kRaw - s.R) / kRs) - s.iL);
        s.iL = std::max (0.0, (s.iL + h / kChoke * (s.R - A)) / (1.0 + h * kChokeR / kChoke));
        s.A += h / 32e-6 * (s.iL - a.ip - b.ip - s.is - iB);
        s.bias += h / 50e-6 * ((kBias - s.bias) / kBiasR + (n.v[6] + n.v[7] - 2.0 * s.bias) / 220e3);
        return n.v[8];
    }
    static constexpr double kC = 1.0 / 27e3 + 2.0 / 220e3;    // what the last capacitors look into, taken implicitly
    static constexpr double kRaw = 523.0;                     // the crest of 370 V

    double fs = 0.0, h = 1.0 / 96000.0;
    double gain[2] { 0.94, 0.94 }, rIn[2] { 63.9e3, 63.9e3 }, gate[2] {}, gateStep = 0.001;
    int busy[2] {};
    Params cur;
    Biquad leak;
};
} // namespace decade
