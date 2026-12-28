// BigMuff.h - four-transistor muff fuzz (red/black V3 topology, 9 V).
//
//   in -> Q1 input booster (shunt feedback, 39k / 470k / 470 pF)
//      -> SUSTAIN (100k divider; here audio taper and a 100R foot so the minimum is milder)
//      -> Q2, Q3 clipping stages: shunt feedback 470k, back-to-back 1N914 in the
//         collector-base loop (through 1 uF), 470 pF Miller, 150R emitters
//      -> TONE: passive low-pass / high-pass blend (classic mid scoop)
//      -> Q4 output recovery (~13 dB)
//
// Q2 and Q3 are simulated transistor by transistor (Ebers-Moll) on a real 9 V supply.
// GATE starves that supply through a series resistance (like a dying battery / bias
// knob), which makes the fuzz sputter and choke on decays. Q1 and Q4 never clip in
// normal use and run as linear small-signal amplifiers to keep the cost low.
#pragma once
#include "CircuitStage.h"

namespace decade
{

class BigMuff
{
public:
    struct Params { double sustain = 0.6, tone = 0.5, gate = 0.0; };

    void prepare (double fs)
    {
        c = CircuitStage();
        build();
        c.finalise (fs);
        first = true;
        setParams (current);
        c.settle (fs);
        c.process (0.0, nOut);
    }
    void reset() { c.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (! built) return;
        bool r = first;
        if (first || p.sustain != applied.sustain)
        {
            // exponential taper over 70 dB: the knob walks evenly from a light, open fuzz
            // (only Q3 clipping) to the full two-stage sustain wall
            const double k = std::clamp (p.sustain, 0.0, 1.0), s = std::pow (10.0, 3.5 * (k - 1.0));
            c.setResistance (rSusTop, std::max (1.0, 100e3 * (1.0 - s)));
            c.setResistance (rSusBot, std::max (1.0, 100e3 * s));
            r = true;
        }
        if (first || p.tone != applied.tone)
        {
            const double t = std::clamp (p.tone, 0.0, 1.0);     // 0 = bass side (low-pass), 1 = treble side
            c.setResistance (rToneL, std::max (1.0, 100e3 * t));
            c.setResistance (rToneH, std::max (1.0, 100e3 * (1.0 - t)));
            r = true;
        }
        if (first || p.gate != applied.gate)
        {
            // supply series resistance: 22 ohm (fresh battery) .. 6.8k (starved)
            c.setResistance (rSag, 22.0 * std::pow (310.0, std::clamp (p.gate, 0.0, 1.0)));
            r = true;
        }
        if (r) c.rebuild();
        applied = p; first = false;
    }

    inline double process (double vin) { return c.process (vin, nOut); }
    CircuitStage& stage() { return c; }

private:
    void build()
    {
        static constexpr double kIs = 2.0e-14, kBf = 500.0, kBr = 5.0;        // 2N5088-ish
        static constexpr double kDIs = 2.52e-9, kDn = 1.75;                   // 1N914
        auto& k = c;
        k.setInput ("in", 100.0);
        // ---- Q1 input booster (linear): base sees 39k from the input, 470k || 470p feedback
        k.addCapacitor ("in", "i1", 1e-6);
        k.addResistor ("i1", "b1", 39e3);
        k.addResistor ("b1", "0", 100e3);
        k.addResistor ("b1", "0", 16.5e3);                  // beta * (re + 100R) input impedance
        k.addResistor ("c1", "b1", 470e3);
        k.addCapacitor ("c1", "b1", 470e-12);
        k.addLinearAmp ("0", "b1", "c1", 91.0, 15e3);       // gm_eff * Rc, collector 15k
        // ---- SUSTAIN: 100k lin pot + 1k foot
        k.addCapacitor ("c1", "st", 0.1e-6);
        rSusTop = k.addResistor ("st", "sw", 50e3);
        rSusBot = k.addResistor ("sw", "sf", 50e3);
        k.addResistor ("sf", "0", 10.0);                     // foot (1k in the pedal; lower = cleaner minimum)
        // ---- supply (GATE = series resistance) feeding the clipping stages
        k.addRail ("v9", 9.0);
        rSag = k.addResistor ("v9", "vcc", 22.0);
        k.addCapacitor ("vcc", "0", 100e-6);
        // ---- Q2 clipping stage
        k.addCapacitor ("sw", "s2", 0.1e-6);
        k.addResistor ("s2", "b2", 10e3);
        clipStage (k, "b2", "c2", "e2", 10e3, kIs, kBf, kBr, kDIs, kDn);
        // ---- Q3 clipping stage
        k.addCapacitor ("c2", "s3", 0.1e-6);
        k.addResistor ("s3", "b3", 10e3);
        clipStage (k, "b3", "c3", "e3", 15e3, kIs, kBf, kBr, kDIs, kDn);
        // ---- TONE: low-pass 22k / 10n, high-pass 4n / 22k, 100k lin blend pot
        k.addCapacitor ("c3", "t", 0.1e-6);
        k.addResistor ("t", "tl", 22e3);
        k.addCapacitor ("tl", "0", 10e-9);
        k.addCapacitor ("t", "th", 4e-9);
        k.addResistor ("th", "0", 22e3);
        rToneL = k.addResistor ("tl", "tw", 50e3);
        rToneH = k.addResistor ("tw", "th", 50e3);
        // ---- Q4 output recovery (linear, ~13 dB), into a 100k volume pot
        k.addCapacitor ("tw", "b4", 0.1e-6);
        k.addResistor ("b4", "0", 45e3);                    // bias divider || beta * 3.3k
        k.addLinearAmp ("0", "b4", "c4", 4.5, 15e3);
        k.addCapacitor ("c4", "out", 1e-6);
        k.addResistor ("out", "0", 100e3);
        nOut = k.node ("out");
        built = true;
    }

    static void clipStage (CircuitStage& k, const std::string& b, const std::string& col, const std::string& e,
                           double rc, double Is, double bf, double br, double dIs, double dn)
    {
        k.addResistor ("vcc", col, rc);
        k.addResistor (e, "0", 150.0);
        k.addResistor (col, b, 470e3);                       // DC + AC shunt feedback
        k.addResistor (b, "0", 100e3);
        k.addCapacitor (col, b, 470e-12);
        k.addCapacitor (col, col + "d", 1e-6);               // diodes in series with 1 uF
        k.addDiodePair (col + "d", b, dIs, dn);
        k.addNPN (b, col, e, Is, bf, br);
    }

    CircuitStage c;
    Params current, applied;
    bool first = true, built = false;
    int rSusTop = 0, rSusBot = 0, rToneL = 0, rToneH = 0, rSag = 0, nOut = 0;
};

} // namespace decade
