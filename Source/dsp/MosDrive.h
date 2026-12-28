// MosDrive.h - the Ibanez MT10 (factory drawing of May 1990, CA3260E): diodes in the first op-amp, and a second one with a MOS output.
//
//   in      20n, 1k, 510k into an emitter follower; 1u and 220R into the op-amp, 1M to the bias
//   DIST    non-inverting, 500k log over 2k7 + 220n, two MA165 in a row each way and 51p in the feedback: twice the knee of a pedal
//           with one diode each way, everything above 270 Hz pushed up to 45 dB, and the clean signal rides along (gain 1 + ...)
//   tone    BASS, MIDDLE and TREBLE of an amplifier: 330p, 47k, 33n and 68n, with 10k under BASS and 15n across MIDDLE
//   IC1A    x 5.7 to win back what the tone controls lose, 1n over its 47k (3.4 kHz). It runs from rail to rail, so at noon it never
//           clips; only a hard note with DIST and all the tone controls at the top reaches its rails
//   LEVEL   1k, 1u, 100k linear, 1u and the switching into a last follower, which cannot go below ground
//
// AC around the 4.5 V bias. The electronic switch is left out: the board switches. The drawing's part list was checked against a
// clone's (madbeanpedals.com, Misfit): the same, but for 22n at the input.
// Not on the drawing: MA165 as a small silicon diode like the 1N4148, the "A" pots as a common 15 % half way, the op-amp's gain as it
// is at 1 kHz (4 MHz), and how near the rails it gets: 0.25 V above, where it is the weaker, and 0.1 V below.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class MosDrive
{
public:
    struct Params { double dist = 0.5, bass = 0.5, middle = 0.5, treble = 0.5, level = 0.5; };      // 0..1

    void prepare (double rate) { c = CircuitStage(); build(); c.finalise (rate); built = first = true; set (now); reset(); }
    void reset() { c.reset(); level = wiper (now.level); }
    // every 32 samples or so
    void set (const Params& p)
    {
        const bool turned = first || p.dist != now.dist || p.bass != now.bass || p.middle != now.middle || p.treble != now.treble; now = p;
        if (! built || ! turned) return;
        first = false; const double t = audio (p.treble);
        c.setResistance (rDist, std::max (1.0, 500e3 * audio (p.dist)));
        c.setResistance (rTop, std::max (1.0, 250e3 * (1.0 - t))); c.setResistance (rBottom, std::max (1.0, 250e3 * t));
        c.setResistance (rBass, 10e3 + 250e3 * audio (p.bass)); c.setResistance (rMiddle, std::max (1.0, 50e3 * audio (p.middle)));
        c.rebuild();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { level += 0.002 * (wiper (now.level) - level); return follower (level * c.process (x, nOut)); }
    int iterations() const { return c.lastIterations(); }

private:
    static double audio (double k) { return (std::pow (32.0, std::clamp (k, 0.0, 1.0)) - 1.0) / 31.0; }
    // the 100k pot into the three 510k behind it
    static double wiper (double k) { k = std::clamp (k, 0.0, 1.0); return k / (1.0 + 100e3 * k * (1.0 - k) / 170e3); }
    // its emitter rests at 3.9 V
    static double follower (double v)
    {
        static constexpr double rest = 3.9, soft = 0.03; const double u = (rest + v) / soft;
        return 0.99 * (u > 30.0 ? v : soft * std::log1p (std::exp (u)) - rest);
    }
    void build()
    {
        static constexpr double kA = 4.0e3, kRo = 100.0;
        auto& k = c;
        k.setInput ("in", 1.0e3);
        k.addCapacitor ("in", "a", 20e-9); k.addResistor ("a", "b", 1e3); k.addResistor ("b", "0", 510e3); k.addLinearAmp ("b", "0", "e1", 0.99, 60.0);
        k.addCapacitor ("e1", "p0", 1e-6); k.addResistor ("p0", "p1", 220.0); k.addResistor ("p1", "0", 1e6);
        k.addAmpAsym ("p1", "m1", "o1", kA, -4.4, 4.25, kRo);
        k.addResistor ("m1", "g", 2.7e3); k.addCapacitor ("g", "0", 220e-9);
        rDist = k.addResistor ("m1", "o1", 100e3); k.addCapacitor ("m1", "o1", 51e-12); k.addDiodePair ("m1", "o1", 2.52e-9, 2.0 * 1.752);
        k.addCapacitor ("o1", "t", 330e-12); k.addResistor ("o1", "x", 47e3);
        rTop = k.addResistor ("t", "p2", 125e3); rBottom = k.addResistor ("p2", "u", 125e3); k.addResistor ("p2", "0", 1e6);
        k.addCapacitor ("x", "u", 33e-9); rBass = k.addResistor ("u", "0", 50e3);
        k.addCapacitor ("x", "d", 68e-9); rMiddle = k.addResistor ("d", "0", 10e3); k.addCapacitor ("d", "0", 15e-9);
        k.addAmpAsym ("p2", "m2", "o2", kA, -4.4, 4.25, kRo); k.addResistor ("m2", "o2", 47e3); k.addCapacitor ("m2", "o2", 1e-9);
        k.addResistor ("m2", "h", 10e3); k.addCapacitor ("h", "0", 1e-6);
        k.addResistor ("o2", "q", 1e3); k.addCapacitor ("q", "v", 1e-6); k.addResistor ("v", "0", 100e3);
        nOut = k.node ("v");
    }
    CircuitStage c; Params now; double level = 0.4; bool built = false, first = true;
    int rDist = 0, rTop = 0, rBottom = 0, rBass = 0, rMiddle = 0, nOut = 0;
};

} // namespace decade
