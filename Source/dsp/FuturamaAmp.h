// FuturamaAmp.h - B4SS1ST: a small British valve head for bass of 1963-64, whole circuit, from its factory drawing
// (D74, "Bassist Minor"): one ECC83, one EL84 in class A, an EZ80, two volumes, one tone knob, no negative feedback.
//
//   INPUT 1, 2   each into its own VOLUME 1M; the two wipers meet at V1a's grid through 47k each.
//                The jacks short to ground when empty, so the volume of the empty input still loads the other one
//   V1a  ECC83   100k plate, 4k7 || 25u cathode; 10n into 470k
//   V1b  ECC83   the same; from its plate TONE, 10n and a 100k rheostat to ground; 50n into 330k
//   V2   EL84    135 ohm || 25u cathode, screen straight on the supply, single-ended transformer to 15 ohm
//   SUPPLY       250-0-250 V, EZ80 -> 32u -> 1k -> 32u (EL84) -> 47k -> 32u (ECC83)
//
// Each half of the ECC83 is solved per sample with the network around it (suprem::Net), grid current included: hit hard,
// the 10n and 50n charge up and the amp gulps and recovers. The EL84 is solved against the transformer and the speaker's
// impedance; with no feedback anywhere, both are part of the sound. The supply is averaged: it sags, but adds no hum.
//
// Not on the drawing, chosen here: the transformer (5200 : 15 ohm, 14 H, 380 ohm of copper, 1.2n across it, a core that starts to
// saturate below 60 Hz at full power), the screened grid lead (100p), the EZ80 and mains winding's drop, the law of the pots
// (VOLUME logarithmic, TONE linear and brighter clockwise, away from its mains switch), and the speaker's load curve.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"       // the ECC83 from tables
#include "SupremAmp.h"       // Net, grid

namespace decade
{
class FuturamaAmp
{
public:
    enum Input { input1 = 0, input2, both };
    struct Params
    {
        double volume1 = 0.5, volume2 = 0.5, tone = 0.5;     // knob travel 0..1
        int input = input1;                                  // both: one lead into the two jacks
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (16000.0, 0.4 * fs), 0.6);     // leakage inductance and winding capacitance
        wire();
        const Params keep = cur; cur = Params();
        buildInput(); buildTone(); initial(); settle();
        idle = { s, in.get(), mid.get() };
        cur = keep; buildInput(); buildTone();
        reset();
    }
    void reset() { s = idle.s; in.set (idle.a); mid.set (idle.b); charge (in); charge (mid); leak.reset(); }

    void setParams (const Params& p)
    {
        const Params old = cur; cur = p;
        if (fs <= 0.0) return;
        if (old.volume1 != p.volume1 || old.volume2 != p.volume2 || old.input != p.input) buildInput();
        if (old.tone != p.tone) buildTone();
    }

    // volts at the jack -> volts across the 15 ohm speaker
    inline double process (double vin)
    {
        const double v = tick (vin);
        if (! std::isfinite (v) || ! std::isfinite (s.D)) { reset(); return 0.0; }
        return leak.process (v);
    }

    struct Report { double D, S, P, v1p, v1k, v2g, v2p, v2k, g, k, ip, is, plate; };
    Report report() const { return { s.D, s.S, s.P, in.v[3], s.vk1, in.v[4], mid.v[0], s.vk2, mid.v[2], s.vk, s.ip, s.is, s.S - kRdc * s.ip - s.e }; }
    double supply() const { return s.S; }
    double idleSupply() const { return idle.s.S; }

private:
    static constexpr double kRa = 5200.0, kSpk = 15.0, kLp = 14.0, kRdc = 380.0, kFluxSat = 1.5, kCw = 1.2e-9;
    static constexpr double kRk = 135.0, kCk = 25e-6, kC = 32e-6;

    struct State
    {
        double D = 312.22, S = 257.54, P = 223.54, vk1 = 1.70, vk2 = 1.70, vk = 7.285, ip = 0.0484, is = 0.0055, e = 0, flux = 0.68;
        double iLe = 0, vRes = 0, iLr = 0;               // speaker, seen from the primary
    } s;
    suprem::Net<5, 3, 5> in;      // 0 wiper 1, 1 wiper 2, 2 V1a's grid, 3 its plate, 4 V1b's grid
    suprem::Net<3, 2, 4> mid;     // 0 V1b's plate, 1 joint of TONE, 2 the EL84's grid
    struct Snapshot { State s; decltype (in.get()) a; decltype (mid.get()) b; } idle {};

    // at rest a capacitor's memory is its conductance times its voltage
    template <typename N> static void charge (N& n)
    {
        for (int c = 0; c < n.nc; ++c) n.capJ[c] = n.caps[c].G * (n.v[n.caps[c].a] - (n.caps[c].b >= 0 ? n.v[n.caps[c].b] : 0.0));
    }

    void wire()
    {
        in.nc = mid.nc = 0; in.tolerance = mid.tolerance = 0.003;
        in.active[0] = 2; in.active[1] = 3; in.active[2] = 4;
        in.cap (3, 2, 1.7e-12); in.cap (2, -1, 100e-12); in.cap (3, 4, 10e-9); in.cap (3, -1, 15e-12);
        in.cap (4, -1, 100e-12);                                            // V1b's Miller capacitance
        mid.active[0] = 0; mid.active[1] = 2;
        mid.cap (0, 1, 10e-9); mid.cap (0, 2, 50e-9); mid.cap (0, -1, 15e-12); mid.cap (2, -1, 25e-12);
    }
    // the guitar (10k) feeds the top of the pots that are plugged in; the others are shorted by their jack
    void buildInput()
    {
        const bool p1 = cur.input != input2, p2 = cur.input != input1;
        const double top = p1 && p2 ? 20e3 : 10e3;           // both share one source: exact while the two knobs load it alike
        in.begin (h);
        Gin[0] = Gin[1] = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            const double x = mahaffay::aTaper (k == 0 ? cur.volume1 : cur.volume2);
            const bool on = k == 0 ? p1 : p2;
            const double upper = std::max (50.0, 1e6 * (1.0 - x) + (on ? top : 0.0));
            in.res (k, -1, upper); in.res (k, -1, 1e6 * x); in.res (k, 2, 47e3);
            if (on) Gin[k] = 1.0 / upper;
        }
        in.res (2, -1, 50e6); in.res (3, -1, 100e3); in.res (4, -1, 470e3);
        in.build();
    }
    void buildTone()
    {
        mid.begin (h);
        mid.res (0, -1, 100e3); mid.res (1, -1, 100e3 * std::clamp (cur.tone, 0.0, 1.0)); mid.res (2, -1, 330e3);
        mid.build();
    }

    // EL84 (Koren), set for the data sheet's point: 250 V, 250 V, -7.3 V: 48 mA, 5.5 mA, 11.3 mA/V
    struct EL84
    {
        double sat = 0, base = 0;
        EL84 (double vg, double vs)
        {
            static constexpr double mu = 19.0, ex = 1.35, kg1 = 665.0, kg2 = 3300.0, kp = 200.0;
            if (vs < 1.0) return;
            const double a = kp * (1.0 / mu + vg / vs), L = a > 30.0 ? a : a < -30.0 ? 0.0 : std::log1p (std::exp (a));
            if (L > 0.0) sat = 2.0 * std::pow (vs / kp * L, ex) / kg1;
            const double es = vs / mu + vg;
            base = es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0;
        }
        static constexpr double kvb = 24.0;
        double plate (double v, double& d) const
        {
            const double p = v > 0.0 ? v : 0.0;
            d = v > -3.0 ? sat * kvb / (kvb * kvb + p * p) : 0.0;
            return sat * std::atan (p / kvb);
        }
        double screen (double v) const { return base + 0.35 * sat * (1.5707963 - std::atan ((v > 0.0 ? v : 0.0) / kvb)); }
    };
    // magnetising current of the core, and its slope: straight, then steep
    static double magnet (double f, double& d)
    {
        const double r = f / kFluxSat, r2 = r * r, r6 = r2 * r2 * r2;
        d = (1.0 + 7.0 * r6) / kLp;
        return f * (1.0 + r6) / kLp;
    }

    inline double tick (double vin)
    {
        // ---- the two inputs and V1a, up to V1b's grid
        in.start();
        in.J[0] = vin * Gin[0]; in.J[1] = vin * Gin[1]; in.J[3] = s.P / 100e3;
        in.solve ([this] (const double* u, double* i, double (&d)[3][3])
        {
            suprem::grid<3> (u, i, d, 0, s.vk1);
            double gg, gp; i[1] += fast::triode (u[0] - s.vk1, u[1] - s.vk1, gg, gp); d[1][0] += gg; d[1][1] += gp;
            suprem::grid<3> (u, i, d, 2, s.vk2);
        });
        // ---- V1b, TONE, up to the EL84's grid
        const double g2 = in.v[4];
        mid.start(); mid.J[0] = s.P / 100e3;
        mid.solve ([this, g2] (const double* u, double* i, double (&d)[2][2])
        {
            double gg, gp; i[0] += fast::triode (g2 - s.vk2, u[0] - s.vk2, gg, gp); d[0][0] += gp;
            // the EL84's grid starts to draw a little later than an ECC83's, and then a good deal more
            const double x = u[1] - s.vk + 0.1;
            if (x > 0.0) { const double q = std::sqrt (x); i[1] += 2.0e-3 * x * q; d[1][1] += 3.0e-3 * q; }
        });
        double a, b;
        const double i1 = fast::triode (in.v[2] - s.vk1, in.v[3] - s.vk1, a, b), i2 = fast::triode (g2 - s.vk2, mid.v[0] - s.vk2, a, b);
        s.vk1 += h / 25e-6 * (i1 - s.vk1 / 4.7e3);
        s.vk2 += h / 25e-6 * (i2 - s.vk2 / 4.7e3);

        const double spk = power (mid.v[2]);

        // ---- EZ80 and the three 32u
        const double drop = std::max (0.0, 353.0 - s.D), iRect = 2.1e-4 * drop * std::sqrt (drop);
        const double i12 = (s.D - s.S) / 1e3, i23 = (s.S - s.P) / 47e3;
        s.D += h / kC * (iRect - i12);
        s.S += h / kC * (i12 - i23 - s.ip - s.is);
        s.P += h / kC * (i23 - (s.P - in.v[3]) / 100e3 - (s.P - mid.v[0]) / 100e3);
        return spk;
    }

    // the EL84 against transformer and speaker. e is the voltage across the winding, pushing the plate down
    inline double power (double vg)
    {
        // speaker: Re + (Le || Rle) + (Lr || Cr || Rr), a 12" of 15 ohm resonating at 65 Hz, times 5200 / 15
        static constexpr double k = kRa / kSpk;
        static constexpr double Re = 13.0 * k, Le = 1.0e-3 * k, Rle = 42.0 * k, Rr = 50.0 * k, Cr = 125e-6 / k, Lr = 48e-3 * k;
        const double z1 = 1.0 / (1.0 / Rle + h / Le), h1 = -s.iLe * z1;
        const double z2 = 1.0 / (1.0 / Rr + Cr / h + h / Lr), h2 = (Cr / h * s.vRes - s.iLr) * z2;
        const double Gl = 1.0 / (Re + z1 + z2), Vh = h1 + h2;
        const EL84 valve (vg - s.vk, s.S - s.vk);
        const double top = s.S - s.vk, Gc = kCw / h, back = s.e * Gc;
        double e = s.e, ip = s.ip;
        for (int it = 0; it < 24; ++it)
        {
            double dp, dm;
            const double vp = top - kRdc * ip - e;
            const double ia = valve.plate (vp, dp), im = magnet (s.flux + h * e, dm) + (e - Vh) * Gl + e * Gc - back;
            // two unknowns: the current through the winding, and e
            const double f1 = ip - ia, f2 = ip - im, a11 = 1.0 + kRdc * dp, a12 = dp, a22 = -(h * dm + Gl + Gc);
            const double det = a11 * a22 - a12;
            const double di = (f1 * a22 - f2 * a12) / det, de = std::clamp ((a11 * f2 - f1) / det, -120.0, 120.0);
            ip -= di; e -= de;
            if (std::abs (de) < 5e-3) break;
        }
        s.ip = ip; s.e = e; s.flux += h * e;
        s.is = valve.screen (top - kRdc * ip - e);
        s.vk += h / kCk * (ip + s.is - s.vk / kRk);
        const double il = (e - Vh) * Gl, vLe = il * z1 + h1;
        s.iLe += h / Le * vLe;
        s.vRes = il * z2 + h2; s.iLr += h / Lr * s.vRes;
        return e * 0.0537086;       // sqrt (15 / 5200)
    }

    void initial()
    {
        s = State();
        in.guess ({ 0.0, 0.0, 0.0, 187.37, 0.0 }); mid.guess ({ 187.37, 0.0, 0.0 });
    }
    // initial() already is the idle point to a tenth of a volt (nothing in this amp moves it): only let it come to rest
    void settle() { for (int i = 0; i < (int) (0.7 * fs); ++i) tick (0.0); }

    double fs = 0.0, h = 1.0 / 96000.0, Gin[2] {};
    Params cur;
    Biquad leak;
};
} // namespace decade
