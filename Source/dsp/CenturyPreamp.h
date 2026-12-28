// CenturyPreamp.h
// Bass preamp in the style of the later Peavey Century (PRE, SATURATION, EQ, POST).
//
// SATURATION is the circuit of US patent 4,405,832 (Peavey, J. C. Sondermeyer),
// FIG. 1, with the component table values:
//   R1 220k, R2 33k, R4 470, R5 10k (ganged), R6 1k (ganged), C2 100 pF,
//   C3 2 uF, C4 0.47 uF, C5 6800 pF, C6 2.2 uF, D1/D2 antiparallel.
//   R3 = 4.7k (the value the patent text uses for its worked example: Av = 8,
//   16 Hz / 50 kHz corners; the table's "330" is marked with a footnote).
//   Point A is grounded (effect on); with SATURATION at 0 the stage is clean.
// How the gang works (from the patent text):
//   R5 sits between point C and the amplifier output with its wiper on point B;
//   fully CCW the wiper is at the output (C5 shorted, no boost), turning CW puts
//   up to 10k || C5 in the feedback T-network whose shunt leg (C4 + R4) goes to
//   point A: more gain in a 700 Hz - 2 kHz bell. R6 (1k) blends from the clean
//   output (CCW) to the diode-clipped node (CW).
//
// PRE (not documented for this version, reconstructed): non-inverting op-amp
// gain stage, x1 to x22, feeding the saturation stage.
// The EQ and POST stages are linear and are done in the processor.

#pragma once
#include "CircuitStage.h"

namespace decade
{

class CenturyPreamp
{
public:
    struct Params { double pre = 0.5, saturation = 0.0; };

    void prepare (double sampleRate)
    {
        c = CircuitStage();
        static constexpr double VSAT = 13.0, A_OL = 2.0e5, ROUT = 10.0;
        static constexpr double Is = 2.52e-9, n = 1.752;    // 1N4148

        // ---- PRE stage (reconstructed) ----
        c.setInput ("in", 1.0e3);
        c.addCapacitor ("in", "p1", 100e-9);
        c.addResistor ("p1", "0", 1.0e6);
        c.addOpAmp ("p1", "pm", "po", A_OL, VSAT, ROUT);
        rPre = c.addResistor ("po", "pm", 50e3);        // gain pot (Rf)
        c.addCapacitor ("po", "pm", 47e-12);
        c.addResistor ("pm", "pg", 4.7e3);              // Rg
        c.addCapacitor ("pg", "0", 10e-6);              // DC gain 1

        // ---- SATURATION stage: patent FIG. 1 ----
        c.addCapacitor ("po", "n11", 100e-9);           // C1 (value not given in the patent)
        c.addResistor ("n11", "0", 220e3);              // R1
        c.addOpAmp ("n11", "n22", "n13", A_OL, VSAT, ROUT);  // U1
        c.addCapacitor ("n22", "n13", 100e-12);         // C2
        c.addResistor ("n22", "nB", 33e3);              // R2
        c.addCapacitor ("nB", "n13", 6.8e-9);           // C5
        rR5out = c.addResistor ("n13", "nB", 1.0);      // R5: output end .. wiper (B)
        rR5c   = c.addResistor ("nB", "nC", 10e3);      // R5: wiper (B) .. point C end
        c.addCapacitor ("nC", "n4", 0.47e-6);           // C4
        c.addResistor ("n4", "0", 470.0);               // R4 to point A (grounded)
        c.addCapacitor ("n22", "nD", 2.0e-6);           // C3
        c.addResistor ("nD", "0", 4.7e3);               // R3
        c.addCapacitor ("n13", "n31", 2.2e-6);          // C6
        rR6a = c.addResistor ("n31", "nW", 1.0);        // R6: terminal 31 .. wiper 30
        rR6b = c.addResistor ("nW", "n32", 1000.0);     // R6: wiper 30 .. terminal 32
        c.addDiodePair ("n32", "0", Is, n);             // D1/D2 to point A
        c.addResistor ("nW", "0", 47e3);                // next stage input (EQ)
        outNode = c.node ("nW");
        c.finalise (sampleRate);
        applied = { -1.0, -1.0 };
        setParams ({});
    }

    static double logTaper (double x)
    {
        x = std::clamp (x, 0.0, 1.0);
        const double e2 = std::exp (2.0);
        return (std::pow (e2, x) - 1.0) / (e2 - 1.0);
    }

    void setParams (const Params& np)
    {
        bool dirty = false;
        if (std::abs (np.pre - applied.pre) > 1e-6)
        {
            // x1 .. x22 (0 .. +27 dB), audio taper
            c.setResistance (rPre, 100e3 * logTaper (np.pre) + 10.0);
            dirty = true;
        }
        if (std::abs (np.saturation - applied.saturation) > 1e-6)
        {
            const double s = std::clamp (np.saturation, 0.0, 1.0);
            c.setResistance (rR5out, 10e3 * s + 1.0);           // CCW: wiper at the output
            c.setResistance (rR5c, 10e3 * (1.0 - s) + 1.0);
            c.setResistance (rR6a, 1000.0 * s + 0.5);           // CCW: clean terminal 31
            c.setResistance (rR6b, 1000.0 * (1.0 - s) + 0.5);
            dirty = true;
        }
        applied = np;
        if (dirty) c.rebuild();
    }

    inline double process (double vin) { return c.process (vin, outNode); }
    CircuitStage& stage() { return c; }

private:
    CircuitStage c;
    int outNode = -1, rPre = 0, rR5out = 0, rR5c = 0, rR6a = 0, rR6b = 0;
    Params applied;
};

} // namespace decade
