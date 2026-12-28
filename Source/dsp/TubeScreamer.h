// TubeScreamer.h - the TS808 (barbarach.com drawing, NE5532).
//
//   in      22n, 1k, 470k into an emitter follower; 1u into the op-amp with 10k to the bias
//   DRIVE   non-inverting, 51k + 500k log over 4k7 + 47n, with a 1N4148 each way and 47p in the feedback: only what
//           is above 720 Hz gets the full gain, and the clean signal always rides along (gain 1 + ...)
//   TONE    1k / 220n low-pass, then an op-amp with the 20k pot between its inputs, wiper on 220n + 220R to ground:
//           towards the + input it cuts more treble, towards the - input it gives it back
//   LEVEL   1u, 1k, 100k log, a second follower and 10u into 10k
//
// AC around the 4.5 V bias. The followers never clip inside a 9 V supply with what reaches them here, so they are linear.
// Not on the drawing: the curves of the pots, "log" as a common 15 % at noon and the 20k "G" as an S.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class TubeScreamer
{
public:
    struct Params { double drive = 0.5, tone = 0.5, level = 0.5; };      // 0..1

    void prepare (double rate) { c = CircuitStage(); build(); c.finalise (rate); first = true; set (now); reset(); }
    void reset() { c.reset(); }
    void set (const Params& p)
    {
        const bool r = first || p.drive != now.drive || p.tone != now.tone; now = p; level = audio (p.level);
        if (! built || ! r) return;
        first = false;
        c.setResistance (rDrive, 51e3 + 500e3 * audio (p.drive));
        const double t = 2.0 * std::clamp (p.tone, 0.0, 1.0) - 1.0, s = 0.5 + 0.5 * std::copysign (std::pow (std::abs (t), 0.32), t);
        c.setResistance (rPlus, std::max (1.0, 20e3 * s)); c.setResistance (rMinus, std::max (1.0, 20e3 * (1.0 - s)));
        c.rebuild();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return level * c.process (x, nOut); }

private:
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    void build()
    {
        static constexpr double kA = 2.0e4, kSat = 3.5, kRo = 50.0;
        auto& k = c;
        k.setInput ("in", 1.0e3);
        k.addCapacitor ("in", "a", 22e-9); k.addResistor ("a", "b", 1e3); k.addResistor ("b", "0", 470e3); k.addLinearAmp ("b", "0", "e1", 0.99, 60.0);
        k.addCapacitor ("e1", "p1", 1e-6); k.addResistor ("p1", "0", 10e3);
        k.addOpAmp ("p1", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("m1", "g", 4.7e3); k.addCapacitor ("g", "0", 47e-9);
        rDrive = k.addResistor ("m1", "o1", 200e3); k.addCapacitor ("m1", "o1", 47e-12); k.addDiodePair ("m1", "o1", 2.52e-9, 1.752);
        k.addResistor ("o1", "p2", 1e3); k.addCapacitor ("p2", "0", 220e-9); k.addResistor ("p2", "0", 10e3);
        rPlus = k.addResistor ("p2", "w", 10e3); rMinus = k.addResistor ("w", "m2", 10e3); k.addCapacitor ("w", "z", 220e-9); k.addResistor ("z", "0", 220.0);
        k.addOpAmp ("p2", "m2", "o2", kA, kSat, kRo); k.addResistor ("m2", "o2", 1e3);
        k.addCapacitor ("o2", "l", 1e-6); k.addResistor ("l", "v", 1e3); k.addResistor ("v", "0", 100e3);
        nOut = k.node ("v"); built = true;
    }
    CircuitStage c; Params now; double level = 0.15; bool first = true, built = false;
    int rDrive = 0, rPlus = 0, rMinus = 0, nOut = 0;
};

} // namespace decade
