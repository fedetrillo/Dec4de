// SiberiaAmp.h - hybrid bass amp, 200 W into 4 ohm: one 6N2P-EV ahead of a transistor power amp. Whole circuit,
// from M. Semenov's drawings (cxem.net, 2012: preamp + power amp, and supply).
//
//   INPUT -> 1M, 36k -> VL1.1 (100k, 1k5 with 10u)
//   -> 4u7 -> four 100k log pots side by side, TREBLE, HI MID, LO MID, BASS. The wipers meet along a ladder:
//      bass - 36k - (10n from LO MID) - 62k - (2n2 from HI MID) - 82k - (510p from TREBLE) = output
//      Nothing is ever boosted: each knob lets its band through, and all four at zero is silence.
//   -> VOLUME 1M log, BRIGHT = 1n from its top to its wiper -> 22n
//   -> VL1.2, cathode follower with a bootstrapped leak, output from the 47k / 33k tap (x0.4) -> FX LOOP (closed here)
//   -> 10k into two green LEDs back to back (the overvoltage guard of the power amp) -> 470n, 36k
//   -> power amp: PNP pair, one VAS with bootstrap, MJE340 / 350, 2 + 2 x 2SC5200 / 2SA1943. Gain 1 + 36k / 470 = 77.6,
//      with 22u at the foot of the 470. No speaker protection, no current limit, no output transformer.
//   Supply: +/- 50 V, 6000u a side, unregulated; 220 V for the valve from a multiplier on the same winding
//
// The preamp is solved as one network. The power amp's loop has some 340 kHz of bandwidth (200 pF, 3.4 mA of tail), so
// inside its rails it is taken as exact, crossover included; what it does at the rails, and what its feedback capacitor
// makes of that, is followed sample by sample. The rails are charged by the mains: they sag, and carry its 100 Hz.
// Chosen here, not on the drawings: winding resistance (for the printed 200 W), LED curve, saturation voltages, and
// the impedance of the 15" speaker. The 6N2P-EV is fitted to its data sheet (250 V, -1.5 V: 2.3 mA, 2.1 mA/V, mu 97.5).
#pragma once
#include "FastTubes.h"
#include "SupremAmp.h"       // Net and the valves of the family

namespace decade
{
class SiberiaAmp
{
public:
    struct Params
    {
        double treble = 0.5, himid = 0.5, lomid = 0.5, bass = 0.5, volume = 0.5;    // knob travel 0..1
        bool bright = false;
        bool standby = false;      // the speaker is disconnected
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        wire();
        const Params keep = cur; cur = Params();
        initial();
        cur = keep;
        gateStep = h / 0.004;
        buildPreamp(); buildSpeaker(); reset();
    }
    void reset()
    {
        s = idle; pre.set (idlePre); recharge();
        gate = cur.standby ? 0.0 : 1.0;
    }
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (o.treble != p.treble || o.himid != p.himid || o.lomid != p.lomid || o.bass != p.bass || o.volume != p.volume || o.bright != p.bright) buildPreamp();
    }

    // volts at the jack -> volts across the speaker
    inline double process (double vin)
    {
        const double y = tick (vin);
        if (! std::isfinite (y) || ! std::isfinite (s.vp + s.vn + s.hv)) { reset(); return 0.0; }
        return y;
    }

    double supply() const { return s.hv; }                         // the valve's, volts
    double rails() const { return 0.5 * (s.vp + s.vn); }
    double guardVolts() const { return std::abs (pre.v[LED]); }    // across the two LEDs
    double ledCurrent() const { return std::abs (iLed); }

    struct Report { double hv, plate, cath, g2, k2, tap, eq, wiper, led, vp, vn, out; };
    Report report() const { return { s.hv, pre.v[P1], pre.v[K1], pre.v[G2], pre.v[K2], pre.v[TAP], pre.v[EQ], pre.v[WV], pre.v[LED], s.vp, s.vn, s.out }; }

    // 6N2P-EV, plate current and its partials
    static inline double tube (double vgk, double vpk, double& dg, double& dp)
    {
        static constexpr city::TubeModel t { 100.5, 1.4, 940.0, 620.0, 300.0 };
        dg = dp = 0.0;
        if (vpk <= 1.0e-6) return 0.0;
        const double is = 1.0 / std::sqrt (t.kvb + vpk * vpk), a = t.kp * (1.0 / t.mu + vgk * is);
        if (a < -30.0) return 0.0;
        double sig; const double L = fast::tables.softplus (a, sig), e = vpk * L * (1.0 / t.kp), pw = fast::tables.p40 (e), dIde = 2.0 * t.ex / t.kg1 * pw;
        dg = dIde * vpk * sig * is;
        dp = dIde * (L * (1.0 / t.kp) - sig * vgk * vpk * vpk * is * is * is);
        return 2.0 / t.kg1 * pw * e;
    }

private:
    enum Node { G1, K1, P1, BUS, WT, WH, WL, WB, EQ, LA, LB, WV, BR, G2, K2, JT, TAP, FX, LED, IN2, kNodes };
    suprem::Net<kNodes, 6, 18> pre;
    decltype (pre.get()) idlePre {};

    struct State
    {
        double hv = 210, vp = 50, vn = 50, phase = 0;      // valve supply after the 6k8; the rails; the mains, in turns
        double foot = 0;                                   // across the 22u of the feedback
        double iLe = 0, iLr = 0, vCr = 0, out = 0;         // the speaker
    } s, idle;

    // what a capacitor remembers of a resting circuit is its conductance times its voltage
    void recharge() { for (int c = 0; c < pre.nc; ++c) pre.capJ[c] = pre.caps[c].G * (pre.v[pre.caps[c].a] - (pre.caps[c].b >= 0 ? pre.v[pre.caps[c].b] : 0.0)); }

    void wire()
    {
        int i = 0; for (int x : { G1, K1, P1, G2, K2, LED }) pre.active[i++] = x;
        pre.nc = 0; pre.tolerance = 0.002; pre.iterations = 40; pre.step[5] = 2.0;
        pre.cap (K1, -1, 10e-6); pre.cap (P1, BUS, 4.7e-6);
        pre.cap (WT, EQ, 510e-12); pre.cap (WH, LA, 2.2e-9); pre.cap (WL, LB, 10e-9);
        pre.cap (BR, WV, 1e-9); pre.cap (WV, G2, 22e-9); pre.cap (TAP, FX, 4.7e-6); pre.cap (LED, IN2, 470e-9);
        pre.cap (P1, G1, 1.5e-12); pre.cap (G1, -1, 10e-12); pre.cap (G2, -1, 10e-12); pre.cap (P1, -1, 15e-12); pre.cap (EQ, -1, 20e-12);
    }
    void buildPreamp()
    {
        auto& n = pre; n.begin (h);
        n.res (G1, -1, 1e12); srcG = 1.0 / 36e3; n.M[G1][G1] += srcG;             // the bass, through the 36k (its own 1M is across the jack)
        n.res (K1, -1, 1.5e3); n.res (P1, -1, 100e3);
        auto pot = [&n] (int w, double k) { const double t = mahaffay::aTaper (k); n.res (BUS, w, 100e3 * (1 - t)); n.res (w, -1, 100e3 * t); };
        pot (WT, cur.treble); pot (WH, cur.himid); pot (WL, cur.lomid); pot (WB, cur.bass);
        n.res (EQ, LA, 82e3); n.res (LA, LB, 62e3); n.res (LB, WB, 36e3);
        const double v = mahaffay::aTaper (cur.volume);
        n.res (EQ, WV, 1e6 * (1 - v)); n.res (WV, -1, 1e6 * v); n.res (EQ, BR, cur.bright ? 50.0 : 1e10);
        n.res (G2, JT, 1e6); n.res (K2, JT, 1.5e3); n.res (JT, TAP, 47e3); n.res (TAP, -1, 33e3);
        n.res (FX, LED, 10e3); n.res (FX, -1, 1e7); n.res (IN2, -1, 36e3);
        n.build();
    }

    // 15", 4 ohm: Re + (Le || Rle) + cone resonance at 55 Hz
    static constexpr double Re = 3.3, Le = 0.8e-3, Rle = 14.0, Rr = 18.0, Lr = 10.4e-3, Cr = 805e-6;
    double spkG = 0.0, zLe = 0.0, zR = 0.0;
    void buildSpeaker() { zLe = 1.0 / (1.0 / Rle + h / Le); zR = 1.0 / (1.0 / Rr + h / Lr + Cr / h); spkG = 1.0 / (Re + zLe + zR); }

    // idle point: long steps first (every capacitor is implicit, so they are safe), then the real one
    void initial()
    {
        const double keep = h;
        s = State();
        pre.guess ({ 0, 1.3, 130, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 90, 91, 89, 37, 0, 0, 0 });
        settling = true;
        for (double step : { 1.0e-4, 5.0e-3, 5.0e-2 })
        {
            h = step; buildPreamp(); recharge();
            for (int i = 0; i < 300; ++i) preamp (0.0);
        }
        h = keep; buildPreamp(); recharge();
        for (int i = 0; i < 400; ++i) preamp (0.0);
        settling = false;
        idlePre = pre.get();
        buildSpeaker();
        for (int i = 0; i < (int) (0.5 * fs); ++i) powerAmp (0.0);      // the rails find their ripple
        s.phase = std::fmod (s.phase, 1.0);
        idle = s;
    }

    inline double preamp (double vin)
    {
        auto& n = pre; n.start();
        n.J[G1] += vin * srcG; n.J[P1] += s.hv / 100e3;
        double il = 0.0;
        n.solve ([&] (const double* u, double* i, double (&d)[6][6])
        {
            double gg, gp, dg;
            double I = tube (u[0] - u[1], u[2] - u[1], gg, gp), G = mahaffay::gridD (u[0] - u[1], dg);
            i[2] += I; d[2][2] += gp; d[2][0] += gg; d[2][1] -= gg + gp;
            i[0] += G; d[0][0] += dg; d[0][1] -= dg;
            i[1] -= I + G; d[1][2] -= gp; d[1][0] -= gg + dg; d[1][1] += gg + gp + dg;
            I = tube (u[3] - u[4], kHV - u[4], gg, gp); G = mahaffay::gridD (u[3] - u[4], dg);
            i[3] += G; d[3][3] += dg; d[3][4] -= dg;
            i[4] -= I + G; d[4][3] -= gg + dg; d[4][4] += gg + gp + dg;
            static constexpr double Is = 6.0e-20, vt = 0.05;              // green: 1.9 V at 2 mA
            const double x = u[5] / vt, c = std::clamp (x, -40.0, 40.0), e = std::exp (c), ei = 1.0 / e, g = Is * (e + ei);
            il = Is * (e - ei) + g * (x - c);
            i[5] += il; d[5][5] += g / vt;
        });
        iLed = il;
        s.hv += h * ((kHV - s.hv) / 6.8e3 - (s.hv - n.v[P1]) / 100e3) / 100e-6;
        return n.v[IN2];
    }

    inline double powerAmp (double v)
    {
        // the speaker as a conductance and a current
        const double e = -zLe * s.iLe, r = zR * (Cr / h * s.vCr - s.iLr);
        const double i0 = -(e + r) * spkG;
        gate = std::clamp (gate + (cur.standby ? -gateStep : gateStep), 0.0, 1.0);
        const double load = gate;
        // what the loop asks for, and how far the transistors can go
        const double want = v + kRf * (v - s.foot) / kRg;
        auto limit = [&] (double rail) { return (rail - kRe * i0 * load) / (1.0 + kRe * spkG * load); };
        const double hi = std::max (0.0, limit (s.vp - kTop)), lo = std::min (0.0, limit (-(s.vn - kBottom)));
        const double y = knee (want, lo, hi);
        s.foot += h / 22e-6 * (y - s.foot) / (kRf + kRg);

        const double i = i0 + y * spkG, vL = zLe * (i - s.iLe), vR = zR * i + r;
        s.iLe += h / Le * vL; s.iLr += h / Lr * vR; s.vCr = vR;
        s.out = y;

        // mains -> bridge -> 6000u a side
        s.phase += 50.0 * h; if (s.phase >= 1.0) s.phase -= 1.0;
        const double w = kPeak * std::abs (std::sin (6.283185307179586 * s.phase)), io = i * load;
        s.vp = std::max (0.0, s.vp + h / 6000e-6 * (std::max (0.0, (w - s.vp) / kWind) - kIdle - std::max (0.0, io)));
        s.vn = std::max (0.0, s.vn + h / 6000e-6 * (std::max (0.0, (w - s.vn) / kWind) - kIdle - std::max (0.0, -io)));
        return y * gate;
    }
    // straight until the last half volt under each limit
    static inline double knee (double x, double lo, double hi)
    {
        static constexpr double k = 0.5;
        auto top = [] (double d) { return d >= k ? 0.0 : d <= -k ? d : -(k - d) * (k - d) / (4.0 * k); };    // d = room left
        return x > 0.0 ? x + top (hi - x) : x - top (x - lo);
    }

    inline double tick (double vin) { return powerAmp (preamp (vin)); }

    static constexpr double kHV = 220.0;
    static constexpr double kRf = 36e3, kRg = 470.0;
    static constexpr double kRe = 0.15;                    // two 0.3 ohm side by side
    static constexpr double kTop = 1.6, kBottom = 1.9;     // driver and output Vbe over a saturated VAS or driver
    static constexpr double kPeak = 51.0, kWind = 1.00;    // of one half of the winding, diodes taken off
    static constexpr double kIdle = 0.07;
    double fs = 0.0, h = 1.0 / 96000.0, srcG = 1.0 / 36e3, gate = 1.0, gateStep = 0.002, iLed = 0.0;
    bool settling = false;
    Params cur;
};
} // namespace decade
