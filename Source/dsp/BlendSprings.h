// BlendSprings.h - a solid-state spring reverb unit of the late sixties, from its factory drawing (062034): ten transistors and a tank.
//
//   in       100k, 10n, a FET follower; one transistor with 3k9 over 560 ohms gives both sounds: the straight one at its emitter (0.9 times),
//            the one for the springs at its collector (6.4 times, turned over)
//   driver   follower, 10u and 2k2; one transistor and a complementary pair without a transformer, which push a CURRENT into the tank: 5k6
//            brings back what falls on the 4.7 ohms under the coil, about half an ampere for each volt. The pair has hardly any bias (1k8
//            between the bases, 270 ohms and a diode at each emitter), so soft notes reach the springs weaker and rougher than loud ones
//   tank     20n across the coil
//   recovery 100n, two transistors, 12k over 1k8: 7.7 times. TONE: 50k // 4n7 behind 47n beside the 12k; down, the treble goes from 280 Hz on
//   GAIN     100n and a 10k pot after the springs. The footswitch shorts it: the tail is cut and the straight sound stays
//   BLEND    a 10k pot with 4k7 at each end, its wiper on the input of the last amplifier (10k across it): from +6.5 to -3.5 dB for each side
//            and the opposite for the other, so neither ever goes away. That is how it was
//
// The driver is the drawing solved whole (CircuitStage). The rest is far from its limits, so it is the filters of the drawing with a soft
// stop where each transistor runs out. The output is upside down on the drawing; that is undone here.
// Not on the drawing: the transistors (beta 200, the pair 100), the supply (24 V: all the bias points land inside the marks on the
// capacitors), the tank (an 8 ohm coil of 1.25 mH and SpringTank.h, a long one with two springs), how much it loses and where its core gives up.
// The springs have nothing above 5 kHz: driver, tank and recovery run at about 48 kHz.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class BlendSprings
{
public:
    struct Params { double gain = 0.5, blend = 0.5, tone = 0.5; bool kill = false; double dry = 1.0; };      // 0..1; dry: how much of the straight sound gets out, 1 = as it was

    void prepare (double sampleRate)
    {
        rate = sampleRate; div = std::max (1, (int) std::lround (rate / 48000.0)); fs = rate / div;
        build(); tank.prepare (fs); air.setLowPass (rate, std::min (40e3, 0.45 * rate)); fold.setLowPass (rate, 16e3, 0.7); slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); cut = 1.0 - std::exp (-1.0 / (0.004 * rate)); reset();
    }
    void reset()
    {
        drive.toRest (rest); tank.reset(); air.reset(); fold.reset(); inHp.reset(); dryHp.reset(); backHp.reset(); potHp.reset(); z1 = z2 = 0.0; core = 0.0; count = 0; y0 = y1 = 0.0; tick = 0;
        p = want; shut = p.kill ? 0.0 : 1.0; tune();
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        const double e = stop (kFront * inHp.highPass (x), 0.90, 1.20), forSprings = fold.process (e);
        if (++count >= div) { count = 0; y0 = y1; y1 = springs (forSprings); }
        const double wet = div == 1 ? y1 : y0 + (y1 - y0) * (double) count / (double) div;
        shut += cut * ((want.kill ? 0.0 : 1.0) - shut);
        return stop (air.lowPass (kLast * (toDry * dryHp.highPass (e) + toWet * shut * wet)), 3.2, 9.0);
    }
    SpringTank& springs() { return tank; }
    double coil() const { return amps; }            // for the test: the current in the tank
    double volts (const char* node) { return drive.nodeVoltage (node); }

private:
    static constexpr double kFront = 0.895, kTurn = -6.41 / 0.895, kLast = 0.952;      // FET follower and emitter; collector against emitter; what the last amplifier falls short of its resistors
    static constexpr double kSense = 4.7, kL = 1.25e-3, kR = 0.8, kCore = 0.3, kLoss = 0.008, kOpen = 54.0;
    static double stop (double v, double down, double up)      // straight until three quarters of the way
    {
        const double lim = v < 0 ? down : up, a = std::abs (v), k = 0.75 * lim; return a < k ? v : std::copysign (k + 0.25 * lim * std::tanh ((a - k) / (0.25 * lim)), v);
    }
    double springs (double e)
    {
        amps = (drive.process (kTurn * e, sense) - quiet) / kSense;
        // the core fills up; what the springs feel is the voltage of the coil, which for a given current rises with the frequency
        const double c = amps / std::sqrt (1.0 + (amps / kCore) * (amps / kCore)), v = kR * c + kL * fs * (c - core); core = c;
        const double back = backHp.highPass (tank.process (kLoss * v));
        const double y = b0 * back + z1; z1 = b1 * back - a1 * y + z2; z2 = b2 * back - a2 * y;
        return potHp.highPass (stop (y, 3.0, 9.0));
    }
    void tune()
    {
        auto go = [this] (double& a, double b) { a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); };
        if (tick != 0) { go (p.gain, want.gain); go (p.blend, want.blend); go (p.tone, want.tone); go (p.dry, want.dry); }
        const double hz = 1.0 / (2 * kPi), dry = 4.7e3 + 10e3 * p.blend, wet = 4.7e3 + 10e3 * (1.0 - p.blend);
        inHp.setLowPass (rate, hz / (3.4e6 * 10e-9)); dryHp.setLowPass (rate, hz / (dry * 1e-6)); toDry = 10e3 / dry * p.dry;
        const double low = 10e3 * p.gain, under = low * wet / (low + wet), all = 10e3 - low + under;      // GAIN with BLEND hanging from its wiper
        toWet = 10e3 / wet * under / all; backHp.setLowPass (fs, hz / (22e3 * 0.1e-6)); potHp.setLowPass (fs, hz / (all * 0.1e-6));
        // the recovery amplifier: 1 + Z / 1k8, Z being 12k beside 47n + (TONE // 4n7)
        const double r = 50e3 * p.tone + 1.0, k = 12e3 / 1.8e3, n1 = r * (47e-9 + 4.7e-9), d1 = n1 + 12e3 * 47e-9, d2 = 12e3 * 47e-9 * r * 4.7e-9, q = 2.0 * fs, u = d1 * q, w = d2 * q * q, m = n1 * q, g = 1.0 / (1.0 + u + w);
        b0 = g * (1.0 + k + u + k * m + w); b1 = g * 2.0 * (1.0 + k - w); b2 = g * (1.0 + k - u - k * m + w); a1 = g * 2.0 * (1.0 - w); a2 = g * (1.0 - u + w);
        const double f = 1.0 / (1.0 + b0 / kOpen); a1 = f * (a1 + b1 / kOpen); a2 = f * (a2 + b2 / kOpen); b0 *= f; b1 *= f; b2 *= f;      // two transistors do not make an ideal amplifier: 0.9 dB less
    }
    void build()
    {
        drive = CircuitStage(); auto& k = drive; k.addRail ("raw", 24.0); k.addRail ("v", 18.7); k.setInput ("x", 2.2e3); k.addCapacitor ("x", "b", 10e-6);
        k.addResistor ("v", "b", 18e3); k.addResistor ("b", "s", 5.6e3); k.addResistor ("s", "0", kSense); k.addNPN ("b", "c", "e", 1e-14, 200, 4); k.addResistor ("e", "0", 470); k.addCapacitor ("e", "0", 10e-6);
        k.addResistor ("v", "c", 820); k.addCapacitor ("c", "l", 25e-6); k.addResistor ("c", "l", 1.8e3); k.addResistor ("l", "0", 10e3);
        k.addNPN ("c", "raw", "eu", 1e-13, 100, 4); k.addPNP ("l", "0", "el", 1e-13, 100, 4); k.addResistor ("eu", "m", 270); k.addResistor ("m", "el", 270); k.addDiode ("eu", "m", 1e-9, 1.8); k.addDiode ("m", "el", 1e-9, 1.8);
        k.addCapacitor ("m", "o", 100e-6); k.addCapacitor ("o", "s", 20e-9); k.addResistor ("o", "t", kR); k.addCoupledInductors ({ { "t", "s" } }, { kL });
        sense = k.node ("s"); k.finalise (fs); k.settle (fs, 4.0); rest = k.rest(); for (int i = 0; i < 64; ++i) quiet = k.process (0.0, sense);
    }
    CircuitStage drive; CircuitStage::Rest rest; SpringTank tank; Params p, want; int sense = 0, div = 2, count = 0; unsigned tick = 0;
    OnePole inHp, dryHp, backHp, potHp, air; Biquad fold;
    double rate = 96000, fs = 48000, slew = 0.1, cut = 0.01, quiet = 0, amps = 0, core = 0, toDry = 1, toWet = 1, shut = 1, y0 = 0, y1 = 0, b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};
} // namespace decade
