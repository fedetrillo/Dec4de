// Ps41Preamp.h - PS4-1: the analogue audio path of a two-rack-unit, all-op-amp programmable
// preamp (hand trace by av500, 2015, five pages; redrawn by DimebuGG). Signal path:
//
//   input   22n -> 10k -> 1N4148 clamp pair to ground, 1M || 10p -> U1b follower (also the dry / bypass feed)
//   U2a     PRE-AMP: 100n -> 1k -> 100k pot -> 47k -> U2a out; wiper -> 1k -> inverting input.
//           Feedback 100k || 100p || 1N4148 pair. TL072 on +-15 V.
//   U2b     BUZZ: 2u2 -> 10k -> 100k pot (C1 / C2 across its halves) -> 10k -> out, wiper -> 10k -> inverting
//           input (a Baxandall bass control inside the loop). Feedback 100k || 300p || 1N4148 pair.
//   U3a     PUNCH: 2u2 -> 100k to the inverting input; 1k -> 100k pot (22n across it) -> 1k -> out,
//           wiper -> 22n -> inverting input (a mid-band boost / cut). Feedback 100k || 300p || 1N4148 pair.
//   CRUNCH / DRIVE: the potted section of the real unit. This follows the redrawn schematic's GUESS:
//           2u2 -> 10k -> 100k || 10n -> U9a (x1 + 330k / (10n + 3k3 + CRUNCH)), 47n -> 100k ->
//           U9b (x1 + 330k / (3k3 + DRIVE)), both || 220p, TLC2272 on +-5 V so they clip on their rails;
//           then two unity Sallen-Key low-passes: 22k 22k 10n 560p (with 10k + 47n shunt), 33k 33k 2n2 1n.
//   U3b     LOW / HIGH: 100n -> [10k -> LOW (22n across each half) -> 10k -> gnd, wiper -> 10k] and
//           [10n -> HIGH -> 10n -> gnd, wiper -> 1k] into the inverting input; feedback 100k || 300p.
//   U4a     LEVEL: 2u2 -> 100k -> +in; the 100k pot runs from +in to a 10k into -in, wiper -> 4k7 -> gnd;
//           feedback 100k || 100p.
//   post    100n -> bridged T (22k over 10n / 6k2 / 22n, a notch near 900 Hz) -> 100k -> 1M || (10n + 100k)
//           || 300p -> U4b: x(1 + 10k || 100n / 10k) with the MIX switch grounding the gain leg (non-MIX: +6 dB
//           below about 160 Hz), else unity. The output stages after it (U5, U6, balanced drivers) are linear,
//           unity overall, and are folded into the plugin's level.
//
// The unknown C1 / C2 of BUZZ are taken as 22n (the same value as the LOW control's caps).
// All pots are linear (the real unit uses DS1267 100k digital pots). Voltages are AC around 0 V.
// Each section between op-amp outputs is solved on its own with CircuitStage: the op-amp outputs are
// near-ideal voltage sources, so splitting there is exact.
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"

namespace decade
{

class Ps41Preamp
{
public:
    struct Params
    {
        double preamp = 0.5, buzz = 0.5, punch = 0.5, crunch = 0.5, drive = 0.5, low = 0.5, high = 0.5, level = 0.5;   // 0..1
        bool mix = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        s1 = CircuitStage(); buildPreamp(); s1.finalise (fs);
        s2 = CircuitStage(); buildBuzz(); s2.finalise (fs);
        s3 = CircuitStage(); buildPunch(); s3.finalise (fs);
        s4 = CircuitStage(); buildDrive(); s4.finalise (fs);
        s5 = CircuitStage(); buildTone(); s5.finalise (fs);
        s6 = CircuitStage(); buildPost(); s6.finalise (fs);
        first = true;
        setParams (current);
        reset();
    }
    void reset() { for (auto* s : { &s1, &s2, &s3, &s4, &s5, &s6 }) s->reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        auto changed = [&] (double a, double b) { return first || a != b; };
        auto pot = [] (CircuitStage& c, int a, int b, double toA)   // toA = 1: wiper at the "a" end
        {
            toA = std::clamp (toA, 0.0, 1.0);
            c.setResistance (a, std::max (1.0, 100e3 * (1.0 - toA)));
            c.setResistance (b, std::max (1.0, 100e3 * toA));
        };
        // rheostat: knob up = less resistance (more gain). Squared so the gain rises evenly across the travel.
        auto rheo = [] (double k) { k = std::clamp (k, 0.0, 1.0); return std::max (1.0, 100e3 * (1.0 - k)); };   // linear, like the unit's DS1267 digital pots

        if (changed (p.preamp, applied.preamp)) { pot (s1, rPreA, rPreB, p.preamp); s1.rebuild(); }
        if (changed (p.buzz, applied.buzz))     { pot (s2, rBuzA, rBuzB, p.buzz);   s2.rebuild(); }
        if (changed (p.punch, applied.punch))   { pot (s3, rPunA, rPunB, p.punch);  s3.rebuild(); }
        if (changed (p.crunch, applied.crunch) || changed (p.drive, applied.drive))
        {
            s4.setResistance (rCrunch, rheo (p.crunch));
            s4.setResistance (rDrive, rheo (p.drive));
            s4.rebuild();
        }
        if (changed (p.low, applied.low) || changed (p.high, applied.high) || changed (p.level, applied.level))
        {
            pot (s5, rLowA, rLowB, p.low);
            pot (s5, rHighA, rHighB, p.high);
            pot (s5, rLvlA, rLvlB, 1.0 - p.level);   // "a" end = +in side: wiper there loads the input most
            s5.rebuild();
        }
        if (first || p.mix != applied.mix)
        {
            s6.setResistance (rMixSw, p.mix ? kOff : kOn);
            s6.rebuild();
        }
        applied = p; first = false;
    }

    // guitar volts in, U4b output volts (the SEND point). The dry feed (U1b follower) is the input itself.
    inline double process (double vin)
    {
        double v = s1.process (vin, nPreOut);
        v = s2.process (v, nBuzOut);
        v = s3.process (v, nPunOut);
        v = s4.process (v, nDrvOut);
        v = s5.process (v, nLvlOut);
        return s6.process (v, nPostOut);
    }

private:
    static constexpr double kOn = 0.1, kOff = 1.0e10;
    static constexpr double kIs = 2.52e-9, kN = 1.75;                 // 1N4148
// Values matched against the PSA-1 plugin for Pro Tools (15 takes, 2026-12-11):
    // 22n CRUNCH cap, Baxandall tone legs to the output, 100p feedback caps, Sallen-Key
    // corners x1.7 without the 10k/47n shunt, and a soft clipper (10k + 4 diodes a side)
    // across each CRUNCH/DRIVE op-amp so the breakup comes in gradually like the unit.
#ifndef PS41_TUNE
    static constexpr double kCrunchC = 22e-9, kHighC = 10e-9, kFbC = 100e-12, kU4bC = 100e-9, kSkF = 1.7, kDrvDR = 10e3, kDN = 4.0;
    static constexpr bool kToneFar = true, kShunt = false, kDrvDiodes = true, kCrDiodes = true;
#else
    PS41_TUNE
#endif
    static constexpr double kA = 2.0e5, kSat15 = 13.5, kSat5 = 4.85, kRo = 50.0;

    void buildPreamp()
    {
        auto& k = s1;
        k.setInput ("j", 100.0);
        k.addCapacitor ("j", "j1", 22e-9);
        k.addResistor ("j1", "g", 10e3);
        k.addDiodePair ("g", "0", kIs, kN);
        k.addResistor ("g", "0", 1e6);
        k.addCapacitor ("g", "0", 10e-12);
        k.addLinearAmp ("g", "0", "b", 1.0, 10.0);              // U1b follower
        k.addResistor ("b", "0", 100e3);                       // dry feed (2u2 -> 100k into the mixer)
        k.addCapacitor ("b", "a", 100e-9);
        k.addResistor ("a", "0", 10e6);
        k.addResistor ("a", "pt", 1e3);
        rPreA = k.addResistor ("pt", "pw", 50e3);
        rPreB = k.addResistor ("pw", "pb", 50e3);
        k.addResistor ("pb", "o", 47e3);
        k.addResistor ("pw", "m", 1e3);
        k.addOpAmp ("0", "m", "o", kA, kSat15, kRo);
        k.addResistor ("o", "m", 100e3);
        k.addCapacitor ("o", "m", 100e-12);
        k.addDiodePair ("o", "m", kIs, kN);
        nPreOut = k.node ("o");
    }

    void buildBuzz()
    {
        auto& k = s2;
        k.setInput ("i", 10.0);
        k.addCapacitor ("i", "c", 2.2e-6);
        k.addResistor ("c", "pl", 10e3);
        rBuzA = k.addResistor ("pl", "w", 50e3);
        rBuzB = k.addResistor ("w", "pr", 50e3);
        k.addCapacitor ("pl", "w", 22e-9);                     // C1
        k.addCapacitor ("w", "pr", 22e-9);                     // C2
        k.addResistor ("pr", "o", 10e3);
        k.addResistor ("w", "m", 10e3);
        k.addOpAmp ("0", "m", "o", kA, kSat15, kRo);
        k.addResistor ("o", "m", 100e3);
        k.addCapacitor ("o", "m", 300e-12);
        k.addDiodePair ("o", "m", kIs, kN);
        nBuzOut = k.node ("o");
    }

    void buildPunch()
    {
        auto& k = s3;
        k.setInput ("i", 10.0);
        k.addCapacitor ("i", "c", 2.2e-6);
        k.addResistor ("c", "m", 100e3);
        k.addResistor ("c", "pt", 1e3);
        rPunA = k.addResistor ("pt", "w", 50e3);
        rPunB = k.addResistor ("w", "pb", 50e3);
        k.addCapacitor ("pt", "pb", 22e-9);
        k.addResistor ("pb", "o", 1e3);
        k.addCapacitor ("w", "m", 22e-9);
        k.addOpAmp ("0", "m", "o", kA, kSat15, kRo);
        k.addResistor ("o", "m", 100e3);
        k.addCapacitor ("o", "m", 300e-12);
        k.addDiodePair ("o", "m", kIs, kN);
        nPunOut = k.node ("o");
    }

    void buildDrive()
    {
        auto& k = s4;
        k.setInput ("i", 10.0);
        k.addCapacitor ("i", "c", 2.2e-6);
        k.addResistor ("c", "0", 100e3);
        k.addResistor ("c", "p1", 10e3);
        k.addCapacitor ("p1", "0", 10e-9);
        k.addResistor ("p1", "0", 10e6);
        // U9a: CRUNCH (treble-weighted gain)
        k.addOpAmp ("p1", "m1", "o1", kA, kSat5, kRo);
        k.addResistor ("o1", "m1", 330e3);
        k.addCapacitor ("o1", "m1", kFbC);
        k.addCapacitor ("m1", "cr", kCrunchC);
        k.addResistor ("cr", "cr2", 3.3e3);
        rCrunch = k.addResistor ("cr2", "0", 50e3);
        // U9b: DRIVE
        k.addCapacitor ("o1", "p2", 47e-9);
        k.addResistor ("p2", "0", 100e3);
        k.addOpAmp ("p2", "m2", "o2", kA, kSat5, kRo);
        k.addResistor ("o2", "m2", 330e3);
        k.addCapacitor ("o2", "m2", kFbC);
        if (kDrvDiodes) { k.addResistor ("o2", "d2", kDrvDR); k.addDiodePair ("d2", "m2", kIs, kN * kDN); }
        if (kCrDiodes) { k.addResistor ("o1", "d1", kDrvDR); k.addDiodePair ("d1", "m1", kIs, kN * kDN); }
        k.addResistor ("m2", "dr", 3.3e3);
        rDrive = k.addResistor ("dr", "0", 50e3);
        // U10a: Sallen-Key 22k 22k / 10n 560p, with 10k + 47n from the middle node to ground
        k.addResistor ("o2", "f1", 22e3 / kSkF);
        if (kShunt) { k.addResistor ("f1", "sh", 10e3); k.addCapacitor ("sh", "0", 47e-9); }
        k.addResistor ("f1", "f2", 22e3 / kSkF);
        k.addCapacitor ("f2", "0", 560e-12);
        k.addCapacitor ("f1", "o3", 10e-9);
        k.addOpAmp ("f2", "o3", "o3", kA, kSat5, kRo);
        // U10b: Sallen-Key 33k 33k / 2n2 1n
        k.addResistor ("o3", "g1", 33e3 / kSkF);
        k.addResistor ("g1", "g2", 33e3 / kSkF);
        k.addCapacitor ("g2", "0", 1e-9);
        k.addCapacitor ("g1", "o4", 2.2e-9);
        k.addOpAmp ("g2", "o4", "o4", kA, kSat5, kRo);
        nDrvOut = k.node ("o4");
    }

    void buildTone()
    {
        auto& k = s5;
        k.setInput ("i", 10.0);
        k.addCapacitor ("i", "t", 100e-9);
        k.addResistor ("t", "0", 1e6);
        // LOW: 10k -> pot (22n across each half) -> 10k -> gnd, wiper -> 10k -> -in
        k.addResistor ("t", "la", 10e3);
        rLowA = k.addResistor ("la", "lw", 50e3);
        rLowB = k.addResistor ("lw", "lb", 50e3);
        k.addCapacitor ("la", "lw", 22e-9);
        k.addCapacitor ("lw", "lb", 22e-9);
        k.addResistor ("lb", kToneFar ? "o" : "0", 10e3);
        k.addResistor ("lw", "m", 10e3);
        // HIGH: 10n -> pot -> 10n -> gnd, wiper -> 1k -> -in
        k.addCapacitor ("t", "ha", kHighC);
        rHighA = k.addResistor ("ha", "hw", 50e3);
        rHighB = k.addResistor ("hw", "hb", 50e3);
        k.addCapacitor ("hb", kToneFar ? "o" : "0", kHighC);
        k.addResistor ("ha", "0", 100e6);
        k.addResistor ("hb", "0", 100e6);
        k.addResistor ("hw", "m", 1e3);
        // U3b
        k.addOpAmp ("0", "m", "o", kA, kSat15, kRo);
        k.addResistor ("o", "m", 100e3);
        k.addCapacitor ("o", "m", 300e-12);
        // LEVEL into U4a
        k.addCapacitor ("o", "lc", 2.2e-6);
        k.addResistor ("lc", "l", 100e3);
        rLvlA = k.addResistor ("l", "vw", 50e3);
        rLvlB = k.addResistor ("vw", "vt", 50e3);
        k.addResistor ("vw", "0", 4.7e3);
        k.addResistor ("vt", "m2", 10e3);
        k.addOpAmp ("l", "m2", "o2", kA, kSat15, kRo);
        k.addResistor ("o2", "m2", 100e3);
        k.addCapacitor ("o2", "m2", 100e-12);
        nLvlOut = k.node ("o2");
    }

    void buildPost()
    {
        auto& k = s6;
        k.setInput ("i", 10.0);
        k.addCapacitor ("i", "p", 100e-9);
        k.addResistor ("p", "0", 10e6);
        // bridged T
        k.addResistor ("p", "q", 22e3);
        k.addCapacitor ("p", "r", 10e-9);
        k.addResistor ("r", "0", 6.2e3);
        k.addCapacitor ("r", "q", 22e-9);
        k.addResistor ("q", "s", 100e3);
        k.addResistor ("s", "0", 1e6);
        k.addCapacitor ("s", "s2", 10e-9);
        k.addResistor ("s2", "0", 100e3);
        k.addCapacitor ("s", "0", 300e-12);
        // U4b
        k.addOpAmp ("s", "m", "o", kA, kSat15, kRo);
        k.addResistor ("o", "m", 10e3);
        k.addCapacitor ("o", "m", kU4bC);
        k.addResistor ("m", "g", 10e3);
        k.addCapacitor ("g", "g2", 2.2e-6);
        k.addResistor ("g2", "0", 1e6);
        rMixSw = k.addResistor ("g2", "0", kOn);
        // SEND: 2u2 -> 100k to ground (folded: AC-coupled, unloaded)
        nPostOut = k.node ("o");
    }

    CircuitStage s1, s2, s3, s4, s5, s6;
    Params current, applied;
    double fs = 0.0;
    bool first = true;
    int rPreA = 0, rPreB = 0, rBuzA = 0, rBuzB = 0, rPunA = 0, rPunB = 0, rCrunch = 0, rDrive = 0;
    int rLowA = 0, rLowB = 0, rHighA = 0, rHighB = 0, rLvlA = 0, rLvlB = 0, rMixSw = 0;
    int nPreOut = 0, nBuzOut = 0, nPunOut = 0, nDrvOut = 0, nLvlOut = 0, nPostOut = 0;
};

} // namespace decade
