// BarbaraAmp.h - Californian solid state bass head of 1985, 400 W into 4 ohm.
//
// POWER AMP, from the maker's own drawing (power board and chassis, 15 January 1985):
//   2k2, input capacitor, 47k -> NPN pair on a current source -> PNP gain transistor on another -> drivers, 3 + 3 complementary
//   output transistors, 0.33 ohm each. Gain 1 + 47k / 2k2 = 22.4, with 4.7u at the foot. Two transistors watch the emitter
//   resistors through 27 / 10 ohm and hold the current. +/- 75 V, unregulated; +/- 15 V for the preamp.
//   Read or chosen: the input capacitor has no value there, 0.22u as in the later drawing of the same maker; the main
//   capacitors are cut off by the scan, 10000u a side; winding resistance for the 400 W of the manual.
//
// PREAMP: ITS DRAWING IS NOT IN THE FILE. This one is a reconstruction from what the owner's manual says it does: 1 Mohm input;
// contour switches of +15 dB at 40 Hz and at 4 kHz; seven bands of +/- 15 dB that do not disturb each other, which add up to
// 30 dB with the contours; and a volume that comes last and feeds the power amp. Built the way such a circuit was:
//   -> op-amp, gain 10. Each contour hangs one more resonant leg from the foot of its feedback
//   -> op-amp with seven resonant legs to ground, one behind the wiper of each band's pot; the pots run from one input to the other
//   -> VOLUME, 10k log -> power amp
// Op-amps on +/- 15 V, that clip at 13.5. The gain of 10, the width of the bands and the taper of the pots are choices, not readings.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class BarbaraAmp
{
public:
    static constexpr int kBands = 7;
    struct Params
    {
        double volume = 0.5, band[kBands] { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };     // knob travel 0..1
        double lo = 0.0, hi = 0.0;                                                  // contours: 0 off, 1 on (in between while they move)
        bool operator== (const Params& o) const { return volume == o.volume && lo == o.lo && hi == o.hi && std::equal (band, band + kBands, o.band); }
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        static constexpr double f[kBands] { 50, 100, 250, 500, 1000, 2000, 5000 };
        for (int k = 0; k < kBands; ++k) leg[k].set (f[k], kLeg, kQ, h);
        contour[0].set (40.0, kConR, 0.55, h); contour[1].set (4000.0, kConR, 0.55, h);
        zLe = 1.0 / (1.0 / Rle + h / Le); zR = 1.0 / (1.0 / Rr + h / Lr + Cr / h); spkG = 1.0 / (Re + zLe + zR);
        coupling = 1.0 / (1.0 + h / (0.22e-6 * (2.2e3 + 47e3)));
        s = State(); build();
        for (int i = 0; i < (int) (0.5 * fs); ++i) powerAmp (0.0);       // the rails find their ripple
        idle = s; reset();
    }
    void reset() { s = idle; for (auto& l : leg) l.rest(); for (auto& l : contour) l.rest(); clipped[0] = clipped[1] = held = false; }
    void setParams (const Params& p) { if (p == cur) return; cur = p; if (fs > 0.0) build(); }

    // volts at the jack -> volts across the speaker
    inline double process (double vin)
    {
        const double y = powerAmp (preamp (vin));
        if (! std::isfinite (y) || ! std::isfinite (s.vp + s.vn + s.first + s.eq)) { reset(); return 0.0; }
        return y;
    }

    double rails() const { return 0.5 * (s.vp + s.vn); }
    struct Report { double first, eq, vp, vn; bool clip1, clip2, held; };
    Report report() const { return { s.first, s.eq, s.vp, s.vn, clipped[0], clipped[1], held }; }

private:
    // R + L + C in series, trapezoidal: as seen from its end, a conductance G and a current source J. L is tuned so that the
    // resonance lands on f at any sample rate.
    struct Leg
    {
        double R = 1, zL = 1, zC = 1, G = 1, i = 0, vL = 0, vC = 0;
        void set (double f, double r, double q, double step)
        {
            const double z0 = q * r, t = std::tan (3.141592653589793 * f * step);       // reactance of both at f
            R = r; zL = z0 / t; zC = z0 * t; G = 1.0 / (R + zL + zC); rest();
        }
        void rest() { i = vL = vC = 0; }
        double J() const { return -G * (vC + zC * i - vL - zL * i); }     // current into the leg with its end at 0 V
        void step (double v)
        {
            const double was = i; i = G * v + J();
            vL = zL * (i - was) - vL; vC += zC * (i + was);
        }
    };
    Leg leg[kBands], contour[2];

    void build()
    {
        for (int k = 0; k < kBands; ++k)
        {
            // S taper: most of the track around the middle, so that the dB go evenly with the knob
            const double u = std::clamp (2.0 * cur.band[k] - 1.0, -1.0, 1.0), q = 1.0 - std::abs (u), near = 0.5 * kPot * q * q * q * q, far = kPot - near;
            gm[k] = 1.0 / ((u > 0 ? near : far) + 47.0); gp[k] = 1.0 / ((u > 0 ? far : near) + 47.0);      // to the inverting input, to the other
            dd[k] = 1.0 / (gm[k] + gp[k] + leg[k].G);
        }
        // the two inputs of the EQ op-amp: currents that leave each one, per volt on each
        App = 1.0 / kRs; Amm = 1.0 / kRs; Apm = 0.0;
        for (int k = 0; k < kBands; ++k) { App += gp[k] * (1.0 - gp[k] * dd[k]); Amm += gm[k] * (1.0 - gm[k] * dd[k]); Apm -= gp[k] * gm[k] * dd[k]; }
        // a leg behind a resistance that goes away as the switch closes
        for (int k = 0; k < 2; ++k)
        {
            const double x = k == 0 ? cur.lo : cur.hi;
            gc[k] = x > 1.0e-4 ? x * x / kConGate : 0.0; dc[k] = 1.0 / (gc[k] + contour[k].G);
        }
        const double v = std::clamp (cur.volume, 0.0, 1.0);
        level = (std::pow (31.0, v) - 1.0) / 30.0;                    // log pot: 15 % at half way
        level /= 1.0 + 10e3 * level * (1.0 - level) / 49.2e3;         // the power amp hangs from its wiper
    }

    static inline double clip (double x, bool& c)       // an op-amp: straight until the last volt
    {
        static constexpr double top = 13.5, k = 0.8;
        const double a = std::abs (x), d = top - a; c = d < k;
        if (d >= k) return x;
        const double y = d <= -k ? top : a - (k - d) * (k - d) / (4.0 * k);
        return x < 0 ? -y : y;
    }

    inline double preamp (double vin)
    {
        // first op-amp: + input at the jack; 1k1 and the contours at the foot of its feedback
        double foot = vin / kR1;
        double Jc[2];
        double sumG = 1.0 / kR1, sumJ = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            Jc[k] = contour[k].J();
            if (gc[k] > 0.0) { const double w = (gc[k] * vin - Jc[k]) * dc[k]; foot += gc[k] * (vin - w); sumG += gc[k] * (1.0 - gc[k] * dc[k]); sumJ += gc[k] * Jc[k] * dc[k]; }
        }
        s.first = clip (vin + kR2 * foot, clipped[0]);
        const double m1 = clipped[0] ? (s.first / kR2 - sumJ) / (1.0 / kR2 + sumG) : vin;       // it no longer holds its own input
        for (int k = 0; k < 2; ++k) contour[k].step (gc[k] > 0.0 ? (gc[k] * m1 - Jc[k]) * dc[k] : 0.0);

        // EQ op-amp
        double Bp = s.first / kRs, Bm = 0.0, J[kBands];
        for (int k = 0; k < kBands; ++k) { J[k] = leg[k].J(); Bp -= gp[k] * J[k] * dd[k]; Bm -= gm[k] * J[k] * dd[k]; }
        double p = Bp / (App + Apm), m = p;                           // both inputs at the same volts...
        s.eq = clip (kRs * ((Amm + Apm) * p - Bm), clipped[1]);       // ...by means of the output
        if (clipped[1])                                               // unless it has nothing left to give
        {
            const double b = Bm + s.eq / kRs, det = App * Amm - Apm * Apm;
            p = (Bp * Amm - Apm * b) / det; m = (App * b - Apm * Bp) / det;
        }
        for (int k = 0; k < kBands; ++k) leg[k].step ((gp[k] * p + gm[k] * m - J[k]) * dd[k]);

        // volume -> 2k2, 0.22u, 47k
        const double x = s.eq * level;
        s.in = coupling * (s.in + x - s.last); s.last = x;
        return s.in * (47.0 / 49.2);
    }

    inline double powerAmp (double v)
    {
        // the loop is fast (10 mA to move 160 pF), so inside its limits it is taken as exact.
        // the speaker as a conductance and a current
        const double e = -zLe * s.iLe, r = zR * (Cr / h * s.vCr - s.iLr), i0 = -(e + r) * spkG;
        const double want = v + kRf * (v - s.foot) / kRg;
        auto limit = [&] (double rail) { return (rail - kRe * i0) / (1.0 + kRe * spkG); };
        const double hi = std::max (0.0, std::min (limit (s.vp - kDropP), (kHold - i0) / spkG));
        const double lo = std::min (0.0, std::max (limit (-(s.vn - kDropN)), (-kHold - i0) / spkG));
        const double y = knee (want, lo, hi);
        s.foot += h / 4.7e-6 * (y - s.foot) / (kRf + kRg);

        const double i = i0 + y * spkG, vL = zLe * (i - s.iLe), vR = zR * i + r;
        held = std::abs (i) > 0.98 * kHold;
        s.iLe += h / Le * vL; s.iLr += h / Lr * vR; s.vCr = vR;

        // mains -> bridge -> 10000u a side
        s.phase += 60.0 * h; if (s.phase >= 1.0) s.phase -= 1.0;
        const double w = kPeak * std::abs (std::sin (6.283185307179586 * s.phase));
        s.vp = std::max (0.0, s.vp + h / kMain * (std::max (0.0, (w - s.vp) / kWind) - kIdle - std::max (0.0, i)));
        s.vn = std::max (0.0, s.vn + h / kMain * (std::max (0.0, (w - s.vn) / kWind) - kIdle - std::max (0.0, -i)));
        return y;
    }
    // straight until the last half volt under each limit
    static inline double knee (double x, double lo, double hi)
    {
        static constexpr double k = 0.5;
        auto top = [] (double d) { return d >= k ? 0.0 : d <= -k ? d : -(k - d) * (k - d) / (4.0 * k); };    // d = room left
        return x > 0.5 * (lo + hi) ? x + top (hi - x) : x - top (x - lo);
    }

    struct State
    {
        double first = 0, eq = 0, in = 0, last = 0;        // the op-amps' outputs; across the 47k
        double vp = 75, vn = 75, phase = 0, foot = 0;      // the rails; the mains, in turns; across the 4.7u of the feedback
        double iLe = 0, iLr = 0, vCr = 0;                  // the speaker
    } s, idle;

    static constexpr double kR1 = 1.1e3, kR2 = 10e3;                          // gain of the first op-amp
    static constexpr double kConGate = 100.0, kConR = 114.0;                  // 214 ohm at the resonance: 15 dB more
    static constexpr double kRs = 4.7e3, kLeg = 660.0, kPot = 100e3;          // EQ: +/- 15 dB at the ends
    static constexpr double kQ = 1.4;                                         // of each leg
    static constexpr double kRf = 47e3, kRg = 2.2e3;
    static constexpr double kRe = 0.11;                                       // three 0.33 ohm side by side
    static constexpr double kDropP = 3.0, kDropN = 2.7;                       // 68 ohm at 9 mA, a saturated transistor, two junctions
    static constexpr double kHold = 22.0;                                     // 0.65 V x 37 / 10 over 0.33 ohm, three of them
    static constexpr double kPeak = 76.5, kWind = 0.78, kMain = 10000e-6, kIdle = 0.12;
    // a cab of 4 ohm: Re + (Le || Rle) + cone resonance at 60 Hz
    static constexpr double Re = 3.3, Le = 0.5e-3, Rle = 14.0, Rr = 18.0, Lr = 9.5e-3, Cr = 741e-6;

    double fs = 0.0, h = 1.0 / 96000.0, zLe = 0, zR = 0, spkG = 0, coupling = 1, level = 0;
    double gm[kBands] {}, gp[kBands] {}, dd[kBands] {}, App = 1, Amm = 1, Apm = 0, gc[2] {}, dc[2] {};
    bool clipped[2] {}, held = false;
    Params cur;
};
} // namespace decade
