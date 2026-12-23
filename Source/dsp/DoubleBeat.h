// DoubleBeat.h - fuzz and wah in one treadle pedal, Japan, first half of the seventies: five silicon transistors and one 9 V battery.
//
//   fuzz    0.1u; 820k, 1k2 and 22k // 1u in the emitter; 2k2; 120k, 22k and 1u to the SUSTAIN pot (10k) in the emitter, 470k back to the first
//           base and 47p from the second collector to the first emitter: a Fuzz Face that lives on 40 uA
//           10n; 22k, 1k, 1M from the collector and 220k to the emitter: a third stage that folds what the other two have squared
//   tone    three ways out of the last 0.1u: 330k, everything; 150k and 250p, only the edges; 150k, 6n8 to ground and 6n8 on, hardly an edge.
//           The panel draws them as what is left of a wave: a sine, a square, spikes
//   wah     47k over 33k, which makes it quiet; 10n, 68k, 1k5 to the coil; 20k and 470 ohms, 470k and 10u behind the coil; the pedal, 150k,
//           feeds a follower (10k) by 0.22u, and that the coil by 10n. The output is the top of the pedal's pot
//   Each half has its own switch, and with both of them out the guitar goes straight through.
//
// The drawing has no OUT LEVEL, and the pedal does: here it only turns the fuzz down, and all the way up is the drawing. Not on it either: the
// gain of the transistors (2SC1000 GR, 300; 2SC828, 200), the coil's own 60 ohms, the guitar (10k) and what comes after (1M).
// Added: TOUCH, the playing pushes the pedal down; and the wah gives back three times what it leaves, because the divider in front of it takes
// 20 dB from the fuzz (the 330k first lose against its 80k) and stepping out of it would be a shock.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class DoubleBeat
{
public:
    enum Tone { sine, square, spikes };
    struct Params { double pedal = 0.5, sustain = 0.7, level = 0.5, touch = 0.0; bool fuzz = true, wah = true; int tone = square; };      // 0..1; pedal 1 = toe down

    void prepare (double sampleRate)
    {
        rate = sampleRate; fz.build (rate); wh.build (rate);
        attack = 1.0 - std::exp (-1.0 / (0.006 * rate)); release = 1.0 - std::exp (-1.0 / (0.16 * rate)); cross = 1.0 / (0.008 * rate); built = true; reset();
    }
    void reset()
    {
        now = want; env = push = 0.0; mix = now.fuzz ? 1.0 : 0.0; wet = now.wah ? 1.0 : 0.0; at = now.pedal; gain = volume (now.level); load = now.wah ? kTop : kOpen;
        for (int k = 0; k < 3; ++k) way[k] = k == now.tone ? 1.0 : 0.0;
        fz.set (now.sustain, way, load); fz.rest(); wh.move (at, source()); wh.rest();
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        const bool fuzzUp = p.fuzz && mix <= 0.0, wahUp = p.wah && wet <= 0.0; want = p;
        if (! built) return;
        const auto glide = [] (double& a, double b, double k, double near) { if (a == b) return false; a = std::abs (b - a) < near ? b : a + k * (b - a); return true; };
        bool moved = glide (now.sustain, p.sustain, 0.15, 1e-4); for (int k = 0; k < 3; ++k) moved = glide (way[k], k == p.tone ? 1.0 : 0.0, 0.12, 1e-3) || moved;
        double g = std::log (load); if (glide (g, std::log (p.wah ? kTop : kOpen), 0.12, 1e-3)) { load = std::exp (g); moved = true; }
        if (moved && (mix > 0.0 || fuzzUp)) fz.set (now.sustain, way, load);
        else if (moved) stale = true;
        if (fuzzUp) { if (stale) fz.set (now.sustain, way, load); fz.rest(); }           // it was asleep
        if (mix > 0.0 || fuzzUp) stale = false;
        now.pedal = p.pedal; const double pushed = p.touch * std::min (1.0, env * 2.2); push += 0.25 * (pushed - push); if (push < 1e-5) push = 0.0;
        glide (at, std::min (1.0, now.pedal + push), 0.25, 1e-4); if (wet > 0.0 || wahUp) wh.move (at, source());
        if (wahUp) wh.rest();
    }
    double pushed() const { return want.wah ? std::min (1.0 - now.pedal, push) : 0.0; }     // how far TOUCH has the pedal down beyond where it was left
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const double a = std::abs (x); env += (a > env ? attack : release) * (a - env); gain += cross * (volume (want.level) - gain);
        const auto fade = [this] (double& m, bool on) { const double to = on ? 1.0 : 0.0; if (m != to) m = to > m ? std::min (1.0, m + cross) : std::max (0.0, m - cross); };
        fade (mix, want.fuzz); fade (wet, want.wah);
        const double f = mix > 0.0 ? mix * gain * fz.c.process (x, fz.nOut) : 0.0, dry = (1.0 - mix) * x;
        if (wet <= 0.0) return f + dry;
        return (1.0 - wet) * (f + dry) + wet * kBack * wh.c.process (f * kLow / (load + kLow) + dry * kLow / (kGuitar + kTop + kLow), wh.nOut);
    }
    double volts (int stage, const char* n) { return (stage == 0 ? fz.c : wh.c).nodeVoltage (n); }

private:
    static constexpr double kIs = 1e-14, kBf = 300.0, kBr = 4.0, kCb = 3e-12, kV = 9.0, kGuitar = 10e3, kTop = 47e3, kLow = 33e3, kOpen = 967e3, kBack = 3.0;      // kOpen + kLow: the 1M after the pedal
    static double volume (double v) { return v <= 0.0 ? 0.0 : (std::pow (1000.0, v) - 1.0) / 999.0; }
    double source() const { const double r = (mix > 0.5 ? 180e3 : kGuitar) + kTop; return r * kLow / (r + kLow); }      // what the wah sees behind the divider
    struct Fuzz
    {
        CircuitStage c; CircuitStage::Rest r; int pot = 0, ways[3] {}, down = 0, nOut = 0;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", kV); k.setInput ("in", kGuitar);
            k.addResistor ("in", "0", 470e3); k.addCapacitor ("in", "b1", 0.1e-6); k.addResistor ("v", "c1", 820e3); k.addResistor ("e1", "x", 1.2e3); k.addResistor ("x", "0", 22e3); k.addCapacitor ("x", "0", 1e-6);
            k.addNPN ("b1", "c1", "e1", kIs, kBf, kBr); k.addCapacitor ("b1", "c1", kCb); k.addCapacitor ("e1", "c2", 47e-12);
            k.addResistor ("c1", "b2", 2.2e3); k.addResistor ("v", "c2", 120e3); k.addResistor ("e2", "0", 22e3); k.addResistor ("e2", "b1", 470e3); k.addCapacitor ("e2", "s", 1e-6); pot = k.addResistor ("s", "0", 1e3);
            k.addNPN ("b2", "c2", "e2", kIs, kBf, kBr); k.addCapacitor ("b2", "c2", kCb);
            k.addCapacitor ("c2", "b3", 10e-9); k.addResistor ("v", "c3", 22e3); k.addResistor ("c3", "b3", 1e6); k.addResistor ("b3", "e3", 220e3); k.addResistor ("e3", "0", 1e3);
            k.addNPN ("b3", "c3", "e3", kIs, kBf, kBr); k.addCapacitor ("b3", "c3", kCb);
            k.addCapacitor ("c3", "t", 0.1e-6); k.addResistor ("t", "0", 1e6);
            // the selector: a big resistance where it is open
            k.addResistor ("t", "l", 150e3); k.addCapacitor ("l", "0", 6.8e-9); k.addCapacitor ("l", "l2", 6.8e-9); ways[sine] = k.addResistor ("l2", "o", 1.0);
            k.addResistor ("t", "h", 330e3); ways[square] = k.addResistor ("h", "o", 1.0);
            k.addResistor ("t", "p", 150e3); k.addCapacitor ("p", "p2", 250e-12); ways[spikes] = k.addResistor ("p2", "o", 1.0);
            k.addResistor ("l2", "0", 100e6); k.addResistor ("p2", "0", 100e6);
            down = k.addResistor ("o", "0", 80e3); nOut = k.node ("o"); c.finalise (fs); c.settle (fs, 8.0); r = c.rest();
        }
        void set (double sustain, const double* way, double load)
        {
            c.setResistance (pot, 10e3 * (std::pow (60.0, 1.0 - std::clamp (sustain, 0.0, 1.0)) - 1.0) / 59.0 + 5.0);
            for (int k = 0; k < 3; ++k) c.setResistance (ways[k], 100.0 * std::pow (1e6, 1.0 - way[k]));
            c.setResistance (down, load + kLow); c.rebuild();
        }
        void rest() { c.toRest (r); }
    };
    struct Wah
    {
        CircuitStage c; CircuitStage::Rest r; int up = 0, down = 0, nOut = 0; double was = -1.0, from = 0.0;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", kV); k.setInput ("in", 25e3);
            k.addCapacitor ("in", "i2", 10e-9); k.addResistor ("i2", "b", 68e3); k.addResistor ("b", "x", 1.5e3); k.addResistor ("v", "c", 20e3); k.addResistor ("e", "0", 470.0); k.addNPN ("b", "c", "e", kIs, kBf, kBr); k.addCapacitor ("b", "c", kCb);
            k.addResistor ("c", "l", 470e3); k.addCapacitor ("l", "0", 10e-6); k.addResistor ("l", "0", 100e3); k.addResistor ("l", "l2", 60.0); k.addCoupledInductors ({ { "l2", "x" } }, { 0.5 });
            k.addCapacitor ("c", "o", 0.22e-6); up = k.addResistor ("o", "w", 75e3); down = k.addResistor ("w", "0", 75e3); k.addCapacitor ("w", "b2", 0.22e-6); k.addResistor ("c", "b2", 470e3);
            k.addResistor ("v", "c2", 1e3); k.addNPN ("b2", "c2", "e2", kIs, 200.0, kBr); k.addResistor ("e2", "0", 10e3); k.addCapacitor ("e2", "x", 10e-9);
            k.addResistor ("o", "0", 1e6); nOut = k.node ("o"); was = -1.0; c.finalise (fs); c.settle (fs, 40.0); r = c.rest();
        }
        void move (double p, double rs)      // toe down: the wiper at the ground end
        {
            if (std::abs (p - was) < 1e-5 && rs == from) return;
            was = p; from = rs; const double a = (std::pow (30.0, 1.0 - std::clamp (p, 0.0, 1.0)) - 1.0) / 29.0; c.setInputResistance (rs); c.setResistance (up, 150e3 * (1.0 - a) + 50.0); c.setResistance (down, 150e3 * a + 50.0); c.rebuild();
        }
        void rest() { c.toRest (r); }
    };
    Fuzz fz; Wah wh; Params want, now; bool built = false, stale = false;
    double rate = 48000, env = 0, push = 0, at = 0.5, mix = 0, wet = 0, gain = 0, load = kTop, way[3] {}, cross = 0.001, attack = 0, release = 0;
};
} // namespace decade
