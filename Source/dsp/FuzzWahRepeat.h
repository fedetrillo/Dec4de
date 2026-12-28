// FuzzWahRepeat.h - fuzz, wah and a chopper in one treadle pedal, London, 1968: eight silicon transistors and two 9 V batteries.
//
//   repeat  phase-shift oscillator (10k, 3k9 // 100u, 180k / 27k; 1u, 68k, 0.47u, 10k + SPEED 100k, 1u) on the full 18 V; 10u and 47k
//           to the base of a transistor that hangs from the input by 10u and has no supply of its own: every swing up shorts the guitar
//   fuzz    10u; 27k / 15k, 2k2, 2k2 // 10u; 10u, a diode to ground and 27k from collector to base, 47k; 10u, 1k from collector to base, 220k;
//           10u and a 50k preset over 750 ohms: BALANCE, which only sets how loud the fuzz is beside the clean guitar
//   wah     always there. FUZZ SW. picks the 750 ohms or the input jack: 10n, 27k, 750 to the coil; 27k and 470 ohms, 470k and 10u behind the
//           coil; the pedal, 100k, feeds a follower (10k) by 0.22u, and that the coil by 10n. The output is the top of the pedal's pot
//   supply  18 V through 4k7 for the wah, 1k and 100u more for the fuzz: about 9 V
//
// The fuzz's first transistor hangs from the input all the time and loads it: the clean wah has some dirt of its own. Not on the drawing: the
// transistors and diodes (small silicon, beta 200), the coil (0.5 H, 60 ohms, as in other wahs) and the guitar (10k). Added: TOUCH, the
// playing pushes the pedal down; and SPEED goes on past both ends of the pot (3 to 5.2 Hz, the middle of the knob), from 1 to 12 Hz. Left
// out: the 5 mV the shorting transistor puts on the input itself, which the fuzz would turn into a tick on every chop of a silence.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class FuzzWahRepeat
{
public:
    struct Params { double pedal = 0.5, balance = 0.5, speed = 0.5, touch = 0.0; bool fuzz = false, repeat = false; };      // 0..1; pedal 1 = toe down

    void prepare (double sampleRate)
    {
        rate = sampleRate; now = want; every = std::max (1, (int) std::lround (rate / 4000.0)); osc.build (rate / every); fz.build (rate, true); cl.build (rate, false); wah.build (rate);
        attack = 1.0 - std::exp (-1.0 / (0.006 * rate)); release = 1.0 - std::exp (-1.0 / (0.16 * rate)); cross = 1.0 / (0.008 * rate); tick = std::max (1, (int) std::lround (rate * 32.0 / 48000.0)); reset();
    }
    void reset()
    {
        now = want; env = push = 0.0; mix = now.fuzz ? 1.0 : 0.0; vc = g0 = g1 = 0.0;
        fz.balance (now.balance); fz.rest(); cl.rest(); wah.move (now.pedal); wah.rest(); osc.speed (now.speed); osc.rest(); phase = 0.0; count = 0;
    }
    // whenever: the pots glide by themselves, every 32 samples or so, whatever the length of the blocks
    void set (const Params& p)
    {
        const bool starts = p.repeat && ! want.repeat, fuzzUp = p.fuzz && mix <= 0.0, cleanUp = ! p.fuzz && mix >= 1.0; want = p;
        if (every == 0) return;
        if (starts) { osc.rest(); phase = 0.0; g0 = g1 = 0.0; }
        if (fuzzUp) fz.rest();
        if (cleanUp) cl.rest();             // it was asleep
    }
    double pushed() const { return std::min (1.0 - now.pedal, push); }     // how far TOUCH has the pedal down beyond where it was left
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (count == 0) { count = tick; pots(); }
        --count;
        const double a = std::abs (x); env += (a > env ? attack : release) * (a - env);
        if (want.repeat || g1 > 1e-9 || g0 > 1e-9)
        {
            phase += osc.pace / every; if (phase >= 1.0) { phase -= 1.0; g0 = g1; g1 = want.repeat ? osc.shunt() : 0.0; }
            const double g = g0 + phase * (g1 - g0);
            // the guitar and the first transistor (kNode together) against the shorting one behind its 10u
            const double c = 2.0 * 10e-6 * rate, y = g * c / (g + c), v = (x / kNode + y * vc) / (1.0 / kNode + y), i = y * (v - vc);
            vc += i / (10e-6 * rate); x = v;
        }
        else vc = 0.0;
        const double to = want.fuzz ? 1.0 : 0.0; if (mix != to) mix = to > mix ? std::min (1.0, mix + cross) : std::max (0.0, mix - cross);
        double y = 0.0; if (mix > 0.0) y += mix * fz.c.process (x, fz.nOut); if (mix < 1.0) y += (1.0 - mix) * cl.c.process (x, cl.nOut);
        return wah.c.process (y, wah.nOut);
    }
    void pots()
    {
        const auto& p = want;
        const auto glide = [] (double& a, double b, double k) { if (a == b) return false; a = std::abs (b - a) < 1e-4 ? b : a + k * (b - a); return true; };
        if (glide (now.balance, p.balance, 0.15)) fz.balance (now.balance);
        if (glide (now.speed, p.speed, 0.15)) osc.speed (now.speed);
        now.pedal = p.pedal; const double pushed = p.touch * std::min (1.0, env * 2.2); push += 0.25 * (pushed - push); if (push < 1e-5) push = 0.0;
        glide (at, std::min (1.0, now.pedal + push), 0.25); wah.move (at);
    }
    double shunt() { return osc.shunt(); }      // for the test: the oscillator by itself, a step of it
    double steps() const { return osc.pace * rate / every; }
    double volts (int stage, const char* n) { return (stage == 0 ? osc.c : stage == 1 ? fz.c : stage == 2 ? cl.c : wah.c).nodeVoltage (n); }

private:
    static constexpr double kIs = 1e-14, kBf = 200.0, kBr = 4.0, kCb = 4e-12, kNode = 2300.0, kV = 18.0;
    struct Osc
    {
        CircuitStage c; CircuitStage::Rest r; int pot = 0, out = 0; double pace = 1.0;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", kV);
            k.addResistor ("v", "c", 10e3); k.addResistor ("e", "0", 3.9e3); k.addCapacitor ("e", "0", 100e-6); k.addResistor ("v", "b", 180e3); k.addResistor ("b", "0", 27e3);
            k.addCapacitor ("c", "p", 1e-6); k.addResistor ("p", "v", 68e3); k.addCapacitor ("p", "q", 0.47e-6); pot = k.addResistor ("q", "v", 60e3); k.addCapacitor ("q", "b", 1e-6); k.addNPN ("b", "c", "e", kIs, kBf, kBr);
            k.addCapacitor ("c", "k", 10e-6); k.addResistor ("k", "s", 47e3); k.addDiode ("0", "s", 4e-9, 1.9); k.addDiode ("s", "0", kIs / kBf * (1.0 + kBf / kBr), 1.0); out = k.node ("s");
            c.finalise (fs); c.settle (fs, 0.004); r = c.rest();       // switched on: it starts from nothing
        }
        void speed (double s)
        {
            const double turn = std::clamp ((s - 0.3) / 0.4, 0.0, 1.0); pace = s < 0.3 ? std::pow (3.0, s / 0.3 - 1.0) : s > 0.7 ? std::pow (2.35, (s - 0.7) / 0.3) : 1.0;
            c.setResistance (pot, 10e3 + 100e3 * (std::pow (12.0, 1.0 - turn) - 1.0) / 11.0); c.rebuild();
        }
        void rest() { c.toRest (r); }
        double shunt() { const double v = c.process (0.0, out); return std::min (0.05, kIs * std::exp (std::min (v, 0.8) / 0.02585) / 0.02585 * (1.0 + 1.0 / kBr)); }
    };
    struct Front      // the whole fuzz, or only the transistor that loads the input
    {
        CircuitStage c; CircuitStage::Rest r; int pot = 0, nOut = 0; bool whole = true;
        void build (double fs, bool all)
        {
            whole = all; c = CircuitStage(); auto& k = c; k.addRail ("v", 9.0); k.setInput ("in", 10e3);
            k.addCapacitor ("in", "b1", 10e-6); k.addResistor ("v", "b1", 27e3); k.addResistor ("b1", "0", 15e3); k.addResistor ("v", "c1", 2.2e3); k.addResistor ("e1", "0", 2.2e3); k.addCapacitor ("e1", "0", 10e-6);
            k.addNPN ("b1", "c1", "e1", kIs, kBf, kBr); k.addCapacitor ("b1", "c1", kCb);
            if (all)
            {
                k.addCapacitor ("c1", "b2", 10e-6); k.addResistor ("b2", "c2", 27e3); k.addDiode ("0", "b2", 4e-9, 1.9); k.addResistor ("v", "c2", 47e3); k.addNPN ("b2", "c2", "0", kIs, kBf, kBr); k.addCapacitor ("b2", "c2", kCb);
                k.addCapacitor ("c2", "b3", 10e-6); k.addResistor ("b3", "c3", 1e3); k.addResistor ("v", "c3", 220e3); k.addNPN ("b3", "c3", "0", kIs, kBf, kBr); k.addCapacitor ("b3", "c3", kCb);
                k.addCapacitor ("c3", "o", 10e-6); pot = k.addResistor ("o", "f", 10e3); k.addResistor ("f", "0", 750.0); nOut = k.node ("f");
            }
            else { k.addCapacitor ("in", "w", 10e-9); k.addResistor ("w", "0", 28e3); nOut = k.node ("in"); }
            c.finalise (fs); c.settle (fs); r = c.rest();
        }
        void balance (double b) { if (whole) { c.setResistance (pot, 50e3 * (std::pow (100.0, 1.0 - b) - 1.0) / 99.0 + 1.0); c.rebuild(); } }
        void rest() { c.toRest (r); }
    };
    struct Wah
    {
        CircuitStage c; CircuitStage::Rest r; int up = 0, down = 0, nOut = 0; double was = -1.0;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", kV); k.setInput ("in", 1.5e3); k.addResistor ("v", "s", 4.7e3); k.addResistor ("s", "sf", 1e3); k.addCapacitor ("sf", "0", 100e-6); k.addResistor ("sf", "0", 5.6e3);
            k.addCapacitor ("in", "i2", 10e-9); k.addResistor ("i2", "b", 27e3); k.addResistor ("b", "x", 750.0); k.addResistor ("s", "c", 27e3); k.addResistor ("e", "0", 470.0); k.addNPN ("b", "c", "e", kIs, kBf, kBr); k.addCapacitor ("b", "c", kCb);
            k.addResistor ("c", "l", 470e3); k.addCapacitor ("l", "0", 10e-6); k.addResistor ("l", "l2", 60.0); k.addCoupledInductors ({ { "l2", "x" } }, { 0.5 });
            k.addCapacitor ("c", "o", 0.22e-6); up = k.addResistor ("o", "w", 50e3); down = k.addResistor ("w", "0", 50e3); k.addCapacitor ("w", "b2", 0.22e-6); k.addResistor ("c", "b2", 470e3); k.addNPN ("b2", "s", "e2", kIs, kBf, kBr); k.addResistor ("e2", "0", 10e3); k.addCapacitor ("e2", "x", 10e-9);
            k.addResistor ("o", "0", 1e6); nOut = k.node ("o"); was = -1.0; c.finalise (fs); c.settle (fs, 40.0); r = c.rest();
        }
        void move (double p)      // toe down: the wiper at the ground end
        {
            if (std::abs (p - was) < 1e-5) return;
            was = p; const double a = (std::pow (30.0, 1.0 - std::clamp (p, 0.0, 1.0)) - 1.0) / 29.0; c.setResistance (up, 100e3 * (1.0 - a) + 50.0); c.setResistance (down, 100e3 * a + 50.0); c.rebuild();
        }
        void rest() { c.toRest (r); }
    };
    Osc osc; Front fz, cl; Wah wah; Params want, now;
    double rate = 48000, env = 0, push = 0, at = 0.5, mix = 0, cross = 0.001, attack = 0, release = 0, vc = 0, g0 = 0, g1 = 0, phase = 0; int every = 0, tick = 64, count = 0;
};
} // namespace decade
