// FarfisaSprings.h - the grey box that fed the Transicord and Compact Duo organs and gave them their springs (Farfisa F/AR), from the
// factory drawing SE-41 of 13-2-67: six germanium transistors, all PNP, a small transformer and a long tank.
//
//   in       2k2, 10u; TR1 with 470 ohms of its emitter bare: 60 mVpp in, 350 mVpp out (the figures are the drawing's own)
//   driver   100n, 22k; TR3 into the transformer; TR4 and TR5, one on top of the other, 15 ohms each, hardly any bias: 1 Vpp on the coil
//   recovery 100n; TR6, with only 1u at its emitter (the bass falls), 100n, and 33n over the REVERB pot (the treble falls)
//   mix      22k for the straight sound, 100n and 10k for the springs, both into the base of TR2, which has 47 ohms bare: 2 Vpp
//   tone     47k; TREBLE 500k as a rheostat after 10n to ground; BASS 250k as a rheostat with 1n across; VOLUME 50k
//
// The springs do not come after a clean mixer: TR2 takes them together with the straight sound, and a guitar that drives it dirties both.
// Four parts are solved whole (CircuitStage); TR6 hands TR2 its short-circuit current, and TR2 sees what TR6 has behind it. All PNP and a positive supply is the same as all NPN and a negative one, which is how it is written.
// The lever on the front holds the springs still to carry the box: LOCKED, no reverb. The organs had a tab that grounded it as well.
// Not on the drawing, chosen so that its printed voltages come out: the transistors (TR3 beta 150, which gives its 25 mVpp at the base), the
// transformer (2 : 1 + 1, 2 H, 45 ohms in each secondary) and the tank (Accutronics, by what its repairers say; 8 ohm coil, 2250 ohm pick-up).
// How much the springs lose is an estimate. Addition: dry, which opens the 22k of the straight sound.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class FarfisaSprings
{
public:
    struct Params { double volume = 0.5, bass = 0.5, treble = 0.5, reverb = 0.5, dry = 1.0; bool locked = false; double pad = 1.0; };      // 0..1; dry = 0: the springs alone; pad: before the input

    void prepare (double sampleRate)
    {
        rate = sampleRate; div = std::max (1, (int) std::lround (rate / 48000.0)); fs = rate / div;
        slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); hold = 1.0 - std::exp (-1.0 / (0.030 * fs)); fold.setLowPass (rate, 16e3, 0.7);
        build(); tank.prepare (fs); reset();
    }
    void reset()
    {
        p = want; pots(); mix.rebuild(); back.rebuild(); back.toRest (restBack); front.toRest (restFront); drive.toRest (restDrive); mix.toRest (restMix); tank.reset(); fold.reset();
        core = y0 = y1 = 0.0; count = 0; tick = 0; amps = 0.0; free = p.locked ? 0.0 : 1.0;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    // volts in, volts at the output lead
    double process (double x)
    {
        if ((++tick & 31) == 0) glide();
        const double a = front.process (-x * p.pad, o1), forSprings = fold.process (a);
        if (++count >= div) { count = 0; y0 = y1; y1 = throughTank (forSprings); }
        const double wet = div == 1 ? y1 : y0 + (y1 - y0) * (double) count / (double) div;
        return -mix.process (a + wet * 22e3 / dryNow, out);      // the current of the springs, as a voltage before the 22k
    }

    SpringTank& springs() { return tank; }
    double coil() const { return amps; }            // the current in the tank
    CircuitStage& stage (int i) { return i == 0 ? front : i == 1 ? drive : i == 2 ? mix : back; }      // for the test

private:
    static constexpr double kSupply = 11.0, kIs = 2e-5, kL = 1.25e-3, kR = 0.8, kCore = 0.3, kLoss = 0.012, kSense = 10.0;

    double throughTank (double a)
    {
        drive.process (a, coilTop); const double i = drive.nodeVoltage (coilLow) / 0.01;     // 10 milliohms under the coil read its current
        amps = i;
        const double c = i / std::sqrt (1.0 + (i / kCore) * (i / kCore)), u = kR * c + kL * fs * (c - core); core = c;      // the core fills up; the springs feel the coil's voltage
        free += hold * ((want.locked ? 0.0 : 1.0) - free);
        return back.process (free * tank.process (free * kLoss * u), sense) / kSense;
    }

    static double audio (double v) { return (std::pow (50.0, v) - 1.0) / 49.0; }       // the "A" pots
    void pots()
    {
        const double vol = audio (p.volume), rev = audio (p.reverb);
        mix.setResistance (rVolHi, 50e3 * (1 - vol) + 1); mix.setResistance (rVolLo, 50e3 * vol + 0.1);
        const double hi = 10e3 * (1 - rev) + 1, lo = 10e3 * rev + 0.1; back.setResistance (rRevHi, hi); back.setResistance (rRevLo, lo); mix.setResistance (rBehind, 10e3 + lo * hi / (lo + hi));
        mix.setResistance (rBass, 250e3 * audio (1 - p.bass) + 1); mix.setResistance (rTreble, 500e3 * audio (p.treble) + 1);
        dryNow = std::max (p.dry, 1e-5); mix.setResistance (rDirect, 22e3 / dryNow);
    }
    void glide()
    {
        bool moved = false;
        auto go = [&] (double& a, double b) { if (a == b) return; moved = true; a = std::abs (b - a) < 1e-4 ? b : a + slew * (b - a); };
        go (p.volume, want.volume); go (p.bass, want.bass); go (p.treble, want.treble); go (p.reverb, want.reverb); go (p.dry, want.dry); p.locked = want.locked; p.pad = want.pad;
        if (moved) { pots(); mix.rebuild(); back.rebuild(); }
    }

    void build()
    {
        // TR1, with what hangs from its collector: 22k to the base of TR2 and 22k to that of TR3
        front = CircuitStage(); auto& f = front; f.addRail ("v", -kSupply); f.setInput ("i", 2.2e3); f.addResistor ("i", "0", 100e3); f.addCapacitor ("i", "b", 10e-6);
        f.addResistor ("v", "b", 8.2e3); f.addResistor ("b", "0", 56e3); f.addNPN ("b", "c", "e", kIs, 70, 5); f.addResistor ("e", "k", 470); f.addResistor ("k", "v", 2.7e3); f.addCapacitor ("k", "v", 25e-6);
        f.addResistor ("c", "0", 6.8e3); f.addCapacitor ("c", "o", 10e-6); f.addResistor ("o", "0", 25e3); f.addCapacitor ("o", "d", 100e-9); f.addResistor ("d", "0", 23.7e3);
        o1 = f.node ("o"); f.finalise (rate); f.settle (rate, 4.0); restFront = f.rest();

        // TR3, transformer, TR4 over TR5, the coil of the tank
        drive = CircuitStage(); auto& d = drive; d.addRail ("raw", -20.0); d.addResistor ("raw", "v", 560); d.addCapacitor ("v", "0", 1000e-6); d.addResistor ("v", "0", 4.9e3);      // what the others take from the 11 V
        d.setInput ("i", 1.0); d.addCapacitor ("i", "j", 100e-9); d.addResistor ("j", "b", 22e3); d.addResistor ("v", "b", 5.6e3); d.addResistor ("b", "0", 82e3);
        d.addNPN ("b", "c", "e", kIs, 150, 5); d.addResistor ("e", "v", 15); d.addResistor ("c", "p", 60);
        d.addTransformer ({ { "p", "0" }, { "raw", "s1" }, { "s2", "m" } }, { 2, 1, 1 }, 0.5, 0.995);
        d.addResistor ("s1", "b4", 45); d.addResistor ("b4", "m", 2.7e3); d.addResistor ("e4", "raw", 15); d.addNPN ("b4", "m", "e4", kIs, 100, 5);
        d.addResistor ("s2", "b5", 45); d.addResistor ("b5", "0", 2.7e3); d.addResistor ("e5", "m", 15); d.addNPN ("b5", "0", "e5", kIs, 100, 5);
        d.addCapacitor ("m", "t", 500e-6); d.addResistor ("t", "0", 100); d.addResistor ("t", "u", kR); d.addCoupledInductors ({ { "u", "w" } }, { kL }); d.addResistor ("w", "0", 0.01);
        coilTop = d.node ("t"); coilLow = d.node ("w"); d.finalise (fs); d.settle (fs, 6.0); restDrive = d.rest();

        // TR2 and the tone pots; then the pick-up and TR6
        mix = CircuitStage(); auto& m = mix; m.addRail ("v", -kSupply); m.setInput ("a", 1.0); m.addCapacitor ("a", "a1", 47e-6); rDirect = m.addResistor ("a1", "b", 22e3);
        m.addResistor ("v", "b", 8.2e3); m.addResistor ("b", "0", 56e3); m.addNPN ("b", "c", "e", kIs, 70, 5); m.addResistor ("e", "k", 47); m.addResistor ("k", "v", 2.7e3); m.addCapacitor ("k", "v", 25e-6);
        m.addResistor ("c", "0", 6.8e3); m.addCapacitor ("c", "o", 10e-6); m.addResistor ("o", "t", 47e3); m.addCapacitor ("t", "q", 10e-9); rTreble = m.addResistor ("q", "0", 100e3);
        rBass = m.addResistor ("t", "h", 100e3); m.addCapacitor ("t", "h", 1e-9); rVolHi = m.addResistor ("h", "w", 25e3); rVolLo = m.addResistor ("w", "0", 25e3); m.addResistor ("w", "0", 1e6);
        m.addCapacitor ("b", "z", 100e-9); rBehind = m.addResistor ("z", "0", 12e3);
        out = m.node ("w"); p = {}; back = CircuitStage(); m.finalise (rate); m.settle (rate, 25.0); restMix = m.rest();
        auto& r = back; r = CircuitStage(); r.addRail ("v", -kSupply); r.setInput ("g1", 200); r.addCoupledInductors ({ { "g1", "g2" } }, { 0.35 }); r.addCapacitor ("g2", "b", 100e-9);
        r.addResistor ("v", "b", 5.6e3); r.addResistor ("b", "0", 33e3); r.addNPN ("b", "c", "e", kIs, 70, 5); r.addResistor ("e", "v", 2.2e3); r.addCapacitor ("e", "v", 1e-6);
        r.addResistor ("c", "0", 5.6e3); r.addCapacitor ("c", "p", 100e-9); r.addCapacitor ("p", "0", 33e-9); rRevHi = r.addResistor ("p", "w", 5e3); rRevLo = r.addResistor ("w", "0", 5e3);
        r.addCapacitor ("w", "x", 100e-9); r.addResistor ("x", "s", 10e3); r.addResistor ("s", "0", kSense);
        sense = r.node ("s"); pots(); r.finalise (fs); r.settle (fs, 4.0); restBack = r.rest();
    }

    CircuitStage front, drive, back, mix; CircuitStage::Rest restFront, restDrive, restBack, restMix; SpringTank tank; Biquad fold; Params p, want;
    int o1 = 0, coilTop = 0, coilLow = 0, out = 0, rDirect = 0, rTreble = 0, rBass = 0, rVolHi = 0, rVolLo = 0, rRevHi = 0, rRevLo = 0, rBehind = 0, sense = 0, div = 2, count = 0; unsigned tick = 0;
    double rate = 96000, fs = 48000, slew = 0.1, hold = 0.001, core = 0, amps = 0, y0 = 0, y1 = 0, free = 1, dryNow = 1;
};
} // namespace decade
