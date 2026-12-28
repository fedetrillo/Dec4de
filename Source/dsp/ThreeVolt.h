// ThreeVolt.h - the first fuzz ever sold: three germanium 2N270 and 3 V (Maestro FZ-1, the drawing "corrected again, 2010").
//
//   in      100k, 10n -> Q1, emitter follower, 1M from the base to ground, 10k below: nothing biases it but its own leakage
//   Q2      20u; 470k from the battery over 2k2 + (22k // FUZZ 50k log): the pot moves the rest point, and with it how long a note
//           holds before it breaks off. 1k5 load, emitter on ground
//   Q3      20u, 10k from the base to ground, 10k load: shut until a note opens it
//   out     3n3 into 56k // VOLUME 500k log: thin, everything below 800 Hz slopes down
//
// The transistors are PNP on a positive ground; here all of it is upside down, and the output turned back. Not on the drawing: the
// transistors (1.2 uA, beta 80, 30 pF) and their leakage, 3 uA at 25 degrees, twice as much for every ten more. HEAT is that temperature,
// from 10 to 40 degrees.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class ThreeVolt
{
public:
    struct Params { double fuzz = 1.0, volume = 0.5, heat = 0.5; };      // 0..1

    void prepare (double rate) { c = CircuitStage(); build(); c.finalise (rate); slew = 32.0 / (0.05 * rate); now = want; apply(); c.settle (rate); rest = c.rest(); reset(); }
    void reset() { now = want; apply(); c.toRest (rest); }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; now.volume = p.volume; if (! built) return;
        const auto glide = [this] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); return true; };
        const bool f = glide (now.fuzz, p.fuzz), h = glide (now.heat, p.heat); if (f || h) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return -audio (now.volume) * c.process (-x, nOut); }
    double volts (const char* node) { return c.nodeVoltage (node); }

private:
    static constexpr double kFar = 300.0;      // a battery so far away that a resistor from it is a source of current
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    void apply()
    {
        const double pot = 50e3 * audio (now.fuzz) + 1.0; c.setResistance (rFuzz, 2.2e3 + 22e3 * pot / (22e3 + pot));
        const double leak = 3e-6 * std::pow (2.0, (now.heat - 0.5) * 3.0); for (int r : rLeak) c.setResistance (r, kFar / leak);
        c.rebuild();
    }
    void build()
    {
        static constexpr double kIs = 1.2e-6, kBf = 80.0, kBr = 10.0, kCb = 30e-12;
        auto& k = c;
        k.setInput ("in", 100e3); k.addRail ("v", 3.0); k.addRail ("far", kFar);
        k.addCapacitor ("in", "b1", 10e-9); k.addResistor ("b1", "0", 1e6); k.addNPN ("b1", "v", "e1", kIs, kBf, kBr); k.addResistor ("e1", "0", 10e3); k.addCapacitor ("b1", "v", kCb);
        k.addCapacitor ("e1", "b2", 20e-6); k.addResistor ("v", "b2", 470e3); rFuzz = k.addResistor ("b2", "0", 17e3); k.addNPN ("b2", "c2", "0", kIs, kBf, kBr); k.addResistor ("v", "c2", 1.5e3); k.addCapacitor ("c2", "b2", kCb);
        k.addCapacitor ("c2", "b3", 20e-6); k.addResistor ("b3", "0", 10e3); k.addNPN ("b3", "c3", "0", kIs, kBf, kBr); k.addResistor ("v", "c3", 10e3); k.addCapacitor ("c3", "b3", kCb);
        k.addCapacitor ("c3", "o", 3.3e-9); k.addResistor ("o", "0", 56e3 * 500e3 / 556e3); nOut = k.node ("o");
        rLeak[0] = k.addResistor ("far", "b1", 1e8); rLeak[1] = k.addResistor ("far", "b2", 1e8); rLeak[2] = k.addResistor ("far", "b3", 1e8); built = true;
    }
    CircuitStage c; CircuitStage::Rest rest; Params now, want; double slew = 0.05; bool built = false; int rFuzz = 0, rLeak[3] {}, nOut = 0;
};
} // namespace decade
