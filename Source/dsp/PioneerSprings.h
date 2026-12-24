// PioneerSprings.h - the walnut box that sat between a Japanese hi-fi and its amplifier (Pioneer SR-202W), from the service drawing:
// ten silicon transistors, a drive amplifier of its own and one spring tank for the two channels.
//
//   in       1k, 100n, a follower; its emitter goes three ways: 5k6 and 10u to the last transistor, 220k to the springs (100p help it on top)
//   driver   the 220k of both channels meet at 30n: 2SC870 with 220 ohms; 2SC734 with 150 ohms and its load pulled up by 33u; the pair 2SC734 and
//            2SA569, 39 ohms each, from the raw +35 V; 3k9 brings the output back to the first emitter; 33u and 47 ohms to the coil, which
//            is all of the load at the bottom: more a current than a voltage
//   recovery 20n and 1k; one transistor, 22k over 560 ohms: 25 times; 10u and the TIME pot, 50k "A". It is a volume of the springs
//   out      one transistor for each channel, 10k over 680 ohms. The springs go in at its base (10k, 20n) and the straight sound at its
//            emitter, so each has its own gain and neither can be heard in the other: 1.7 times the straight sound, some 14 the springs
//
// The driver is the drawing solved whole (CircuitStage). The rest is far from its limits, so it is the drawing's filters and gains with a soft
// stop where each transistor runs out. TIME loads the two channels, and that is counted.
// One tank for both sides is the original (one = 1, together with share()); one = 0 gives each side its own.
// Not on the drawing: the transistors (beta 200, the pair 100), the tank (its symbol shows two springs, each wound in two halves; an 8 ohm coil
// of 1.25 mH, somewhat shorter than the long ones, as the box is), how much it loses and where its core gives up.
// The springs have nothing above 5 kHz: driver, tank and recovery run at about 48 kHz.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class PioneerSprings
{
public:
    struct Params { double time = 0.5; bool off = false, one = true; double dry = 1.0; };      // time 0..1; off: no springs; dry: how much of the straight sound gets out, 1 = as it was

    void prepare (double sampleRate)
    {
        rate = sampleRate; div = std::max (1, (int) std::lround (rate / 48000.0)); fs = rate / div;
        slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); cut = 1.0 - std::exp (-1.0 / (0.004 * rate)); join = 1.0 - std::exp (-1.0 / (0.015 * rate));
        const double hz = 1.0 / (2 * kPi); inHp.setLowPass (rate, hz / (195e3 * 0.1e-6)); dryHp.setLowPass (rate, hz / (5.7e3 * 10e-6)); backHp.setLowPass (fs, hz / (53e3 * 20e-9)); fold.setLowPass (rate, 16e3, 0.7);
        build(); tank.prepare (fs); reset();
    }
    void reset()
    {
        drive.toRest (rest); tank.reset(); for (auto* f : { &inHp, &dryHp, &backHp, &potHp }) f->reset(); fold.reset();
        core = still; amps = y0 = y1 = wet = guest = 0.0; count = 0; tick = 0; p = want; shut = p.off ? 0.0 : 1.0; joined = p.one ? 1.0 : 0.0; tune();
    }
    void set (const Params& np) { want = np; }                  // every chunk; the pot glides by itself
    void share (PioneerSprings* first) { host = first; }        // the right channel leans on the left one's springs; the left has to be processed first

    // volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        const double e = stop (kFollow * inHp.highPass (x), 12.5, 10.5); joined += join * ((want.one ? 1.0 : 0.0) - joined);
        if (host != nullptr) host->guest = e;                   // it gets there one sample late, some 10 us
        const double both = paired ? e + 0.5 * joined * (guest - e) : e, forSprings = fold.process (both);
        if (++count >= div) { count = 0; y0 = y1; y1 = throughTank (forSprings); }
        wet = div == 1 ? y1 : y0 + (y1 - y0) * (double) count / (double) div;
        const double mine = host != nullptr ? wet + joined * (host->wet - wet) : wet;
        shut += cut * ((want.off ? 0.0 : 1.0) - shut);
        return stop (kDry * p.dry * dryHp.highPass (e) + toOut * shut * potHp.highPass (mine), 9.0, 15.0);
    }
    void pair (bool both) { paired = both; }                    // the left channel: is there a right one?

    SpringTank& springs() { return tank; }
    double coil() const { return amps; }                        // for the test: the current in the tank
    double volts (const char* node) { return drive.nodeVoltage (node); }

private:
    static constexpr double kFollow = 0.985, kDry = 10e3 / 5.72e3, kWet = 10e3 / 622.0, kSense = 0.01;      // 5k6 and what is left of the emitter; 680 // 5k6 and the emitter
    static constexpr double kL = 1.25e-3, kR = 0.8, kCore = 0.3, kLoss = 0.025, kZin = 21e3;                 // kZin: 390k // 27k // the base
    static double stop (double v, double down, double up)       // straight until three quarters of the way
    {
        const double lim = v < 0 ? down : up, a = std::abs (v), k = 0.75 * lim; return a < k ? v : std::copysign (k + 0.25 * lim * std::tanh ((a - k) / (0.25 * lim)), v);
    }
    static double audio (double v) { return (std::pow (50.0, v) - 1.0) / 49.0; }        // the "A" pot
    double throughTank (double e)
    {
        drive.process (e, sense); amps = drive.nodeVoltage (sense) / kSense;
        const double c = amps / std::sqrt (1.0 + (amps / kCore) * (amps / kCore)), v = kR * c + kL * fs * (c - core); core = c;      // the core fills up; the springs feel the coil's voltage
        return stop (kRecover * backHp.highPass (tank.process (kLoss * v)), 9.0, 11.0);
    }
    void tune()
    {
        auto go = [this] (double& a, double b) { a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); };
        if (tick != 0) { go (p.time, want.time); go (p.dry, want.dry); }
        // the pot between the 22k of the collector and two inputs of 10k + 20n + 21k
        const double low = 50e3 * audio (p.time) + 1.0, high = 50e3 - low + 22e3, thev = low * high / (low + high), each = 10e3 + kZin + 2.0 * thev;
        toOut = kWet * low / (low + high) * kZin / each; potHp.setLowPass (rate, 1.0 / (2 * kPi * each * 20e-9));
    }
    static constexpr double kRecover = 22e3 / (560.0 + 52.0);   // with nothing on the collector: the pot and what hangs from it are in tune()
    void build()
    {
        drive = CircuitStage(); auto& k = drive; k.addRail ("raw", 35.0); k.addRail ("v", 25.0);
        k.setInput ("i", 110e3); k.addCapacitor ("i", "b", 30e-9); k.addResistor ("v", "b", 330e3); k.addResistor ("b", "0", 22e3);
        k.addNPN ("b", "c", "e", 1e-14, 200, 4); k.addResistor ("e", "0", 220); k.addResistor ("v", "c", 3.3e3); k.addCapacitor ("c", "b2", 10e-6);
        k.addResistor ("m", "b2", 56e3); k.addResistor ("b2", "0", 5.6e3); k.addNPN ("b2", "l", "e2", 1e-14, 200, 4); k.addResistor ("e2", "0", 150); k.addCapacitor ("b2", "l", 300e-12);
        k.addResistor ("raw", "h", 2.2e3); k.addCapacitor ("h", "m", 33e-6); k.addResistor ("h", "u", 1e3); k.addResistor ("u", "l", 270);
        k.addNPN ("u", "raw", "eu", 1e-13, 100, 4); k.addPNP ("l", "0", "el", 1e-13, 100, 4); k.addResistor ("eu", "m", 39); k.addResistor ("m", "el", 39);
        k.addCapacitor ("m", "p", 33e-6); k.addResistor ("p", "e", 3.9e3); k.addResistor ("p", "o", 47); k.addCapacitor ("o", "z", 20e-9); k.addResistor ("z", "0", 100);
        k.addResistor ("o", "t", kR); k.addCoupledInductors ({ { "t", "s" } }, { kL }); k.addResistor ("s", "0", kSense);
        sense = k.node ("s"); k.finalise (fs); k.settle (fs, 6.0); for (int i = 0; i < (int) (0.3 * fs); ++i) k.process (0.0, sense); rest = k.rest(); still = k.nodeVoltage (sense) / kSense;
    }
    CircuitStage drive; CircuitStage::Rest rest; SpringTank tank; Params p, want; PioneerSprings* host = nullptr; bool paired = false; int sense = 0, div = 2, count = 0; unsigned tick = 0;
    OnePole inHp, dryHp, backHp, potHp; Biquad fold;
    double rate = 96000, fs = 48000, slew = 0.1, cut = 0.01, join = 0.001, core = 0, amps = 0, still = 0, y0 = 0, y1 = 0, wet = 0, guest = 0, shut = 1, joined = 1, toOut = 1;
};
} // namespace decade
