// Punkifier.h - a fuzz and a distortion side by side, with a pot from one to the other (DOD FX76 drawing).
//
//   in      10k, 47n, 120p, a J201 follower into 10k; 0.22u and the J201 that switches the effect
//   fuzz    22n, 2k, two 2N5088 with 1M and 120p from collector to base and 22M up to the supply: 10k above the first, 220k above the
//           second. 0.22u and 1k into two 1N4148 and 47n: those 220k can hardly fill the 47n, so this side is dark and lopsided
//   SLAM    10n, 470k, half a 1458 with 1M and 25p over 47k, 56n and the 500k pot: 3 to 22 times. 4.7u, 1k, 1n and two 1N4148
//   PUNK    100k between the two pairs of diodes, the fuzz at the CCW end as the drawing says; the wiper by 4.7u into a follower
//   SPIKES  22k and half a 4558 with 47k and 50p, the 100k pot between its inputs, the wiper through 4k7 and 33n to ground: towards one end
//           it takes the treble away, towards the other it gives up to ten times more
//   MENACE  4.7u, 100k, 0.22u, an emitter follower, 4.7u and 100 ohms
//
// AC around the 4.5 V bias, except the two transistors, which have their real supply. The followers never clip here, so they are linear.
// Not on the drawing: the resistors that bias the gate of the input, the follower after PUNK and the base of the output (1M and 470k here), the curves of the pots
// (MENACE logarithmic, SLAM backwards so that the gain grows evenly, the others straight), the J201 (1k2 as a follower, 700 ohms as a
// switch), the transistors (beta 400) and the guitar (10k in front).
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class Punkifier
{
public:
    struct Params { double punk = 0.5, slam = 0.6, spikes = 0.5, menace = 0.5; };      // 0..1

    void prepare (double rate) { slew = 32.0 / (0.03 * rate); build (rate); now = want; apply (true, true); rest = calm (dirt, rate); built = true; reset(); }
    void reset() { now = want; level = audio (now.menace); apply (true, true); dirt.toRest (rest); tone.reset(); }      // no pot is in the way of the bias
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        const auto glide = [this] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); return true; };
        const bool punk = glide (now.punk, p.punk), slam = glide (now.slam, p.slam), spikes = glide (now.spikes, p.spikes);
        glide (now.menace, p.menace); level = audio (now.menace); if (punk || slam || spikes) apply (punk || slam, spikes);
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return level * tone.process (dirt.process (x, nWiper), nOut); }
    double volts (const char* node) { return dirt.nodeVoltage (node); }

private:
    static constexpr double kA = 2.0e4, kSat = 3.5, kRo = 50.0;
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    void apply (bool first, bool second)
    {
        const auto pot = [] (CircuitStage& k, int a, int b, double at) { at = std::clamp (at, 0.0, 1.0); k.setResistance (a, 1.0 + 100e3 * at); k.setResistance (b, 1.0 + 100e3 * (1.0 - at)); };
        if (first)  { pot (dirt, rFuzz, rDist, now.punk); dirt.setResistance (rSlam, 47e3 + 500e3 * audio (1.0 - now.slam)); dirt.rebuild(); }
        if (second) { pot (tone, rPlus, rMinus, now.spikes); tone.rebuild(); }
    }
    // long steps to get there, then the real ones. What the capacitors leave on the diodes would take minutes to go through them: here it goes at once
    CircuitStage::Rest calm (CircuitStage& k, double rate)
    {
        k.setResistance (rBleed, 1e3); k.rebuild(); k.settle (rate, 20.0); for (int i = 0; i < (int) (0.3 * rate); ++i) k.process (0.0, CircuitStage::GND);
        k.setResistance (rBleed, 1e12); k.rebuild(); return k.rest();
    }
    void build (double rate)
    {
        built = false; dirt = tone = CircuitStage();
        {
            auto& k = dirt; k.addRail ("v", 9.0);
            k.setInput ("in", 20e3); k.addCapacitor ("in", "g", 47e-9); k.addResistor ("g", "0", 1e6); k.addCapacitor ("g", "0", 120e-12); k.addLinearAmp ("g", "0", "s", 0.89, 1.1e3);
            k.addCapacitor ("s", "a", 0.22e-6); k.addResistor ("a", "0", 220e3); k.addResistor ("a", "n", 700.0); k.addResistor ("n", "0", 220e3);
            k.addCapacitor ("n", "i", 22e-9); k.addResistor ("i", "b1", 2e3); k.addResistor ("b1", "v", 22e6); k.addResistor ("b1", "c1", 1e6); k.addCapacitor ("b1", "c1", 120e-12); k.addResistor ("v", "c1", 10e3); k.addNPN ("b1", "c1", "0", 1e-14, 400.0, 4.0);
            k.addCapacitor ("c1", "b2", 22e-9); k.addResistor ("b2", "v", 22e6); k.addResistor ("b2", "c2", 1e6); k.addCapacitor ("b2", "c2", 120e-12); k.addResistor ("v", "c2", 220e3); k.addNPN ("b2", "c2", "0", 1e-14, 400.0, 4.0);
            k.addCapacitor ("c2", "j", 0.22e-6); k.addResistor ("j", "fuzz", 1e3); k.addCapacitor ("fuzz", "0", 47e-9); k.addDiodePair ("fuzz", "0", 2.52e-9, 1.752);
            k.addCapacitor ("n", "p", 10e-9); k.addResistor ("p", "0", 470e3); k.addOpAmp ("p", "m", "o", kA, kSat, kRo); k.addResistor ("m", "o", 1e6); k.addCapacitor ("m", "o", 25e-12); k.addCapacitor ("m", "q", 56e-9); rSlam = k.addResistor ("q", "0", 200e3);
            k.addCapacitor ("o", "r", 4.7e-6); k.addResistor ("r", "dist", 1e3); k.addCapacitor ("dist", "0", 1e-9); k.addDiodePair ("dist", "0", 2.52e-9, 1.752);
            rFuzz = k.addResistor ("fuzz", "w", 50e3); rDist = k.addResistor ("w", "dist", 50e3); rBleed = k.addResistor ("w", "0", 1e12); k.addCapacitor ("w", "x", 4.7e-6); k.addResistor ("x", "0", 470e3); nWiper = k.node ("x"); k.finalise (rate);
        }
        {
            auto& k = tone; k.setInput ("p", 22e3); k.addOpAmp ("p", "m", "o", kA, kSat, kRo); k.addResistor ("m", "o", 47e3); k.addCapacitor ("m", "o", 50e-12);
            rPlus = k.addResistor ("p", "w", 50e3); rMinus = k.addResistor ("w", "m", 50e3); k.addResistor ("w", "z", 4.7e3); k.addCapacitor ("z", "0", 33e-9);
            k.addCapacitor ("o", "l", 4.7e-6); k.addResistor ("l", "0", 100e3); nOut = k.node ("l"); k.finalise (rate);
        }
    }
    CircuitStage dirt, tone; CircuitStage::Rest rest; Params now, want; double slew = 0.05, level = 0.15; bool built = false;
    int rFuzz = 0, rDist = 0, rSlam = 0, rBleed = 0, rPlus = 0, rMinus = 0, nWiper = 0, nOut = 0;
};
} // namespace decade
