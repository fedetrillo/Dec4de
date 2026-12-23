// WeatherPedal.h - volume, surf, tornado, wah and a siren in one treadle pedal, Japan, about 1970: eight 2SC828 and a 9 V battery.
//
//   noise    a transistor's emitter backwards from +9 through 100k; 0.03u; 47k, 1k and (220k from the next emitter to this base) 10k + 4k7,
//            4k7 // 10u; taken where the 10k meets the 4k7; 10u, its volume 50k, 10k
//   pedal    one wah for everything: 10u, 1k5 to the coil, 22k and 470, 470k / 100k and 10u behind the coil; 0.2u, the treadle 50k; 0.2u, a follower
//            (470k, 10k) and 0.03u back to the coil. The selector (four decks) picks what goes in, whether the coil is shorted, and where it is heard:
//              VOLUME   guitar by 20k, coil shorted, from the wiper      SURF     noise, coil shorted, from the wiper
//              WAH      guitar by 20k, from the top of the pot           TORNADO  noise by 22k more, from the wiper: it sweeps and swells at once
//            heard through 50k; with the noises the guitar goes straight to the output by its 20k
//   siren    1k; an emitter-coupled pair (100k / 47k, 1k // 10u, 470; 150) made to oscillate by 10u; 0.5u at the second emitter emptied by a
//            third transistor on 1k, whose base follows 10u: 470k from +9 while the button is held, 470k to ground. 10u, its volume 50k, 220k to the output
//
// Toe down is the top of the pot: loudest, and for the wah the LOW end, the other way round from most. Not on the drawing: the battery (9 V, from the
// maker's data), the coil (0.2 H, 100 ohms: the size that puts the sweep where a wah has it with 0.03u), how loud the backwards junction hisses
// (2.5 uV per root Hz), beta 200. Left out: the siren sounding while the pedal is bypassed.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "CircuitStage.h"

namespace decade
{
class WeatherPedal
{
public:
    enum Mode { volume = 0, surf, tornado, wah };
    struct Params { double pedal = 0.5, noise = 0.5, siren = 0.5; int mode = wah; bool wail = false; };      // 0..1; pedal 1 = toe down

    void prepare (double sampleRate)
    {
        rate = sampleRate; hiss.build (rate); horn.build (rate); for (int m = 0; m < 4; ++m) amp[m].build (rate, m);
        cross = 1.0 / (0.010 * rate); ready = true; reset();
    }
    void reset()
    {
        now = want; from = now.mode; mix = 1.0; hiss.rest(); horn.rest(); awake = want.wail; for (auto& a : amp) { a.move (now.pedal); a.level (now.noise); a.rest(); }
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! ready) return;
        if (p.mode != now.mode && mix >= 1.0) { from = now.mode; now.mode = p.mode; mix = 0.0; amp[now.mode].rest(); if (! noisy (from) && noisy (now.mode)) hiss.rest(); }
        const auto glide = [] (double& a, double b, double k) { a = std::abs (b - a) < 1e-4 ? b : a + k * (b - a); };
        glide (now.pedal, p.pedal, 0.25); glide (now.noise, p.noise, 0.25); glide (now.siren, p.siren, 0.25);
        for (int m : { now.mode, from }) { amp[m].move (now.pedal); amp[m].level (now.noise); }
        if (p.wail != horn.held) { if (! awake) { horn.rest(); awake = true; } horn.hold (p.wail); }
        if (awake) { if (! horn.held && horn.pitch < 0.40) awake = false; }
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const bool fading = mix < 1.0; const double n = noisy (now.mode) || (fading && noisy (from)) ? hiss.process() : 0.0;
        double y = hear (now.mode, x, n); if (fading) { y = mix * y + (1.0 - mix) * hear (from, x, n); mix = std::min (1.0, mix + cross); }
        if (awake) { const double s = now.siren; y += horn.process() * s / (kSiren + 50e3 * s * (1.0 - s)) * outOhms (now.mode); }
        return y;
    }
    double howling() const { return awake ? std::clamp ((horn.pitch - 0.6) / 1.8, 0.0, 1.0) : 0.0; }      // how far up the siren is
    double cap() const { return horn.u; }        // the siren's 0.5u, for the test
    double volts (int stage, const char* n) { return (stage == 0 ? hiss.c : amp[now.mode].c).nodeVoltage (n); }

private:
    static constexpr double kIs = 1e-14, kBf = 200.0, kBr = 4.0, kCb = 3.5e-12, kV = 9.0, kGuitar = 10e3, kIn = 20e3, kMix = 50e3, kSiren = 220e3, kLoad = 1e6;
    static bool noisy (int m) { return m == surf || m == tornado; }
    static double outOhms (int m) { return 1.0 / (1.0 / kMix + 1.0 / kSiren + 1.0 / kLoad + (noisy (m) ? 1.0 / (kGuitar + kIn) : 0.0)); }
    double hear (int m, double x, double n)
    {
        auto& a = amp[m]; const double r = outOhms (m);
        return noisy (m) ? r * (a.c.process (n * a.lev, a.nOut) / kMix + x / (kGuitar + kIn)) : r / kMix * a.c.process (x, a.nOut);
    }
    struct Hiss
    {
        CircuitStage c; CircuitStage::Rest r; int out = 0; double size = 0; std::uint32_t seed = 0x1970u;
        void build (double fs)
        {
            c = CircuitStage(); auto& k = c; k.addRail ("v", kV); k.setInput ("z", 3e3); k.addResistor ("z", "0", 100e3);
            k.addCapacitor ("z", "b1", 0.03e-6); k.addResistor ("v", "c1", 47e3); k.addResistor ("e1", "0", 1e3); k.addResistor ("b1", "e2", 220e3); k.addNPN ("b1", "c1", "e1", kIs, kBf, kBr); k.addCapacitor ("b1", "c1", kCb);
            k.addResistor ("e2", "0", 4.7e3); k.addCapacitor ("e2", "0", 10e-6); k.addResistor ("c2", "o", 4.7e3); k.addResistor ("o", "v", 10e3); k.addNPN ("c1", "c2", "e2", kIs, kBf, kBr); k.addCapacitor ("c1", "c2", kCb);
            k.addCapacitor ("o", "p", 10e-6); k.addResistor ("p", "0", 50e3); out = k.node ("p"); c.finalise (fs); c.settle (fs); r = c.rest(); size = 2.5e-6 * std::sqrt (0.5 * fs);
        }
        void rest() { c.toRest (r); }
        double process()      // twelve uniform numbers would be a bell; the sum of four is near enough
        {
            double g = 0; for (int i = 0; i < 4; ++i) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; g += (double) seed / 4294967296.0 - 0.5; }
            return c.process (g * std::sqrt (3.0) * size, out);
        }
    };
    // The pair flips in microseconds, where the solver of the others goes astray: here each of its two states is written out and the flip put between
    // the samples, its corner rounded (a two-point BLEP, hence the sample of delay). Against ngspice on the whole circuit: test_weatherpedal
    struct Horn
    {
        bool held = false, open = true; double pitch = 0, T = 0, u = 0, a = 0, e3 = 0, dc = 0, drain = 0, charge = 0, last = 0; int tick = 0;
        void build (double fs) { T = 1.0 / fs; charge = 1.0 - std::exp (-T / (1e3 * kC)); rest(); }
        void hold (bool h) { held = h; }
        void rest() { held = false; open = true; pitch = drain = last = 0; tick = 0; e3 = 1.49; a = 4.55; dc = 6.72; u = 5.2; }      // what ngspice finds before the button is pressed
        double process()
        {
            if (tick-- == 0) { tick = 15; slide (16.0 * T); }
            double left = T, jump = 0, at = 0;
            for (int guard = 0; left > 0 && guard < 4; ++guard)
            {
                double took = left;
                if (open)      // the first transistor conducts and holds the second one shut; the third empties 0.5u in a straight line
                {
                    const auto [s, c4, ic] = first(); const double foot = s - 470.0 * ic - 0.58, slope = drain / kC;
                    if (u - slope * left < foot) took = std::max (0.0, (u - foot) / std::max (slope, 1e-9));
                    if (took > left) took = left;
                    u -= slope * took; a += took * (s - c4) / 150.0 / 10e-6; e3 += took * (ic * 1.005 - e3 / 1e3) / 10e-6;
                    if (took < left) { left -= took; const double was = c4; open = false; jump += second() - was; at = left / T; continue; }
                }
                else           // the second one fills it again through the 1k, until its collector has pulled the first one's base up
                {
                    const double top = kV - 0.70 - 1e3 * drain, enough = e3 + 0.58 + a, full = (enough + 0.15 * kV) / 1.15 - 0.70, next = u + (top - u) * (left == T ? charge : 1.0 - std::exp (-left / (1e3 * kC)));
                    if (next > full && top > full) took = std::clamp (-1e3 * kC * std::log ((top - full) / std::max (top - u, 1e-6)), 0.0, left);
                    u = top - (top - u) * std::exp (-took / (1e3 * kC)); e3 -= took * e3 / (1e3 * 10e-6); { const double b = second() - a; a -= took * ((u + 0.70 - b) / 100e3 - b / 47e3) / 10e-6; }
                    if (took < left) { left -= took; const double was = second(); open = true; jump += first().c4 - was; at = left / T; continue; }
                }
                left -= took;
            }
            const double c4 = open ? first().c4 : second(), y = c4 - dc; dc += T * y / (50e3 * 10e-6);
            const double out = last + 0.5 * jump * at * at; last = y - 0.5 * jump * (1.0 - at) * (1.0 - at); return out;      // at: how long before this sample it flipped
        }
        static constexpr double kC = 0.5e-6;
        struct On { double s, c4, ic; };
        On first() const
        {
            const double b = e3 + 0.68, bias = b / 100e3 + b / 47e3;      // base current = what comes through 150 and 10u, and the divider; 200 times that in the 470
            const double g = 1.0 / 150.0, i0 = -(b + a) * g, s = (kV - 1e3 * (201.0 * i0 - 200.0 * bias)) / (1.0 + 1e3 * (201.0 * g + 200.0 / 100e3)), i = s * g + i0, ib = std::max (0.0, i + s / 100e3 - bias);
            return { s, s - 150.0 * i, kBf * ib };
        }
        double second() const { const double s = u + 0.70; return s - 0.15 * (kV - s); }
        void slide (double t)      // the button's 10u, and what the third transistor draws for it
        {
            for (int n = 0; n < 6; ++n) { const double v = 0.02585 * std::log (drain / kIs + 1.0), f = v + 1e3 * drain - pitch; drain = std::max (0.0, drain - f / (0.02585 / (drain + kIs) + 1e3)); }
            pitch += t * ((held ? kV - pitch : 0.0) / 470e3 - pitch / 470e3 - drain / kBf) / 10e-6;
        }
    };
    struct Amp
    {
        CircuitStage c; CircuitStage::Rest r; int up = 0, down = 0, nOut = 0, mode = 0; double was = -1.0, wasLevel = -1.0, lev = 1.0;
        void build (double fs, int m)
        {
            mode = m; c = CircuitStage(); auto& k = c; k.addRail ("v", kV); k.setInput ("in", kGuitar + kIn); k.addCapacitor ("in", "b", 10e-6); k.addResistor ("b", "x", 1.5e3);
            k.addResistor ("v", "c", 22e3); k.addResistor ("e", "0", 470.0); k.addNPN ("b", "c", "e", kIs, kBf, kBr); k.addCapacitor ("b", "c", kCb); k.addResistor ("c", "l", 470e3); k.addResistor ("l", "0", 100e3); k.addCapacitor ("l", "0", 10e-6);
            if (m == wah || m == tornado) { k.addResistor ("l", "l2", 100.0); k.addCoupledInductors ({ { "l2", "x" } }, { 0.2 }); } else k.addResistor ("l", "x", 0.1);
            k.addCapacitor ("c", "o", 0.2e-6); up = k.addResistor ("o", "w", 25e3); down = k.addResistor ("w", "0", 25e3);
            k.addCapacitor ("w", "b2", 0.2e-6); k.addResistor ("c", "b2", 470e3); k.addNPN ("b2", "v", "e2", kIs, kBf, kBr); k.addResistor ("e2", "0", 10e3); k.addCapacitor ("e2", "x", 0.03e-6);
            nOut = k.node (m == wah ? "o" : "w"); k.addResistor (m == wah ? "o" : "w", "0", kMix + (noisy (m) ? 27e3 : 180e3)); was = wasLevel = -1.0; c.finalise (fs); c.settle (fs, 20.0); r = c.rest();
        }
        void move (double p)      // the treadle does not reach the very end of the pot: it never shuts quite off
        {
            if (std::abs (p - was) < 1e-5) return;
            was = p; const double a = 0.015 + 0.985 * std::clamp (p, 0.0, 1.0); c.setResistance (up, 50e3 * (1.0 - a) + 20.0); c.setResistance (down, 50e3 * a); c.rebuild();
        }
        void level (double p)
        {
            if (! noisy (mode) || std::abs (p - wasLevel) < 1e-5) return;
            wasLevel = p; lev = p; c.setInputResistance (10e3 + (mode == tornado ? 22e3 : 0.0) + 50e3 * p * (1.0 - p)); c.rebuild();
        }
        void rest() { c.toRest (r); }
    };
    Hiss hiss; Horn horn; Amp amp[4]; Params want, now;
    double rate = 48000, mix = 1.0, cross = 0.001; int from = wah; bool awake = false, ready = false;
};
} // namespace decade
