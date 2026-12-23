// FrenchToast.h - four silicon transistors: a splitter whose two halves meet in two germanium diodes, which is the octave, and a clipper with a tone
// (the Foxx Tone Machine as Justin Philpott drew it in 1997, which is the drawing that goes round for the Danelectro DJ-13 French Toast).
//
//   Q1, Q2    0.1u, 47k above, 1k; straight into Q2 with 4k7 above and 4k7 below: the note comes out of it twice, one upside down. The base takes its rest
//             from half of Q2's emitter (100k, 100k, 0.1u) through 47k, with 1n across
//   OCTAVE    10u and 100k from each half, a 1N34A from each up to one point that hangs from the 9 volts by 100k: it follows whichever half is lower, so the
//             note comes out folded, an octave up. Switched off, the emitter's diode hangs loose and only the collector's half goes through
//   DIST      10u, 50k over 220, 10u
//   Q3        150k over 15k, 10k, 1k with 10u; 10u, then two 1N34As to ground
//   EQ        3.3n to one end of 50k; 22k, 47n to ground and 4k7 to the other
//   Q4        10u, 470k over 47k, 10k, 1k5; 10u and LEVEL, 50k, to the output
//
// Not on the drawing: the transistors (beta 300 for the 2N3565), the diodes (0.29 V at 1 mA), the guitar (10k in front), what comes behind (1M and 500p),
// and the law of the pots (LEVEL logarithmic, the others linear).
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class FrenchToast
{
public:
    struct Params { double level = 0.6, dist = 0.7, eq = 0.5; bool octave = true; };      // 0..1

    void prepare (double rate)
    {
        slew = 32.0 / (0.03 * rate); warm = (int) (0.02 * rate); cross = (int) (0.03 * rate); built = false;
        for (int s = 0; s < 2; ++s) build (way[s], s == 1, rate);
        built = true; reset();
    }
    void reset() { now = want; on = now.octave ? 1 : 0; turning = -1; for (auto& w : way) { apply (w); w.toRest(); } }      // no pot is in the way of the bias
    // every 32 samples or so: the pots glide. The switch moves what the diodes hang from by a volt and a half, which in the original is a thump:
    // here the other circuit starts from its rest, listens for 20 ms and takes over in 30
    void set (const Params& p)
    {
        want = p; if (! built) return;
        bool moved = false; const auto glide = [&] (double& a, double b) { if (a != b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); moved = true; } };
        glide (now.level, p.level); glide (now.dist, p.dist); glide (now.eq, p.eq); now.octave = p.octave;
        if (moved) { apply (way[on]); if (turning >= 0) apply (way[1 - on]); }
        if (turning < 0 && on != (p.octave ? 1 : 0)) { apply (way[1 - on]); way[1 - on].toRest(); turning = 0; }
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const double y = way[on].process (x); if (turning < 0) return y;
        const double z = way[1 - on].process (x), t = std::clamp ((double) (turning - warm) / cross, 0.0, 1.0);
        if (++turning > warm + cross) { on = 1 - on; turning = -1; }
        return y + (z - y) * t;
    }
    double volts (const char* node) { auto& w = way[on]; return std::string (node).back() == '4' ? w.last.nodeVoltage (node) : w.k.nodeVoltage (node); }
    int iterations() const { return way[on].k.lastIterations(); }

private:
    static constexpr double kPot = 50e3;
    // Two pieces: Q4 has the tone of its own, fed by the voltage on the diodes; the first piece sees a copy of the tone with a resistor for Q4
    struct Way
    {
        CircuitStage k, last; CircuitStage::Rest r0, r1; int rDist = 0, rEq = 0, rEq2 = 0, rLevel = 0, nA = 0, nOut = 0;
        double process (double x) { return last.process (k.process (x, nA), nOut); }
        void toRest() { k.toRest (r0); last.toRest (r1); }
    } way[2];
    void apply (Way& w)
    {
        const auto pot = [] (CircuitStage& k, int top, double at) { at = std::clamp (at, 0.0, 1.0); k.setResistance (top, 1.0 + kPot * (1.0 - at)); k.setResistance (top + 1, 1.0 + kPot * at); };
        pot (w.k, w.rDist, now.dist); pot (w.k, w.rEq, now.eq); w.k.rebuild(); pot (w.last, w.rEq2, now.eq); pot (w.last, w.rLevel, (std::pow (32.0, now.level) - 1.0) / 31.0); w.last.rebuild();
    }
    static int potBetween (CircuitStage& k, const char* top, const char* wiper, const char* bottom) { const int r = k.addResistor (top, wiper, 0.5 * kPot); k.addResistor (wiper, bottom, 0.5 * kPot); return r; }
    static void transistor (CircuitStage& k, const char* b, const char* c, const char* e) { k.addNPN (b, c, e, 1e-14, 300.0, 4.0); }
    static void diode (CircuitStage& k, const char* a, const char* c) { k.addDiode (a, c, 2e-7, 1.3); }
    static int tone (CircuitStage& k)
    {
        k.addCapacitor ("a", "t", 3.3e-9); k.addResistor ("a", "l", 22e3); k.addCapacitor ("l", "0", 47e-9); k.addResistor ("l", "u", 4.7e3); return potBetween (k, "t", "x", "u");
    }
    void build (Way& w, bool octave, double rate)
    {
        auto& k = w.k; k = CircuitStage(); k.addRail ("v", 9.0); k.setInput ("in", 10e3);
        k.addCapacitor ("in", "b1", 0.1e-6); k.addResistor ("v", "c1", 47e3); k.addResistor ("e1", "0", 1e3); transistor (k, "b1", "c1", "e1");
        k.addResistor ("v", "c2", 4.7e3); k.addResistor ("e2", "0", 4.7e3); transistor (k, "c1", "c2", "e2");
        k.addCapacitor ("b1", "e2", 1e-9); k.addResistor ("e2", "m", 100e3); k.addResistor ("m", "0", 100e3); k.addCapacitor ("m", "0", 0.1e-6); k.addResistor ("m", "b1", 47e3);
        k.addCapacitor ("c2", "h1", 10e-6); k.addResistor ("h1", "0", 100e3); k.addCapacitor ("e2", "h2", 10e-6); k.addResistor ("h2", "0", 100e3);
        k.addResistor ("v", "o", 100e3); diode (k, "o", "h1"); if (octave) diode (k, "o", "h2");
        k.addCapacitor ("o", "p", 10e-6); w.rDist = potBetween (k, "p", "w", "q"); k.addResistor ("q", "0", 220.0); k.addCapacitor ("w", "b3", 10e-6);
        k.addResistor ("v", "b3", 150e3); k.addResistor ("b3", "0", 15e3); k.addResistor ("v", "c3", 10e3); k.addResistor ("e3", "0", 1e3); k.addCapacitor ("e3", "0", 10e-6); transistor (k, "b3", "c3", "e3");
        k.addCapacitor ("c3", "a", 10e-6); k.addDiodePair ("a", "0", 2e-7, 1.3); w.rEq = tone (k); k.addResistor ("x", "0", 40e3); w.nA = k.node ("a");
        auto& l = w.last; l = CircuitStage(); l.addRail ("v", 9.0); l.setInput ("a", 1.0); w.rEq2 = tone (l); l.addCapacitor ("x", "b4", 10e-6);
        l.addResistor ("v", "b4", 470e3); l.addResistor ("b4", "0", 47e3); l.addResistor ("v", "c4", 10e3); l.addResistor ("e4", "0", 1.5e3); transistor (l, "b4", "c4", "e4");
        l.addCapacitor ("c4", "y", 10e-6); w.rLevel = potBetween (l, "y", "out", "0"); l.addResistor ("out", "0", 1e6); l.addCapacitor ("out", "0", 500e-12); w.nOut = l.node ("out");
        k.finalise (rate); l.finalise (rate); now = want; apply (w); k.settle (rate, 20.0); l.settle (rate, 20.0);
        for (int i = 0; i < (int) (0.2 * rate); ++i) { k.process (0.0, CircuitStage::GND); l.process (0.0, CircuitStage::GND); } w.r0 = k.rest(); w.r1 = l.rest();
    }
    Params now, want; double slew = 0.05; int warm = 0, cross = 1, on = 1, turning = -1; bool built = false;
};
} // namespace decade
