// BuzzCell.h - a fuzz of the late sixties that plugs into the guitar and runs from one 1.5 V cell (drawing by G. Divos, 2005).
//
//   in      47k, 10n -> Q1, emitter follower: 220k from the base to the cell, 4k7 below
//   EFFECT  10u, 1n to ground, 5k log -> 2u
//   Q2      24k over 15k on the base, 10k load, emitter on ground: held just at the edge of conducting
//   Q3      2u, 100n to ground, 27k over 15k, 10k load: held below that edge, so it is shut until a note opens it
//   GAIN    2n2 into 50k log (it is the volume): only what is above 1.4 kHz gets through whole
//
// Three 2N2923. Not on the drawing: their saturation current, on which the whole feel depends with so little voltage
// (1.5e-14 A, beta 130, a usual planar silicon at room temperature), and "log" taken as 15 % at noon.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class BuzzCell
{
public:
    struct Params { double gain = 0.5, effect = 1.0; };      // 0..1

    void prepare (double rate) { c = CircuitStage(); build(); c.finalise (rate); slew = 32.0 / (0.03 * rate); now = want; apply(); c.settle (rate); rest = c.rest(); reset(); }
    void reset() { now = want; apply(); c.toRest (rest); }   // no pot is in the way of the bias
    // every 32 samples or so: the pot glides
    void set (const Params& p)
    {
        want = p; now.gain = p.gain; if (! built || now.effect == p.effect) return;
        now.effect = std::abs (p.effect - now.effect) <= slew ? p.effect : now.effect + (p.effect > now.effect ? slew : -slew); apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return audio (now.gain) * c.process (x, nOut); }
    double volts (const char* node) { return c.nodeVoltage (node); }

private:
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    void apply() { const double k = audio (now.effect); c.setResistance (rTop, std::max (1.0, 5e3 * (1.0 - k))); c.setResistance (rBot, std::max (1.0, 5e3 * k)); c.rebuild(); }
    void build()
    {
        static constexpr double kIs = 1.5e-14, kBf = 130.0, kBr = 2.0;
        auto& k = c;
        k.setInput ("in", 47e3); k.addRail ("v", 1.5);
        k.addCapacitor ("in", "b1", 10e-9); k.addResistor ("v", "b1", 220e3); k.addNPN ("b1", "v", "e1", kIs, kBf, kBr); k.addResistor ("e1", "0", 4.7e3);
        k.addCapacitor ("e1", "p", 10e-6); k.addCapacitor ("p", "0", 1e-9); rTop = k.addResistor ("p", "w", 100.0); rBot = k.addResistor ("w", "0", 4.9e3);
        k.addCapacitor ("w", "b2", 2e-6); k.addResistor ("v", "b2", 24e3); k.addResistor ("b2", "0", 15e3); k.addNPN ("b2", "c2", "0", kIs, kBf, kBr); k.addResistor ("v", "c2", 10e3); k.addCapacitor ("c2", "b2", 10e-12);
        k.addCapacitor ("c2", "b3", 2e-6); k.addCapacitor ("b3", "0", 100e-9); k.addResistor ("v", "b3", 27e3); k.addResistor ("b3", "0", 15e3); k.addNPN ("b3", "c3", "0", kIs, kBf, kBr); k.addResistor ("v", "c3", 10e3);
        k.addCapacitor ("c3", "o", 2.2e-9); k.addResistor ("o", "0", 50e3); nOut = k.node ("o"); built = true;
    }
    CircuitStage c; CircuitStage::Rest rest; Params now, want; double slew = 0.05; bool built = false; int rTop = 0, rBot = 0, nOut = 0;
};
} // namespace decade
