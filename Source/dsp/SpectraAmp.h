// SpectraAmp.h - SP3CTR4: an American 60 W head of 1967, one 12AX7, one 6AN8 and two KT88, whole circuit,
// from the factory schematic dated November 1, 1967.
//
//   jack 68k -> V1a 12AX7 (100k, 1k5 || 250u) -> 0.1u -> VOLUME 500k, 470p always across its upper half
//   V1b 12AX7 (100k, 1k5 unbypassed) -> 56k slope, TREBLE 250k (270p), BASS 1M (22n), CONTOUR 25k (22n)
//   V2a 6AN8 pentode (270k || 12p, screen 1M5 with 0.1u to the cathode) -> straight into
//   V2b 6AN8 triode, split load 47k / 47k -> 0.25u, 100k to -55 V, 1k -> 2 x KT88, screens on taps of the transformer
//   feedback: 16 ohm tap -> 1k || 750p -> the 47 ohm at the foot of V2a's cathode, plus 390p there from one screen tap
//   GZ34, 30u, choke, 20u (plates) -> 15k, 20u (V2b) -> 33k, 20u (V1, V2a)
//
// Everything from V2a's cathode to the speaker is one network solved at once per sample, the feedback included.
// Not on the drawing, chosen here: the transformer (4300 ohm plate to plate, screen taps at a third, as the Dynaco one
// for this pair of valves), its inductance, supply and choke resistance (set for the printed 500 and 480 V), speaker
// curve, valve input capacitances, pot tapers, guitar source 10k. The 6AN8 curves are fitted to the printed voltages.
#pragma once
#include "CommanderAmp.h"        // Loop, the network for a strong feedback loop
#include "FastTubes.h"

namespace decade
{
class SpectraAmp
{
public:
    struct Params
    {
        double volume = 0.5, treble = 0.5, bass = 0.5, contour = 0.5;     // travel 0..1
        bool standby = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (30000.0, 0.42 * fs), 0.6);
        wire();
        const Params keep = cur; cur = Params(); s = State();
        // long steps first: the large capacitors would take seconds
        const double real = h;
        in.guess ({ 0, 1.5, 180, 0, 0 }); tone.guess ({ 180, 1.5, 180, 0, 0, 0, 0, 0 });
        pw.guess ({ 0.75, 0.05, 35, 75, 340, 90, -55, -55, -55, -55, 0, 0, 0 });
        for (double step : { 1.0e-4, 1.0e-3, 1.0e-2 }) settle (step, 600);
        settle (real, (int) (0.03 * fs));
        idle = s; idleIn = in.get(); idleTone = tone.get(); idlePw = pw.get();
        cur = keep; buildInput(); buildTone();
        reset();
    }
    void reset()
    {
        s = idle; in.set (idleIn); tone.set (idleTone); pw.set (idlePw);
        charge (in); charge (tone); leak.reset();
    }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (o.volume != p.volume) buildInput();
        if (o.treble != p.treble || o.bass != p.bass || o.contour != p.contour) buildTone();
    }

    // guitar volts in -> speaker volts out, as across 8 ohm
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.A)) { reset(); return 0.0; }
        return leak.process (v * kTap8);
    }

    double supply() const { return s.A; }
    struct Report { double raw, A, B, C, v1ap, v1ak, v1bp, v1bk, v2k, v2s, v2p, v2bp, v2bk, g1, i1, i2, is, pentGrid, out16; };
    Report report() const
    {
        return { s.R, s.A, s.B, s.C, in.v[2], in.v[1], tone.v[0], tone.v[1], pw.v[0], pw.v[2], pw.v[3], pw.v[4], pw.v[5], pw.v[8], s.i1, s.i2, s.is, tone.v[4], pw.v[10] };
    }
    double feedback = 1.0;                                                    // for the tests

private:
    static constexpr double kTurns = 8.1968, kTap = 1.0 / 3.0;                // half primary : 16 ohm tap = sqrt (4300 / 16) / 2; screen taps
    static constexpr double kTap8 = 0.70710678;
    static constexpr double kBias = -55.0;
    static constexpr double kRaw = 527.0, kRrect = 160.0, kRchoke = 125.0, kLchoke = 1.5;

    struct State
    {
        double R = 500, A = 480, B = 410, C = 300, iCh = 0.15, i1 = 0.065, i2 = 0.065, is = 0.01;
        double iLm = 0, iLe = 0, iLr = 0, q390 = 0;
    } s, idle;

    suprem::Net<5, 4, 5> in;               // 0 V1a grid, 1 cathode, 2 plate, 3 VOLUME top, 4 V1b grid
    suprem::Net<8, 3, 5> tone;             // 0 V1b plate, 1 cathode, 2 after 56k, 3 TREBLE top, 4 V2a grid, 5 TREBLE foot, 6 BASS foot, 7 CONTOUR wiper
    // 0 V2a cathode, 1 feedback node, 2 screen, 3 V2a plate, 4 V2b plate, 5 V2b cathode, 6 / 7 behind the 0.25u, 8 / 9 KT88 grids,
    // 10 the 16 ohm tap, 11 / 12 inside the speaker
    commander::Loop<13, 8, 10> pw;
    decltype (in.get()) idleIn {};
    decltype (tone.get()) idleTone {};
    decltype (pw.get()) idlePw {};

    // at another step a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n)
    {
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }
    void settle (double step, int n)
    {
        h = step; buildInput(); buildTone(); buildPower(); charge (in); charge (tone); charge (pw); s.q390 = 0.0;
        for (int i = 0; i < n; ++i) tick (0.0);
    }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; };
        act (in, { 0, 1, 2, 4 }); in.iterations = 40; in.tolerance = 0.003;
        in.cap (2, 3, 0.1e-6); in.cap (3, 4, 470e-12); in.cap (1, -1, 250e-6); in.cap (0, 2, 1.7e-12); in.cap (4, -1, 60e-12);     // V1b's Miller capacitance
        act (tone, { 0, 1, 4 }); tone.iterations = 40; tone.tolerance = 0.003;
        tone.cap (0, 3, 270e-12); tone.cap (2, 5, 22e-9); tone.cap (2, 7, 22e-9); tone.cap (4, -1, 20e-12); tone.cap (0, -1, 10e-12);
        act (pw, { 0, 2, 3, 4, 5, 8, 9, 10 });
        { int i = 0; for (double x : { 1.0, 15.0, 25.0, 40.0, 25.0, 20.0, 20.0, 6.0 }) pw.reach[i++] = x; }
        pw.cap (2, 0, 0.1e-6); pw.cap (3, -1, 12e-12 + 7e-12); pw.cap (3, 4, 1.5e-12); pw.cap (4, 6, 0.25e-6); pw.cap (5, 7, 0.25e-6);
        pw.cap (8, -1, 40e-12); pw.cap (9, -1, 40e-12); pw.cap (10, 1, 750e-12); pw.cap (10, -1, 0.5e-9 * kTurns * kTurns); pw.cap (12, -1, kCr);
        pw.tolerance = 0.02;                             // the last step is followed to first order
        for (auto& c : pw.caps) c.trap = false;          // the loop likes the damping
    }
    // an American audio-taper pot is two straight carbon tracks: 15 % of its value at half travel
    static double audio (double k) { k = std::clamp (k, 0.0, 1.0); return k < 0.5 ? 0.3 * k : 0.15 + 1.7 * (k - 0.5); }
    void buildInput()
    {
        const double v = audio (cur.volume);
        in.begin (h);
        in.res (0, -1, 1e6); in.res (0, -1, 78e3); in.res (1, -1, 1.5e3); in.res (2, -1, 100e3);
        in.res (3, 4, 500e3 * (1 - v)); in.res (4, -1, 500e3 * v);
        in.build();
    }
    void buildTone()
    {
        const double t = std::clamp (cur.treble, 0.0, 1.0), b = audio (cur.bass), c = std::clamp (cur.contour, 0.0, 1.0);
        auto& n = tone; n.begin (h);
        n.res (0, -1, 100e3); n.res (1, -1, 1.5e3); n.res (0, 2, 56e3);
        n.res (3, 4, 250e3 * (1 - t)); n.res (4, 5, 250e3 * t); n.res (4, -1, 1e6);
        n.res (5, 6, 1e6 * b); n.res (6, 7, 25e3 * (1 - c)); n.res (7, -1, 25e3 * c);
        n.build();
    }
    // two 15" cones in a closed box, as seen from the 16 ohm tap: Re + (Le || Rle) + resonance at 55 Hz
    static constexpr double Re = 12.4, Le = 0.9e-3, Rle = 40.0, Rr = 60.0, kCr = 190e-6, Lr = 44e-3;
    static constexpr double kLm = 25.0 / (kTurns * kTurns);
    static constexpr double k390 = 390e-12, kTapV = kTap * kTurns;
    void buildPower()
    {
        auto& n = pw; n.begin (h);
        auto con = [&n] (int a, int b, double g) { n.M[a][a] += g; if (b >= 0) { n.M[b][b] += g; n.M[a][b] -= g; n.M[b][a] -= g; } };
        n.res (0, 1, 680.0); con (1, -1, 1.0 / 47.0); con (10, 1, feedback / 1e3); con (10, -1, 1.0 / 680.0);
        n.res (2, -1, 1.5e6); n.res (3, -1, 270e3); n.res (4, -1, 47e3); n.res (5, -1, 47e3);
        n.res (6, -1, 100e3); n.res (7, -1, 100e3); n.res (6, 8, 1e3); n.res (7, 9, 1e3);
        con (10, 11, 1.0 / Re); con (11, 12, 1.0 / Rle + h / Le); con (12, -1, 1.0 / Rr + h / Lr); con (10, -1, h / kLm);
        // the 390p hangs from a screen tap, which moves kTapV times the 16 ohm tap
        const double g = k390 / h * feedback;
        n.M[1][1] += g; n.M[1][10] -= g * kTapV; n.M[10][1] -= g * kTapV; n.M[10][10] += g * kTapV * kTapV;
        n.build();
    }

    // ---- valves
    struct Pent { double ip = 0, is = 0, pg = 0, ps = 0, pp = 0, sg = 0, ss = 0, sp = 0; };      // currents and their slopes with grid, screen, plate

    // Koren pentode; how much the screen takes grows as the plate falls: is = sat (kA + kB (pi / 2 - t))
    static inline Pent pentode (double vg, double vs, double vp, double mu, double kp, double kvb, double kg1, bool p15, double kA, double kB)
    {
        Pent r; if (vs < 1.0) return r;
        const double g = vg / vs, a = kp * (1.0 / mu + g);
        if (a < -30.0) return r;
        double sig; const double L = fast::tables.softplus (a, sig), e = vs * L / kp, pw = p15 ? std::sqrt (e) : fast::tables.p35 (e);
        const double sat = 2.0 / kg1 * pw * e, d = (p15 ? 3.0 : 2.7) / kg1 * pw, dg = d * sig, ds = d * (L / kp - sig * g);
        const double v = std::clamp (vp, 0.0, 5000.0), t = fast::tables.plate.at (std::min (v / (v + kvb), 0.999999) * 512.0), dt = vp > -3.0 ? kvb / (kvb * kvb + v * v) : 0.0;
        const double k = kA + kB * (1.5707963 - t);
        r.ip = sat * t; r.pg = dg * t; r.ps = ds * t; r.pp = sat * dt;
        r.is = sat * k; r.sg = dg * k; r.ss = ds * k; r.sp = -sat * kB * dt;
        return r;
    }
    static inline Pent kt88 (double vg, double vs, double vp) { return pentode (vg, vs, vp, 9.0, 32.0, 16.0, 960.0, false, 0.10, 0.45); }
    static inline Pent an8 (double vg, double vs, double vp)  { return pentode (vg, vs, vp, 39.0, 45.0, 10.0, 1060.0, true, 0.20, 0.9); }
    static inline double an8triode (double vgk, double vpk, double& dg, double& dp)
    {
        static constexpr double mu = 20.0, kp = 84.0, kvb = 300.0, kg1 = 1190.0;
        dg = dp = 0.0;
        if (vpk <= 1.0e-6) return 0.0;
        const double is = 1.0 / std::sqrt (kvb + vpk * vpk), a = kp * (1.0 / mu + vgk * is);
        if (a < -30.0) return 0.0;
        double sig; const double L = fast::tables.softplus (a, sig), e = vpk * L / kp, pw = fast::tables.p35 (e), d = 2.7 / kg1 * pw;
        dg = d * vpk * sig * is; dp = d * (L / kp - sig * vgk * vpk * vpk * is * is * is);
        return 2.0 / kg1 * pw * e;
    }

    inline double tick (double vin)
    {
        using suprem::grid; using mahaffay::gridD;
        const double k1b = tone.v[1], k2 = pw.v[0];
        in.start(); in.J[0] += vin / 78e3; in.J[2] += s.C / 100e3;
        in.solve ([&] (const double* u, double* i, double (&d)[4][4])
        {
            double gg, gp, dg;
            const double I = fast::triode (u[0] - u[1], u[2] - u[1], gg, gp), G = gridD (u[0] - u[1], dg);
            i[2] += I; d[2][2] += gp; d[2][0] += gg; d[2][1] -= gg + gp;
            i[0] += G; d[0][0] += dg; d[0][1] -= dg;
            i[1] -= I + G; d[1][2] -= gp; d[1][0] -= gg + dg; d[1][1] += gg + gp + dg;
            grid (u, i, d, 3, k1b);
        });

        const double g1b = in.v[4];
        tone.start(); tone.J[0] += s.C / 100e3;
        tone.solve ([&] (const double* u, double* i, double (&d)[3][3])
        {
            double gg, gp;
            const double I = fast::triode (g1b - u[1], u[0] - u[1], gg, gp);
            i[0] += I; d[0][0] += gp; d[0][1] -= gg + gp;
            i[1] -= I; d[1][0] -= gp; d[1][1] += gg + gp;
            grid (u, i, d, 2, k2);
        });

        auto& n = pw; const double g2 = tone.v[4], A = s.A;
        n.start();
        n.J[1] -= s.q390; n.J[10] += kTapV * s.q390;
        n.J[2] += s.C / 1.5e6; n.J[3] += s.C / 270e3; n.J[4] += s.B / 47e3;
        n.J[6] += kBias / 100e3; n.J[7] += kBias / 100e3;
        n.J[10] -= s.iLm; n.J[11] -= s.iLe; n.J[12] += s.iLe - s.iLr;
        Pent a, b;
        n.solve ([&] (const double* u, double* i, double (&d)[8][8])
        {
            // active: 0 V2a cathode, 1 screen, 2 V2a plate = V2b grid, 3 V2b plate, 4 V2b cathode, 5 / 6 KT88 grids, 7 the tap
            const Pent p = an8 (g2 - u[0], u[1] - u[0], u[2] - u[0]);
            const double pk = p.pg + p.ps + p.pp, sk = p.sg + p.ss + p.sp;
            i[2] += p.ip; d[2][2] += p.pp; d[2][1] += p.ps; d[2][0] -= pk;
            i[1] += p.is; d[1][2] += p.sp; d[1][1] += p.ss; d[1][0] -= sk;
            i[0] -= p.ip + p.is; d[0][2] -= p.pp + p.sp; d[0][1] -= p.ps + p.ss; d[0][0] += pk + sk;
            double gg, gp, dg;
            const double I = an8triode (u[2] - u[4], u[3] - u[4], gg, gp), G = gridD (u[2] - u[4], dg);
            i[3] += I; d[3][3] += gp; d[3][2] += gg; d[3][4] -= gg + gp;
            i[2] += G; d[2][2] += dg; d[2][4] -= dg;
            i[4] -= I + G; d[4][3] -= gp; d[4][2] -= gg + dg; d[4][4] += gg + gp + dg;
            i[5] += gridD (u[5], dg); d[5][5] += dg;
            i[6] += gridD (u[6], dg); d[6][6] += dg;
            // each valve pulls on its plate and, a third of the way in, on its screen tap
            const double x = kTurns * u[7], y = kTapV * u[7];
            a = kt88 (u[5], A - y, A - x); b = kt88 (u[6], A + y, A + x);
            i[7] -= kTurns * (a.ip - b.ip) + kTapV * (a.is - b.is);
            d[7][5] -= kTurns * a.pg + kTapV * a.sg; d[7][6] += kTurns * b.pg + kTapV * b.sg;
            d[7][7] += kTurns * (kTurns * (a.pp + b.pp) + kTapV * (a.ps + b.ps)) + kTapV * (kTurns * (a.sp + b.sp) + kTapV * (a.ss + b.ss));
        });
        s.q390 = k390 / h * feedback * (kTapV * n.v[10] - n.v[1]);
        s.iLm += h / kLm * n.v[10]; s.iLe += h / Le * (n.v[11] - n.v[12]); s.iLr += h / Lr * n.v[12];
        s.i1 = a.ip; s.i2 = b.ip; s.is = a.is + b.is;

        // GZ34 -> 30u -> choke -> 20u (A) -> 15k -> 20u (B) -> 33k -> 20u (C). STANDBY opens the rectifier's output
        const double iRect = cur.standby ? 0.0 : std::max (0.0, (kRaw - s.R) / kRrect), iAB = (s.A - s.B) / 15e3, iBC = (s.B - s.C) / 33e3;
        const double iC = (2.0 * s.C - in.v[2] - tone.v[0]) / 100e3 + (s.C - n.v[3]) / 270e3 + (s.C - n.v[2]) / 1.5e6;
        const double load = s.i1 + s.i2 + s.is + iAB;
        if (h > 5.0e-5)      // settling with long steps: the supply goes straight to where it is heading
        {
            const double k = 0.05;
            s.iCh += k * (load - s.iCh); s.R += k * (kRaw - kRrect * s.iCh - s.R); s.A += k * (s.R - kRchoke * s.iCh - s.A);
            s.B += k * (s.A - 15e3 * ((s.B - n.v[4]) / 47e3 + iBC) - s.B); s.C += k * (s.B - 33e3 * iC - s.C);
            return n.v[10];
        }
        s.R += h / 30e-6 * (iRect - s.iCh);
        s.iCh = std::max (0.0, s.iCh + h / kLchoke * (s.R - s.A - kRchoke * s.iCh));
        s.A += h / 20e-6 * (s.iCh - load);
        s.B += h / 20e-6 * (iAB - (s.B - n.v[4]) / 47e3 - iBC);
        s.C += h / 20e-6 * (iBC - iC);
        return n.v[10];
    }

    double fs = 0.0, h = 1.0 / 96000.0;
    Params cur;
    Biquad leak;
};

// Its cabinet: two fifteens with a wide aluminium dome (the original left the factory with JBL D130F), close-miked.
// Fuller lows and more top than the other fifteen here: the dome carries it to about 5 kHz.
class SpectraSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 45.0, 0.8);
        f[1].setPeak (fs, 95.0, 0.8, 4.0);         // two big cones in one box
        f[2].setPeak (fs, 260.0, 0.8, 2.0);
        f[3].setPeak (fs, 1300.0, 0.9, 1.5);
        f[4].setPeak (fs, 2700.0, 1.6, 2.5);       // the dome
        f[5].setLowPass (fs, 4600.0, 0.75);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};
} // namespace decade
