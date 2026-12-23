// BlackSheep.h - three silicon transistors: a treble booster, or the same one pushing two more into a fuzz with two voices
// (Roland AF-100 Bee Baa, as R.G. Keen drew it in 1996).
//
//   in        SUSTAIN (100k over 1k) and BOOSTER (100k over 10k) side by side; the switch takes the wiper of one or of the other
//   Q1        1k, 1u, 100k over 18k, 100p from collector to base, 10k above and 1k8 with 10u below, on the 9 volts through 1k and 47u
//   BOOSTER   220k, 6.8n and 10k, straight to the output: hardly any lows
//   FUZZ      1u -> Q2 (100k over 15k, 10k, 1k5 with 10u) with 4.7n from collector to base, which slants the edges of the square -> 1u -> Q3, the same without it
//   voices    SCOOP: 2.2n beside 47k and 22k with 0.1u to ground between them. FULL: 33k over 10k, with 2.2n and 47k across the 33k
//   TONE      100k to ground, 2.2n from its top to its wiper: up, nothing; down, the cap takes the treble to ground
//   VOLUME    68k, 100k, 47k to the output. It stays there with the booster, and takes a little from it
//
// Not on the drawing: the transistors (beta 300 for the 2SC644, 200 for the 2SC828s), the guitar (10k in front), what comes behind (1M and 500p),
// the law of the pots (VOLUME logarithmic, the others linear), and 1M on each side of the switch, so that it does not thump.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class BlackSheep
{
public:
    struct Params { double sustain = 0.7, tone = 0.6, volume = 0.5, boost = 0.7; bool fuzz = true, scoop = false; };      // 0..1

    void prepare (double rate)
    {
        slew = 32.0 / (0.03 * rate); build (rate); built = true; reset();
    }
    void reset() { now = want; effect = now.fuzz ? 1.0 : 0.0; voice = now.scoop ? 1.0 : 0.0; apply(); k.toRest (rest); }      // no pot is in the way of the bias
    // every 32 samples or so: the pots glide, and the switches cross over
    void set (const Params& p)
    {
        want = p; if (! built) return;
        bool moved = false; const auto glide = [&] (double& a, double b) { if (a != b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); moved = true; } };
        glide (now.sustain, p.sustain); glide (now.tone, p.tone); glide (now.volume, p.volume); glide (now.boost, p.boost); glide (effect, p.fuzz ? 1.0 : 0.0); glide (voice, p.scoop ? 1.0 : 0.0);
        now.fuzz = p.fuzz; now.scoop = p.scoop; if (moved) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return k.process (x, nOut); }
    double volts (const char* node) { return k.nodeVoltage (node); }
    int iterations() const { return k.lastIterations(); }

private:
    static constexpr double kPot = 100e3;
    void apply()
    {
        const auto pot = [this] (int top, int bottom, double at) { at = std::clamp (at, 0.0, 1.0); k.setResistance (top, 1.0 + kPot * (1.0 - at)); k.setResistance (bottom, 1.0 + kPot * at); };
        const auto way = [this] (int r, double on) { k.setResistance (r, std::pow (10.0, 11.0 * (1.0 - on))); };      // open is 100 G: Q2 and Q3 make ten thousand times more of what leaks
        pot (rSus, rSus + 1, now.sustain); pot (rBoost, rBoost + 1, now.boost); pot (rTone, rTone + 1, now.tone); pot (rVol, rVol + 1, (std::pow (32.0, now.volume) - 1.0) / 31.0);
        way (rInFuzz, effect); way (rToFuzz, effect); way (rInBoost, 1.0 - effect); way (rToBoost, 1.0 - effect); way (rScoop, voice); way (rFull, 1.0 - voice); k.rebuild();
    }
    int potBetween (const char* top, const char* wiper, const char* bottom) { const int r = k.addResistor (top, wiper, 0.5 * kPot); k.addResistor (wiper, bottom, 0.5 * kPot); return r; }
    void build (double rate)
    {
        built = false; k = CircuitStage(); k.addRail ("v", 9.0); k.setInput ("in", 10e3);
        rSus = potBetween ("in", "sw", "sb"); k.addResistor ("sb", "0", 1e3); rBoost = potBetween ("in", "bw", "bb"); k.addResistor ("bb", "0", 10e3);
        rInFuzz = k.addResistor ("sw", "i", 1.0); rInBoost = k.addResistor ("bw", "i", 1.0); k.addResistor ("i", "i1", 1e3); k.addCapacitor ("i1", "b1", 1e-6);
        k.addResistor ("v", "v1", 1e3); k.addCapacitor ("v1", "0", 47e-6); k.addResistor ("v1", "b1", 100e3); k.addResistor ("b1", "0", 18e3); k.addResistor ("v1", "c1", 10e3); k.addCapacitor ("c1", "b1", 100e-12);
        k.addNPN ("b1", "c1", "e1", 1e-14, 300.0, 4.0); k.addResistor ("e1", "0", 1.8e3); k.addCapacitor ("e1", "0", 10e-6); k.addCapacitor ("c1", "s", 1e-6); k.addResistor ("s", "0", 1e6);
        rToBoost = k.addResistor ("s", "t", 1.0); k.addResistor ("t", "0", 220e3); k.addCapacitor ("t", "t1", 6.8e-9); k.addResistor ("t1", "out", 10e3);
        rToFuzz = k.addResistor ("s", "f", 1.0); k.addResistor ("f", "0", 1e6); k.addCapacitor ("f", "b2", 1e-6);
        const auto stage = [this] (const char* b, const char* c, const char* e) { k.addResistor ("v", b, 100e3); k.addResistor (b, "0", 15e3); k.addResistor ("v", c, 10e3); k.addNPN (b, c, e, 1e-14, 200.0, 4.0); k.addResistor (e, "0", 1.5e3); k.addCapacitor (e, "0", 10e-6); };
        stage ("b2", "c2", "e2"); k.addCapacitor ("c2", "b2", 4.7e-9); k.addCapacitor ("c2", "b3", 1e-6); stage ("b3", "c3", "e3"); k.addCapacitor ("c3", "a", 1e-6);
        k.addCapacitor ("a", "n", 2.2e-9); k.addResistor ("a", "m", 47e3); k.addResistor ("m", "n", 22e3); k.addCapacitor ("m", "0", 0.1e-6);
        k.addResistor ("a", "d", 33e3); k.addResistor ("d", "0", 10e3); k.addCapacitor ("a", "a1", 2.2e-9); k.addResistor ("a1", "d", 47e3);
        rScoop = k.addResistor ("n", "p", 1.0); rFull = k.addResistor ("d", "p", 1.0); rTone = potBetween ("p", "w", "0"); k.addCapacitor ("p", "w", 2.2e-9);
        k.addResistor ("p", "q", 68e3); rVol = potBetween ("q", "y", "0"); k.addResistor ("y", "out", 47e3); k.addResistor ("out", "0", 1e6); k.addCapacitor ("out", "0", 500e-12); nOut = k.node ("out");
        k.finalise (rate); now = want; effect = voice = 1.0; apply();      // not with every switch closed, which would lead Q3 back to Q2
        k.settle (rate, 20.0); for (int i = 0; i < (int) (0.2 * rate); ++i) k.process (0.0, CircuitStage::GND); rest = k.rest();
    }
    CircuitStage k; CircuitStage::Rest rest; Params now, want;
    double slew = 0.05, effect = 1.0, voice = 0.0; bool built = false;
    int nOut = 0, rSus = 0, rBoost = 0, rTone = 0, rVol = 0, rInFuzz = 0, rInBoost = 0, rToFuzz = 0, rToBoost = 0, rScoop = 0, rFull = 0;
};
} // namespace decade
