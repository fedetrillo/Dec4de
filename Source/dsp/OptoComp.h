// OptoComp.h - an optical compressor of the seventies: one 741 whose feedback is a light cell (Ibanez CP-830, factory drawing).
//
//   741       1u, 470k to half the battery; from the output to "-": 4k7 + SUSTAIN 250k + 4k7, and the cell across them; from "-" to
//             ground 470R + trimmer 500R + 1u. So up to 48 dB if the cell were dark, 37 with it at rest, and the bass rolled off below
//             160 Hz
//   detector  1u -> TR1, 10k in the collector and in the emitter -> 47n each -> TR2 and TR3 (220k, 100R), which only conduct at the peaks
//             and pull 47u // 47k down. The lamp of the cell hangs from there to the battery through 100R
//   out       1u, 22k, LEVEL 10k
//
// As drawn (220k above, 470k below) TR1 rests saturated: its collector goes up with the note as much as when it goes down, and so both
// halves of the wave still reach the detector. The trimmer is crossed out on the paper and 22k written by hand: that is FULL, all the bass
// and 12 dB at most.
// Not on the drawing, chosen here: what the cell does (MCD735, no data sheet found): 95k at the 150 uA that the 47k always draws, 10k at 1 mA, 10 ms
// to fall and a fifth of a second or so to climb back.
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"

namespace decade
{
class OptoComp
{
public:
    struct Params { double sustain = 0.5, level = 0.7, blend = 0.0; bool full = false; };      // 0..1

    void prepare (double rate) { fs = rate; slew = 1.0 - std::exp (-1.0 / (0.012 * rate)); reset(); }
    void reset()
    {
        for (auto* f : { &in, &split, &out }) f->reset(); p = want; full = want.full ? 1.0 : 0.0; vc = op = 0; tuneNow();
        base[0] = base[1] = 0; node = 9.0 - 1.6 - 0.1; for (int i = 0; i < 20000; ++i) node += (lamp (node) - node / 47e3) * 1e-5 / 47e-6;      // the battery has been in for a while
        cell = target (lamp (node)); rest = cell;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        // ---- the 741: gain times bandwidth is a megahertz, and it stops 1.5 V short of either end of the battery
        const double v = in.highPass (x), rf = 1.0 / (1.0 / pot + 1.0 / cell), gf = 1.0 / rf, gg = 1.0 / rg, beta = gf / (gf + gg), w = 2 * kPi * 1.0e6 / fs;
        op = (op + w * (v - vc * (1 - beta))) / (1 + w * beta); op = std::clamp (op, -3.0, 3.0);
        const double minus = beta * op + (1 - beta) * vc; vc += (minus - vc) * gg / (1e-6 * fs);
        // ---- the detector
        const double e = split.highPass (op), drive[2] { e, std::abs (e) }; double pull = 0;
        for (int k = 0; k < 2; ++k)
        {
            const double vb = drive[k] - base[k], i = collector (vb) * std::clamp ((node - 0.1 - 0.5 * vb) * 4.0, 0.0, 1.0); pull += i;
            base[k] += (vb / 220e3 + i / 200.0) / (47e-9 * fs);
        }
        const double light = lamp (node); node = std::max (0.0, node + (light - node / 47e3 - pull) / (47e-6 * fs));
        // ---- the cell: quick to fall, and it climbs back in a straight line
        const double goal = target (light); if (goal < cell) cell += (goal - cell) / (0.010 * fs); else cell += 250e3 / fs * (1.0 - cell / goal);
        // ---- out: the straight sound is an addition
        const double wet = out.highPass (op) * 10e3 / 32e3 * p.level * p.level;
        return wet * (1 - p.blend) + x * p.blend;
    }
    double squeeze() const { return std::clamp (std::log (rest / cell) / 3.5, 0.0, 1.0); }      // how far the cell has come down, 0..1
    double resistance() const { return cell; }
    double lampCurrent() const { return lamp (node); }

private:
    static double lamp (double v) { const double z = (9.0 - v - 1.58) / 0.045; return 0.045 * (z > 30 ? z : std::log1p (std::exp (z))) / 115.0; }
    static double target (double i) { return std::clamp (10e3 * std::pow (std::max (i, 1e-7) / 1e-3, -1.2), 250.0, 1e6); }
    // 2SC1815 with 100R under the emitter
    static double collector (double vb)
    {
        if (vb < 0.35) return 0.0; double i = vb > 0.66 ? (vb - 0.64) / 100.0 : 1e-5;
        for (int k = 0; k < 8; ++k) { const double f = 0.0259 * std::log (i / 1e-14) + 100.0 * i - vb, s = f / (0.0259 / i + 100.0); i = std::max (i - s, i * 0.1); if (std::abs (s) < 1e-4 * i) break; }
        return i;
    }
    void tuneNow()
    {
        pot = 9.4e3 + 250e3 * (std::pow (30.0, p.sustain) - 1.0) / 29.0; rg = 970.0 * std::pow (22470.0 / 970.0, full);
        in.setLowPass (fs, 1.0 / (2 * kPi * 470e3 * 1e-6)); split.setLowPass (fs, 5.0); out.setLowPass (fs, 1.0 / (2 * kPi * 32e3 * 1e-6));
    }
    void tune()
    {
        const double g = 1.0 - std::pow (1.0 - slew, 32.0); auto go = [g] (double& a, double b) { a += g * (b - a); };
        go (p.sustain, want.sustain); go (p.level, want.level); go (p.blend, want.blend); go (full, want.full ? 1.0 : 0.0); tuneNow();
    }
    double fs = 48000.0, slew = 0.01, full = 0, pot = 1e5, rg = 970, vc = 0, op = 0, base[2] {}, node = 7.3, cell = 1e5, rest = 1e5; unsigned tick = 0; Params p, want; OnePole in, split, out;
};
} // namespace decade
