// Ng51Pre.h - the preamplifier of the Echolette NG 51 as a pedal, from the machine's schematic (three ECC83 halves).
//
//   input    22n, 10M to ground: the grid biases itself with the little current it leaks; cathode to ground, plate 22k
//   TONE     4700p -> 100k. Pot 2M with its wiper to ground: one end loads the 4700p through 22k (cuts bass), the other
//            grounds 2200p behind the 100k (cuts treble)
//   VOLUME   500k -> 220k with 100p -> the mixing point, loaded by the other inputs' 220k, 1M and the reverb's 470k + 1000p
//   record   ECC83, 220k plate, 1k cathode without a capacitor -> 22n / 1M -> ECC83, 47k plate, 330R // 10u
//   feedback last plate -> 5n -> 100k -> (680p to ground) -> 220k -> the 1k cathode: flat below, a lift above 1 kHz
//   output   0.47u -> 1M trimmer -> 100k -> (100k and 47k to ground) -> 10k with 2200p to ground: takes back that lift
//
// Two networks, cut at the second valve's grid (its cathode is one sample old there, for the grid current only); inside each,
// the valves and what loads them are solved together, so the grids block as they do.
// Output network: as with the machine's reverb switched off. Added here, not on the machine: BIAS (1 = as drawn; less moves the
// first grid and the last cathode towards cut-off) and the LOW supply (a third of the volts). Not in the papers: the supply
// (from the transformer's 275 V) and the trimmer's position.
#pragma once
#include <iterator>
#include "SupremAmp.h"

namespace decade
{

class Ng51Pre
{
public:
    struct Params { double volume = 0.5, tone = 0.5, bias = 1.0; bool lowVolts = false; };

    void prepare (double sampleRate)
    {   // the rest points of both supplies at three settings of BIAS: reset() starts from between them, without a thump
        const Params keep = par;
        for (int l = 0; l < 2; ++l) for (int k = 0; k < 3; ++k)
        {
            par.lowVolts = l == 1; par.bias = 0.5 * k;
            fs = 2000.0; applied = par; volts = goal(); build();                   // big steps first
            a.guess ({ 0, -0.6, 0.45 * volts, 0, 0, 0, 0, 0, 0, 0.6 * volts }); b.guess ({ 0.4 * volts, 0.7, 0, 0.6 * volts, 0.9, 0, 0, 0, 0 });
            for (int i = 0; i < 8000; ++i) process (0.0);
            double u[kA], w[kB]; std::copy (a.v, a.v + kA, u); std::copy (b.v, b.v + kB, w);
            fs = sampleRate; build();
            a.guess ({ u[0], u[1], u[2], u[3], u[4], u[5], u[6], u[7], u[8], u[9] }); b.guess ({ w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8] });
            for (int i = 0; i < (int) (0.01 * fs); ++i) process (0.0);
            restA[l][k] = a.get(); restB[l][k] = b.get();
        }
        par = keep; reset();
    }
    void reset()
    {
        applied = par; volts = goal(); build();
        const double x = 2.0 * std::clamp (par.bias, 0.0, 1.0); const int l = par.lowVolts ? 1 : 0, k = std::min (1, (int) x);
        a.set (between (restA[l][k], restA[l][k + 1], x - k)); b.set (between (restB[l][k], restB[l][k + 1], x - k));
    }

    // call every 32 samples or so. The capacitors keep their charge: only the conductances change
    void set (const Params& p)
    {
        par = p; volts += (goal() - volts) * std::min (1.0, 32.0 / (0.03 * fs));
        auto far = [] (double x, double y) { return std::abs (x - y) > 1e-4; };
        if (far (p.volume, applied.volume) || far (p.tone, applied.tone) || far (p.bias, applied.bias) || p.lowVolts != applied.lowVolts) { applied = p; build(); }
    }

    // volts at the jack -> volts at the output
    inline double process (double x)
    {
        a.start(); a.J[In] = x / kSource; a.J[G1] = pull; a.J[B1] = 0.69 * volts / 18e3;
        const double k2 = b.v[K2];
        a.solve ([k2] (const double* u, double* i, double (&d)[3][3])
        {
            double gm, gp, gd; i[1] = suprem::korenD (suprem::ECC83, u[0], u[1], gm, gp); d[1][0] = gm; d[1][1] = gp;
            i[0] = gridI (u[0], gd); d[0][0] = gd; i[2] = gridI (u[2] - k2, gd); d[2][2] = gd;
        });
        const double g2 = a.v[G2];
        b.start(); b.J[P2] = 0.85 * volts / 220e3; b.J[P3] = volts / 47e3;
        b.solve ([g2] (const double* u, double* i, double (&d)[5][5])
        {
            double gm, gp, gd; const double I = suprem::korenD (suprem::ECC83, g2 - u[1], u[0] - u[1], gm, gp);
            i[0] = I; i[1] = -I; d[0][0] = gp; d[0][1] = -gm - gp; d[1][0] = -gp; d[1][1] = gm + gp;
            const double I3 = suprem::korenD (suprem::ECC83, u[2] - u[4], u[3] - u[4], gm, gp), Ig = gridI (u[2] - u[4], gd);
            i[2] = Ig; i[3] = I3; i[4] = -I3 - Ig;
            d[2][2] = gd; d[2][4] = -gd; d[3][3] = gp; d[3][2] = gm; d[3][4] = -gm - gp; d[4][3] = -gp; d[4][2] = -gm - gd; d[4][4] = gm + gp + gd;
        });
        return b.v[Out];
    }
    double plate (int k) const { return k == 0 ? a.v[P1] : b.v[k == 1 ? P2 : P3]; }
    double grid (int k) const { return k == 0 ? a.v[G1] : k == 1 ? a.v[G2] : b.v[G3]; }
    double cathode (int k) const { return k == 0 ? 0.0 : b.v[k == 1 ? K2 : K3]; }

private:
    enum { In, G1, P1, A, TB, BB, TT, VW, G2, B1, kA };
    enum { P2, K2, G3, P3, K3, F1, F2, O1, Out, kB };
    static constexpr double kSource = 10e3;                      // a guitar's pickup at mid band, or a pedal

    // grid current: the steep part of gridD plus the tenths of a microamp that flow around -0.6 V and bias the first valve
    static inline double gridI (double v, double& d)
    {
        const double I = suprem::gridD (v, d); const double e = 6e-8 * std::exp (std::clamp ((v + 0.65) / 0.11, -40.0, 9.0));
        const double s = 1.0 / (1.0 + e / 4e-6); d += e / 0.11 * s * s; return I + e * s;
    }
    double goal() const { return par.lowVolts ? 110.0 : 330.0; }
    template <typename S> static S between (S p, const S& q, double t)
    {
        auto mix = [t] (auto& u, const auto& w) { for (size_t i = 0; i < std::size (u); ++i) u[i] += t * (w[i] - u[i]); };
        mix (p.u, q.u); mix (p.v, q.v); mix (p.capJ, q.capJ); return p;
    }
    static double taper (double k) { return k * k * k; }         // most of the 2M does nothing: spread the part that does

    void build()
    {
        const auto& p = applied; const double cold = 1.0 - std::clamp (p.bias, 0.0, 1.0);
        a.begin (1.0 / fs); a.nc = 0; a.active[0] = G1; a.active[1] = P1; a.active[2] = G2;
        pull = -cold * (p.lowVolts ? 0.9 : 2.5) / 10e6;
        a.res (In, -1, kSource); a.cap (In, G1, 22e-9); a.res (G1, -1, 10e6);
        a.res (P1, B1, 22e3); a.cap (P1, -1, 60e-12); a.res (B1, -1, 18e3); a.cap (B1, -1, 50e-6);
        a.cap (P1, A, 4700e-12); a.res (A, TB, 22e3); a.res (A, BB, 100e3); a.cap (BB, TT, 2200e-12);
        const double t = std::clamp (p.tone, 0.0, 1.0);          // 0 dark: the wiper at the 2200p's end
        a.res (TB, -1, 2e6 * taper (1.0 - t) + 60.0); a.res (TT, -1, 2e6 * taper (t) + 60.0);
        const double v = mahaffay::aTaper (p.volume);
        a.res (BB, VW, 500e3 * (1.0 - v) + 60.0); a.res (VW, -1, 500e3 * v + 60.0); a.res (VW, -1, 700e3);
        a.res (VW, G2, 220e3); a.cap (VW, G2, 100e-12); a.res (G2, -1, 1.0 / (2.0 / 220e3 + 1.0 / 1e6 + 1.0 / 470e3)); a.cap (G2, -1, 220e-12);
        a.build();

        b.begin (1.0 / fs); b.nc = 0; b.active[0] = P2; b.active[1] = K2; b.active[2] = G3; b.active[3] = P3; b.active[4] = K3;
        b.res (P2, -1, 220e3); b.res (K2, -1, 1e3); b.cap (P2, G3, 22e-9); b.res (G3, -1, 1e6); b.cap (G3, -1, 80e-12);
        b.res (P3, -1, 47e3); b.res (K3, -1, 330.0 * std::pow (p.lowVolts ? 8.0 : 20.0, cold)); b.cap (K3, -1, 10e-6);
        b.cap (P3, F1, 5e-9); b.res (F1, F2, 100e3); b.cap (F2, -1, 680e-12); b.res (F2, K2, 220e3);
        b.cap (P3, O1, 0.47e-6); b.res (O1, -1, 200e3); b.res (O1, Out, 1e6); b.res (Out, -1, 36.5e3); b.cap (Out, -1, 2200e-12);
        b.build();
    }

    using NetA = suprem::Net<kA, 3, 7>; using NetB = suprem::Net<kB, 5, 7>;
    NetA a; NetA::State restA[2][3] {}; NetB b; NetB::State restB[2][3] {};
    Params par, applied;
    double fs = 96000.0, volts = 330.0, pull = 0.0;
};

} // namespace decade
