// ParaEq.h - the EQ section of an Ibanez PQ-L parametric EQ pedal, solved as a circuit
// (schematic: Dirk Hendrik, 7 March 2008, "ibanez_pql").
//
//   U3.B   LOW / HI: 2.2u in, 20k || 100n and 20k to the + input; LOW (50kB) from the 20k junction to the
//          feedback node, wiper -> 2.2u -> 3k to ground; HI (50kB) between the + and - inputs, wiper ->
//          10n -> 3k to ground; feedback 20k || 100n, 20k to the - input.
//   U2.B   inverting x1 (27k in, 27k || 30p); U2.A inverting x1 (27k in, 27k || 30p).
//          MID (50kB) sits between the two - inputs (3k3 each side); its wiper -> 10u -> node S.
//   U4.B / U3.A / U4.A   state-variable band-pass: summer (10k / 10k, 10k to the + input), two integrators
//          680 + FREQ (dual 50kC) into 39n. S is fed back from the band-pass output through 15k and drives
//          the summer's + input through 10u + Q (50kA) + 820; U2.B's output drives its - input through
//          the other half of Q + 820.
//   out    2.2u, 510k.
// Left out, both linear and net flat: the input buffer's pre-emphasis (4k7 over 470 + 10n) and the output's
// matching de-emphasis (4k7 into 10n + 470), the JFET bypass switching and the output buffer.
// The op-amps (4558) never clip at guitar levels here: they are linear amplifiers in the solve.
// LEVEL is an extra trim, not on the pedal.
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"

namespace decade
{
class ParaEq
{
public:
    struct Params { double low = 0.5, mid = 0.5, freq = 0.5, q = 0.5, high = 0.5, level = 0.0; };   // knobs 0..1, level dB

    void prepare (double sampleRate)
    {
        c = CircuitStage();
        build();
        c.finalise (sampleRate);
        prepared = true;
        first = true;
        set (cur);
        c.reset();
        c.settle (sampleRate, 1.0);
    }
    void reset() { c.reset(); }

    // FREQ knob (0..1) -> resistance of each FREQ section, and the band centre it gives
    static double freqOhms (double k) { k = std::clamp (k, 0.0, 1.0); return 50e3 * (std::pow (81.0, 1.0 - k) - 1.0) / 80.0; }
    static double centreHz (double k) { return 1.0 / (2.0 * 3.14159265358979 * (680.0 + freqOhms (k)) * 39e-9); }

    void set (const Params& p)
    {
        if (! first && p.low == cur.low && p.mid == cur.mid && p.freq == cur.freq && p.q == cur.q && p.high == cur.high && p.level == cur.level) return;
        const bool circuit = first || p.low != cur.low || p.mid != cur.mid || p.freq != cur.freq || p.q != cur.q || p.high != cur.high;
        cur = p; first = false;
        gain = std::pow (10.0, p.level / 20.0);
        if (! circuit || ! prepared) { if (! prepared) first = true; return; }
        auto pot = [this] (int a, int b, double toB)   // toB = 1: wiper at the "b" end
        {
            toB = std::clamp (toB, 0.0, 1.0);
            c.setResistance (a, std::max (1.0, 50e3 * toB));
            c.setResistance (b, std::max (1.0, 50e3 * (1.0 - toB)));
        };
        pot (rLowA, rLowB, p.low);
        pot (rHiA, rHiB, p.high);
        pot (rMidA, rMidB, p.mid);
        const double rf = std::max (1.0, freqOhms (p.freq));
        c.setResistance (rFreqA, rf);
        c.setResistance (rFreqB, rf);
        // Q: 50kA rheostats; knob up = narrower band
        const double qk = std::clamp (p.q, 0.0, 1.0);
        const double rq = std::max (1.0, 50e3 * (std::pow (81.0, qk) - 1.0) / 80.0);
        c.setResistance (rQa, rq);
        c.setResistance (rQb, rq);
        c.rebuild();
    }

    inline double process (double x) { return gain * c.process (x, nOut); }

private:
    void build()
    {
        static constexpr double A = 1e5, ro = 50.0;
        c.setInput ("in", 1.0);
        // U3.B: LOW / HI
        c.addCapacitor ("in", "x", 2.2e-6);                // C4
        c.addResistor ("x", "0", 100e3);                   // R7 (VBIAS)
        c.addResistor ("x", "a", 20e3);                    // R46
        c.addCapacitor ("x", "a", 100e-9);                 // C19
        c.addResistor ("a", "b", 20e3);                    // R48
        rLowA = c.addResistor ("a", "wl", 25e3);           // VR1 LOW
        rLowB = c.addResistor ("wl", "n", 25e3);
        c.addCapacitor ("wl", "l1", 2.2e-6);               // C21
        c.addResistor ("l1", "0", 3e3);                    // R49
        rHiA = c.addResistor ("b", "wh", 25e3);            // VR3 HI
        rHiB = c.addResistor ("wh", "m", 25e3);
        c.addCapacitor ("wh", "h1", 10e-9);                // C20
        c.addResistor ("h1", "0", 3e3);                    // R50
        c.addResistor ("m", "n", 20e3);                    // R47
        c.addResistor ("n", "o3", 20e3);                   // R8
        c.addCapacitor ("n", "o3", 100e-9);                // C5
        c.addLinearAmp ("b", "m", "o3", A, ro);            // U3.B
        // U2.B / U2.A with MID between their - inputs
        c.addCapacitor ("o3", "c6", 2.2e-6);               // C6
        c.addResistor ("c6", "p", 27e3);                   // R52
        c.addResistor ("p", "qn", 27e3);                   // R5
        c.addCapacitor ("p", "qn", 30e-12);                // C26
        c.addLinearAmp ("0", "p", "qn", A, ro);            // U2.B
        c.addResistor ("qn", "r", 27e3);                   // R10
        c.addResistor ("r", "o2", 27e3);                   // R13
        c.addCapacitor ("r", "o2", 30e-12);                // C7
        c.addLinearAmp ("0", "r", "o2", A, ro);            // U2.A
        c.addResistor ("p", "m1", 3.3e3);                  // R6
        rMidA = c.addResistor ("m1", "wm", 25e3);          // VR2 MID
        rMidB = c.addResistor ("wm", "m2", 25e3);
        c.addResistor ("m2", "r", 3.3e3);                  // R11
        c.addCapacitor ("wm", "s", 10e-6);                 // C22
        c.addResistor ("s", "bp", 15e3);                   // R51
        // state-variable filter
        c.addCapacitor ("s", "c23", 10e-6);                // C23
        rQb = c.addResistor ("c23", "q5b", 25e3);          // VR5.B
        c.addResistor ("q5b", "sp", 820.0);                // R38
        c.addResistor ("sp", "0", 10e3);                   // R39 (VBIAS)
        rQa = c.addResistor ("qn", "q5a", 25e3);           // VR5.A
        c.addResistor ("q5a", "sn", 820.0);                // R37
        c.addResistor ("lp", "sn", 10e3);                  // R35
        c.addResistor ("sn", "hp", 10e3);                  // R36
        c.addLinearAmp ("sp", "sn", "hp", A, ro);          // U4.B
        c.addResistor ("hp", "f1", 680.0);                 // R40
        rFreqB = c.addResistor ("f1", "i1", 25e3);         // VR4.B
        c.addCapacitor ("i1", "bp", 39e-9);                // C17
        c.addLinearAmp ("0", "i1", "bp", A, ro);           // U3.A
        c.addResistor ("bp", "f2", 680.0);                 // R43
        rFreqA = c.addResistor ("f2", "i2", 25e3);         // VR4.A
        c.addCapacitor ("i2", "lp", 39e-9);                // C18
        c.addLinearAmp ("0", "i2", "lp", A, ro);           // U4.A
        // output coupling
        c.addCapacitor ("o2", "out", 2.2e-6);              // C27
        c.addResistor ("out", "0", 510e3);                 // R14
        nOut = c.node ("out");
    }

    CircuitStage c;
    int rLowA = 0, rLowB = 0, rHiA = 0, rHiB = 0, rMidA = 0, rMidB = 0, rFreqA = 0, rFreqB = 0, rQa = 0, rQb = 0, nOut = 0;
    Params cur;
    bool first = true, prepared = false;
    double gain = 1.0;
};
} // namespace decade
