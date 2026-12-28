// SinmarcAmp.h - Sinmarc B 2160 C (Barcelona), whole circuit, from the maker's drawing.
// A 75 W bass head on two EL34 with two channels, one voiced for double bass and one for bass guitar.
//
//   Both channels: two jacks, 68k each (jack 1 full level, jack 2 half) -> 1M -> 12AX7 -> TMB stack (250k log
//   TREBLE and BASS, a fixed resistor for the mids) -> VOLUME 1M log -> 12AX7
//   CONTRABAJO     1k5 cathodes, 10n across the first plate load, 470p / .1 / .1 / 2k7, then 470k || 1n into
//                  .22 + 4k7 (lows and highs over a deep hole at 200 Hz) -> a third 12AX7, 3n3 across its load
//   GUITARRA BAJA  1k cathodes, 270p / .1 / .047 / 6k8, 120p over VOLUME, no third stage
//   220k + 220k -> 1n -> long-tailed pair (820 / 6k8 / 4k7) -> .1, 220k, 22k -> 2 x EL34, 15 ohm shared by the
//   cathodes, 1k5 shared by the screens; 82k || 120p from the 16 ohm tap back into the tail
//   Silicon bridge, 100u, choke; 545 / 540 / 430 / 390 / 325 V
//
// One channel has three stages and the other two, so at the mixer they are upside down to each other, as on the
// real amp. `flip` turns the second one round.
// The drawing says 1000K for the first plate load and the slope resistor of CONTRABAJO; the printed 215 V and
// 1.75 V only add up with 100K, as in the other channel, so that is what is here.
// The pair, both EL34, the transformer and the speaker are solved as one network, feedback included; what comes
// before is solved stage by stage. Chosen here, not on the drawing: the transformer (ratio from the printed 24.5 V
// at 8 ohm), the speaker load, stray capacitances and the 30 mA the EL34 idle at (the drawing has a trimmer).
#pragma once
#include "FastTubes.h"
#include "SupremAmp.h"       // Net and the valves of the family

namespace decade
{
class SinmarcAmp
{
public:
    struct Params
    {
        struct Channel { double volume = 0.5, bass = 0.5, treble = 0.5; bool on = false, low = false; } ch[2];     // 0 contrabajo, 1 guitarra baja; low: jack 2
        bool flip = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (30000.0, 0.42 * fs), 0.6);
        gateStep = h / 0.01;
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep;
        build(); reset();
    }
    void reset()
    {
        s = idle.s; for (int c = 0; c < 2; ++c) rest (c);
        pw.set (idle.f); charge (pw); leak.reset();
        for (int c = 0; c < 2; ++c) { gate[c] = target (c); busy[c] = 0; }
    }
    void setParams (const Params& p)
    {
        const Params old = cur;
        cur = p;
        if (fs <= 0.0) return;
        for (int c = 0; c < 2; ++c)
        {
            const auto &a = old.ch[c], &b = cur.ch[c];
            if (a.volume != b.volume || a.bass != b.bass || a.treble != b.treble) buildInput (c);
        }
    }

    // volts at the jack -> volts across an 8 ohm speaker
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.A)) { reset(); return 0.0; }
        return leak.process (v * kTap8);
    }

    double supply() const { return s.A; }

    struct Report { double A, B, C, D, E, v1p, v1k, v2p, v2k, v3p, v3k, g1p, g1k, g2p, g2k, piA, piB, piK, joint, i1, i2, bias, out16; };
    Report report() const
    {
        return { s.A, s.B, s.C, s.D, s.E, in[0].v[0], in[0].v[1], mid.v[0], mid.v[1], last[0].v[0], last[0].v[1], in[1].v[0], in[1].v[1], last[1].v[0], last[1].v[1],
                 pw.v[2], pw.v[6], pw.v[4], pw.v[3], s.i1, s.i2, s.bias, pw.v[12] };
    }

private:
    static constexpr double kTurns = 9.0, kTap8 = 0.70710678;       // half primary : 16 ohm tap; 8 ohm tap : 16 ohm tap
    static constexpr double kIdle = 0.030;

    struct State
    {
        double A = 545, B = 540, C = 430, D = 390, E = 325, iCh = 0.02, i1 = kIdle, i2 = kIdle, is = 0.008, bias = -46;
        double bleedB = 0, bleedC = 0, bleedD = 0, bleedE = 0;
        double iLm = 0, iLe = 0, iLr = 0;
    } s;

    suprem::Net<9, 4, 9> in[2];       // first valve, tone stack, VOLUME
    suprem::Net<5, 3, 6> mid;         // CONTRABAJO: second valve and the network after it
    suprem::Net<2, 2, 2> last[2];     // the valve that drives the mixer
    suprem::Net<16, 8, 15> pw;        // mixer, phase splitter, EL34, transformer, speaker

    struct Snapshot { State s; decltype (in[0].get()) a[2]; decltype (mid.get()) b; decltype (last[0].get()) c[2]; decltype (pw.get()) f; } idle {};

    // the snapshot keeps voltages; at rest a capacitor's memory is just its conductance times its voltage
    template <typename N> static void charge (N& n)
    {
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }
    void rest (int c)
    {
        in[c].set (idle.a[c]); charge (in[c]); last[c].set (idle.c[c]); charge (last[c]);
        if (c == 0) { mid.set (idle.b); charge (mid); }
    }
    void recharge() { for (auto& n : in) charge (n); charge (mid); for (auto& n : last) charge (n); charge (pw); }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; n.tolerance = 0.005; };
        // 0 plate, 1 cathode, 2 after the slope resistor, 3 TREBLE top, 4 its wiper = VOLUME top, 5 TREBLE foot = BASS top,
        // 6 BASS foot, 7 next grid, 8 grid
        for (int c = 0; c < 2; ++c)
        {
            auto& n = in[c]; act (n, { 8, 0, 1, 7 });
            n.cap (0, 8, 1.7e-12); n.cap (1, -1, 25e-6); n.cap (0, 3, c == 0 ? 470e-12 : 270e-12); n.cap (2, 5, 0.1e-6); n.cap (2, 6, c == 0 ? 0.1e-6 : 0.047e-6);
            n.cap (7, -1, 110e-12); n.cap (8, -1, 20e-12);                              // the next valve's Miller capacitance
            if (c == 0) n.cap (0, -1, 0.01e-6); else n.cap (4, 7, 120e-12);
        }
        // 0 plate, 1 cathode, 2 after 470k, 3 top of the 4k7, 4 next grid
        act (mid, { 0, 1, 4 });
        mid.cap (0, 2, 1e-9); mid.cap (2, 3, 0.22e-6); mid.cap (2, 4, 0.047e-6); mid.cap (1, -1, 25e-6); mid.cap (4, -1, 110e-12); mid.cap (0, -1, 15e-12);
        for (int c = 0; c < 2; ++c) { act (last[c], { 0, 1 }); last[c].cap (0, -1, c == 0 ? 3.3e-9 : 20e-12); last[c].cap (1, -1, 25e-6); }
        // 0 mixer, 1 grid A, 2 plate A, 3 joint under the 820, 4 cathodes, 5 grid B, 6 plate B, 7 top of the 4k7 (feedback),
        // 8 / 9 after the .1, 10 / 11 EL34 grids, 12 the 16 ohm tap, 13 / 14 inside the speaker, 15 top of the 22k
        act (pw, { 1, 2, 4, 5, 6, 10, 11, 12 });
        pw.cap (0, 1, 1e-9); pw.cap (7, 5, 0.1e-6); pw.cap (7, 12, 120e-12); pw.cap (7, 15, 0.1e-6); pw.cap (2, 8, 0.1e-6); pw.cap (6, 9, 0.1e-6);
        pw.cap (1, 2, 1.7e-12); pw.cap (5, 6, 1.7e-12); pw.cap (2, -1, 10e-12); pw.cap (6, -1, 10e-12); pw.cap (10, -1, 40e-12); pw.cap (11, -1, 40e-12);
        pw.cap (12, -1, 2.0e-9 * kTurns * kTurns); pw.cap (14, -1, kCr); pw.cap (0, -1, 100e-12);
        for (auto& x : pw.step) x = 25.0;
        pw.step[7] = 6.0; pw.iterations = 60; pw.tolerance = 0.02;
        for (auto& c : pw.caps) c.trap = false;          // the loop likes the damping
    }

    void buildInput (int c)
    {
        auto& n = in[c]; const auto& p = cur.ch[c];
        const double t = mahaffay::aTaper (p.treble), b = mahaffay::aTaper (p.bass), v = mahaffay::aTaper (p.volume);
        n.begin (h);
        n.res (8, -1, 34e3); n.res (8, -1, 1e6);
        n.res (0, -1, 100e3); n.res (1, -1, c == 0 ? 1.5e3 : 1e3); n.res (0, 2, 100e3);
        n.res (3, 4, 250e3 * (1 - t)); n.res (4, 5, 250e3 * t); n.res (5, 6, 250e3 * b); n.res (6, -1, c == 0 ? 2.7e3 : 6.8e3);
        n.res (4, 7, 1e6 * (1 - v)); n.res (7, -1, 1e6 * v);
        n.build();
    }
    // speaker as seen from the 16 ohm tap: Re + (Le || Rle) + cone resonance (50 Hz)
    static constexpr double Re = 12.8, Le = 1.2e-3, Rle = 48.0, Rr = 52.0, kCr = 200e-6, Lr = 50e-3;
    static constexpr double kLm = 16.0 / (kTurns * kTurns);
    void build()
    {
        for (int c = 0; c < 2; ++c)
        {
            buildInput (c);
            auto& n = last[c]; n.begin (h); n.res (0, -1, 100e3); n.res (0, -1, 220e3); n.res (1, -1, 1e3); n.build();
        }
        mid.begin (h); mid.res (0, -1, 100e3); mid.res (1, -1, 1.5e3); mid.res (0, 2, 470e3); mid.res (4, 3, 1e6); mid.res (3, -1, 4.7e3); mid.build();
        auto& n = pw; n.begin (h);
        n.res (0, -1, 110e3); n.res (1, 3, 1e6); n.res (5, 3, 1e6); n.res (4, 3, 820.0); n.res (3, 7, 6.8e3); n.res (7, -1, 4.7e3);
        n.res (15, -1, 22e3); n.res (7, 12, 82e3); n.res (2, -1, 82e3); n.res (6, -1, 100e3);
        n.res (8, -1, 220e3); n.res (9, -1, 220e3); n.res (8, 10, 22e3); n.res (9, 11, 22e3);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        con (12, 13, 1.0 / Re); con (13, 14, 1.0 / Rle + h / Le); con (14, -1, 1.0 / Rr + h / Lr); con (12, -1, h / kLm);
        n.build();
    }

    // idle point: long steps first (every capacitor is implicit, so they are safe), bias trimmed, then the real step
    void initial()
    {
        const double keep = h;
        s = State();
        in[0].guess ({ 215, 1.75, 215, 0, 0, 0, 0, 0, 0 }); in[1].guess ({ 230, 1.7, 230, 0, 0, 0, 0, 0, 0 });
        mid.guess ({ 215, 1.75, 215, 0, 0 }); for (auto& n : last) n.guess ({ 230, 1.7 });
        pw.guess ({ 230, 31.7, 320, 31.7, 34, 31.7, 310, 13, -46, -46, -46, -46, 0, 0, 0, 0 });
        settling = true;
        for (double step : { 1.0e-4, 2.0e-3, 2.0e-2 })
        {
            h = step; build(); recharge();
            for (int i = 0; i < 300; ++i) tick (0.0);
        }
        h = keep; build(); recharge();
        for (int i = 0; i < 400; ++i) tick (0.0);
        settling = false;
        idle = { s, { in[0].get(), in[1].get() }, mid.get(), { last[0].get(), last[1].get() }, pw.get() };
    }

    // EL34 (Koren, as in SupremAmp.h), plate and screen current with the derivatives of the plate current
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
    // a triode whose grid is known from the stage before
    template <int A> static inline void triode (const double* u, double* i, double (&d)[A][A], int p, int k, double vg)
    {
        double gg, gp; const double I = fast::triode (vg - u[k], u[p] - u[k], gg, gp);
        i[p] += I; d[p][p] += gp; d[p][k] -= gg + gp;
        i[k] -= I; d[k][p] -= gp; d[k][k] += gg + gp;
    }
    // a triode between three active nodes, grid current included
    template <int A> static inline void valve (const double* u, double* i, double (&d)[A][A], int g, int p, int k)
    {
        double gg, gp, dg;
        const double I = fast::triode (u[g] - u[k], u[p] - u[k], gg, gp), G = mahaffay::gridD (u[g] - u[k], dg);
        i[p] += I; d[p][p] += gp; d[p][g] += gg; d[p][k] -= gg + gp;
        i[g] += G; d[g][g] += dg; d[g][k] -= dg;
        i[k] -= I + G; d[k][p] -= gp; d[k][g] -= gg + dg; d[k][k] += gg + gp + dg;
    }

    double target (int c) const { return ! cur.ch[c].on ? 0.0 : (cur.ch[c].low ? 0.5 : 1.0) * (c == 1 && cur.flip ? -1.0 : 1.0); }

    inline double tick (double vin)
    {
        using suprem::grid;
        for (int c = 0; c < 2; ++c)
        {
            gate[c] += std::clamp (target (c) - gate[c], -gateStep, gateStep);
            if (! cur.ch[c].on && gate[c] == 0.0 && ! settling) { if (busy[c] <= 0) continue; if (--busy[c] == 0) { rest (c); continue; } }    // a channel nobody uses costs nothing
            else busy[c] = (int) (0.5 * fs);
            const double hv = c == 0 ? s.E : s.D;
            auto& n = in[c]; const double vkNext = c == 0 ? mid.v[1] : last[1].v[1];
            n.start(); n.J[8] += gate[c] * vin / 34e3; n.J[0] += hv / 100e3;
            n.solve ([&] (const double* u, double* i, double (&d)[4][4]) { valve (u, i, d, 0, 1, 2); grid (u, i, d, 3, vkNext); });
            double g = n.u[3];
            if (c == 0)
            {
                const double vk3 = last[0].v[1], g2 = g;
                mid.start(); mid.J[0] += hv / 100e3;
                mid.solve ([&] (const double* u, double* i, double (&d)[3][3]) { SinmarcAmp::triode (u, i, d, 0, 1, g2); grid (u, i, d, 2, vk3); });
                g = mid.u[2];
            }
            auto& l = last[c]; l.start(); l.J[0] += s.D / 100e3 + pw.v[0] / 220e3;
            l.solve ([&] (const double* u, double* i, double (&d)[2][2]) { SinmarcAmp::triode (u, i, d, 0, 1, g); });
        }

        auto& n = pw; n.start();
        n.J[0] += (last[0].v[0] + last[1].v[0]) / 220e3; n.J[2] += s.C / 82e3; n.J[6] += s.C / 100e3;
        n.J[8] += s.bias / 220e3; n.J[9] += s.bias / 220e3;
        n.J[12] -= s.iLm; n.J[13] -= s.iLe; n.J[14] += s.iLe - s.iLr;
        const double vk = 15.0 * (s.i1 + s.i2 + s.is), vs = s.B - 1500.0 * s.is - vk, A = s.A - vk;       // shared resistors, from the sample before
        Pent a {}, b {};
        n.solve ([&] (const double* u, double* i, double (&d)[8][8])
        {
            valve (u, i, d, 0, 1, 2); valve (u, i, d, 3, 4, 2);
            grid (u, i, d, 5, vk); grid (u, i, d, 6, vk);
            a = el34 (u[6] - vk, vs, A - kTurns * u[7]); b = el34 (u[5] - vk, vs, A + kTurns * u[7]);
            i[7] -= kTurns * (a.ip - b.ip);
            d[7][6] -= kTurns * a.dg; d[7][5] += kTurns * b.dg; d[7][7] += kTurns * kTurns * (a.dp + b.dp);
        });
        s.iLm += h / kLm * n.v[12]; s.iLe += h / Le * (n.v[13] - n.v[14]); s.iLr += h / Lr * n.v[14];
        s.i1 = a.ip; s.i2 = b.ip; s.is += 0.5 * (a.is + b.is - s.is);

        // supply: bridge -> 100u (plates) -> choke -> 25u (screens) -> 10k -> 16u (splitter) -> 4k7 -> 16u -> 27k -> 16u
        const double iBC = (s.B - s.C) / 10e3, iCD = (s.C - s.D) / 4.7e3, iDE = (s.D - s.E) / 27e3;
        const double iC = (s.C - n.v[2]) / 82e3 + (s.C - n.v[6]) / 100e3, iE = (2.0 * s.E - in[0].v[0] - mid.v[0]) / 100e3;
        const double iD = (3.0 * s.D - last[0].v[0] - last[1].v[0] - in[1].v[0]) / 100e3;
        if (settling)       // hold the printed voltages, note what the rest must draw, and turn the bias trimmer
        {
            s.bleedC = iBC - iCD - iC; s.bleedD = iCD - iDE - iD; s.bleedE = iDE - iE; s.iCh = 5.0 / kChoke; s.bleedB = s.iCh - iBC - s.is;
            s.bias += std::clamp (20.0 * (kIdle - 0.5 * (a.ip + b.ip)), -0.05, 0.05);
            rawV = 545.0 + kRect * (a.ip + b.ip + s.iCh);
            return n.v[12];
        }
        const double iRect = std::max (0.0, (rawV - s.A) / kRect);
        s.A += h / 100e-6 * (iRect - a.ip - b.ip - s.iCh);
        s.iCh = std::max (0.0, s.iCh + h / 4.0 * (s.A - s.B - kChoke * s.iCh));
        s.B += h / 25e-6 * (s.iCh - iBC - s.is - s.bleedB * s.B / 540.0);
        s.C += h / 16e-6 * (iBC - iCD - iC - s.bleedC * s.C / 430.0);
        s.D += h / 16e-6 * (iCD - iDE - iD - s.bleedD * s.D / 390.0);
        s.E += h / 16e-6 * (iDE - iE - s.bleedE * s.E / 325.0);
        return n.v[12];
    }

    static constexpr double kRect = 170.0, kChoke = 200.0;       // bridge and windings, and the short time it conducts
    double fs = 0.0, h = 1.0 / 96000.0, rawV = 565.0;
    bool settling = false;
    double gate[2] {}, gateStep = 0.001;
    int busy[2] {};
    Params cur;
    Biquad leak;
};
} // namespace decade
