// BulbVibe.h - the vibe of 1968: a bulb that throbs between four photocells, each in a phase shifter of its own. Thirteen transistors.
//
//   preamp  22k, 47k; 1u; three transistors with the feedback from the last one's emitter (3k3 over 1k2) to the first one's
//   phase   four times: a Darlington with 4k7 at the emitter and at the collector; the emitter goes on by 1u, a photocell and 4k7, the
//           collector by a capacitor that is different in each: 15n, 220n, 470p, 4n7. Follower; CHORUS adds the preamp to it (100k and 100k),
//           VIBRATO is the shifted sound alone (47k over 220k). VOLUME 100k
//   lamp    oscillator with a Darlington follower: three 1u in a row from its base to ground, the two joints fed back from the emitter by 4k7
//           + SPEED 250k // 220k, two diodes across the middle one; INTENSITY 50k; a transistor with the bulb in its collector, 150 ohms and
//           a 500 ohm trimmer at the emitter: LAMP, how bright it rests
//
// A phase stage solves by hand: what the photocell takes from the emitter comes back from the collector, so the collector is always -k times
// the emitter, k = 1.15 and not 1 because the base's bias hangs from the emitter too. tests/test_bulbvibe.cpp has the ten transistors whole
// beside it. The drawing does not say how the bulb and the cells behave. The bulb: 12 V 25 mA; tungsten that heats with its
// current and cools with T^4. The cells: a light seen near 580 nm makes carriers that meet and vanish, faster the more there are, so
// they wake at once and fall asleep slowly; scaled to the 7k to 3M measured on a real one (Champion et al., DAFx 2019). The bulb's
// transistor gets the oscillator by 4k7 and not the 47k drawn, with which the cells cover a tenth of what was measured. SPEED runs past the
// drawing's 0.6 to 4 Hz at both ends: the real one was measured up to 7.6. Left out: hum.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{
class BulbVibe
{
public:
    struct Params { double volume = 0.7, intensity = 0.7, speed = 0.4, lamp = 0.5; bool vibrato = false; };      // 0..1

    void prepare (double sampleRate)
    {
        rate = sampleRate; every = std::max (1, (int) std::lround (rate / 2000.0)); pre.build (rate); lfo.build (rate / every); now = want; slow = 1.0 - std::exp (-2 * M_PI * 1.6 / rate); cross = 1.0 / (0.01 * rate);
        const double caps[4] { 15e-9, 220e-9, 470e-12, 4.7e-9 }; for (int i = 0; i < 4; ++i) st[i].size (caps[i], i == 0 ? kFirst : kBias, rate);
        lfo.set (now, true); reset();
    }
    void reset()
    {
        now = want; pre.c.toRest (pre.r); lfo.set (now, true); lfo.rest(); for (int i = 0; i < 4; ++i) { st[i].rest(); r0[i] = r1[i] = lfo.cell (i); }
        phase = 0; dcD = pre.quiet; dcW = 0.0; mix = now.vibrato ? 1.0 : 0.0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (every == 0) return;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); }; glide (now.volume, p.volume); glide (now.intensity, p.intensity); glide (now.speed, p.speed); glide (now.lamp, p.lamp); lfo.set (now);
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (++phase >= every) { phase = 0; lfo.step(); for (int i = 0; i < 4; ++i) { r0[i] = r1[i]; r1[i] = lfo.cell (i); } }
        const double t = (double) phase / every; double e = pre.c.process (x, pre.out);
        dcD += slow * (e - dcD); const double d = e - dcD; double w = d;
        for (int i = 0; i < 4; ++i) w = st[i].process (w, r0[i] + t * (r1[i] - r0[i]));
        dcW += slow * (w - dcW); w -= dcW;
        const double to = want.vibrato ? 1.0 : 0.0; if (mix != to) mix = to > mix ? std::min (1.0, mix + cross) : std::max (0.0, mix - cross);
        return now.volume * ((1.0 - mix) * (d + w) / 3.0 + mix * 0.594 * w);
    }
    double glow() const { return lfo.glow(); }                      // 0..1, how bright the bulb looks
    double cell (int i) const { return lfo.cell (i); }              // ohms
    void hold (double ohms) { held = ohms; lfo.held = ohms; for (int i = 0; i < 4; ++i) r0[i] = r1[i] = ohms; }      // for the test: the cells still
    double volts (int stage, const char* n) { return (stage == 0 ? pre.c : lfo.c).nodeVoltage (n); }
    double lampVolts() { return 24.0 - lfo.c.nodeVoltage ("d"); }
    double kelvin() const { return lfo.T; }

private:
    static constexpr double kIs = 1e-14, kBf = 250.0, kBr = 4.0, kFirst = 1.09, kBias = 1.0 + 4.7 / 32.0;
    struct Pre
    {
        CircuitStage c; CircuitStage::Rest r; int out = 0; double quiet = 0;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", 15.0); k.setInput ("in", 32e3); k.addResistor ("in", "0", 47e3); k.addCapacitor ("in", "b1", 1e-6);
            k.addResistor ("b1", "n", 1.2e6); k.addCapacitor ("n", "0", 1e-6); k.addResistor ("n", "0", 6.8e3); k.addResistor ("v", "vd", 100e3); k.addCapacitor ("vd", "0", 1e-6); k.addResistor ("vd", "c1", 1.2e6);
            k.addNPN ("b1", "c1", "j", kIs, kBf, kBr); k.addNPN ("c1", "c2", "n", kIs, kBf, kBr); k.addResistor ("v", "c2", 47e3); k.addCapacitor ("c2", "0", 330e-12); k.addNPN ("c2", "c3", "e3", kIs, kBf, kBr);
            k.addResistor ("v", "c3", 4.7e3); k.addResistor ("e3", "j", 3.3e3); k.addResistor ("j", "0", 1.2e3); out = k.node ("e3");
            c.finalise (fs); c.settle (fs, 12.0); r = c.rest(); quiet = c.process (0.0, out); c.toRest (r);
        }
    };
    // from one emitter to the next: the cell and the capacitor between -k e and e, then the follower they feed
    struct Phase
    {
        double g = 0, k = 1, share = 1, vs = 0, is = 0, ve = 0;
        void size (double cap, double gain, double fs) { const double c = cap * 1e-6 / (cap + 1e-6); g = 1.0 / (2.0 * fs * c); share = c / cap; k = gain; }      // the 1u is in the same loop
        void rest() { vs = is = ve = 0; }
        double process (double e, double cell)
        {
            const double low = e - 7.4, over = -k * e - low, c = low + 0.5 * (over + std::sqrt (over * over + 0.04));      // the transistor closes: the collector meets the emitter
            const double r = cell + 4.7e3, was = is; is = (e - c - vs - g * was) / (r + g); vs += g * (is + was);      // is: current round the loop, vs: across both capacitors
            const double b = c + share * vs;
            ve = std::max (-3.6, 0.988 * b - 0.0517 * std::log (std::max (0.004, 1.0 + ve / 4.1e3 / 0.77e-3))); return ve;
        }
    };
    struct Lamp
    {
        CircuitStage c; CircuitStage::Rest r; int s1 = 0, s2 = 0, up = 0, down = 0, trim = 0, bulb = 0, node = 0, cap = 0, cap2 = 0; double T = 1000, n[4] {}, dt = 0, held = 0, was[3] { -1, -1, -1 };
        static constexpr double kHot = 2400.0, kWatts = 0.30, kHeat = 6e-6;
        static double ohms (double t) { return 480.0 * std::pow (t / kHot, 1.2); }
        static double light (double t) { return std::exp (-24800.0 * (1.0 / t - 1.0 / kHot)); }
        void build (double fs)
        {
            dt = 1.0 / fs; c = CircuitStage(); auto& k = c; k.addRail ("v", 24.0);
            k.addResistor ("v", "m", 3.3e3); k.addResistor ("m", "0", 4.7e3); k.addResistor ("m", "b", 2.2e6); k.addNPN ("b", "v", "f", kIs, kBf, kBr); k.addNPN ("f", "v", "e", kIs, kBf, kBr); k.addResistor ("e", "0", 4.7e3);
            cap = k.addCapacitor ("b", "p", 1e-6); k.addCapacitor ("p", "q", 1e-6); k.addCapacitor ("q", "0", 1e-6); k.addDiodePair ("p", "q", 4e-9, 1.9);
            k.addResistor ("p", "e", 220e3); k.addResistor ("q", "e", 220e3); s1 = k.addResistor ("p", "e", 100e3); s2 = k.addResistor ("q", "e", 100e3);
            cap2 = k.addCapacitor ("e", "i", 10e-6); up = k.addResistor ("i", "w", 25e3); down = k.addResistor ("w", "0", 25e3); k.addCapacitor ("w", "x", 10e-6); k.addResistor ("x", "g", 4.7e3);
            k.addResistor ("g", "0", 47e3); k.addResistor ("g", "d", 100e3); k.addNPN ("g", "d", "s", kIs, kBf, kBr); trim = k.addResistor ("s", "0", 400.0); bulb = k.addResistor ("v", "d", 200.0); node = k.node ("d");
            c.finalise (fs);
        }
        void set (const Params& p, bool force = false)
        {
            const double v[3] { p.speed, p.intensity, p.lamp }; if (! force && v[0] == was[0] && v[1] == was[1] && v[2] == was[2]) return;
            std::copy (v, v + 3, was); const double turn = 250e3 * (std::pow (60.0, 1.0 - p.speed) - 1.0) / 59.0 + 4.7e3; c.setResistance (s1, turn); c.setResistance (s2, turn); const double pace = 0.6 * std::pow (2.0 / 0.6, p.speed); for (int i = 0; i < 3; ++i) c.setCapacitance (cap + i, 1e-6 / pace); for (int i : { cap2, cap2 + 1 }) c.setCapacitance (i, 10e-6 / std::min (1.0, pace));
            c.setResistance (up, 50e3 * (1.0 - p.intensity) + 20.0); c.setResistance (down, 50e3 * p.intensity + 20.0); c.setResistance (trim, 150.0 + 500.0 * (1.0 - p.lamp) * (1.0 - p.lamp)); if (force) c.rebuild();
        }
        // switched on some seconds ago
        void rest() { c.reset(); T = 1200; for (auto& q : n) q = 0.05; for (int i = 0; i < (int) (6.0 / dt); ++i) step(); }
        void step()
        {
            const double R = ohms (T); c.setResistance (bulb, R); c.rebuild(); const double v = 24.0 - c.process (0.0, node);
            T = std::clamp (T + dt / kHeat * (v * v / R - kWatts * std::pow (T / kHot, 4.0)), 300.0, 3200.0);
            const double L = light (T); const double sees[4] { 0.55, 1.0, 0.9, 1.1 };
            // n = 1 under the full bulb; the carriers meet: dn/dt = (L - n^1.4) / 12 ms. Implicit, it can not overshoot
            for (int i = 0; i < 4; ++i) n[i] = (n[i] + dt / 0.012 * sees[i] * L) / (1.0 + dt / 0.012 * std::pow (std::max (n[i], 1e-6), 0.4));
        }
        double cell (int i) const { return held > 0 ? held : 1.0 / (n[i] / 4000.0 + 1.0 / 4e6); }
        double glow() const { return std::clamp ((T - 1150.0) / 850.0, 0.0, 1.0); }
    };
    Pre pre; Phase st[4]; Lamp lfo; Params want, now; double rate = 48000, slow = 0, dcD = 0, dcW = 0, mix = 0, cross = 0.001, held = 0, r0[4] {}, r1[4] {}; int every = 0, phase = 0;
};
} // namespace decade
