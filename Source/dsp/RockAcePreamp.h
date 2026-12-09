// RockAcePreamp.h - the Rockman "Ace" headphone amps (Scholz design, Dunlop reissue): Guitar Ace and
// Metal Ace, from the darthoverdrive trace "Rockman Guitar / Metal Ace" rev 1.1 (3/27/2011), which
// draws both on one board with a table of the parts that differ.
//
//   in    C11 2n7 / R13 1M -> R14 10k -> U2b buffer -> C12 4n7 -> R12 2k4 -> X (R11 27k to bias)
//         X is shorted to bias by CLN (SW2) or by SEMI (SW1): 14 kHz high-pass; only DIST + HVY
//         leaves R11 in (1.1 kHz). The Rockman trick: mostly treble goes into the compressor.
//   U2a   the Sustainor compressor: non-inverting, R22 160k || C31 100p feedback, ground leg
//         C26 / C30 (22u back to back) -> R34 56k || (R35 390 + JFET Q1 2N4340).
//         Detector: R23 390 -> D5 onto C27 560n (R39 10M, R38 10M bleed), U4 TL061 x (1 + TP1 20k / R40 12k)
//         -> R37 / R36 10M / 10M -> Q1 gate. Quiet: Q1 on, gain ~ 200. Loud: Q1 pinches, gain ~ 4.
//         D4 + LED1 on the detector node clamp its negative swing (about -2.4 V): they cap the control
//         voltage (less pumping) and light when the compressor works hard. TJ1 (jumper) disconnects the
//         detector: no compression, U2a stays at full gain.
//   paths from U2a, chosen by the two push switches:
//     SW1-4 (SEMI)  R33 4k7, shunt C25 680n + R32 750                  -> distortion
//     SW1-6 (HVY)   C19 150n / R31 10k, R30 560 / C24 82n, R21 3k2 / C18 27n -> distortion
//     SW2-4 (CLN)   R9 2k7, shunt C29 / C10 2u2 + R10 390, R8 8k || C9 12n   -> output
//   dist  U3d inverting, R7 33k + C17 10n in, R20 1M || 1N4148 pair; R4 330k -> R5 16k (+ C8, shorted
//         by HVY) || R19 -> R18 68k1 -> R17 || C16 + C15; U3b non-inverting (R25, R26 / C21 / R27 T,
//         C22); R24 -> U3a inverting (R16 / C13 1n / R15 T, C20 150p)                -> SW2-6
//   out   R6 1k8 -> VR1 10kA VOLUME -> C4 -> LM386 (gain 20) -> 220u -> headphones
//
// Grounds in the signal path are the 4.5 V bias (U3c); everything here is AC around it.
// U2a and the detector run per sample (the JFET changes every sample); the filter / distortion
// network is solved with CircuitStage (U3d with its diodes on a Newton port).
#pragma once
#include <cmath>
#include <algorithm>
#include "CircuitStage.h"

namespace decade
{

class RockAcePreamp
{
public:
    enum Model { guitarAce = 0, metalAce = 1, mockman = 2, fetman = 3, kNumModels };
    static constexpr int kNumAceBoards = 2;

    struct Params
    {
        int model = guitarAce;
        bool dist = true;     // SW2: CLN (out) / DIST (in)
        bool heavy = false;   // SW1: SEMI (out) / HVY (in); on the Mockman: CLASSIC (out) / MODERN (in); Fetman: FAT / TIGHT
                              // (dist on the Fetman: EDGE (out, 5k6 bias leg) / FULL (in, 180k added))
        double trim = 0.5;    // TP1 20k trimmer (0..1): detector gain, how early the compressor bites
        bool comp = true;     // TJ1 jumper in
        double tone = 0.0;    // mod (0..1): 0 = stock; up = resistors in series with C15, C22 and C13 open up the post-clipper filter
    };

    // parts that differ between the boards (trace table)
    struct Values { double R15, R16, R17, R19, R24, R25, R26, R27, C8, C15, C16, C21, C22; };
    static const Values& values (int m)
    {
        static const Values v[kNumAceBoards] {
            { 100e3, 100e3, 47e3, 33e3, 110e3, 47e3, 82e3, 82e3, 1.2e-9, 4.7e-9, 56e-12, 8.2e-9, 1.5e-9 },   // Guitar Ace
            { 130e3, 130e3, 56e3, 47e3, 130e3, 30e3, 390e3, 0.0, 10e-9, 6.8e-9, 39e-12, 0.0, 12e-9 },        // Metal Ace (R27 jumper, no C21)
        };
        return v[std::clamp (m, 0, kNumAceBoards - 1)];
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate; T = 1.0 / fs;
        for (int m = 0; m < kNumAceBoards; ++m)
        {
            dist[m] = CircuitStage(); buildDist (dist[m], values (m), sw[m]); dist[m].finalise (fs);
        }
        clean = CircuitStage(); buildClean(); clean.finalise (fs);
        mock = CircuitStage(); buildMockman(); mock.finalise (fs);
        fet = CircuitStage(); buildFetman(); fet.finalise (fs);
        // C31 100p across R22 160k: 9.9 kHz, prewarped
        g11 = std::tan (kPi * 1.0 / (2.0 * kPi * 1e6 * 2.7e-9) / fs);
        gF = std::tan (kPi * std::min (1.0 / (2.0 * kPi * 160e3 * 100e-12), 0.45 * fs) / fs);
        first = true;
        setParams (current);
        reset();
    }

    void reset()
    {
        for (auto& d : dist) d.reset();
        clean.reset();
        mock.reset();
        fet.reset(); fetCount = 0;
        s11 = s12 = sCc = sF = 0.0;
        det = 0.0; rj = rjOn;
    }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        const int m = std::clamp (p.model, 0, (int) kNumModels - 1);
        if (m == fetman)
        {
            if (first || p.heavy != applied.heavy || p.dist != applied.dist || m != applied.model)
            {
                fet.setResistance (rFetEdge, p.dist ? kOff : kOn);
                fet.setResistance (rFetTight, p.heavy ? kOn : kOff);
                fet.rebuild();
            }
        }
        else if (m == mockman)
        {
            if (first || p.heavy != applied.heavy || m != applied.model)
            {
                mock.setResistance (rModern, p.heavy ? kOn : kOff);
                mock.rebuild();
            }
        }
        else if (first || p.heavy != applied.heavy || m != applied.model || p.tone != applied.tone)
        {
            auto& s = sw[m];
            const double t = sq (std::clamp (p.tone, 0.0, 1.0));
            dist[m].setResistance (s.tC15, std::max (0.1, 100e3 * t));
            dist[m].setResistance (s.tC22, std::max (0.1, 400e3 * t));
            dist[m].setResistance (s.tC13, std::max (0.1, 100e3 * t));
            dist[m].setResistance (s.semi, p.heavy ? kOff : kOn);
            dist[m].setResistance (s.hvy, p.heavy ? kOn : kOff);
            dist[m].setResistance (s.c8short, p.heavy ? kOn : kOff);
            dist[m].rebuild();
        }
        // input high-pass: X to bias unless DIST + HVY
        const double rIn = (p.dist && p.heavy) ? 2.4e3 + 27e3 : 2.4e3;
        g12 = std::tan (kPi * std::min (1.0 / (2.0 * kPi * rIn * 4.7e-9), 0.45 * fs) / fs);
        detGain = 0.5 * (1.0 + 20e3 * std::clamp (p.trim, 0.0, 1.0) / 12e3);
        applied = p; applied.model = m; first = false;
    }

    // guitar volts in, volts at the top of VOLUME (before the pot)
    inline double process (double vin)
    {
        if (applied.model == mockman) return mock.process (vin, nMock);
        if (applied.model == fetman) return processFetman (vin);

        // C11 2n7 / R13 1M (59 Hz), U2b buffer
        double x = tpHigh (vin, g11, s11);
        // C12 4n7 into R12 (+ R11)
        x = tpHigh (x, g12, s12);

        // ---- U2a: v- = v+ = x; ground leg current i through Cc (11u) and Rg = R34 || (R35 + Rj)
        const double rg = 1.0 / (1.0 / 56e3 + 1.0 / (390.0 + rj));
        const double gc = T / (2.0 * rg * 11e-6);
        const double vv = (x - sCc) * gc / (1.0 + gc);
        const double vc = vv + sCc; sCc = vc + vv;
        const double i = (x - vc) / rg;
        // feedback R22 || C31: Vf = lowpass (160k i)
        const double fv = (160e3 * i - sF) * gF / (1.0 + gF);
        const double vf = fv + sF; sF = vf + fv;
        double y = x + vf;
        y = y / std::sqrt (std::sqrt (1.0 + sq (sq (y / kU2Sat))));      // TL072 into its rails (~ +-3.3 V on 9 V)

        // ---- detector: D5 pulls C27 down to the negative peaks through R23; 10M || 10M bleed
        const double vq = y > -2.2 ? y : -2.2 - 0.25 * std::tanh ((-2.2 - y) / 0.25);   // D4 + LED1 clamp
        const double vd = det - vq - 0.55;
        const double id = vd > 0.0 && applied.comp ? vd / 440.0 : 0.0;
        det += T * (-id - det / 5.0e6) / 560e-9;
        det = std::max (det, -4.0);
        // U4 (TL061, swings down to about -3 V from bias), half to the gate
        const double vg = std::max (detGain * det * 2.0, -3.0) * 0.5;
        rj = vg > kVp ? rjOn / std::max (1.0e-4, 1.0 - vg / kVp) : 1.0e8;
        rj = std::min (rj, 1.0e8);
        peak = std::max (peak * 0.9995, applied.comp ? -2.0 - y : 0.0);   // LED1 current: how far past the clamp

        const auto& p = applied;
        if (! p.dist) return clean.process (y, nClean);
        return dist[p.model].process (y, sw[p.model].out);
    }

    // compressor gain reduction against idle, dB (for the meter)
    double gainReductionDb() const
    {
        auto gain = [] (double r) { return 1.0 + 160e3 * (1.0 / 56e3 + 1.0 / (390.0 + r)); };
        return 20.0 * std::log10 (gain (rjOn) / gain (rj));
    }
    double ledLevel() const { return peak; }

    // the Ace boards drive an LM386; the Mockman is a pedal (its own 50k volume, no power amp)
    bool hasHeadphoneAmp() const { return applied.model != mockman && applied.model != fetman; }

    static double audioTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kOn = 0.1, kOff = 1.0e10;
    static constexpr double kU2Sat = 3.3;
    static constexpr double kVp = -1.3, rjOn = 1.3 / (2.0 * 1.6e-3);   // 2N4340: Vp -1.3 V, Idss 1.6 mA -> ~400R
    static double sq (double v) { return v * v; }

    static double tpHigh (double x, double g, double& s)
    {
        const double v = (x - s) * g / (1.0 + g);
        const double lp = v + s; s = lp + v;
        return x - lp;
    }

    struct Switches { int semi = 0, hvy = 0, c8short = 0, out = 0, tC15 = 0, tC22 = 0, tC13 = 0; };

    static void buildDist (CircuitStage& k, const Values& v, Switches& s)
    {
        constexpr double kA = 2.0e5, kSat = 3.3, kRo = 75.0;   // TL074 on 9 V
        k.setInput ("u", 50.0);
        // SEMI path
        k.addResistor ("u", "a1", 4.7e3);
        k.addCapacitor ("a1", "a2", 680e-9);
        k.addResistor ("a2", "0", 750.0);
        s.semi = k.addResistor ("a1", "d", kOff);
        // HVY path
        k.addCapacitor ("u", "b1", 150e-9);
        k.addResistor ("b1", "0", 10e3);
        k.addResistor ("b1", "b2", 560.0);
        k.addCapacitor ("b2", "0", 82e-9);
        k.addResistor ("b2", "b3", 3.2e3);
        k.addCapacitor ("b3", "0", 27e-9);
        s.hvy = k.addResistor ("b3", "d", kOff);
        k.addResistor ("d", "0", 100e6);
        // U3d clipper
        k.addResistor ("d", "e", 33e3);
        k.addCapacitor ("e", "m1", 10e-9);
        k.addOpAmp ("", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "m1", 1e6);
        k.addDiodePair ("o1", "m1", 2.52e-9, 1.75);
        // R4 / R5 + C8 / R19 / R18 / R17 || C16, C15
        k.addResistor ("o1", "n1", 330e3);
        k.addResistor ("n1", "n5", 16e3);
        k.addCapacitor ("n5", "0", v.C8);
        k.addResistor ("n5", "0", 100e6);
        s.c8short = k.addResistor ("n5", "0", kOff);
        k.addResistor ("n1", "0", v.R19);
        k.addResistor ("n1", "n2", 68.1e3);
        k.addResistor ("n2", "n3", v.R17);
        k.addCapacitor ("n2", "n3", v.C16);
        k.addCapacitor ("n3", "n4", v.C15);
        s.tC15 = k.addResistor ("n4", "0", 0.1);
        // U3b non-inverting, T feedback
        k.addLinearAmp ("n2", "m2", "o2", kA, 10.0);
        k.addResistor ("m2", "0", v.R25);
        k.addCapacitor ("m2", "x2", v.C22);
        s.tC22 = k.addResistor ("x2", "o2", 0.1);
        if (v.R27 > 0.0)
        {
            k.addResistor ("m2", "t2", v.R26);
            k.addResistor ("t2", "o2", v.R27);
            k.addCapacitor ("t2", "0", v.C21);
        }
        else k.addResistor ("m2", "o2", v.R26);
        // U3a inverting, T feedback
        k.addResistor ("o2", "m3", v.R24);
        k.addLinearAmp ("0", "m3", "o3", kA, 10.0);
        k.addResistor ("m3", "t3", v.R16);
        k.addCapacitor ("t3", "x3", 1e-9);
        s.tC13 = k.addResistor ("x3", "0", 0.1);
        k.addResistor ("t3", "o3", v.R15);
        k.addCapacitor ("m3", "o3", 150e-12);
        // R6 into VOLUME
        k.addResistor ("o3", "w", 1.8e3);
        k.addResistor ("w", "0", 10e3);
        s.out = k.node ("w");
    }

    void buildClean()
    {
        auto& k = clean;
        k.setInput ("u", 50.0);
        k.addResistor ("u", "c1", 2.7e3);
        k.addCapacitor ("c1", "c2", 1.1e-6);     // C29 / C10 2u2 back to back
        k.addResistor ("c2", "0", 390.0);
        k.addResistor ("c1", "s", 8e3);
        k.addCapacitor ("c1", "s", 12e-9);
        k.addResistor ("s", "w", 1.8e3);
        k.addResistor ("w", "0", 10e3);
        nClean = k.node ("w");
    }

    // Mockman 2.0 (runoffgroove, 2008): a Rockman-inspired pedal, two inverting op-amp stages driven into
    // their rails, each with a 10n / 10k high-pass in and 1M || 47p feedback; then 6n8 out (CLASSIC) or
    // 47n added through the switch (MODERN, more bass), 100k into the 50k-A VOLUME with Cx 470p.
    void buildMockman()
    {
        constexpr double kA = 1.0e5, kSat = 3.4, kRo = 75.0;   // JRC4558 on 9 V
        auto& k = mock;
        k.setInput ("j", 1e3);
        k.addResistor ("j", "0", 1e6);
        k.addCapacitor ("j", "a", 10e-9);
        k.addResistor ("a", "m1", 10e3);
        k.addOpAmp ("", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "m1", 1e6);
        k.addCapacitor ("o1", "m1", 47e-12);
        k.addCapacitor ("o1", "b", 10e-9);
        k.addResistor ("b", "m2", 10e3);
        k.addOpAmp ("", "m2", "o2", kA, kSat, kRo);
        k.addResistor ("o2", "m2", 1e6);
        k.addCapacitor ("o2", "m2", 47e-12);
        k.addCapacitor ("o2", "r", 6.8e-9);
        k.addCapacitor ("o2", "c47", 47e-9);
        k.addResistor ("c47", "r", 1e6);
        rModern = k.addResistor ("c47", "r", kOff);
        k.addResistor ("r", "v", 100e3);
        k.addResistor ("v", "0", 50e3);
        k.addCapacitor ("v", "0", 470e-12);
        nMock = k.node ("v");
    }

    // FETMAN: a hand-drawn trace Fede found of a small Rockman-style unit (name his).
    //   in .027 + 1k -> NPN follower (510k bias, 10k emitter) -> .001 into the op-amp's + input, biased by
    //   5k6 (EDGE: a 28 kHz pre-emphasis, the Rockman trick) or 5k6 + 180k (FULL, 860 Hz).
    //   U1 non-inverting, 180k feedback, 12k ground leg, plus .01 + JFET (22M) to ground: the compressor's
    //   variable leg, and TIGHT: 1k / .1 / 10k from the output back to - (less gain in the lows).
    //   Detector: diode + 390 onto .082 (22M bleed), the second diode + 390 limits it.
    //   3k3 / .033 low-pass, 33k + .01 into U2 inverting, 1M with two diodes in series each way
    //   (clips at about +-1.2 V), 10k (the trace's "?") -> .1 -> NPN follower -> 10u out.
    // The trace marks the 10k and one 390 as unsure; the switches' sense is a guess.
    void buildFetman()
    {
        constexpr double kA = 1.0e5, kSat = 3.3, kRo = 75.0;
        auto& k = fet;
        k.setInput ("j", 1e3);
        k.addCapacitor ("j", "b", 27e-9);
        k.addResistor ("b", "0", 510e3);
        k.addLinearAmp ("b", "0", "e", 0.99, 25.0);
        k.addResistor ("e", "0", 10e3);
        k.addCapacitor ("e", "p", 1e-9);
        k.addResistor ("p", "a", 5.6e3);
        k.addResistor ("a", "0", 180e3);
        rFetEdge = k.addResistor ("a", "0", kOn);
        k.addOpAmp ("p", "n", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "n", 180e3);
        k.addResistor ("n", "0", 12e3);
        k.addCapacitor ("n", "jd", 10e-9);
        rFetJ = k.addResistor ("jd", "0", rjOn);
        k.addResistor ("jd", "0", 22e6);
        k.addResistor ("n", "q", 1e3);
        k.addCapacitor ("q", "0", 100e-9);
        k.addResistor ("q", "qs", 10e3);
        rFetTight = k.addResistor ("qs", "o1", kOff);
        k.addResistor ("qs", "0", 100e6);
        // low-pass and clipper
        k.addResistor ("o1", "l", 3.3e3);
        k.addCapacitor ("l", "0", 33e-9);
        k.addResistor ("l", "c", 33e3);
        k.addCapacitor ("c", "m2", 10e-9);
        k.addOpAmp ("", "m2", "o2", kA, kSat, kRo);
        k.addResistor ("o2", "m2", 1e6);
        k.addDiodePair ("o2", "m2", 2.52e-9, 3.5);     // two 1N4148 in series each way
        k.addResistor ("o2", "f", 10e3);
        k.addCapacitor ("f", "g", 100e-9);
        k.addResistor ("g", "0", 510e3);
        k.addLinearAmp ("g", "0", "eo", 0.99, 25.0);
        k.addResistor ("eo", "0", 10e3);
        nFetOut = k.node ("eo");
        nFetO1 = k.node ("o1");
    }

    inline double processFetman (double vin)
    {
        const double y = fet.process (vin, nFetOut);
        const double o1 = fet.nodeVoltage (nFetO1);
        // detector: diode + 390 onto .082, 22M bleed; the second diode + 390 caps it near -1.25 V
        const double vd = det - o1 - 0.55;
        const double id = vd > 0.0 && applied.comp ? vd / 440.0 : 0.0;
        det += T * (-id - det / 22.0e6) / 82e-9;
        if (det < -1.0) det = -1.0 - 0.25 * std::tanh ((-1.0 - det) / 0.25);
        const double rNew = det > kVp ? std::min (1.0e8, rjOn / std::max (1.0e-4, 1.0 - det / kVp)) : 1.0e8;
        peak = std::max (peak * 0.9995, applied.comp ? -0.9 - o1 : 0.0);
        rj = rNew;
        if (++fetCount >= 4)   // the JFET leg: re-solve the network every 4 samples
        {
            fetCount = 0;
            fet.setResistance (rFetJ, rj);
            fet.rebuild();
        }
        return y;
    }

    CircuitStage dist[kNumAceBoards], clean, mock, fet;
    int rFetEdge = 0, rFetTight = 0, rFetJ = 0, nFetOut = 0, nFetO1 = 0, fetCount = 0;
    Switches sw[kNumAceBoards];
    int nClean = 0, nMock = 0, rModern = 0;
    Params current, applied;
    double fs = 0.0, T = 0.0;
    bool first = true;

    double g11 = 0.0, g12 = 0.0, gF = 0.0;
    double s11 = 0.0, s12 = 0.0, sCc = 0.0, sF = 0.0;
    double det = 0.0, detGain = 0.917, rj = rjOn, peak = 0.0;
};

// LM386 headphone amp after the VOLUME wiper: gain 20 into a 9 V single supply
struct Lm386
{
    double s = 0.0, g = 0.0;
    void prepare (double fs) { g = std::tan (3.14159265358979 * 20.0 / fs); s = 0.0; }   // 220u into the phones
    inline double process (double w)
    {
        double y = 20.0 * w;
        y = y / std::sqrt (std::sqrt (1.0 + std::pow (y / 3.6, 4.0)));
        const double v = (y - s) * g / (1.0 + g);
        const double lp = v + s; s = lp + v;
        return y - lp;
    }
};

} // namespace decade
