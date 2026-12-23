// StarvedDrive.h - a real 12AX7 behind an op-amp in a stompbox, run on some 28 V: the American valve overdrive of the
// eighties, from the General Guitar Gadgets drawing (J.D. Sleep, 2003-12-09).
//
//   in        10k, 33n, 1M, an op-amp as a follower
//   DRIVE     5u, 1k5 into an inverting op-amp, 500k log || 120p: up to 50 dB, and then nothing above 2k6 gets all of it.
//             It runs into its supply long before the end of the knob
//   valve 1   10n, 10k / 10k to V-: the grid sits on the cathode and draws current; 68k plate, cathode straight to V-
//   valve 2   47n, 10k / 10k to V-, the same again
//   HI, LO    330p into 500k with 220k from its wiper to its foot; 22k, 100n, 47n, 47n; LO 100k as a rheostat, 2k2 to ground
//   LEVEL     100k log
//
// The op-amp is ideal between its limits. The two triodes with their grid currents and everything that hangs from them
// are solved together at every sample, so the grids block and shift as they do.
// All voltages of the valve part are from V-, where the cathodes are.
//
// Not on the drawing, chosen here: the rails, worked out from the 12.6 V winding, two half-wave rectifiers, the 470R and
// 1k of the filters and 4 mA for an RC4558 (it asks for +14.8 / -12.7 V, and the 1k of R3 leaves the op-amp +11.3 V);
// the curve of the log pots, 15 % half way.
#pragma once
#include "SupremAmp.h"

namespace decade
{

class StarvedDrive
{
public:
    struct Params { double level = 0.5, hi = 0.5, lo = 0.5, drive = 0.5; };      // 0..1

    void prepare (double sampleRate)
    {
        fs = 2000.0; now = want; build();                   // the coupling capacitors charge with long steps
        n.guess ({ 0, -0.15, 0.4 * kB, 0, -0.15, 0.4 * kB, 0, 0, 0, 0.4 * kB, 0 }); lastOut = 0.0;
        for (int i = 0; i < 8000; ++i) valves (0.0);
        double v[kN]; std::copy (n.v, n.v + kN, v);
        fs = sampleRate; build();
        n.guess ({ v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10] });
        for (int i = 0; i < (int) (0.02 * fs); ++i) valves (0.0);
        idle = n.get(); ready = true; reset();
    }
    void reset()
    {
        if (! ready) return;
        now = want; build(); n.set (idle); lastOut = 0.0; c1 = c4 = vf = icf = 0.0; level = loud;
    }
    // every 32 samples or so. No pot here carries direct current: the capacitors keep their charge and nothing thumps
    void set (const Params& p)
    {
        want = p; if (! ready) return;
        const bool moved = p.hi != now.hi || p.lo != now.lo; now = p;
        if (moved) build(); else gain();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        level += (loud - level) * glide;
        return level * valves (opamp (x));
    }
    double volts (int node) const { return n.v[node]; }     // from V-, for the tests
    double driven() const { return lastOut; }
    enum { X, G1, P1, C7, G2, P2, Top, Out, Foot, S, Q, kN };

private:
    static constexpr double kB = 27.5, kHigh = 10.0, kLow = -11.4;      // plates' supply; how far the op-amp gets, from ground
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }

    double opamp (double x)
    {
        c1 += k1 * (x - c1); const double e = std::clamp ((x - c1) * (1e6 / 1.011e6), kLow, kHigh);
        // 5u and 1k5 into the - input, which stays at ground while the output can follow
        const double i = (e - c4) / r4; double f = (i + 2.0 * gf * vf + icf) / (2.0 * gf + gd), m = 0.0;
        if (-f > kHigh || -f < kLow)
        {   // it cannot: the output stands still and the - input is dragged along (a backward Euler step, that does not ring)
            const double o = -f > kHigh ? kHigh : kLow; m = (i + gf * vf + o * (gf + gd)) / (1.0 / r4 + gf + gd);
            f = m - o; icf = gf * (f - vf);
        }
        else icf = 2.0 * gf * (f - vf) - icf;
        vf = f; c4 += (e - c4 - m) / r4 / (5e-6 * fs);
        return m - f;
    }
    double valves (double o)
    {
        n.start(); n.J[X] = 10e-9 * fs * (o - lastOut); lastOut = o; n.J[P1] = n.J[P2] = kB / 68e3;
        n.solve ([] (const double* u, double* i, double (&d)[4][4])
        {
            for (int k = 0; k < 4; k += 2)
            {
                double gm, gp, gg; i[k] = suprem::gridD (u[k], gg); d[k][k] = gg;
                i[k + 1] = suprem::korenD (suprem::ECC83, u[k], u[k + 1], gm, gp); d[k + 1][k] = gm; d[k + 1][k + 1] = gp;
            }
        });
        return n.v[Out];
    }
    void gain()
    {
        loud = audio (now.level); gd = 1.0 / (50.0 + 500e3 * audio (now.drive)); gf = 120e-12 * fs;
        r4 = 1.5e3 + 0.5 / (5e-6 * fs); k1 = 1.0 - std::exp (-1.0 / (1.011e6 * 33e-9 * fs)); glide = 1.0 - std::exp (-1.0 / (0.004 * fs));
    }
    void build()
    {
        gain(); n.begin (1.0 / fs); n.nc = 0; n.active[0] = G1; n.active[1] = P1; n.active[2] = G2; n.active[3] = P2;
        n.cap (X, -1, 10e-9); n.res (X, G1, 10e3); n.res (G1, -1, 10e3); n.res (P1, -1, 68e3);
        n.cap (P1, C7, 47e-9); n.res (C7, G2, 10e3); n.res (G2, -1, 10e3); n.res (P2, -1, 68e3);
        const double h = std::clamp (now.hi, 0.0, 1.0), l = std::clamp (now.lo, 0.0, 1.0);
        n.cap (P2, Top, 330e-12); n.res (Top, Out, 500e3 * (1.0 - h)); n.res (Out, Foot, 1.0 / (1.0 / 220e3 + 1.0 / std::max (50.0, 500e3 * h)));
        n.res (P2, S, 22e3); n.cap (S, Foot, 100e-9); n.cap (S, Q, 47e-9); n.cap (Q, -1, 47e-9);
        n.res (Foot, Q, 100e3 * l); n.res (Q, -1, 2.2e3); n.res (Out, -1, 100e3);
        n.build();
    }

    using Network = suprem::Net<kN, 4, 6>; Network n; Network::State idle {}; Params want, now; bool ready = false;
    double fs = 96000.0, level = 0.0, loud = 0.0, lastOut = 0.0, c1 = 0.0, c4 = 0.0, vf = 0.0, icf = 0.0, gd = 1e-5, gf = 0.0, r4 = 1.5e3, k1 = 0.0, glide = 0.01;
};

} // namespace decade
