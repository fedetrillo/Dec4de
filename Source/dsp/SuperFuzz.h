// SuperFuzz.h - six silicon transistors, a full-wave rectifier and two germanium diodes (Unicord drawing 68-04-06, June 1968).
//
//   in        10u, 22k -> Q1: 47k and 2n on the collector, 1k8 in the emitter; Q2 follows it, and feeds the base of Q1 back through
//             470k (what biases it) and 10u + 47k, with 0.1u to ground in the middle: only the lows go back
//   EXPANDER  10u, 50k over 3k3 -> Q3 with 10k above and 10k below: the note, and the note upside down
//   octave    10u and 470 to the bases of Q4 and Q5, which share collector and emitter: each takes one half of the wave, so what comes out
//             goes by twice as fast. 100k and 22k bias each one, and a 10k trimmer between the two 22k evens them out: OCTAVE here
//   clipping  10u into two DA-90 to ground, 10u
//   TONE      47k over 10k, all of it but quieter, or 22k, 0.1u and 10k with 1n across: the middle scooped out
//   BALANCE   50k, and Q6 (100k over 15k, 10k over 1k): ten times more
//
// Not on the drawing: the transistors (beta 200), the diodes (small germanium: 0.2 uA, 1.3, and 60 ohms), the guitar
// (10k in front) and a cable behind (1n), which rounds the needles that the scoop leaves at each edge of the wave.
// The trimmer stands in the middle, where the note itself all but goes and the octave stays; away from there it only changes the last
// of a dying note. Added instead: OCTAVE, more resistance in front of Q5. At 10 it is the drawing's 470 ohms; at 0 Q5 hears next to nothing,
// and Q4 alone makes an ordinary fuzz.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class SuperFuzz
{
public:
    struct Params { double balance = 0.5, expander = 1.0, octave = 1.0; bool scoop = true; };      // 0..1

    void prepare (double rate)
    {
        slew = 32.0 / (0.03 * rate); build (rate);
        now = want; side = now.scoop ? 1.0 : 0.0; apply(); restMid = calm (mid, rate); built = true; reset();
    }
    void reset() { now = want; side = now.scoop ? 1.0 : 0.0; apply(); front.toRest (restFront); mid.toRest (restMid); last.toRest (restLast); }   // no pot is in the way of the bias
    // every 32 samples or so: the pots glide, and the switch crosses over
    void set (const Params& p)
    {
        want = p; if (! built) return;
        bool moved = false; const auto glide = [&] (double& a, double b) { if (a != b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); moved = true; } };
        glide (now.balance, p.balance); glide (now.expander, p.expander); glide (now.octave, p.octave); glide (side, p.scoop ? 1.0 : 0.0); now.scoop = p.scoop;
        if (moved) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return last.process (mid.process (front.process (x, nTop), nWiper), nOut); }
    double volts (int stage, const char* node) { return (stage == 0 ? front : stage == 1 ? mid : last).nodeVoltage (node); }

private:
    static constexpr double kIs = 1e-14, kBf = 200.0, kBr = 4.0, kV = 9.0, kPot = 50e3, kLoad = 12.4e3;      // kLoad: what the base of Q6 is for BALANCE
    void apply()
    {
        const auto pot = [this] (int top, int bottom, double ohms, double at) { at = std::clamp (at, 0.0, 1.0); mid.setResistance (top, 1.0 + ohms * (1.0 - at)); mid.setResistance (bottom, 1.0 + ohms * at); };
        pot (rExpTop, rExpBot, kPot, now.expander); pot (rBalTop, rBalBot, kPot, now.balance);
        mid.setResistance (rOct, 470.0 * std::pow (10.0, 3.33 * std::pow (1.0 - std::clamp (now.octave, 0.0, 1.0), 0.6)));
        mid.setResistance (rScoop, std::pow (10.0, 8.0 * (1.0 - side))); mid.setResistance (rFull, std::pow (10.0, 8.0 * side)); mid.rebuild();
    }
    static void bjt (CircuitStage& k, const char* b, const char* c, const char* e) { k.addNPN (b, c, e, kIs, kBf, kBr); }
    // long steps to get there, then the real ones, since the long ones leave the 1n of the scoop swinging
    static CircuitStage::Rest calm (CircuitStage& k, double rate) { k.settle (rate, 60.0); for (int i = 0; i < (int) (0.6 * rate); ++i) k.process (0.0, CircuitStage::GND); return k.rest(); }
    void build (double rate)
    {
        built = false; front = mid = last = CircuitStage();
        {
            auto& k = front; k.addRail ("v", kV); k.setInput ("in", 32e3); k.addCapacitor ("in", "b1", 10e-6); k.addResistor ("b1", "0", 100e3); k.addResistor ("b1", "f", 100e3); k.addResistor ("v", "c1", 47e3); k.addCapacitor ("v", "c1", 2e-9);
            k.addResistor ("e1", "0", 1.8e3); bjt (k, "b1", "c1", "e1"); bjt (k, "c1", "v", "e2"); k.addResistor ("e2", "0", 10e3); k.addResistor ("e2", "f", 470e3); k.addCapacitor ("f", "0", 0.1e-6);
            k.addCapacitor ("e2", "g", 10e-6); k.addResistor ("g", "f", 47e3); k.addCapacitor ("e2", "top", 10e-6); k.addResistor ("top", "0", 53.3e3); nTop = k.node ("top"); k.finalise (rate); restFront = calm (k, rate);
        }
        {
            auto& k = mid; k.addRail ("v", kV); k.setInput ("top", 300.0); rExpTop = k.addResistor ("top", "w", 1.0); rExpBot = k.addResistor ("w", "x", kPot); k.addResistor ("x", "0", 3.3e3);
            k.addCapacitor ("w", "b3", 10e-6); k.addResistor ("v", "b3", 220e3); k.addResistor ("b3", "0", 150e3); k.addResistor ("v", "c3", 10e3); k.addResistor ("e3", "0", 10e3); bjt (k, "b3", "c3", "e3");
            k.addCapacitor ("c3", "h", 10e-6); k.addResistor ("h", "b4", 470.0); k.addResistor ("v", "b4", 100e3); k.addResistor ("b4", "0", 27e3);
            k.addCapacitor ("e3", "i", 10e-6); rOct = k.addResistor ("i", "b5", 470.0); k.addResistor ("v", "b5", 100e3); k.addResistor ("b5", "0", 27e3);
            bjt (k, "b4", "c", "e"); bjt (k, "b5", "c", "e"); k.addResistor ("e", "0", 1.8e3); k.addCapacitor ("e", "0", 10e-6); k.addResistor ("v", "c", 10e3);
            k.addCapacitor ("c", "d", 10e-6); k.addResistor ("d", "dd", 60.0); k.addDiodePair ("dd", "0", 0.2e-6, 1.3); k.addCapacitor ("d", "n", 10e-6);
            k.addResistor ("n", "full", 47e3); k.addResistor ("full", "0", 10e3); k.addResistor ("n", "m", 22e3); k.addCapacitor ("m", "0", 0.1e-6); k.addResistor ("m", "s", 10e3); k.addCapacitor ("n", "s", 1e-9);
            rScoop = k.addResistor ("s", "p", 1.0); rFull = k.addResistor ("full", "p", 1e8); rBalTop = k.addResistor ("p", "wiper", 25e3); rBalBot = k.addResistor ("wiper", "0", 25e3); k.addResistor ("wiper", "0", kLoad); nWiper = k.node ("wiper"); k.finalise (rate);
        }
        {   // 1u at the output instead of 10u: it still passes 2 Hz, and is back at once after a loud note
            auto& k = last; k.addRail ("v", kV); k.setInput ("in", 1.0); k.addCapacitor ("in", "b6", 10e-6); k.addResistor ("v", "b6", 100e3); k.addResistor ("b6", "0", 15e3); k.addResistor ("v", "c6", 10e3); k.addResistor ("e6", "0", 1e3); bjt (k, "b6", "c6", "e6");
            k.addCapacitor ("c6", "o", 1e-6); k.addResistor ("o", "0", 100e3); k.addCapacitor ("o", "0", 1e-9); nOut = k.node ("o"); k.finalise (rate); restLast = calm (k, rate);
        }
    }
    CircuitStage front, mid, last; CircuitStage::Rest restFront, restMid, restLast; Params now, want;
    double slew = 0.05, side = 1.0; bool built = false;
    int nTop = 0, nWiper = 0, nOut = 0, rExpTop = 0, rExpBot = 0, rBalTop = 0, rBalBot = 0, rOct = 0, rScoop = 0, rFull = 0;
};
} // namespace decade
