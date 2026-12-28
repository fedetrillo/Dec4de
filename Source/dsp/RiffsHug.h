// RiffsHug.h - RIFF'S HUG OP-4MP: the '77 op-amp muff (DoItFuzz trace of the Big Muff Pi '77 OpAmp).
//
//   in    2M2 to ground, 180n -> 56k into IC1a (JRC4558, inverting, 330k feedback: x 5.9)
//   IC1b  10k -> 47k -> +in with 10n to ground and 4n7 from the 10k/47k node back to the output
//         (a Sallen-Key low-pass around 1 kHz with some lift), gain 1 + 560k / 62k (62k + 10u to ground):
//         this stage already runs into the 4558's rails with any real guitar signal
//   SUST  10u -> B10K pot over a 47R foot; wiper -> 1u -> 8k2 into IC2
//   IC2   LM741 inverting: 470k || 330p || (3 x 1N4148 each way) -> x 57, diode-limited, slew-dark
//         (its bias is 4.95 V from 820k / 1M, so the 741 has more room downwards than upwards)
//   TONE  100n into 1k2 (high-pass leg, lug 3) and 1u -> 5k6 into 150n (low-pass leg, lug 1), B10K blend
//   TONE switch (as on the reissue): OFF bypasses the tone stack, the 741 straight into VOLUME
//   VOL   B100K with a 100k load after its wiper
//
// All voltages are AC around the bias rails; every op-amp and the diode strings are solved together
// (CircuitStage: exact linear network + Newton on the four nonlinear ports).
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"

namespace decade
{

class RiffsHug
{
public:
    struct Params
    {
        double vol = 0.5, sustain = 0.5, tone = 0.5;   // knob positions 0..1
        bool toneOn = true;                            // false = tone stack bypassed
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        c = CircuitStage(); build(); c.finalise (fs);
        first = true;
        setParams (current);
        reset();
    }
    void reset() { c.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        bool r = first;
        if (first || p.sustain != applied.sustain)
        {
            const double s = std::clamp (p.sustain, 0.0, 1.0);        // B10K, linear
            c.setResistance (rSusTop, std::max (1.0, 10e3 * (1.0 - s)));
            c.setResistance (rSusBot, std::max (1.0, 10e3 * s));
            r = true;
        }
        if (first || p.tone != applied.tone)
        {
            const double t = std::clamp (p.tone, 0.0, 1.0);           // 1 = wiper at lug 3 = treble leg
            c.setResistance (rToneA, std::max (1.0, 10e3 * (1.0 - t)));
            c.setResistance (rToneB, std::max (1.0, 10e3 * t));
            r = true;
        }
        if (first || p.vol != applied.vol)
        {
            const double v = std::clamp (p.vol, 0.0, 1.0);            // B100K, linear
            c.setResistance (rVolTop, std::max (1.0, 100e3 * (1.0 - v)));
            c.setResistance (rVolBot, std::max (1.0, 100e3 * v));
            r = true;
        }
        if (first || p.toneOn != applied.toneOn)
        {
            c.setResistance (rWiper, p.toneOn ? kOn : kOff);
            c.setResistance (rBypass, p.toneOn ? kOff : kOn);
            r = true;
        }
        if (r) c.rebuild();
        applied = p; first = false;
    }

    // guitar volts in, volts at the output jack
    inline double process (double vin) { return c.process (vin, nOut); }
    // the 741's output (for the drive meter / LED)
    double ic2() { return c.nodeVoltage (nIc2); }
    CircuitStage& stage() { return c; }

private:
    static constexpr double kOn = 0.1, kOff = 1.0e10;

    void build()
    {
        static constexpr double kA = 2.0e5, kRo = 75.0;
        static constexpr double kSat4558 = 3.3;                     // 9 V, bias 4.5 V: about 1.2 V from each rail
        static constexpr double kLo741 = -3.1, kHi741 = 2.2;        // bias 4.95 V, the 741 stops ~1.8 V short of its rails
        static constexpr double kDIs = 2.52e-9, kDn = 1.752;        // 1N4148
        auto& k = c;
        k.setInput ("j", 1.0e3);
        k.addResistor ("j", "0", 2.2e6);
        // ---- IC1a: inverting, x 5.9
        k.addCapacitor ("j", "a1", 180e-9);
        k.addResistor ("a1", "m1", 56e3);
        k.addResistor ("m1", "o1", 330e3);
        k.addOpAmp ("0", "m1", "o1", kA, kSat4558, kRo);
        // ---- IC1b: Sallen-Key low-pass + gain 10
        k.addResistor ("o1", "s1", 10e3);
        k.addResistor ("s1", "p2", 47e3);
        k.addCapacitor ("p2", "0", 10e-9);
        k.addCapacitor ("s1", "o2", 4.7e-9);
        k.addResistor ("m2", "o2", 560e3);
        k.addResistor ("m2", "g2", 62e3);
        k.addCapacitor ("g2", "0", 10e-6);
        k.addOpAmp ("p2", "m2", "o2", kA, kSat4558, kRo);
        // ---- SUSTAIN
        k.addCapacitor ("o2", "su", 10e-6);
        rSusTop = k.addResistor ("su", "sw", 5e3);
        rSusBot = k.addResistor ("sw", "sf", 5e3);
        k.addResistor ("sf", "0", 47.0);
        k.addCapacitor ("sw", "w2", 1e-6);
        k.addResistor ("w2", "m3", 8.2e3);
        // ---- IC2: LM741 inverting, diode strings in the feedback
        k.addResistor ("m3", "o3", 470e3);
        k.addCapacitor ("m3", "o3", 330e-12);
        k.addDiodePair ("m3", "o3", kDIs, 3.0 * kDn);       // three in series each way
        k.addAmpAsym ("0", "m3", "o3", kA, kLo741, kHi741, kRo);
        // ---- TONE
        k.addCapacitor ("o3", "ta", 100e-9);
        k.addResistor ("ta", "0", 1.2e3);
        k.addCapacitor ("o3", "tc", 1e-6);
        k.addResistor ("tc", "tb", 5.6e3);
        k.addCapacitor ("tb", "0", 150e-9);
        rToneA = k.addResistor ("ta", "tw", 5e3);
        rToneB = k.addResistor ("tw", "tb", 5e3);
        rWiper = k.addResistor ("tw", "vt", kOn);
        // tone bypass: the 741 straight to the volume pot through its own 1u
        k.addCapacitor ("o3", "bp", 1e-6);
        k.addResistor ("bp", "0", 1e6);
        rBypass = k.addResistor ("bp", "vt", kOff);
        // ---- VOLUME, 100k after the wiper, an amp input (1M) on the jack
        rVolTop = k.addResistor ("vt", "out", 50e3);
        rVolBot = k.addResistor ("out", "0", 50e3);
        k.addResistor ("out", "0", 100e3);
        k.addResistor ("out", "0", 1e6);
        nOut = k.node ("out");
        nIc2 = k.node ("o3");
    }

    CircuitStage c;
    Params current, applied;
    double fs = 0.0;
    bool first = true;
    int rSusTop = 0, rSusBot = 0, rToneA = 0, rToneB = 0, rWiper = 0, rBypass = 0, rVolTop = 0, rVolBot = 0, nOut = 0, nIc2 = 0;
};

} // namespace decade
