// FuzzFace.h - Josh Scott's "Japan Fuzz" (his drawing of 1.22.23): a Fuzz Face with two germanium PNP 2SA49, hFE about 100.
//
//   in     2.2u straight into Q1's base
//   Q1     30k load, emitter on ground; its base is fed back from Q2's emitter through 100k
//   Q2     straight from Q1's collector. 1k and the 10k trimmer as load, 1k || 47u in the emitter
//   out    from between the 1k and the trimmer into the 500k volume, 0.05u from its top to its wiper
//
// PNP on -9 V: solved as its NPN mirror image, with the signal turned over at both ends.
// BIAS is the trimmer: 10 is the whole 10k, about the "proper" 4.5 V on Q2; less of it is where he says it stops being boring.
// FUZZ is not on the drawing, which has it nailed at full: here it is a Fuzz Face's 1k pot with the 47u on its wiper.
// proper: the output of the usual Fuzz Face, with the 0.01u that he notes and leaves out "for chaos" and without the 0.05u.
// As drawn the pedal passes its DC on; 0.47u keeps that DC in and lets everything from 1 Hz through.
// VOLUME as drawn hardly turns anything down but the lows: the 0.05u goes around the pot. Whoever uses this needs a gain after it.
// Chosen: the leakage (0.3 uA in Q1, 1 uA in Q2), and 10k in front, since this input loads whatever plays into it.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class FuzzFace
{
public:
    struct Params { double volume = 0.5, fuzz = 1.0, bias = 1.0; };      // 0..1

    void prepare (double rate, bool proper)
    {
        c = CircuitStage(); build (proper); c.finalise (rate); slew = 32.0 / (0.03 * rate);
        for (int k = 0; k < kRests; ++k) { now = want; now.bias = k / (kRests - 1.0); apply(); c.settle (rate); rests[k] = c.rest(); }
        reset();
    }
    void reset()
    {
        now = want; apply(); const double p = std::clamp (now.bias, 0.0, 1.0) * (kRests - 1); const int k = std::min ((int) p, kRests - 2);
        c.toRest (rests[k], rests[k + 1], p - k);
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        bool moved = false; auto glide = [&] (double& a, double b) { if (a != b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); moved = true; } };
        glide (now.volume, p.volume); glide (now.fuzz, p.fuzz); glide (now.bias, p.bias);
        if (moved) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { return -c.process (-x, nOut); }
    double volts (const char* node) { return c.nodeVoltage (node); }

private:
    static constexpr int kRests = 9;
    void apply()
    {
        auto pot = [this] (int top, int bottom, double ohms, double at) { c.setResistance (top, std::max (1.0, ohms * (1.0 - at))); c.setResistance (bottom, std::max (1.0, ohms * at)); };
        pot (rVolTop, rVolBot, 500e3, std::clamp (now.volume, 0.0, 1.0));
        pot (rFuzzTop, rFuzzBot, 1e3, std::clamp (now.fuzz, 0.0, 1.0));  // bottom: from the wiper to ground
        c.setResistance (rTrim, std::max (10.0, 10e3 * std::clamp (now.bias, 0.0, 1.0)));
        c.rebuild();
    }
    void build (bool proper)
    {
        static constexpr double kIs = 1.0e-6, kBf = 100.0, kBr = 8.0;
        auto& k = c;
        k.setInput ("in", 10.0e3); k.addRail ("v", 9.0);
        k.addCapacitor ("in", "b1", 2.2e-6); k.addResistor ("v", "c1", 30e3); k.addNPN ("b1", "c1", "0", kIs, kBf, kBr);
        k.addNPN ("c1", "c2", "e2", kIs, kBf, kBr); k.addResistor ("e2", "b1", 100e3);
        rFuzzTop = k.addResistor ("e2", "fw", 10.0); rFuzzBot = k.addResistor ("fw", "0", 1e3); k.addCapacitor ("fw", "0", 47e-6);
        k.addResistor ("v", "x", 1e3); rTrim = k.addResistor ("x", "c2", 10e3);
        k.addResistor ("v", "b1", 30e6); k.addResistor ("v", "c1", 9e6);             // leakage into both bases
        k.addCapacitor ("c1", "b1", 15e-12); k.addCapacitor ("c2", "c1", 15e-12);    // and the transistors' own capacitance
        k.addCapacitor ("x", "vt", proper ? 0.01e-6 : 0.47e-6);
        rVolTop = k.addResistor ("vt", "out", 250e3); rVolBot = k.addResistor ("out", "0", 250e3); if (! proper) k.addCapacitor ("vt", "out", 0.05e-6);
        k.addResistor ("out", "0", 1e6); nOut = k.node ("out"); built = true;
    }
    CircuitStage c; CircuitStage::Rest rests[kRests]; Params now, want; double slew = 0.05; bool built = false;
    int rVolTop = 0, rVolBot = 0, rFuzzTop = 0, rFuzzBot = 0, rTrim = 0, nOut = 0;
};

} // namespace decade
