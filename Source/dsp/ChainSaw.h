// ChainSaw.h - two metal distortions with the same four knobs, and a lever between them.
//
//   93   the Hyper Metal as traced part by part (nashvillebill's drawing, music-electronics-forum.com, thread 49872), M5218L op-amps:
//        10k, 47n, FET follower -> 4k7 / 6n8, 47n -> op-amp, gain 2 to 229: DIST 50k log + 220R || 470p over 220R + 10u
//        -> 10k / 10n -> op-amp, gain 11, 220k || 100p over 22k + 47n, one diode one way and two the other
//        -> 1u, 2k2, a diode pair to ground -> 10k || 10n into 5k6 + 47n -> COLOR MIX -> LEVEL 50k log
//   83   what the drawing called "hm3 hypermetal" really holds: the older pedal of the family. FET follower, 47n, 22k -> NPN (10k, 22R)
//        -> 47n, 22k -> PNP (10k, 120R) -> op-amp with 220k and the same three diodes -> 1u, 10k, a germanium pair IN SERIES, which lets
//        nothing below its knee through, 10k, a silicon pair to ground -> COLOR MIX -> 10u, 10k, LEVEL 10k log.
//        DRIVE is a 250k pot with its wiper grounded: one half loads the NPN's collector, the other sets the op-amp's gain
//   COLOR MIX   an op-amp between two 3k3, the pots between its inputs and the wipers on gyrators: LOW on one, HIGH on two.
//        93: 5k pots, 79 Hz / 0.86 kHz and 4.9 kHz, 10n over the feedback. 83: 10k pots, 87 Hz / 0.96 kHz and 1.3 kHz
//
// That drawing has slips, put right with the older pedal's own (schematicheaven.net, boss_hm2): the 100k at the NPN's base goes to the
// minus rail (to ground it would saturate), 68k and not 6k8 at the PNP's collector (it would hardly conduct), and the 100k, 100k and 82k
// the gyrators need. Chosen: 1SS133 as a small silicon diode, the germanium, transistors of beta 300, op-amps that swing 3.4 V each way
// and the "log" of the pots, 15 % half way.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class ChainSaw
{
public:
    struct Params { double level = 0.5, low = 0.5, high = 0.5, dist = 0.7; bool old = false; };      // 0..1; old: the 83

    void prepare (double rate)
    {
        built = false; front93 = CircuitStage(); pair83 = CircuitStage(); clip83 = CircuitStage();
        buildFront93(); front93.finalise (rate); buildPair83(); pair83.finalise (rate); pair83.settle (rate, 4.0);
        for (int i = 0; i < (int) (0.4 * rate); ++i) pair83.process (0.0, nPair);       // at the real rate too: 80 dB behind it make a thump of the last millivolt
        quiet = pair83.nodeVoltage (nPair); restPair = pair83.rest(); buildClip83(); clip83.finalise (rate);
        for (int m = 0; m < 2; ++m) { mix[m] = CircuitStage(); buildMix (m); mix[m].finalise (rate); }
        fade = 1.0 / (0.02 * rate); built = true; for (auto& f : fresh) f = true; reset();
    }
    void reset() { side = now.old ? 1.0 : 0.0; if (! built) return; for (int m = 0; m < 2; ++m) wake (m); level = audio (now.level); }
    // every 32 samples or so
    void set (const Params& p)
    {
        const Params was = now; now = p; if (! built) return;
        const int to = p.old ? 1 : 0; const bool dist = p.dist != was.dist, eq = p.low != was.low || p.high != was.high;
        for (int m = 0; m < 2; ++m)
        {
            if (dist || eq) fresh[m] = true;
            const bool asleep = side == 1.0 - m; if (asleep && m == to) wake (m); else if (! asleep && fresh[m]) apply (m);
        }
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const double to = now.old ? 1.0 : 0.0; level += 0.002 * (audio (now.level) - level);
        if (side == to) return level * run ((int) to, x);
        side = to > side ? std::min (1.0, side + fade) : std::max (0.0, side - fade);
        return level * ((1.0 - side) * run (0, x) + side * run (1, x));
    }
    double colorMix (int m, double x) { return mix[m].process (x, nMix[m]); }      // on its own, for the test
    double volts (const char* n) { return pair83.nodeVoltage (n); }
    int iterations() const { return std::max (std::max (front93.lastIterations(), pair83.lastIterations()), clip83.lastIterations()); }

private:
    static constexpr double kA = 2.0e4, kSwing = 3.4, kRo = 50.0, kIs = 2.52e-9, kN = 1.752, kTop = 9.0, kMiddle = 4.5;
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    double run (int m, double x)
    {
        if (m == 0) return mix[0].process (front93.process (x, nFront), nMix[0]);
        return mix[1].process (clip83.process (0.0, nClip, pair83.process (x, nPair) - quiet), nMix[1]);
    }
    void wake (int m) { apply (m); mix[m].reset(); if (m == 0) front93.reset(); else { pair83.toRest (restPair); clip83.reset(); } }
    void apply (int m)
    {
        fresh[m] = false; const double d = audio (now.dist), ends = m == 0 ? 5e3 : 10e3;
        if (m == 0) { front93.setResistance (rDist, 220.0 + 50e3 * d); front93.rebuild(); }
        else
        {
            pair83.setResistance (rLoad, 250e3 * d + 1.0); pair83.rebuild();
            clip83.setResistance (rGain, 47e3 + 250e3 * (1.0 - d)); clip83.rebuild();
        }
        const double k[2] { std::clamp (now.low, 0.0, 1.0), std::clamp (now.high, 0.0, 1.0) };
        for (int j = 0; j < 2; ++j) { mix[m].setResistance (rPlus[m][j], 1.0 + ends * k[j]); mix[m].setResistance (rMinus[m][j], 1.0 + ends * (1.0 - k[j])); }
        mix[m].rebuild();
    }

    // one diode from the minus input to the output, two in a row (one of twice the knee) the other way
    static void threeDiodes (CircuitStage& k, const char* m, const char* o) { k.addDiode (m, o, kIs, kN); k.addDiode (o, m, kIs, 2.0 * kN); }
    void buildFront93()
    {
        auto& k = front93; k.setInput ("in", 10e3); k.addCapacitor ("in", "g", 47e-9); k.addResistor ("g", "0", 1e6); k.addLinearAmp ("g", "0", "s", 0.98, 150.0);
        k.addCapacitor ("s", "a", 1e-6); k.addResistor ("a", "0", 110e3); k.addResistor ("a", "b", 4.7e3); k.addCapacitor ("b", "0", 6.8e-9);
        k.addCapacitor ("b", "p1", 47e-9); k.addResistor ("p1", "0", 47e3);
        k.addOpAmp ("p1", "m1", "o1", kA, kSwing, kRo); rDist = k.addResistor ("m1", "o1", 10e3); k.addCapacitor ("m1", "o1", 470e-12);
        k.addResistor ("m1", "e1", 220.0); k.addCapacitor ("e1", "0", 10e-6);
        k.addResistor ("o1", "p2", 10e3); k.addCapacitor ("p2", "0", 10e-9);
        k.addOpAmp ("p2", "m2", "o2", kA, kSwing, kRo); k.addResistor ("m2", "o2", 220e3); k.addCapacitor ("m2", "o2", 100e-12); threeDiodes (k, "m2", "o2");
        k.addResistor ("m2", "e2", 22e3); k.addCapacitor ("e2", "0", 47e-9);
        k.addCapacitor ("o2", "c", 1e-6); k.addResistor ("c", "d", 2.2e3); k.addDiodePair ("d", "0", kIs, kN);
        k.addResistor ("d", "f", 10e3); k.addCapacitor ("d", "f", 10e-9); k.addResistor ("f", "h", 5.6e3); k.addCapacitor ("h", "0", 47e-9);
        k.addCapacitor ("f", "out", 1e-6); k.addResistor ("out", "0", 1e6); nFront = k.node ("out");
    }
    void buildPair83()
    {
        auto& k = pair83; k.setInput ("in", 10e3); k.addCapacitor ("in", "g", 47e-9); k.addResistor ("g", "0", 1e6); k.addLinearAmp ("g", "0", "s", 0.98, 150.0);
        k.addRail ("vcc", kTop); k.addRail ("half", kMiddle); k.addResistor ("vcc", "va", 1e3); k.addCapacitor ("va", "0", 47e-6);
        k.addCapacitor ("s", "a", 47e-9); k.addResistor ("a", "b1", 22e3); k.addResistor ("b1", "0", 100e3); k.addResistor ("b1", "c1", 470e3); k.addCapacitor ("b1", "c1", 10e-12);
        k.addNPN ("b1", "c1", "e1", 1e-14, 300.0, 4.0); k.addResistor ("e1", "0", 22.0); k.addResistor ("va", "c1", 10e3);
        k.addResistor ("c1", "l1", 150.0); k.addCapacitor ("l1", "l2", 10e-6); rLoad = k.addResistor ("l2", "0", 1.0);        // the quickest to come to rest
        k.addCapacitor ("c1", "n", 47e-9); k.addResistor ("n", "b2", 22e3); k.addResistor ("va", "b2", 100e3); k.addResistor ("b2", "c2", 470e3); k.addCapacitor ("b2", "c2", 40e-12);
        k.addPNP ("b2", "c2", "e2", 1e-14, 300.0, 4.0); k.addResistor ("va", "e2", 120.0); k.addResistor ("c2", "0", 10e3); k.addResistor ("c2", "half", 68e3);
        nPair = k.node ("c2");
    }
    void buildClip83()
    {   // round the PNP's resting collector, where the op-amp rests too: its way up and down to the rails is what is left from there
        auto& k = clip83; k.addAmpAsym ("", "m", "o", kA, kMiddle - kSwing - quiet, kMiddle + kSwing - quiet, kRo);
        k.addResistor ("m", "o", 220e3); k.addCapacitor ("m", "o", 10e-12); threeDiodes (k, "m", "o");
        k.addCapacitor ("m", "e", 47e-9); rGain = k.addResistor ("e", "0", 100e3);
        k.addCapacitor ("o", "c", 1e-6); k.addResistor ("c", "g1", 10e3); k.addDiodePair ("g1", "g2", 2e-7, 1.3); k.addResistor ("g2", "d", 10e3); k.addDiodePair ("d", "0", kIs, kN);
        k.addCapacitor ("d", "out", 1e-6); k.addResistor ("out", "0", 68e3); nClip = k.node ("out");
    }
    // c and l in series from the wiper to ground, the coil being a follower: cg into its input, held by rb, and r back from its output
    static void gyrator (CircuitStage& k, const std::string& w, const std::string& id, double c, double cg, double r, double rb, double ro)
    {
        k.addCapacitor (w, "x" + id, c); k.addCapacitor ("x" + id, "y" + id, cg); k.addResistor ("y" + id, "0", rb);
        k.addLinearAmp ("y" + id, "0", "x" + id, ro > 1.0 ? 0.993 : 1.0, r + ro);
    }
    void buildMix (int m)
    {
        auto& k = mix[m]; k.setInput ("p", 3.3e3); k.addOpAmp ("p", "n", "o", kA, kSwing, kRo); k.addResistor ("n", "o", 3.3e3); k.addCapacitor ("n", "o", m == 0 ? 10e-9 : 47e-12);
        const std::string w[2] { "wl", "wh" };
        for (int j = 0; j < 2; ++j) { rPlus[m][j] = k.addResistor ("p", w[j], 5e3); rMinus[m][j] = k.addResistor (w[j], "n", 5e3); }
        if (m == 0)      // emitter followers at 0.4 mA: 68 ohms more in each coil
        {
            gyrator (k, "wl", "1", 1.5e-6, 68e-9, 330.0, 100e3, 68.0); gyrator (k, "wh", "2", 39e-9, 8.2e-9, 1e3, 100e3, 68.0); gyrator (k, "wh", "3", 22e-9, 1.2e-9, 330.0, 100e3, 68.0);
            k.addCapacitor ("o", "out", 1e-6); k.addResistor ("out", "0", 50e3);
        }
        else
        {
            gyrator (k, "wl", "1", 1.5e-6, 68e-9, 330.0, 100e3, 0.0); gyrator (k, "wh", "2", 0.15e-6, 6.8e-9, 330.0, 82e3, 0.0); gyrator (k, "wh", "3", 0.1e-6, 4.7e-9, 330.0, 100e3, 0.0);
            k.addCapacitor ("o", "q", 10e-6); k.addResistor ("q", "out", 10e3); k.addResistor ("out", "0", 10e3);
        }
        nMix[m] = k.node ("out");
    }

    CircuitStage front93, pair83, clip83, mix[2]; CircuitStage::Rest restPair; Params now; bool built = false, fresh[2] { true, true };
    double side = 0.0, fade = 0.001, level = 0.0, quiet = 0.0;
    int rDist = 0, rLoad = 0, rGain = 0, rPlus[2][2] {}, rMinus[2][2] {}, nFront = 0, nPair = 0, nClip = 0, nMix[2] {};
};

} // namespace decade
