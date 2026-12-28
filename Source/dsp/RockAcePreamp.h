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
    enum Model { guitarAce = 0, metalAce = 1, mockman = 2, fetman = 3, x100 = 4, kNumModels };
    static constexpr int kNumAceBoards = 2;

    struct Params
    {
        int model = guitarAce;
        bool dist = true;     // SW2: CLN (out) / DIST (in)
        bool heavy = false;   // SW1: SEMI (out) / HVY (in); on the Mockman: CLASSIC (out) / MODERN (in); Fetman: FAT / TIGHT
                              // (dist on the Fetman: EDGE (out, 5k6 bias leg) / FULL (in, 180k added))
                              // X100 (SW101, four positions): dist out = CLN1 / CLN2 (heavy), dist in = EDGE / DIST (heavy)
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
        xin = CircuitStage(); buildX100In(); xin.finalise (fs);
        xout = CircuitStage(); buildX100Out(); xout.finalise (fs);
        // C31 100p across R22 160k: 9.9 kHz, prewarped
        g11 = std::tan (kPi * 1.0 / (2.0 * kPi * 1e6 * 2.7e-9) / fs);
        gF = std::tan (kPi * std::min (1.0 / (2.0 * kPi * 160e3 * 100e-12), 0.45 * fs) / fs);
        // detector weighting matched to the reference X100 recordings: lows below 100 Hz count
        // 20 dB more (it limits bass notes as hard as 1 kHz ones) and the whole drive is halved
        scA = 1.0 - std::exp (-2.0 * kPi * 100.0 / fs);
        scG = std::pow (10.0, 20.0 / 20.0) - 1.0;
        scK = 0.5;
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
        xin.reset(); xout.reset();
        s11 = s12 = sCc = sF = 0.0;
        det = 0.0; rj = rjOn; scLp = 0.0;
    }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        const int m = std::clamp (p.model, 0, (int) kNumModels - 1);
        if (m == x100)
        {
            if (first || p.heavy != applied.heavy || p.dist != applied.dist || m != applied.model)
            {
                const bool cln1 = ! p.dist && ! p.heavy, cln2 = ! p.dist && p.heavy, distMode = p.dist && p.heavy;
                xin.setResistance (rXDistIn, distMode ? kOn : kOff);       // A1-A2: the .015 network joins C103
                xin.rebuild();
                xout.setResistance (rXSelDist, p.dist ? kOn : kOff);       // B1/B2/B3: DIST AMP OUT -> EQ 1
                xout.setResistance (rXC109Dist, distMode ? kOn : kOff);    // EDGE: less low end into the LEDs
                xout.setResistance (rXSelCln1, cln1 ? kOn : kOff);         // B3-B4: R111 || C107 -> EQ 1
                xout.setResistance (rXSelCln2, cln2 ? kOn : kOff);         // B4-B5: R111 || C107 -> EQ 2
                xout.rebuild();
            }
            // detector floor through D117: R175 12k / R176 33k from -6 V (-1.6 V). The redraw notes -0.42 V
            // outside DIST (R174 3k3 added), but the reference X100 limits just as hard in every mode
            // (about 22 dB at 1 kHz), and -0.42 V caps the clean modes near 7 dB, so -1.6 V everywhere.
            xBias = -1.6;
            // SUSTAIN = VR101, the input trimmer in front of the Sustainor (factory B20K / B25K; the
            // schematic notes a B100K works well): more resistance = less of the low end thrown away
            // before IC101B, so more gain and compression. 5.75 = 25k, 10 = 100k.
            const double t = std::clamp (p.trim, 0.0, 1.0);
            const double vr = std::max (100.0, 100e3 * std::pow (t, 2.5));
            if (first || std::abs (vr - xVr) > 1.0 || m != applied.model)
            {
                xVr = vr;
                xin.setResistance (rXVr, vr + 2.2e3);
                xin.rebuild();
            }
        }
        else if (m == fetman)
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
        // input high-pass C12 4n7 into R12 2k4. The trace reads as R11 27k joining it in DIST + HVY (more lows
        // into the clipper), but the reference X100 recordings cut the lows before the LEDs just as hard in
        // its DIST mode, and with 2k4 in every mode both Ace HEAVY curves land on it (within 1-2 dB below
        // 300 Hz; with 27k the Metal Ace HEAVY had its lows 30 dB up, the "descafeinado" sound).
        const double rIn = 2.4e3;
        g12 = std::tan (kPi * std::min (1.0 / (2.0 * kPi * rIn * 4.7e-9), 0.45 * fs) / fs);
        detGain = 0.5 * (1.0 + 20e3 * std::clamp (p.trim, 0.0, 1.0) / 12e3);
        applied = p; applied.model = m; first = false;
    }

    // guitar volts in, volts at the top of VOLUME (before the pot)
    inline double process (double vin)
    {
        if (applied.model == mockman) return mock.process (vin, nMock);
        if (applied.model == fetman) return processFetman (vin);
        if (applied.model == x100) return processX100 (vin);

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
        // weighted like the X100's (see prepare): lows below 100 Hz count 26 dB more, the drive x0.6,
        // so bass notes are limited too instead of booming through the clean mode
        scLp += scA * (y - scLp);
        const double ys = 0.6 * (y + kAceScG * scLp);
        const double vq = ys > -2.2 ? ys : -2.2 - 0.25 * std::tanh ((-2.2 - ys) / 0.25);   // D4 + LED1 clamp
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
        if (applied.model == x100)
        {
            auto gx = [] (double r) { return 1.0 + 160e3 * (1.0 / 56e3 + 1.0 / r); };
            return 20.0 * std::log10 (gx (kXrjOn) / gx (rj));
        }
        auto gain = [] (double r) { return 1.0 + 160e3 * (1.0 / 56e3 + 1.0 / (390.0 + r)); };
        return 20.0 * std::log10 (gain (rjOn) / gain (rj));
    }
    double ledLevel() const { return peak; }

    // the Ace boards drive an LM386; the Mockman is a pedal (its own 50k volume, no power amp)
    bool hasHeadphoneAmp() const { return applied.model != mockman && applied.model != fetman; }   // the X100 drives LM386s too

    static double audioTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kOn = 0.1, kOff = 1.0e10;
    static constexpr double kU2Sat = 3.3;
    static constexpr double kAceScG = 18.95;   // 10^(26/20) - 1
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
        static constexpr double kA = 2.0e5, kSat = 3.3, kRo = 75.0;   // TL074 on 9 V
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
        static constexpr double kA = 1.0e5, kSat = 3.4, kRo = 75.0;   // JRC4558 on 9 V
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
        static constexpr double kA = 1.0e5, kSat = 3.3, kRo = 75.0;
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

    // ---------------- Rockman X100 (factory schematic, 100 board rev. 10, sheet 1 of 9, S. J. Root 2007)
    //   in    CN102 -> R101 10k -> IC101A buffer -> C103 .001 -> IC101B + (VR101 (B25K in the units, = SUSTAIN)
    //         + R102 2k2 to ground: the pre-emphasis); DIST (SW101 A1-A2) adds C103A .015 / R177 1k / C137 .015 in parallel.
    //   IC101B the Sustainor: R104 160k feedback, R105 56k ground leg, C104 10u -> Q101 2N4339 to ground
    //         (no series resistor: idle gain ~ 300). Detector: TEST POINT 1 -> R169 390 -> D101 onto C106 .082,
    //         D113 + LED D114 clamp the drive, D117 from the R174 / R175 / R176 bias floors it (-1.6 V; the
    //         redraw gives -0.42 V outside DIST, see setParams), gate = 6M8 / (6M8 + 5M1) of it.
    //   DIST AMP R112A 560 / C108A .082, R112 3k3 / C108 27n, R113 33k + C109 4n7 -> IC102B inverting,
    //         R114 4M7 || C136 22p, R173 1k into two LEDs (D115 / D116) -> R168 30k / C134 6n8 -> C133 .047.
    //         Those are Mark Davis's drawing of the V1 / V2 units (the factory sheet: R114 1M || C136 220p,
    //         C108 .015, C109 .01, R168 22k, C134 .005). Both clipped too much bass, so the model is tuned to
    //         recordings of a reference X100 (2026-12-11): C109 1n8 in DIST, 470p in EDGE (it keeps bass
    //         notes clean), R114 2M2, C134 10n. Harmonics at 1 kHz now within 2-5 dB of the reference.
    //   CLEAN R111 18k || C107 .01 from TEST POINT 1
    //   EQ 1  (CLN1, EDGE, DIST) R115 2k7, R116 82k / R117 8k2 + C110 .033 -> IC103B (R118 100k, T R119 / R120
    //         100k + C112 .012, C111 .001) -> R121 47k -> IC103A (T R122 / R123 100k + C114 2n7, C113 82p)
    //         -> multiple-feedback low-pass R125 13k / C115 .047 / R126 13k / R127 3k9 / C116 .001 (3.3 kHz).
    //         With those, Q 2.4: a peak that made 3 kHz 7 dB louder than in the reference. Tuned to it:
    //         C112 .015, C114 2n2, C115 18n, C116 2n2 (3.5 kHz, Q 1).
    //   EQ 2  (CLN2) R130 120k -> IC104B, R131 100k + R132 560k || C117 4n7 (bass shelf)
    //   both through 2k2 (R128 / R129) to MAIN SIG -> board 2: R202 120k into the mixer, R259 2k2 / R210 2k2
    //         -> LM386 (gain 20). The mixer drops the signal about 37 dB before the power amp.
    // Rails +-6 V (TL072s swing about +-4.5 V).
    void buildX100In()
    {
        auto& k = xin;
        k.setInput ("j", 1e3);
        k.addResistor ("j", "0", 1e6);
        k.addLinearAmp ("j", "0", "b", 1.0, 10.0);
        k.addCapacitor ("b", "p", 1e-9);
        rXVr = k.addResistor ("p", "0", 27.2e3);   // VR101 + R102 2k2
        k.addCapacitor ("b", "na", 15e-9);
        k.addResistor ("na", "0", 1e3);
        k.addCapacitor ("na", "ne", 15e-9);
        k.addResistor ("ne", "0", 100e6);
        rXDistIn = k.addResistor ("ne", "p", kOff);
        nXp = k.node ("p");
    }

    void buildX100Out()
    {
        static constexpr double kA = 2.0e5, kSat = 4.5, kRo = 75.0;   // TL072 on +-6 V
        auto& k = xout;
        k.setInput ("u", 75.0);
        // DIST AMP
        k.addResistor ("u", "a", 560.0);
        k.addCapacitor ("a", "0", 82e-9);
        k.addResistor ("a", "c", 3.3e3);
        k.addCapacitor ("c", "0", 27e-9);
        k.addResistor ("c", "d", 33e3);
        k.addCapacitor ("d", "m1", 470e-12);
        rXC109Dist = k.addResistor ("d", "dx", kOff);
        k.addCapacitor ("dx", "m1", 1.8e-9 - 470e-12);
        k.addOpAmp ("", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "m1", 2.2e6);
        k.addCapacitor ("o1", "m1", 22e-12);
        k.addResistor ("o1", "led", 1e3);
        k.addDiodePair ("led", "0", 1.4e-17, 2.0);            // red LEDs, ~1.7 V
        k.addResistor ("led", "q", 30e3);
        k.addCapacitor ("q", "0", 10e-9);
        k.addCapacitor ("q", "bd", 47e-9);
        k.addResistor ("bd", "0", 100e6);
        // CLEAN
        k.addResistor ("u", "cn", 18e3);
        k.addCapacitor ("u", "cn", 10e-9);
        k.addResistor ("cn", "0", 100e6);
        rXSelDist = k.addResistor ("bd", "e1", kOff);
        rXSelCln1 = k.addResistor ("cn", "e1", kOff);
        rXSelCln2 = k.addResistor ("cn", "e2", kOff);
        // EQ 1
        k.addResistor ("e1", "0", 2.7e3);
        k.addResistor ("e1", "p2", 82e3);
        k.addResistor ("p2", "r117", 8.2e3);
        k.addCapacitor ("r117", "0", 33e-9);
        k.addLinearAmp ("p2", "m2", "o2", kA, 10.0);
        k.addResistor ("m2", "0", 100e3);
        k.addCapacitor ("m2", "o2", 1e-9);
        k.addResistor ("m2", "t2", 100e3);
        k.addResistor ("t2", "o2", 100e3);
        k.addCapacitor ("t2", "0", 15e-9);
        k.addResistor ("o2", "m3", 47e3);
        k.addLinearAmp ("0", "m3", "o3", kA, 10.0);
        k.addResistor ("m3", "t3", 100e3);
        k.addResistor ("t3", "o3", 100e3);
        k.addCapacitor ("t3", "0", 2.2e-9);
        k.addCapacitor ("m3", "o3", 82e-12);
        k.addResistor ("o3", "k", 13e3);
        k.addCapacitor ("k", "0", 18e-9);
        k.addResistor ("k", "o4", 13e3);
        k.addResistor ("k", "m4", 3.9e3);
        k.addCapacitor ("m4", "o4", 2.2e-9);
        k.addLinearAmp ("0", "m4", "o4", kA, 10.0);
        // EQ 2
        k.addResistor ("e2", "m5", 120e3);
        k.addLinearAmp ("0", "m5", "o5", kA, 10.0);
        k.addResistor ("m5", "r5", 100e3);
        k.addResistor ("r5", "o5", 560e3);
        k.addCapacitor ("r5", "o5", 4.7e-9);
        // MAIN SIG, loaded by the mixer
        k.addResistor ("o4", "main", 2.2e3);
        k.addResistor ("o5", "main", 2.2e3);
        k.addResistor ("main", "0", 123e3);
        nXMain = k.node ("main");
    }

    inline double processX100 (double vin)
    {
        const double x = xin.process (vin, nXp);
        // IC101B: ground leg R105 56k || (C104 10u + Q101)
        const double rg = 1.0 / (1.0 / 56e3 + 1.0 / rj);
        const double gc = T / (2.0 * rg * 10e-6);
        const double vv = (x - sCc) * gc / (1.0 + gc);
        const double vc = vv + sCc; sCc = vc + vv;
        double y = x + 160e3 * (x - vc) / rg;
        y = y / std::sqrt (std::sqrt (1.0 + sq (sq (y / 4.5))));
        // detector: TEST POINT 1 -> (COMP) + R169 -> D101 onto C106; D113 + LED D114 clamp the drive
        scLp += scA * (y - scLp);
        const double yd = xDetGain * scK * (y + scG * scLp);
        const double vq = yd > -2.2 ? yd : -2.2 - 0.25 * std::tanh ((-2.2 - yd) / 0.25);
        const double vd = det - vq - 0.55;
        const double id = vd > 0.0 && applied.comp ? vd / (440.0 + xComp) : 0.0;
        det += T * (-id - det / 11.9e6) / 82e-9;
        const double fl = xBias - 0.55;                                   // D117
        if (det < fl) det = fl - 0.05 * std::tanh ((fl - det) / 0.05);
        const double vg = det * 6.8 / 11.9;
        rj = vg > kXVp ? std::min (1.0e8, kXrjOn / std::max (1.0e-4, 1.0 - vg / kXVp)) : 1.0e8;
        peak = std::max (peak * 0.9995, applied.comp ? -2.0 - yd : 0.0);   // LED D114
        return kX100Mixer * xout.process (y, nXMain);
    }
    static constexpr double kXVp = -1.0, kXrjOn = 1.0 / (2.0 * 1.0e-3);   // 2N4339: Vp about -1 V (the note), Idss 1 mA
    static constexpr double kX100Mixer = 0.014;                         // R202 / mixer / R259 / R210 on board 2
    CircuitStage xin, xout;
    int rXDistIn = 0, rXC109Dist = 0, rXSelDist = 0, rXSelCln1 = 0, rXSelCln2 = 0, nXp = 0, nXMain = 0;
    double xBias = -0.423, xComp = 0.0, xDetGain = 1.0, xVr = 25e3;
    double scLp = 0.0, scA = 0.0, scG = 0.0, scK = 1.0;
    int rXVr = 0;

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
