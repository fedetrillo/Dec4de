// BuzzTone.h - three germanium 2N2613 and 3 V (Selmer Buzz Tone, 1966, factory drawing 2517).
//
//   in      27k, 25u -> Q1: 39k over 15k on the base, 1k in the emitter with nothing across it, 2k2 load: gain of about two, clean
//   DEPTH   50u and a 25k rheostat in series: it feeds Q2 with more or less current
//   Q2      its own collector biases the base through 22k; 1k load, emitter on ground
//   Q3      25u, the same again with 15k and 1k5
//   out     50u into VOLUME 100k log; 1u here, which still passes 2 Hz and does not drift for seconds after a loud note
//
// The transistors are PNP on a positive ground; here all of it is upside down, and the signal turned over at both ends. Not on the drawing:
// the transistors (beta 120 and 20 pF, the data sheet's; 0.8 uA) and their leakage, 1.5 uA into each base, which hardly matters with so much feedback around Q2 and Q3.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class BuzzTone
{
public:
    struct Params { double depth = 1.0, volume = 0.5; };      // 0..1

    void prepare (double rate) { c = CircuitStage(); build(); c.finalise (rate); slew = 32.0 / (0.03 * rate); now = want; apply(); c.settle (rate, 15.0); rest = c.rest(); reset(); }
    void reset() { now = want; apply(); c.toRest (rest); }   // no pot is in the way of the bias
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        const auto glide = [this] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); return true; };
        glide (now.volume, p.volume); if (glide (now.depth, p.depth)) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return -audio (now.volume) * c.process (-x, nOut); }
    double volts (const char* node) { return c.nodeVoltage (node); }

private:
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    void apply() { c.setResistance (rDepth, 1.0 + 25e3 * (1.0 - std::clamp (now.depth, 0.0, 1.0))); c.rebuild(); }
    void build()
    {
        static constexpr double kIs = 0.8e-6, kBf = 120.0, kBr = 10.0, kCb = 20e-12, kFar = 300.0, kLeak = 1.5e-6;      // kFar: a battery so far away that a resistor from it is a source of current
        auto& k = c;
        k.setInput ("in", 27e3); k.addRail ("v", 3.0); k.addRail ("far", kFar);
        k.addCapacitor ("in", "b1", 25e-6); k.addResistor ("v", "b1", 39e3); k.addResistor ("b1", "0", 15e3); k.addNPN ("b1", "c1", "e1", kIs, kBf, kBr); k.addResistor ("e1", "0", 1e3); k.addResistor ("v", "c1", 2.2e3);
        k.addCapacitor ("c1", "d", 50e-6); rDepth = k.addResistor ("d", "b2", 12.5e3);
        k.addResistor ("c2", "b2", 22e3); k.addNPN ("b2", "c2", "0", kIs, kBf, kBr); k.addResistor ("v", "c2", 1e3);
        k.addCapacitor ("c2", "b3", 25e-6); k.addResistor ("c3", "b3", 15e3); k.addNPN ("b3", "c3", "0", kIs, kBf, kBr); k.addResistor ("v", "c3", 1.5e3);
        k.addCapacitor ("c3", "o", 1e-6); k.addResistor ("o", "0", 100e3); nOut = k.node ("o");
        for (const char* n : { "1", "2", "3" }) { const std::string b = std::string ("b") + n, col = std::string ("c") + n; k.addCapacitor (col, b, kCb); k.addResistor ("far", b, kFar / kLeak); }
        built = true;
    }
    CircuitStage c; CircuitStage::Rest rest; Params now, want; double slew = 0.05; bool built = false; int rDepth = 0, nOut = 0;
};
} // namespace decade
