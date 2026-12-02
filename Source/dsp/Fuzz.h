// Fuzz.h - germanium two-transistor fuzz, solved at component level.
//
// Core: the classic two-transistor germanium fuzz (Q1 common emitter, Q2 with
// 100k DC feedback from its emitter to Q1's base, 1k "fuzz" pot with a 20 uF
// bypass on Q2's emitter, 470 R / 8k2 output divider), simulated as its NPN
// mirror image (identical behaviour to the PNP / positive-ground original).
//
// Wild extras, in the spirit of "starve and destabilise" fuzzes:
//   DRIVE - the emitter bypass pot (how much AC feedback is removed)
//   GATE  - steals Q1's base bias to ground: high settings choke the decay
//           into a sputtering, velcro-like gate
//   STAB  - starves the supply through a resistor into a 100 uF reservoir:
//           the bias sags with every note, low settings get unstable and spitty
//
// Germanium-ish transistor parameters: leaky (high Is), beta ~70 / ~110.

#pragma once
#include "CircuitStage.h"

namespace decade
{

class Fuzz
{
public:
    struct Params { double drive = 0.8, gate = 0.3, stab = 0.7; };

    void prepare (double sampleRate)
    {
        c = CircuitStage();
        c.setInput ("in", 3.0e3);                         // guitar-ish source impedance
        c.addRail ("vcc", 9.0);
        rStab = c.addResistor ("vcc", "vs", 50.0);         // STAB: supply starve
        c.addCapacitor ("vs", "0", 100e-6);                // supply reservoir
        c.addCapacitor ("in", "b1", 2.2e-6);               // C1
        c.addResistor ("vs", "c1", 33e3);                  // R1
        c.addResistor ("vs", "nx", 470.0);                 // R3
        c.addResistor ("nx", "c2", 8.2e3);                 // R4
        c.addResistor ("e2", "b1", 100e3);                 // feedback
        rFuzzTop = c.addResistor ("e2", "w", 100.0);       // 1k fuzz pot, top half
        rFuzzBot = c.addResistor ("w", "0", 900.0);        //              bottom half
        c.addCapacitor ("w", "0", 20e-6);                  // C2 bypass on the wiper
        rGate = c.addResistor ("b1", "0", 4.7e6);          // GATE: bias steal
        c.addNPN ("b1", "c1", "0", 5e-7, 70.0, 3.0, 1.15); // Q1
        c.addNPN ("c1", "c2", "e2", 5e-7, 110.0, 3.0, 1.15); // Q2
        c.addCapacitor ("nx", "out", 10e-9);               // C3
        c.addResistor ("out", "0", 100e3);                 // volume pot load
        outNode = c.node ("out");
        c.finalise (sampleRate);
        applied = Params(); applied.drive = applied.gate = applied.stab = -1.0;
        setParams (Params());
        c.settle (sampleRate);
    }

    void setParams (const Params& np)
    {
        bool dirty = false;
        auto changed = [] (double a, double b) { return std::abs (a - b) > 1e-6; };
        if (changed (np.drive, applied.drive))
        {
            double d = std::clamp (np.drive, 0.0, 1.0);
            c.setResistance (rFuzzTop, 1000.0 * (1.0 - d) + 2.0);
            c.setResistance (rFuzzBot, 1000.0 * d + 2.0);
            dirty = true;
        }
        if (changed (np.gate, applied.gate))
        {
            // 4.7 M (no gating) down to ~8 k (choked)
            double g = std::clamp (np.gate, 0.0, 1.0);
            c.setResistance (rGate, 4.7e6 * std::pow (8e3 / 4.7e6, g));
            dirty = true;
        }
        if (changed (np.stab, applied.stab))
        {
            // STAB high = stable (50 R), low = starved (6 k)
            double s = std::clamp (np.stab, 0.0, 1.0);
            c.setResistance (rStab, 6000.0 * std::pow (50.0 / 6000.0, s));
            dirty = true;
        }
        applied = np;
        if (dirty) c.rebuild();
    }

    inline double process (double vin) { return c.process (vin, outNode); }

    CircuitStage& stage() { return c; }

private:
    CircuitStage c;
    int outNode = -1, rStab = 0, rFuzzTop = 0, rFuzzBot = 0, rGate = 0;
    Params applied;
};

} // namespace decade
