// BrassBass.h - a bass fuzz of 1971 that puts an octave of brass on top of the clean string: a ring of diodes and a transformer.
// (Maestro BB-1 Bass Brassmaster, from its service schematic as redrawn by Geofex.)
//
//   in      0.1u; Q1, 150k / 150k from its own collector, 12k and 390: gain of 25 at the collector, and the clean bass at its emitter by 1u to BASS, 10k
//   driver  0.1u, SENSITIVITY 10k, 0.1u; Q4, 1M5 from its collector, 12k and 150, with 0.05u to ground (the treble goes); straight to Q5,
//           2k2 above and below: two copies of the note, one upside down
//   ring    1u from each: the collector to one corner of a ring of four diodes, the emitter to the one across it and the centre tap; the
//           other two corners to the ends of the primary. Every swing, up or down, drives the core the same way: an octave, and never
//           over the drop of one diode, so that it is also a clipper
//   filter  0.01u over the secondary, 0.1u, a follower (220k / 220k, 2k2), that drives a twin T by its legs, into the base of a Darlington with gain
//           (1M5, 47k, 1k). The twin T goes round it, from behind its 0.05u back to the base: it only lets go at one note, and there the
//           horn honks, near 700 Hz. BRASS 2 puts 6k8 and 3k3 beside its 47k and 22k: only the top gets out, thin and much quieter. 150k to BRASS VOL.,
//           10k. HARMONIC 2 adds 82k from before the filter: the octave whole
//   out     10k from each volume, 1u, Q2 (470k, 10k, 470) and a follower, 4k7; 1u
//
// Added: BODY. As drawn, 0.1u into the 5k that Q1 shows takes 12 dB off the low E of the clean string; FULL makes that one 1u, and the two of 1u
// on the way to the mixer 4.7u. The brass gets the lows too, and speaks sooner down there.
//
// The redrawn schematic leaves the far end of the twin T in the air, and then it hardly filters. Builders found the line that is missing: from
// the junction of R28 and C12 up to that of C10 and R25 (freestompboxes.org, "the corrections", quoted on TalkBass); and it makes sense of it.
// The drawing says that the transformer is unknown and that a 10k CT to 10k CT serves: it is the 42TM018 the clones use, 5 H, 550 and 500 ohms.
// Estimated: its leakage (1 %), no saturation of the core, the transistors (beta 200; the Darlington, two of them), small silicon diodes, a bass of 10k.
// SENSITIVITY has no value on the drawing; 10k linear, as in the clones. Which way round 1 and 2 go on both switches is not on it either.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class BrassBass
{
public:
    struct Params { double brass = 0.5, sensitivity = 0.5, bass = 0.5; bool brass2 = false, harmonic2 = false, full = false; };      // 0..1

    void prepare (double rate)
    {
        now = want; slew = 32.0 / (0.03 * rate); flip = 32.0 / (0.02 * rate); ease = 1.0 - std::exp (-1.0 / (0.0004 * rate)); buildInput (rate); buildDriver (rate); buildFilter (rate); buildOutput (rate); built = true; reset();
    }
    void reset()
    {
        now = want; mix = 1.0; wake (on); pots(); levels(); for (int k = 0; k < 2; ++k) level[k] = toLevel[k];
        body (0.0); a.toRest (ra); b.toRest (rb); d.toRest (rd); body (low = now.full ? 1.0 : 0.0);      // the rest was found with the small ones
    }
    // every 32 samples or so: pots and switches glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        const auto glide = [] (double& x, double to, double step) { if (x == to) return false; x = std::abs (to - x) <= step ? to : x + (to > x ? step : -step); return true; };
        bool in = glide (now.sensitivity, p.sensitivity, slew); in = glide (now.bass, p.bass, slew) || in; if (in) pots();
        if (glide (low, p.full ? 1.0 : 0.0, flip)) body (low);
        if (mix >= 1.0 && (p.brass2 != now.brass2 || p.harmonic2 != now.harmonic2)) { now.brass2 = p.brass2; now.harmonic2 = p.harmonic2; wake (on = 1 - on); mix = 0.0; }
        glide (now.brass, p.brass, slew); glide (mix, 1.0, flip); levels();
    }
    // bass volts in, volts at the output jack
    double process (double x)
    {
        const double drive = a.process (x, nDrive), clean = a.nodeVoltage (nClean);
        const double ring = b.process (drive, nRing); double brass = 0.0;
        for (int k = 0; k < 2; ++k) { level[k] += ease * (toLevel[k] - level[k]); if (k == on || level[k] > 1e-7) brass += level[k] * f[k].process (ring, nBrass); }
        return d.process (0.5 * (clean + brass), nOut);      // both wipers by 10k: one source of 5k
    }
    double volts (int stage, const char* n) { return (stage == 0 ? a : stage == 1 ? b : stage == 2 ? f[on] : d).nodeVoltage (n); }

private:
    static constexpr double kIs = 1e-14, kBf = 200.0, kBr = 4.0, kCb = 5e-12, kPot = 10e3, kMin = 5.0;
    using Rest = CircuitStage::Rest;

    void buildInput (double rate)
    {
        a = CircuitStage(); auto& k = a; k.setInput ("in", 10e3); k.addRail ("v", 9.0); cIn = k.addCapacitor ("in", "b", 0.1e-6);
        k.addResistor ("b", "0", 150e3); k.addResistor ("b", "c", 150e3); k.addResistor ("v", "c", 12e3); k.addResistor ("e", "0", 390.0); k.addNPN ("b", "c", "e", kIs, kBf, kBr); k.addCapacitor ("b", "c", kCb);
        k.addCapacitor ("c", "s", 0.1e-6); sUp = k.addResistor ("s", "sw", 5e3); sDown = k.addResistor ("sw", "0", 5e3); k.addCapacitor ("sw", "q4", 0.1e-6); k.addResistor ("q4", "0", 16e3);      // what Q4 looks like
        cClean = k.addCapacitor ("e", "l", 1e-6); lUp = k.addResistor ("l", "lw", 5e3); lDown = k.addResistor ("lw", "0", 5e3); k.addResistor ("lw", "0", 18e3);      // 10k and the rest of the mixer
        nDrive = k.node ("sw"); nClean = k.node ("lw"); k.finalise (rate); k.settle (rate); ra = k.rest();
    }
    void buildDriver (double rate)
    {
        b = CircuitStage(); auto& k = b; k.setInput ("sw", 10.0); k.addRail ("v", 9.0);
        k.addCapacitor ("sw", "b4", 0.1e-6); k.addResistor ("b4", "c4", 1.5e6); k.addResistor ("v", "c4", 12e3); k.addResistor ("e4", "0", 150.0); k.addNPN ("b4", "c4", "e4", kIs, kBf, kBr); k.addCapacitor ("c4", "0", 0.05e-6);
        k.addResistor ("v", "c5", 2.2e3); k.addResistor ("e5", "0", 2.2e3); k.addNPN ("c4", "c5", "e5", kIs, kBf, kBr);
        k.addCapacitor ("c5", "top", 1e-6); k.addCapacitor ("e5", "tap", 1e-6); k.addResistor ("tap", "0", 4.7e6);      // the primary floats: leakage
        const auto diode = [&k] (const char* p, const char* n) { k.addDiode (p, n, 2.5e-9, 1.75); }; diode ("top", "left"); diode ("left", "tap"); diode ("tap", "right"); diode ("right", "top");
        k.addResistor ("left", "p1", 275.0); k.addResistor ("right", "p2", 275.0); k.addResistor ("sec", "s1", 500.0);
        k.addTransformer ({ { "p1", "tap" }, { "tap", "p2" }, { "s1", "0" } }, { 0.5, 0.5, 1.0 }, 5.0, 0.99);
        k.addCapacitor ("sec", "0", 0.01e-6); k.addCapacitor ("sec", "q7", 0.1e-6); k.addResistor ("q7", "0", 90e3); nRing = k.node ("sec");
        k.finalise (rate); k.settle (rate, 60.0); rb = k.rest();
    }
    void buildFilter (double rate)      // both switches move the bias of a transistor, so there are two of it: a switch sets the one asleep and they cross over, without a thump
    {
        auto& k = f[0]; k = CircuitStage(); k.setInput ("sec", 10.0); k.addRail ("v", 9.0);
        k.addCapacitor ("sec", "b7", 0.1e-6); k.addResistor ("v", "b7", 220e3); k.addResistor ("b7", "0", 220e3); k.addNPN ("b7", "v", "e7", kIs, kBf, kBr); k.addResistor ("e7", "0", 2.2e3);
        k.addCapacitor ("e7", "m", 0.01e-6); t47[0] = k.addResistor ("m", "y", 47e3); t47[1] = k.addResistor ("m", "b6", 47e3);
        t22 = k.addResistor ("e7", "n", 22e3); k.addCapacitor ("n", "y", 0.005e-6); k.addCapacitor ("n", "b6", 0.005e-6);
        k.addResistor ("b6", "c6", 1.5e6); k.addResistor ("v", "c6", 47e3); k.addNPN ("b6", "c6", "d6", kIs, kBf, kBr); k.addNPN ("d6", "c6", "e6", kIs, kBf, kBr); k.addResistor ("e6", "0", 1e3);
        k.addCapacitor ("c6", "y", 0.05e-6); k.addResistor ("y", "t", 150e3); rHarm = k.addResistor ("b7", "t", 82e3); k.addResistor ("t", "0", kPot);
        k.addCapacitor ("t", "o", 0.1e-6); k.addResistor ("o", "0", 1e6); nBrass = k.node ("o"); k.finalise (rate);      // only the signal goes on
        for (int w = 0; w < 4; ++w) { switches (k, w & 1, w > 1); k.settle (rate, 6.0); rf[w] = k.rest(); }
        f[1] = k;
    }
    void switches (CircuitStage& k, bool brass2, bool harmonic2)
    {
        for (int i : t47) k.setResistance (i, brass2 ? 1.0 / (1.0 / 47e3 + 1.0 / 6.8e3) : 47e3);
        k.setResistance (t22, brass2 ? 1.0 / (1.0 / 22e3 + 1.0 / 3.3e3) : 22e3); k.setResistance (rHarm, harmonic2 ? 82e3 : 1e12); k.rebuild();
    }
    void wake (int k) { harm[k] = now.harmonic2; switches (f[k], now.brass2, now.harmonic2); f[k].toRest (rf[(now.brass2 ? 1 : 0) + (now.harmonic2 ? 2 : 0)]); }
    void buildOutput (double rate)
    {
        d = CircuitStage(); auto& k = d; k.setInput ("m", 5e3); k.addRail ("v", 8.0); cMix = k.addCapacitor ("m", "b2", 1e-6);
        k.addResistor ("b2", "c2", 470e3); k.addResistor ("v", "c2", 10e3); k.addResistor ("e2", "0", 470.0); k.addNPN ("b2", "c2", "e2", kIs, kBf, kBr); k.addCapacitor ("b2", "c2", kCb);
        k.addNPN ("c2", "v", "e3", kIs, kBf, kBr); k.addResistor ("e3", "0", 4.7e3); k.addCapacitor ("e3", "o", 1e-6); k.addResistor ("o", "0", 100e3);
        nOut = k.node ("o"); k.finalise (rate); k.settle (rate); rd = k.rest();
    }
    void body (double k)      // a capacitor grows with the voltage it has: no thump
    {
        a.setCapacitance (cIn, 0.1e-6 * std::pow (10.0, k)); a.setCapacitance (cClean, 1e-6 * std::pow (4.7, k)); a.rebuild(); d.setCapacitance (cMix, 1e-6 * std::pow (4.7, k)); d.rebuild();
    }
    void pots()
    {
        const double s = std::clamp (now.sensitivity, 0.0, 1.0), l = std::clamp (now.bass, 0.0, 1.0);
        a.setResistance (sUp, kPot * (1.0 - s) + kMin); a.setResistance (sDown, kPot * s + kMin); a.setResistance (lUp, kPot * (1.0 - l) + kMin); a.setResistance (lDown, kPot * l + kMin); a.rebuild();
    }
    void levels()      // BRASS VOL. is solved by hand: its top is fed by plain resistors, and its wiper by 10k into the mixer, 18k in all
    {
        const double p = std::clamp (now.brass, 0.0, 1.0), low = 1.0 / (1.0 / (kPot * p + kMin) + 1.0 / 18e3), top = kPot * (1.0 - p) + low;
        for (int k = 0; k < 2; ++k) { const double g = 1.0 / 150e3 + (harm[k] ? 1.0 / 82e3 : 0.0); toLevel[k] = (k == on ? mix : 1.0 - mix) * low / top * (g + 1.0 / kPot) / (g + 1.0 / top); }
    }

    CircuitStage a, b, f[2], d; Rest ra, rb, rf[4], rd; Params want, now; double slew = 0.01, flip = 0.02, ease = 0.03, mix = 1, low = 0, level[2] {}, toLevel[2] {}; bool built = false, harm[2] {}; int on = 0;
    int nDrive = 0, nClean = 0, nRing = 0, nBrass = 0, nOut = 0, sUp = 0, sDown = 0, lUp = 0, lDown = 0, t47[2] {}, t22 = 0, rHarm = 0, cIn = 0, cClean = 0, cMix = 0;
};
} // namespace decade
