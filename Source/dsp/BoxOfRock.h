// BoxOfRock.h - the Z.Vex Box of Rock with the Distortron's switches (Aion "Megalith", 1.0.2): four MOSFET boosts.
//
//   every stage   BS170, 5k1 to the supply, 1M from drain to gate and 1M from gate to ground
//   DRIVE   Q1 with the 5k reverse-log GAIN pot in its source -> 22n, 470k || 470p -> Q2 with 180R -> 22n -> Q3 with 330R,
//           which HI GAIN shorts (high), leaves (low) or puts 390R across (mid)
//           -> 56n, SUB adding 47n or 822n -> TONE, 47k / 22n against 100n / 82k with a 100k pot between -> two 9k1 / 2n2 -> 100k LEVEL
//   BOOST   one more like Q1, 5k reverse-log, 11u and 47k at the output, before or after the drive
//   supply  9 V less the 1N5817 and 82R
//
// Chosen: the BS170 (2.0 V, 0.25 A/V2, 7 pF from drain to gate) and the pots' curve, 15 % half way.
// The pots move the bias, as in the pedal, where that is the crackle everybody knows; here they glide.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class BoxOfRock
{
public:
    enum Gain { low = 0, mid, high };
    enum Sub { tight = 0, full, deep };
    struct Params { double level = 0.5, tone = 0.5, gain = 0.5, boost = 0.3; int hiGain = mid, sub = tight; bool driveOn = true, boostOn = false, boostFirst = false; };   // tone 1 = the bright end

    void prepare (double rate)
    {
        d = CircuitStage(); b = CircuitStage(); buildDrive(); buildBoost(); d.finalise (rate); b.finalise (rate);
        slew = 32.0 / (0.03 * rate); fade = 1.0 / (0.008 * rate); built = true;
        for (int k = 0; k < kRests; ++k)
        {
            const double at = k / (kRests - 1.0);
            b.setResistance (rBoost, source (at)); b.rebuild(); b.settle (rate, k == 0 ? 6.0 : 4.0); restB[k] = b.rest();
            for (int h = 0; h < 3; ++h) { State s; s.gain = at; s.r12 = kR12[h]; s.sub = kSub[0]; applyDrive (s); d.settle (rate, 1.0); restD[h][k] = d.rest(); }
        }
        reset();
    }
    void reset() { route = want; duck = 1.0; now = target(); wakeDrive(); wakeBoost(); }
    // every 32 samples or so
    void set (const Params& p)
    {
        want = p; if (! built) return;
        const State to = target(); bool drive = false, boost = false;
        auto glide = [this] (double& a, double t, bool& moved) { if (a != t) { a = std::abs (t - a) <= slew ? t : a + (t > a ? slew : -slew); moved = true; } };
        auto ratio = [this] (double& a, double t, bool& moved) { if (a != t) { const double q = std::log (t / a); a = std::abs (q) <= 4.0 * slew ? t : a * std::exp (q > 0 ? 4.0 * slew : -4.0 * slew); moved = true; } };
        bool level = false; glide (now.level, to.level, level); glide (now.gain, to.gain, drive); glide (now.tone, to.tone, drive); glide (now.boost, to.boost, boost);
        ratio (now.r12, to.r12, drive); ratio (now.sub, to.sub, drive);
        if (drive && route.driveOn) applyDrive (now);
        if (boost && route.boostOn) { b.setResistance (rBoost, source (now.boost)); b.rebuild(); }
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const bool changing = route.driveOn != want.driveOn || route.boostOn != want.boostOn || route.boostFirst != want.boostFirst;
        if (changing && (duck -= fade) <= 0.0)       // a footswitch or the order: out, change, in again
        {
            const bool wasD = route.driveOn, wasB = route.boostOn; route = want; duck = 0.0; now = target();
            if (route.driveOn && ! wasD) wakeDrive(); if (route.boostOn && ! wasB) wakeBoost();
        }
        if (! changing && duck < 1.0) duck = std::min (1.0, duck + fade);
        if (route.boostOn && route.boostFirst) x = b.process (x, nB);
        if (route.driveOn) x = now.level * d.process (x, nD);
        if (route.boostOn && ! route.boostFirst) x = b.process (x, nB);
        return duck * x;
    }
    double volts (const char* n, bool boost = false) { return (boost ? b : d).nodeVoltage (n); }

private:
    static constexpr int kRests = 9;
    static constexpr double kR12[3] { 330.0, 330.0 * 390.0 / 720.0, 0.5 }, kSub[3] { 56e-9, 103e-9, 878e-9 };
    struct State { double level = 0.5, tone = 0.5, gain = 0.5, boost = 0.3, r12 = 179.0, sub = 56e-9; } now;
    State target() const { return { std::clamp (want.level, 0.0, 1.0), std::clamp (want.tone, 0.0, 1.0), std::clamp (want.gain, 0.0, 1.0), std::clamp (want.boost, 0.0, 1.0), kR12[std::clamp (want.hiGain, 0, 2)], kSub[std::clamp (want.sub, 0, 2)] }; }
    static double source (double k) { return 0.5 + 5e3 * (std::pow (32.0, 1.0 - k) - 1.0) / 31.0; }     // reverse log: turning up takes resistance out
    void applyDrive (const State& s)
    {
        d.setResistance (rGain, source (s.gain)); d.setResistance (rSrc3, s.r12); d.setCapacitance (cSub, s.sub);
        d.setResistance (rDark, std::max (10.0, 100e3 * s.tone)); d.setResistance (rBright, std::max (10.0, 100e3 * (1.0 - s.tone)));
        d.rebuild();
    }
    void wakeDrive()
    {
        State s = now; s.sub = kSub[0]; applyDrive (s); const double p = now.gain * (kRests - 1); const int k = std::min ((int) p, kRests - 2), h = std::clamp (want.hiGain, 0, 2);
        d.toRest (restD[h][k], restD[h][k + 1], p - k); applyDrive (now);
    }
    void wakeBoost()
    {
        b.setResistance (rBoost, source (now.boost)); b.rebuild(); const double p = now.boost * (kRests - 1); const int k = std::min ((int) p, kRests - 2);
        b.toRest (restB[k], restB[k + 1], p - k);
    }
    static int stage (CircuitStage& k, const std::string& g, const std::string& dr, const std::string& s, double source)
    {
        k.addResistor ("va", dr, 5.1e3); k.addResistor (dr, g, 1e6); k.addResistor (g, "0", 1e6);
        k.addNMOS (g, dr, s, 0.25, 2.0); k.addCapacitor (dr, g, 7e-12); return k.addResistor (s, "0", source);
    }
    void buildDrive()
    {
        auto& k = d; k.setInput ("in", 1.0e3); k.addResistor ("in", "0", 1e6); k.addRail ("va", 8.5); k.addCapacitor ("in", "g1", 100e-9);
        rGain = stage (k, "g1", "d1", "s1", 1e3); k.addCapacitor ("d1", "n", 22e-9); k.addResistor ("n", "g2", 470e3); k.addCapacitor ("n", "g2", 470e-12);
        stage (k, "g2", "d2", "s2", 180.0); k.addCapacitor ("d2", "g3", 22e-9); rSrc3 = stage (k, "g3", "d3", "s3", 330.0);
        cSub = k.addCapacitor ("d3", "t", 56e-9);
        k.addResistor ("t", "tl", 47e3); k.addCapacitor ("tl", "0", 22e-9); k.addCapacitor ("t", "th", 100e-9); k.addResistor ("th", "0", 82e3);
        rDark = k.addResistor ("tl", "w", 50e3); rBright = k.addResistor ("w", "th", 50e3);
        k.addResistor ("w", "f1", 9.1e3); k.addCapacitor ("f1", "0", 2.2e-9); k.addResistor ("f1", "f2", 9.1e3); k.addCapacitor ("f2", "0", 2.2e-9); k.addResistor ("f2", "0", 100e3);
        nD = k.node ("f2");
    }
    void buildBoost()
    {
        auto& k = b; k.setInput ("in", 1.0e3); k.addResistor ("in", "0", 1e6); k.addRail ("va", 8.5); k.addCapacitor ("in", "g1", 100e-9);
        rBoost = stage (k, "g1", "d1", "s1", 1e3); k.addCapacitor ("d1", "o", 11e-6); k.addResistor ("o", "0", 47e3); nB = k.node ("o");
    }
    CircuitStage d, b; CircuitStage::Rest restD[3][kRests], restB[kRests]; Params want, route; double slew = 0.05, fade = 0.003, duck = 1.0; bool built = false;
    int rGain = 0, rSrc3 = 0, rDark = 0, rBright = 0, rBoost = 0, cSub = 0, nD = 0, nB = 0;
};

} // namespace decade
