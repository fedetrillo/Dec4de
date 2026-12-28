// ToneBender3.h - the three-knob germanium Tone Bender (GGG "ColorSound ToneBender 3-Knob Replica", 2013).
//
//   in     1M5 to ground, 0.1u into Q1
//   Q1/Q2  a Darlington pair on one 10k collector load: base from 220k / 47k with 220p collector to base,
//          Q1's emitter on 10k and on Q2's base, Q2's emitter on 3k3 || 10u
//   FUZZ   0.22u, then the 100k pot as a series resistance into Q3
//   Q3     no bias resistor at all: it is held on by its own leakage. A 1N270 from its base to ground carries the
//          half of the signal that would shut it. Collector on 18k from the middle of a 10k / 10k divider
//   TONE   100k between two signals: the middle of the divider through 0.1u (full, quieter) and the collector
//          through 2n2 into 10k (thin, louder)
//   VOL    220k into the 100k pot
//
// All PNP on -9 V: solved as its NPN mirror image, with the signal turned over at both ends. Every resistor and
// capacitor is the drawing's. Not on it, and chosen here: the transistors (gain, saturation current, Q3's leakage) and the
// 1N270. They are set so that the rest voltages land on those GGG publishes for its germanium build: collectors
// 3.4 V, Q1 1.7 V base and 1.6 V emitter, Q2's emitter 1.4 V. For Q3 it gives 4.2 V, a device with hardly any leakage;
// other builders measure 2 V. Here it sits between the two.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class ToneBender3
{
public:
    struct Params { double volume = 0.5, tone = 0.5, fuzz = 0.7; };      // 0..1; tone 1 = the bright end

    void prepare (double rate)
    {
        c = CircuitStage(); build(); c.finalise (rate);
        slew = 32.0 / (0.02 * rate); volStep = 1.0 / (0.01 * rate);
        now = want; apply(); c.settle (rate); rest = c.rest(); reset();
    }
    void reset() { now = want; apply(); vol = want.volume; c.toRest (rest); }
    // every 32 samples or so: the two pots inside the circuit glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        const Params was = now;
        auto glide = [this] (double& a, double b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); };
        glide (now.fuzz, p.fuzz); glide (now.tone, p.tone);
        if (now.fuzz != was.fuzz || now.tone != was.tone) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        vol += std::clamp (want.volume - vol, -volStep, volStep);
        return -vol * c.process (-x, nVol);
    }
    double volts (const char* node) { return c.nodeVoltage (node); }

private:
    void apply()
    {
        c.setResistance (rFuzz, std::max (100.0, 100e3 * (1.0 - std::clamp (now.fuzz, 0.0, 1.0))));
        const double t = std::clamp (now.tone, 0.0, 1.0);
        c.setResistance (rFull, std::max (10.0, 100e3 * t)); c.setResistance (rThin, std::max (10.0, 100e3 * (1.0 - t)));
        c.rebuild();
    }
    void build()
    {
        static constexpr double kIs = 1.0e-6, kBr = 8.0;                        // germanium: 0.1 to 0.2 V from base to emitter
        auto& k = c;
        k.setInput ("in", 1.0e3); k.addRail ("v", 9.4);
        k.addResistor ("in", "0", 1.5e6); k.addCapacitor ("in", "b1", 0.1e-6);
        k.addResistor ("v", "b1", 220e3); k.addResistor ("b1", "0", 47e3); k.addCapacitor ("c", "b1", 220e-12);
        k.addResistor ("v", "c", 10e3); k.addResistor ("e1", "0", 10e3); k.addResistor ("e2", "0", 3.3e3); k.addCapacitor ("e2", "0", 10e-6);
        k.addNPN ("b1", "c", "e1", kIs, 80.0, kBr); k.addNPN ("e1", "c", "e2", kIs, 80.0, kBr);
        k.addCapacitor ("c", "f", 0.22e-6); rFuzz = k.addResistor ("f", "b3", 30e3);
        k.addDiode ("0", "b3", 1.5e-6, 1.4);
        k.addResistor ("v", "m", 10e3); k.addResistor ("m", "0", 10e3); k.addResistor ("m", "c3", 18e3);
        k.addNPN ("b3", "c3", "0", kIs, 100.0, kBr); k.addCapacitor ("c3", "b3", 15e-12);
        // leakage from collector to base, which hardly follows the collector: from the supply, not a feedback path
        k.addResistor ("v", "b1", 3.3e6); k.addResistor ("v", "b3", kLeak);
        k.addCapacitor ("m", "t1", 0.1e-6); k.addCapacitor ("c3", "t2", 2.2e-9); k.addResistor ("t2", "0", 10e3);
        rFull = k.addResistor ("t1", "w", 50e3); rThin = k.addResistor ("w", "t2", 50e3);
        k.addResistor ("w", "o", 220e3); k.addResistor ("o", "0", 100e3);
        nVol = k.node ("o"); built = true;
    }
    static constexpr double kLeak = 4.3e6;                       // about 2 uA: Q3 rests at 2.7 V
    CircuitStage c; CircuitStage::Rest rest; Params now, want;
    double slew = 0.05, volStep = 0.001, vol = 0.5; bool built = false;
    int rFuzz = 0, rFull = 0, rThin = 0, nVol = 0;
};

} // namespace decade
