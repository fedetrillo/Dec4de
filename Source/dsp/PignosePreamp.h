// PignosePreamp.h - P1GNO1SE: the whole circuit of a 70s battery practice amp (5" speaker, 6 x AA),
// from two schematics of the same design:
//
//   GE  "Model 7-100" (hand drawing): all-germanium PNP, 2SB172A / 2SB175B / 2 x 2SB324H, 9 V NiCd pack.
//   SI  "7-100-(R)" (trace by Lissovoy A.V., Saratov 2007, serial 05/5429): silicon NPN, 2 x 2SC9014 /
//       2 x TIP41C, 6 x 1.5 V AA.
//
// Same topology in both:
//   VOLUME pot -> 10u -> Q1 common emitter (Rc 4k7, Re 470/510 bypassed by 47u, then 47 to ground;
//   base divider R1 / R2 returned to the 47 ohm node) -> 10u -> Q2 driver (15k / 6k8 divider, 220 + 100u
//   in the emitter) -> TR1 driver transformer (centre-tapped secondary = the bias node) -> Q3 / Q4
//   class B push-pull (common emitter resistor) -> TR2 output transformer (centre tap to the supply)
//   -> 8 ohm speaker on the 8 ohm tap. Global feedback 68k from the top of the secondary (16 ohm tap)
//   to the 47 ohm node. PREAMP OUT = the same secondary through 33k (so it carries the power amp's
//   own distortion). 220 ohm + 100u decouple the small-signal stages.
//
// Differences carried by the VERSION switch (each version is its own netlist):
//                     GE                              SI
//   volume            A10k (log) + 1n on the wiper    50k linear + 10 pF ("10" on the trace) on the wiper
//   Q1 divider        470k / 39k, Re 510              1M / 120k, Re 470
//   driver load       TR1 primary only                TR1 primary || 680 (R8)
//   output bias       4k7 from the supply,            820 from the supply, 220 || 1N4148
//                     220 || "Green" (taken as a 150 ohm NTC at room temperature: the usual germanium
//                     thermal compensation)
//   output emitters   1 ohm                           2.2 ohm, plus 100n across the collectors
//   supply            9 V NiCd, no reservoir cap       6 x AA (9.6 V fresh) + 1000u
//
// Unknowns (not on either drawing), chosen and documented here: transformer inductances, ratios and
// winding resistances, junction capacitances of the transistors, battery internal resistance, and the
// HF damping of the driver (see Q2).
// The PNP germanium circuit is simulated as its NPN mirror image (every voltage negated), then the
// output is negated back.
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"
#include "Filters.h"

namespace decade
{

class PignoseAmp
{
public:
    enum Version { germanium = 0, silicon = 1 };

    struct Params
    {
        double volume = 0.5;   // 0..1 knob travel
        double battery = 1.0;  // 1 = fresh, 0 = nearly flat
    };

    void prepare (double sampleRate, Version v)
    {
        fs = sampleRate; ver = v;
        c = CircuitStage();
        build();
        c.finalise (fs);
        first = true;
        setParams (current);
        c.reset();
        c.settle (fs, 2.0); atRest = c.rest();
    }

    void reset() { c.toRest (atRest); }       // from the audio thread too: it must not allocate

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        bool dirty = false;
        if (first || p.volume != applied.volume)
        {
            const double k = std::clamp (p.volume, 0.0, 1.0);
            double frac;   // fraction of the track between wiper and ground
            if (ver == germanium) frac = (std::pow (kLogBase, k) - 1.0) / (kLogBase - 1.0);   // A taper: 10 % at noon
            else frac = k;
            const double rPot = ver == germanium ? 10e3 : 50e3;
            c.setResistance (rVolTop, std::max (1.0, rPot * (1.0 - frac)));
            c.setResistance (rVolBot, std::max (1.0, rPot * frac));
            dirty = true;
        }
        if (first || p.battery != applied.battery)
        {
            const double b = std::clamp (p.battery, 0.0, 1.0);
            // fresh -> flat: open-circuit voltage falls, internal resistance rises
            const double v0 = ver == germanium ? 9.0 : 9.6;
            c.setRailVoltage (railBat, v0 * (0.64 + 0.36 * b));
            c.setResistance (rEsr, ver == germanium ? 1.2 + 9.0 * (1.0 - b) * (1.0 - b) : 0.6 + 7.0 * (1.0 - b) * (1.0 - b));
            dirty = true;
        }
        if (dirty) c.rebuild();
        applied = p; first = false;
    }

    // guitar volts in -> volts at the top of the output secondary (the 16 ohm tap)
    inline double process (double vin)
    {
        const double s = ver == germanium ? -1.0 : 1.0;   // mirror image for the PNP circuit
        return s * c.process (s * vin, nOut);
    }

    // speaker volts (8 ohm tap) for a given secondary-top voltage
    static constexpr double kTapRatio = 1.0 / 1.41421356;
    // PREAMP OUT: 33k series into a 1M input
    static constexpr double kPreampOut = 1.0e6 / (1.0e6 + 33.0e3);

    double nodeVoltage (const char* n) { const double s = ver == germanium ? -1.0 : 1.0; return s * c.nodeVoltage (n); }
    CircuitStage& stage() { return c; }

private:
    static constexpr double kLogBase = 81.0;

    struct Bjt { double Is, betaF, betaR, n, cbc, cbe, rLeak; };

    void transistor (const char* b, const char* col, const char* e, const Bjt& t)
    {
        c.addNPN (b, col, e, t.Is, t.betaF, t.betaR, t.n);
        if (t.cbc > 0) c.addCapacitor (b, col, t.cbc);
        if (t.cbe > 0) c.addCapacitor (b, e, t.cbe);
        if (t.rLeak > 0) c.addResistor (col, b, t.rLeak);   // germanium collector leakage
    }

    void build()
    {
        const bool ge = ver == germanium;
        // transistors (germanium: alloy junction types, low Vbe, slow, leaky)
        const Bjt q1 = ge ? Bjt { 2.0e-7, 90, 4, 1.1, 30e-12, 6e-9, 2.0e6 } : Bjt { 1.2e-14, 200, 5, 1.0, 3.5e-12, 0, 0 };
        const Bjt q2 = ge ? Bjt { 2.0e-7, 110, 4, 1.1, 30e-12, 6e-9, 2.0e6 } : Bjt { 1.2e-14, 200, 5, 1.0, 3.5e-12, 0, 0 };
        const Bjt qo = ge ? Bjt { 2.6e-6, 110, 5, 1.1, 150e-12, 100e-9, 3.0e5 } : Bjt { 1.2e-12, 60, 3, 1.0, 60e-12, 20e-9, 0 };

        // supply: battery (open-circuit volts + internal resistance)
        railBat = c.addRail ("bat", 9.0);
        rEsr = c.addResistor ("bat", "vcc", 1.0);
        if (! ge) c.addCapacitor ("vcc", "0", 1000e-6);                  // C6
        c.addResistor ("vcc", "vd", 220.0);                              // R6
        c.addCapacitor ("vd", "0", 100e-6);                              // C7

        // input and VOLUME
        c.setInput ("jin", 100.0);
        rVolTop = c.addResistor ("jin", "w", 5e3);
        rVolBot = c.addResistor ("w", "0", 5e3);
        c.addCapacitor ("w", "0", ge ? 1e-9 : 10e-12);                   // 1n / C1
        c.addCapacitor ("w", "b1", 10e-6);                               // C2

        // Q1
        c.addResistor ("vd", "b1", ge ? 470e3 : 1.0e6);                  // R1
        c.addResistor ("b1", "efb", ge ? 39e3 : 120e3);                  // R2
        transistor ("b1", "c1", "e1", q1);
        c.addResistor ("e1", "efb", ge ? 510.0 : 470.0);                 // R3
        c.addCapacitor ("e1", "efb", 47e-6);                             // C3
        c.addResistor ("efb", "0", 47.0);                                // R4
        c.addResistor ("vd", "c1", 4.7e3);                               // R5
        c.addResistor ("s16", "efb", 68e3);                              // R13: global feedback

        // Q2 driver
        c.addCapacitor ("c1", "b2", 10e-6);                              // C4
        c.addResistor ("vd", "b2", 15e3);                                // R15
        c.addResistor ("b2", "0", 6.8e3);                                // R7
        transistor ("b2", "c2", "e2", q2);
        c.addResistor ("e2", "0", 220.0);                                // R9
        c.addCapacitor ("e2", "0", 100e-6);                              // C5
        // SI: R8 680 across the primary. GE has none drawn; 2k stands in for the driver transformer's own
        // losses, and 2n base-collector for the slow driver: without them the model (ideal-ish transformers,
        // fast junctions) rings at 50 kHz inside the feedback loop, which the real amp does not.
        c.addResistor ("vcc", "c2", ge ? 2000.0 : 680.0);
        c.addCapacitor ("b2", "c2", 2e-9);

        // TR1: primary vcc -> c2, secondary b3 | ct1 | b4 (2:1+1)
        c.addResistor ("vcc", "p1", 150.0);
        c.addResistor ("b3", "s1a", 40.0);
        c.addResistor ("b4", "s1b", 40.0);
        c.addTransformer ({ { "p1", "c2" }, { "s1a", "ct1" }, { "ct1", "s1b" } }, { 1.0, 0.5, 0.5 }, 3.0, 0.99);

        // output bias network on the centre tap
        c.addResistor ("vcc", "ct1", ge ? 4.7e3 : 820.0);                // R10
        c.addResistor ("ct1", "0", 220.0);                               // R11
        if (ge) c.addResistor ("ct1", "0", kGreen);                      // "Green": NTC
        else c.addDiode ("ct1", "0", 2.52e-9, 1.75);                     // D1 1N4148

        // Q3 / Q4 push-pull
        transistor ("b3", "c3", "eo", qo);
        transistor ("b4", "c4", "eo", qo);
        c.addResistor ("eo", "0", ge ? 1.0 : 2.2);                       // R12
        if (! ge) c.addCapacitor ("c3", "c4", 100e-9);                   // C8

        // TR2: primary halves c3 | ct2 | c4 (centre tap to vcc), secondary 0 | s8 | s16
        c.addResistor ("c3", "p2a", 0.5);
        c.addResistor ("c4", "p2b", 0.5);
        c.addResistor ("vcc", "ct2", 0.05);
        c.addResistor ("s8w", "s8", 0.35);
        c.addResistor ("s16w", "s16", 0.15);
        static constexpr double n8 = 0.85, n16 = n8 * 0.41421356;
        c.addTransformer ({ { "p2a", "ct2" }, { "ct2", "p2b" }, { "s8w", "0" }, { "s16w", "s8" } },
                          { 1.0, 1.0, n8, n16 }, 0.06, 0.997);

        // loads: 8 ohm speaker (voice coil R + L), PREAMP OUT (33k into 1M)
        c.addResistor ("s8", "vc", 6.5);
        c.addCoupledInductors ({ { "vc", "0" } }, { 0.4e-3 });
        c.addResistor ("s16", "po", 33e3);
        c.addResistor ("po", "0", 1e6);

        nOut = c.node ("s16");
    }

    static constexpr double kGreen = 150.0;

    CircuitStage c;
    CircuitStage::Rest atRest;
    Version ver = silicon;
    double fs = 0.0;
    int rVolTop = 0, rVolBot = 0, rEsr = 0, railBat = 0, nOut = 0;
    Params current, applied;
    bool first = true;
};

// BOOST: a one-transistor silicon booster in front of the amp (the classic LPB-1 circuit: 2N5088,
// 430k / 43k bias, 10k collector, 390 emitter, 100n in and out, 100k level pot). Not part of either
// Pignose: it stands for the pedal people put in front of one. The knob is set in dB of small-signal gain
// (0 = bypassed); the level pot is placed to give it, and the booster's own transistor adds a little
// asymmetric grit when it is hit hard.
class PignoseBoost
{
public:
    static constexpr double kMaxDb = 24.0;
    static constexpr double kFullDb = 25.7;   // small-signal gain with the level pot full up

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        c = CircuitStage();
        c.addRail ("v9", 9.0);
        c.setInput ("in", 1000.0);
        c.addCapacitor ("in", "b", 100e-9);
        c.addResistor ("v9", "b", 430e3);
        c.addResistor ("b", "0", 43e3);
        c.addNPN ("b", "col", "e", 2.0e-14, 500, 5, 1.0);
        c.addCapacitor ("b", "col", 4e-12);
        c.addResistor ("v9", "col", 10e3);
        c.addResistor ("e", "0", 390.0);
        c.addCapacitor ("col", "o", 100e-9);
        rTop = c.addResistor ("o", "w", 50e3);
        rBot = c.addResistor ("w", "0", 50e3);
        c.addResistor ("w", "0", 1e6);                                   // the amp's input as load
        nOut = c.node ("w");
        c.finalise (fs);
        c.reset(); c.settle (fs, 1.0); atRest = c.rest();
        applied = -1.0;
        setBoostDb (target);
    }

    void reset() { c.toRest (atRest); }       // from the audio thread too: it must not allocate

    void setBoostDb (double db)
    {
        target = std::clamp (db, 0.0, kMaxDb);
        if (fs <= 0.0 || std::abs (target - applied) < 1.0e-3) return;
        applied = target;
        const double frac = std::clamp (std::pow (10.0, (target - kFullDb) / 20.0), 1.0e-4, 1.0);   // wiper fraction
        c.setResistance (rTop, std::max (1.0, 100e3 * (1.0 - frac)));
        c.setResistance (rBot, std::max (1.0, 100e3 * frac));
        c.rebuild();
    }

    inline double process (double v) { return c.process (v, nOut); }

private:
    CircuitStage c;
    CircuitStage::Rest atRest;
    double fs = 0.0, target = 0.0, applied = -1.0;
    int rTop = 0, rBot = 0, nOut = 0;
};

// The little closed box: a 5" full-range cone a few inches from the mic (lid wide open).
class PignoseSpeaker
{
public:
    void prepare (double sampleRate)
    {
        f[0].setHighPass (sampleRate, 110.0, 1.05);     // sealed 5": steep low end
        f[1].setPeak (sampleRate, 190.0, 1.4, 4.0);     // cone resonance in the box
        f[2].setPeak (sampleRate, 1100.0, 1.1, 3.0);    // boxy honk
        f[3].setPeak (sampleRate, 2900.0, 1.6, 3.5);    // cone break-up
        f[4].setLowPass (sampleRate, 5600.0, 0.75);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[5];
};

// The hinged lid in front of whatever speaker is playing. LID 0 = shut (muffled, boxy, lower honk),
// 1 = wide open (no effect).
class PignoseLid
{
public:
    void prepare (double sampleRate) { fs = sampleRate; setLid (1.0); reset(); }
    void reset() { for (auto& b : f) b.reset(); fresh = true; }

    // it glides there (about 30 ms); before the first sample it is there already
    void setLid (double l)
    {
        l = std::clamp (l, 0.0, 1.0);
        if (std::abs (l - want) >= 1.0e-4) want = l;
    }

    inline double process (double x)
    {
        if (fresh || lid != want || mix != (want < 0.9999 ? 1.0 : 0.0)) step();
        if (mix <= 0.0) return x;
        double y = x; for (auto& b : f) y = b.process (y);
        return mix >= 1.0 ? y : x + mix * (y - x);
    }

private:
    void step()
    {
        const double to = want < 0.9999 ? 1.0 : 0.0, by = 1.0 / (0.01 * fs);
        if (fresh) { fresh = false; lid = soft = want; mix = to; tune(); return; }
        if (mix <= 0.0) { lid = soft = want; tune(); for (auto& b : f) b.reset(); }       // unheard: it can start afresh
        if (mix != to) mix = to > mix ? std::min (to, mix + by) : std::max (to, mix - by);
        if (lid != want && ++count >= 8)
        {   // twice smoothed: it neither starts nor stops with a jerk
            count = 0; const double k = 1.0 - std::exp (-8.0 / (0.005 * fs)); soft += k * (want - soft); lid += k * (soft - lid);
            if (std::abs (want - lid) < 1.0e-3 && std::abs (want - soft) < 1.0e-3) lid = soft = want;
            tune();
        }
    }
    void tune()
    {
        const double l = lid;
        const double shut = 1.0 - l;
        f[0].setPeak (fs, 1100.0 - 350.0 * shut, 1.1, 3.0 * shut);    // the box resonance comes forward
        f[1].setHighShelf (fs, 1800.0, -11.0 * shut, 0.8);            // the lid in front of the cone
        f[2].setLowPass (fs, 20000.0 - 15600.0 * shut, 0.75);
        f[3].setLowShelf (fs, 160.0, 2.0 * shut, 0.8);                // a little bass build-up in the closed space
    }

    double fs = 48000.0, want = 1.0, soft = 1.0, lid = 1.0, mix = 0.0;
    int count = 0;
    bool fresh = true;
    Biquad f[4];
};

} // namespace decade
