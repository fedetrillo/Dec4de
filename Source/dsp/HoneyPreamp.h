// HoneyPreamp.h - Danelectro Honeytone N-10 mini amp (drawn from PCB, Blackcorvo 2015).
//
//   in (1n to gnd) -> 1u -> TL072 #1 non-inverting, gain 1 + OVERDRIVE(0..100k) / 1k, 100p across
//   -> 10u -> 1k -> 1N4148 to ground (clips the positive half only)
//   -> splits:  1k5 -> 1u -> T (100n to gnd)                 = low-pass branch (~1 kHz)
//               22n -> C (1N4148 C->gnd, reversed) -> 10n -> L = bright, near all-pass branch
//   TONE 100k between T and L, wiper -> 10k -> VOLUME 100k -> 10n (1n to gnd)
//   -> TL072 #2 non-inverting, gain 1 + 2k2 / (1k + 470n) -> 1u -> 4k7 -> TDA7052 (BTL, ~39 dB)
//
// The 4.8 V bias rail (56k/47k with 47u + 100u) is an AC ground here. The TL072 on a 9 V
// single supply swings from about 1.5 V to 7.5 V, i.e. +2.7 / -3.3 V around the bias, which
// is where its own (asymmetric) clipping comes from. The TDA7052 is a fixed-gain bridge amp
// that clips on the battery: BATTERY sets how worn the cell is (lower volts, more sag).
#pragma once
#include "CircuitStage.h"
#include "PowerAmp.h"

namespace decade
{

class HoneyPreamp
{
public:
    struct Params { double overdrive = 0.3, tone = 0.5, volume = 0.5; };

    void prepare (double fs)
    {
        c = CircuitStage();
        build();
        built = true;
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
        if (first || p.overdrive != applied.overdrive)
        {
            // A100K (audio taper) rheostat in the feedback loop: gain 1 + R / 1k
            const double d = std::clamp (p.overdrive, 0.0, 1.0);
            c.setResistance (rOd, 10.0 + 100e3 * (std::pow (10.0, 2.0 * d) - 1.0) / 99.0);
            r = true;
        }
        if (first || p.tone != applied.tone)
        {
            const double t = std::clamp (p.tone, 0.0, 1.0);     // 0 = dark (T side), 1 = bright (L side)
            c.setResistance (rToneT, std::max (1.0, 100e3 * t));
            c.setResistance (rToneL, std::max (1.0, 100e3 * (1.0 - t)));
            r = true;
        }
        if (first || p.volume != applied.volume)
        {
            // 100k audio-taper volume (pot to ground, wiper out)
            const double v = std::clamp (p.volume, 0.0, 1.0), a = (std::pow (10.0, 2.0 * v) - 1.0) / 99.0;
            c.setResistance (rVolTop, std::max (1.0, 100e3 * (1.0 - a)));
            c.setResistance (rVolBot, std::max (1.0, 100e3 * a));
            r = true;
        }
        if (r) c.rebuild();
        applied = p; first = false;
    }

    // returns the TDA7052 input voltage (after the 1u / 4k7)
    inline double process (double vin) { return c.process (vin, nOut); }
    CircuitStage& stage() { return c; }

private:
    void build()
    {
        static constexpr double kDIs = 2.52e-9, kDn = 1.75;          // 1N4148
        static constexpr double kA = 2.0e5;                           // TL072 open-loop gain
        static constexpr double kLo = -3.3, kHi = 2.7;                // swing around the 4.8 V bias on 9 V
        auto& k = c;
        k.setInput ("in", 100.0);
        k.addCapacitor ("in", "0", 1e-9);
        k.addCapacitor ("in", "p1", 1e-6);
        k.addResistor ("p1", "0", 330e3);                      // to the bias rail (AC ground)
        k.addAmpAsym ("p1", "m1", "o1", kA, kLo, kHi, 50.0);
        rOd = k.addResistor ("o1", "m1", 30e3);                // OVERDRIVE
        k.addCapacitor ("o1", "m1", 100e-12);
        k.addResistor ("m1", "g1", 1e3);
        k.addCapacitor ("g1", "0", 1e-6);
        // clipping + tone
        k.addCapacitor ("o1", "a0", 10e-6);
        k.addResistor ("a0", "A", 1e3);
        k.addDiode ("A", "0", kDIs, kDn);                      // positive half only
        k.addResistor ("A", "TOP", 1.5e3);
        k.addCapacitor ("TOP", "T", 1e-6);
        k.addCapacitor ("T", "0", 100e-9);
        k.addCapacitor ("A", "C", 22e-9);                       // bright branch straight from the clip node
        k.addDiode ("0", "C", kDIs, kDn);                      // reversed: clips C's negative half
        k.addCapacitor ("C", "L", 10e-9);
        rToneT = k.addResistor ("T", "W", 50e3);
        rToneL = k.addResistor ("W", "L", 50e3);
        k.addResistor ("W", "V", 10e3);
        rVolTop = k.addResistor ("V", "VW", 50e3);
        rVolBot = k.addResistor ("VW", "0", 50e3);
        k.addCapacitor ("VW", "p2", 10e-9);
        k.addCapacitor ("p2", "0", 1e-9);
        k.addResistor ("p2", "0", 470e3);
        // stage 2: x3.2
        k.addAmpAsym ("p2", "m2", "o2", kA, kLo, kHi, 50.0);
        k.addResistor ("o2", "m2", 2.2e3);
        k.addResistor ("m2", "g2", 1e3);
        k.addCapacitor ("g2", "0", 470e-9);
        k.addCapacitor ("o2", "out", 1e-6);
        k.addResistor ("out", "0", 4.7e3);
        nOut = k.node ("out");
    }

    CircuitStage c;
    Params current, applied;
    bool first = true, built = false;
    int rOd = 0, rToneT = 0, rToneL = 0, rVolTop = 0, rVolBot = 0, nOut = 0;
};

// TDA7052 bridge amp on a 9 V cell: ~39 dB fixed gain, output clips at the battery
// voltage minus ~1.6 V. A worn battery (higher internal resistance) sags under load.
class Tda7052
{
public:
    void prepare (double fs) { sagCoef = 1.0 - std::exp (-1.0 / (0.030 * fs)); relCoef = 1.0 - std::exp (-1.0 / (0.250 * fs)); sag = 0.0; }
    void setBattery (double fresh)   // 1 = fresh 9 V, 0 = nearly dead
    {
        fresh = std::clamp (fresh, 0.0, 1.0);
        vbat = 6.8 + 2.4 * fresh;                      // open-circuit cell voltage
        rint = 1.5 + 8.0 * (1.0 - fresh) * (1.0 - fresh);    // internal resistance, ohms
    }
    // returns the speaker voltage
    inline double process (double vin)
    {
        const double vsup = std::max (4.5, vbat - sag);
        const double clip = 0.5 * (vsup - 1.6);        // per-side swing; bridge doubles it
        const double y = solidStatePowerAmp (89.0 * vin, 2.0 * clip);
        // supply current ~ |Vout| / 8 ohm (speaker) -> sag through the cell's internal resistance
        const double target = rint * std::abs (y) / 8.0 * 0.6;
        sag += (target > sag ? sagCoef : relCoef) * (target - sag);
        return y;
    }
    double fullScale() const { return vbat - 1.6; }
    double sagVolts() const { return sag; }
private:
    double vbat = 9.2, rint = 1.5, sag = 0.0, sagCoef = 0.01, relCoef = 0.001;
};

} // namespace decade
