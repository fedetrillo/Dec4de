// DecadePreamp.h
// Peavey Decade (c. 1980) preamp, built component-by-component from the
// LiveSPICE schematic "Peavey Decade (Preamp section).schx"
// (github.com/MARKTHERENCE/LiveSPICE-MK-Circuits, GPLv3).
//
// AC-equivalent model: the 11 V bias rail and the 23 V supply are AC ground,
// op-amps clip symmetrically at +/- VSAT around the bias point.
//
// Stage A/B : input network, X1 (gain stage with diode feedback D3/D4),
//             saturation switch (Q1 grounds C7 -> T-network feedback + D5/D6),
//             PRE dual-function pot, tone stack (L, M, H).
// Stage C   : X3 buffer (ideal), X2 recovery stage (gain 4.3), D7/D8 clamp, POST pot.

#pragma once
#include "CircuitStage.h"
#include "Filters.h"

namespace decade
{

class DecadePreamp
{
public:
    struct Params
    {
        double pre = 0.5, low = 0.5, mid = 0.5, high = 0.5, post = 0.5; // 0..1 knob positions
        bool saturation = false;
    };

    void prepare (double sampleRate)
    {
        ab = CircuitStage();
        c = CircuitStage();
        static constexpr double Is = 2.52e-9, n = 1.752;   // 1N4148 as in the schematic
        static constexpr double VSAT = 10.5;               // ~23 V single supply, biased at 11 V
        static constexpr double A_OL = 3.0e5;              // 4558 open-loop gain
        static constexpr double ROUT = 10.0;

        // ---------- input + X1 gain stage ----------
        ab.setInput ("n2", 1.0e3);                 // R1 1k
        ab.addCapacitor ("n2", "n3", 100e-9);       // C1
        ab.addCapacitor ("n3", "0", 100e-12);       // C2
        ab.addResistor ("n3", "0", 220e3);          // R2 to bias
        ab.addOpAmp ("n3", "n4", "n5", A_OL, VSAT, ROUT); // X1
        ab.addCapacitor ("n4", "n5", 100e-12);      // C4
        ab.addResistor ("n4", "n6", 33e3);          // R3
        ab.addCapacitor ("n6", "n5", 6.8e-9);       // C5
        ab.addResistor ("n5", "n6", 10e3);          // R4
        ab.addResistor ("n5", "n7", 2.7e3);         // R5
        ab.addDiodePair ("n6", "n7", Is, n);        // D3/D4
        ab.addResistor ("n8", "n6", 6.8e3);         // R6
        ab.addResistor ("n6", "n8", 1.0e3);         // R7
        ab.addCapacitor ("n12", "n8", 22e-6);       // C7 (saturation cap)
        rQ1 = ab.addResistor ("n12", "0", 1e7);     // Q1 collector-emitter (switch)
        ab.addResistor ("n12", "n5", 47e3);         // R11
        ab.addCapacitor ("n4", "n13", 22e-9);       // C8
        ab.addResistor ("n13", "0", 4.7e3);         // R12
        ab.addCapacitor ("n4", "n14", 2.2e-6);      // C9
        ab.addResistor ("n14", "n15", 680.0);       // R13
        rPreA = ab.addResistor ("n15", "0", 5e3);   // PRE (anode-wiper), wiper at bias
        rPreK = ab.addResistor ("n18", "0", 5e3);   // PRE (cathode-wiper)
        // ---------- inter-stage + hard clip ----------
        ab.addResistor ("n5", "n16", 1.0e3);        // R14
        ab.addDiodePair ("n8", "n16", Is, n);       // D5/D6
        ab.addCapacitor ("n16", "n17", 2.2e-6);     // C10
        ab.addResistor ("n17", "n18", 2.7e3);       // R15
        // ---------- tone stack ----------
        ab.addResistor ("n18", "n19", 47e3);        // R16
        ab.addCapacitor ("n18", "n20", 270e-12);    // C11
        ab.addCapacitor ("n19", "n21", 33e-9);      // C12
        ab.addResistor ("n21", "n22", 10e3);        // R17
        rLow = ab.addResistor ("n22", "0", 125e3);  // L 250k log (rheostat)
        ab.addCapacitor ("n19", "n23", 100e-9);     // C13
        rMid = ab.addResistor ("n23", "0", 25e3);   // M 50k (rheostat)
        ab.addCapacitor ("n23", "0", 15e-9);        // C14
        rHighK = ab.addResistor ("n21", "n33", 125e3); // H 250k cathode-wiper
        rHighA = ab.addResistor ("n20", "n33", 125e3); // H 250k anode-wiper
        ab.addCapacitor ("n33", "n34", 100e-9);     // C15
        ab.addResistor ("n34", "0", 470e3);         // R18 to bias
        outAB = ab.node ("n34");
        ab.finalise (sampleRate);

        // ---------- X2 recovery stage + POST ----------
        c.addOpAmp ("", "n25", "n26", A_OL, VSAT, ROUT); // X2, v+ = buffered n34 (X3)
        c.addCapacitor ("n25", "n26", 100e-12);     // C16
        c.addResistor ("n25", "n26", 33e3);         // R19
        c.addCapacitor ("n25", "n27", 2.2e-6);      // C17
        c.addResistor ("n27", "0", 10e3);           // R20
        c.addResistor ("n26", "n28", 1.0e3);        // R21
        c.addCapacitor ("n28", "n29", 2.2e-6);      // C18
        c.addDiodePair ("n29", "0", Is, n);         // D7/D8
        c.addResistor ("n29", "n30", 22e3);         // R22
        rPostA = c.addResistor ("n30", "out", 5e3); // POST anode-wiper
        rPostK = c.addResistor ("out", "0", 5e3);   // POST cathode-wiper
        outC = c.node ("out");
        c.finalise (sampleRate);

        applied = Params(); applied.pre = applied.low = applied.mid = applied.high = applied.post = -1.0; // force first update
        firstUpdate = true;
        setParams (Params());
    }

    // Potentiometer law from LiveSPICE (VariableResistor.AdjustWipe)
    static double wipe (double x, bool logTaper)
    {
        x = std::clamp (x, 1e-3, 1.0 - 1e-3);
        if (! logTaper) return x;
        const double e2 = std::exp (2.0);
        return (std::pow (e2, x) - 1.0) / (e2 - 1.0);
    }

    void setParams (const Params& np)
    {
        bool abDirty = false, cDirty = false;
        auto changed = [] (double a, double b) { return std::abs (a - b) > 1e-6; };
        if (changed (np.pre, applied.pre))
        {
            double P = wipe (np.pre, false);
            ab.setResistance (rPreK, 10e3 * P);
            ab.setResistance (rPreA, 10e3 * (1.0 - P));
            abDirty = true;
        }
        if (changed (np.low, applied.low)) { ab.setResistance (rLow, 250e3 * wipe (np.low, true)); abDirty = true; }
        if (changed (np.mid, applied.mid)) { ab.setResistance (rMid, 50e3 * wipe (np.mid, false)); abDirty = true; }
        if (changed (np.high, applied.high))
        {
            double P = wipe (np.high, false);
            ab.setResistance (rHighK, 250e3 * P);
            ab.setResistance (rHighA, 250e3 * (1.0 - P));
            abDirty = true;
        }
        if (np.saturation != applied.saturation || firstUpdate)
        {
            ab.setResistance (rQ1, np.saturation ? 5.0 : 1e7);
            abDirty = true;
        }
        if (changed (np.post, applied.post))
        {
            double P = wipe (np.post, false);
            c.setResistance (rPostK, 10e3 * P);
            c.setResistance (rPostA, 10e3 * (1.0 - P));
            cDirty = true;
        }
        applied = np;
        firstUpdate = false;
        if (abDirty) ab.rebuild();
        if (cDirty) c.rebuild();
    }

    // input/output in volts
    inline double process (double vin)
    {
        double v34 = ab.process (vin, outAB);
        return c.process (0.0, outC, v34);
    }

    void reset() { ab.reset(); c.reset(); }

    CircuitStage& stageAB() { return ab; }
    CircuitStage& stageC() { return c; }

private:
    CircuitStage ab, c;
    int outAB = -1, outC = -1;
    int rQ1 = 0, rPreA = 0, rPreK = 0, rLow = 0, rMid = 0, rHighK = 0, rHighA = 0, rPostA = 0, rPostK = 0;
    Params applied;
    bool firstUpdate = true;
};

// The combo's own speaker (CAB "ORIG 8\""): the Decade's ceramic 8" in its small, partly open-backed
// cabinet. Tighter low end than a bigger box with a little cabinet thump, a scooped low-mid, the
// bright 8" cone break-up around 1.6 kHz with some fizz above it, then a fast roll-off.
class DecadeSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 100.0, 0.9);
        f[1].setPeak (fs, 145.0, 1.3, 2.5);      // cabinet thump
        f[2].setPeak (fs, 450.0, 1.0, -2.5);     // low-mid scoop of the small open box
        f[3].setPeak (fs, 1600.0, 1.2, 4.5);     // cone break-up
        f[4].setPeak (fs, 3200.0, 2.0, 2.0);     // ceramic fizz
        f[5].setLowPass (fs, 5200.0, 0.8);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};

// The combo's 8" for the ORIGINAL voicing: fitted to the tonal balance of captures of a stock
// Decade (2026-12-12): a tight low end that falls fast under 100 Hz, more 600 Hz - 2 kHz, and an
// earlier top roll-off than our own DecadeSpeaker (the MOD voicing).
class DecadeSpeakerStock
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 262.2, 0.61);
        f[1].setHighPass (fs, 51.7, 3.00);
        f[2].setLowPass (fs, 4297, 0.85);
        f[3].setPeak (fs, 135, 1.30, 12.96);
        f[4].setPeak (fs, 723, 1.70, 3.30);
        f[5].setPeak (fs, 1739, 1.67, 4.54);
        f[6].setPeak (fs, 4386, 2.00, 3.85);
        f[7].setPeak (fs, 5319, 8.00, -6.70);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[8];
};

} // namespace decade
