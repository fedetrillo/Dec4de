// SansPreamp.h - S4NS CL4SSIC: an all-op-amp "amp in a box" (traced 2002 schematic of a 9 V
// tube-amp emulator pedal, rev 1.2, plus a 2010s stripboard layout of the same circuit for the
// values the trace marks as guesses).
//
//   buffer  47n -> 10k -> 2SK117 source follower (1M to bias, 7V5 zeners on the gate) -> 47n
//   input   3-way slide switch:  LEAD  = 470p in series (tight, bright)
//                                NORM  = straight through
//                                BASS  = 1M bridged by a 2n2 / 22k / 2n2 / 220k / 2n2 high-pass ladder
//   IC1a    non-inverting, 10k in, 1M to bias. Feedback 1M || 39p (|| 100k with CLEAN AMP).
//           Ground leg: 100R + PRESENCE DRIVE (100k rheostat) + 10n, with MID BOOST 1 (+10n)
//           and MID BOOST 2 (+22n + 1k) to bias.
//   link    1M || 1n (|| 10k with LOW DRIVE, || 4n7 with BRIGHT) into AMP DRIVE (100k audio, 1k under it)
//   IC1b    10k -> 100k || 68p at +in, gain 1 + 1M / 10k (VINTAGE TUBES puts 100p across the 1M):
//           the main clipper, the op-amp running into its 9 V rails
//   out     100k / 100k divider
//   IC2a-c  three unity-gain Sallen-Key low-passes: 22k 22k 1n5 680p (7.2 kHz), 22k 22k 2n7 1n5
//           (3.6 kHz), 33k (|| 10k with SPEAKER EDGE) 33k 2n2 1n5 (2.6 kHz): the speaker
//   IC2d    inverting, 100k in; HIGH = 100k pot in the feedback, 2n2 from the inverting input to its
//           wiper; CLOSE MIKING adds 4n7 + 100k across the feedback. -> OUTPUT 100k audio.
//
// Unknown caps per the trace's notes: NOTE 2 = 10n, NOTE 3 = 1n, NOTE 4 = 4n7 (the stripboard's values).
// All voltages are AC, around the 4.5 V bias rail. IC1a and IC1b are solved with CircuitStage
// (exact linear network + Newton on the two op-amps); the IC2 filters never clip and run linear.
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"

namespace decade
{

class SansPreamp
{
public:
    enum Input { lead = 0, norm = 1, bass = 2 };
    enum Dip { midBoost1 = 0, midBoost2, lowDrive, cleanAmp, bright, vintage, speakerEdge, closeMiking, kNumDips };

    struct Params
    {
        double presence = 0.5, drive = 0.5, high = 0.5;   // 0..1 knob positions
        int input = norm;
        bool dip[kNumDips] {};
    };

    static double audioTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        front = CircuitStage(); buildFront(); front.finalise (fs);
        post = CircuitStage(); buildPost(); post.finalise (fs);
        first = true;
        setParams (current);
        reset();
    }
    void reset() { front.reset(); post.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        bool rf = first, rp = first;
        auto changed = [&] (double a, double b) { return first || a != b; };
        auto sw = [] (CircuitStage& c, int idx, bool on) { c.setResistance (idx, on ? kOn : kOff); };

        if (changed (p.input, applied.input))
        {
            sw (front, rLead, p.input == lead);
            sw (front, rNorm, p.input == norm);
            sw (front, rBassA, p.input == bass);
            sw (front, rBassB, p.input == bass);
            rf = true;
        }
        if (changed (p.presence, applied.presence))
        {
            // rheostat: up = less resistance in the ground leg = more treble gain
            front.setResistance (rPres, std::max (1.0, 100e3 * (1.0 - std::clamp (p.presence, 0.0, 1.0))));
            rf = true;
        }
        if (changed (p.drive, applied.drive))
        {
            const double below = 100e3 * audioTaper (p.drive);
            front.setResistance (rDriveTop, std::max (1.0, 100e3 - below));
            front.setResistance (rDriveBot, std::max (1.0, below));
            rf = true;
        }
        for (int d : { (int) midBoost1, (int) midBoost2, (int) lowDrive, (int) cleanAmp, (int) bright, (int) vintage })
            if (first || p.dip[d] != applied.dip[d]) { sw (front, rDip[d], p.dip[d]); rf = true; }
        for (int d : { (int) speakerEdge, (int) closeMiking })
            if (first || p.dip[d] != applied.dip[d]) { sw (post, rDip[d], p.dip[d]); rp = true; }
        if (changed (p.high, applied.high))
        {
            // HIGH up: the cap-bypassed part (input side of the wiper) shrinks -> flatter, brighter
            const double x = 1.0 - std::clamp (p.high, 0.0, 1.0);
            post.setResistance (rHighA, std::max (1.0, 100e3 * x));
            post.setResistance (rHighB, std::max (1.0, 100e3 * (1.0 - x)));
            rp = true;
        }
        if (rf) front.rebuild();
        if (rp) post.rebuild();
        applied = p; first = false;
    }

    // guitar volts in, IC2d output volts (before the OUTPUT pot)
    inline double process (double vin)
    {
        const double v = front.process (vin, nFrontOut);
        return post.process (0.5 * v, nPostOut);        // 100k / 100k divider (Thevenin: v/2 behind 50k)
    }

    CircuitStage& frontStage() { return front; }
    double ic1a() { return front.nodeVoltage ("o1"); }

private:
    static constexpr double kOn = 0.1, kOff = 1.0e10;

    void buildFront()
    {
        static constexpr double kA = 1.0e5, kSat = 4.1, kRo = 60.0;   // TLC2262, rail to rail on 9 V
        auto& k = front;
        k.setInput ("j", 100.0);
        k.addCapacitor ("j", "j1", 47e-9);
        k.addResistor ("j1", "gate", 10e3);
        k.addResistor ("gate", "0", 1e6);
        k.addLinearAmp ("gate", "0", "src", 0.96, 250.0);      // 2SK117 follower (1 / gm ~ 250R)
        k.addResistor ("src", "0", 10e3);
        k.addCapacitor ("src", "sw", 47e-9);
        k.addResistor ("sw", "0", 100e6);

        // input slide switch
        k.addCapacitor ("sw", "ld", 470e-12);
        k.addResistor ("ld", "0", 100e6);
        rLead = k.addResistor ("ld", "fx", kOff);
        rNorm = k.addResistor ("sw", "fx", kOff);
        rBassA = k.addResistor ("sw", "bA", kOff);
        k.addResistor ("bA", "bB", 1e6);
        k.addCapacitor ("bA", "n1", 2.2e-9);
        k.addResistor ("n1", "0", 22e3);
        k.addCapacitor ("n1", "n2", 2.2e-9);
        k.addResistor ("n2", "0", 220e3);
        k.addCapacitor ("n2", "bB", 2.2e-9);
        k.addResistor ("bA", "0", 100e6);
        k.addResistor ("bB", "0", 100e6);
        rBassB = k.addResistor ("bB", "fx", kOff);
        k.addResistor ("fx", "0", 100e6);

        // IC1a
        k.addResistor ("fx", "p1", 10e3);
        k.addResistor ("p1", "0", 1e6);
        k.addOpAmp ("p1", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "m1", 1e6);
        k.addCapacitor ("o1", "m1", 39e-12);
        k.addResistor ("o1", "ca", 100e3);
        rDip[cleanAmp] = k.addResistor ("ca", "m1", kOff);
        k.addResistor ("m1", "r1", 100.0);
        rPres = k.addResistor ("r1", "y", 50e3);
        k.addCapacitor ("y", "0", 10e-9);                     // NOTE 2
        rDip[midBoost1] = k.addResistor ("y", "mb1", kOff);
        k.addCapacitor ("mb1", "0", 10e-9);
        k.addResistor ("mb1", "0", 100e6);
        rDip[midBoost2] = k.addResistor ("y", "mb2", kOff);
        k.addCapacitor ("mb2", "mb2b", 22e-9);
        k.addResistor ("mb2b", "0", 1e3);
        k.addResistor ("mb2", "0", 100e6);

        // link into AMP DRIVE
        k.addResistor ("o1", "t", 1e6);
        k.addCapacitor ("o1", "t", 1e-9);                     // NOTE 3
        k.addResistor ("o1", "ld1", 10e3);
        rDip[lowDrive] = k.addResistor ("ld1", "t", kOff);
        k.addCapacitor ("o1", "br1", 4.7e-9);
        k.addResistor ("br1", "0", 100e6);
        rDip[bright] = k.addResistor ("br1", "t", kOff);
        rDriveTop = k.addResistor ("t", "w", 50e3);
        rDriveBot = k.addResistor ("w", "pb", 50e3);
        k.addResistor ("pb", "0", 1e3);

        // IC1b
        k.addResistor ("w", "p2", 10e3);
        k.addResistor ("p2", "0", 100e3);
        k.addCapacitor ("p2", "0", 68e-12);
        k.addOpAmp ("p2", "m2", "o2", kA, kSat, kRo);
        k.addResistor ("m2", "0", 10e3);
        k.addResistor ("o2", "m2", 1e6);
        k.addCapacitor ("o2", "vt", 100e-12);
        k.addResistor ("vt", "0", 100e6);
        rDip[vintage] = k.addResistor ("vt", "m2", kOff);
        nFrontOut = k.node ("o2");
    }

    void buildPost()
    {
        auto& k = post;
        k.setInput ("i", 50e3);
        // IC2a
        k.addResistor ("i", "a1", 22e3);
        k.addResistor ("a1", "a2", 22e3);
        k.addCapacitor ("a2", "0", 680e-12);
        k.addCapacitor ("a1", "o3", 1.5e-9);
        k.addLinearAmp ("a2", "0", "o3", 1.0, 10.0);
        // IC2b
        k.addResistor ("o3", "b1", 22e3);
        k.addResistor ("b1", "b2", 22e3);
        k.addCapacitor ("b2", "0", 1.5e-9);
        k.addCapacitor ("b1", "o4", 2.7e-9);
        k.addLinearAmp ("b2", "0", "o4", 1.0, 10.0);
        // IC2c (SPEAKER EDGE: 10k across the first 33k)
        k.addResistor ("o4", "c1", 33e3);
        k.addResistor ("o4", "se", 10e3);
        rDip[speakerEdge] = k.addResistor ("se", "c1", kOff);
        k.addResistor ("c1", "c2", 33e3);
        k.addCapacitor ("c2", "0", 1.5e-9);
        k.addCapacitor ("c1", "o5", 2.2e-9);
        k.addLinearAmp ("c2", "0", "o5", 1.0, 10.0);
        // IC2d: inverting, HIGH in the feedback, CLOSE MIKING across it
        k.addResistor ("o5", "m4", 100e3);
        k.addLinearAmp ("0", "m4", "o6", 2.0e5, 10.0);
        rHighA = k.addResistor ("m4", "hw", 50e3);
        rHighB = k.addResistor ("hw", "o6", 50e3);
        k.addCapacitor ("m4", "hw", 2.2e-9);
        k.addCapacitor ("m4", "cm", 4.7e-9);                  // NOTE 4
        k.addResistor ("cm", "cm2", 100e3);
        k.addResistor ("cm2", "0", 100e6);
        rDip[closeMiking] = k.addResistor ("cm2", "o6", kOff);
        k.addResistor ("o6", "0", 100e3);                     // OUTPUT pot
        nPostOut = k.node ("o6");
    }

    CircuitStage front, post;
    Params current, applied;
    double fs = 0.0;
    bool first = true;
    int rLead = 0, rNorm = 0, rBassA = 0, rBassB = 0, rPres = 0, rDriveTop = 0, rDriveBot = 0, rHighA = 0, rHighB = 0;
    int rDip[kNumDips] {};
    int nFrontOut = 0, nPostOut = 0;
};

} // namespace decade
