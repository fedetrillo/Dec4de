// FootPhaser.h - the one-knob phaser of 1975 with a foot on its lid: six halves of 1458 and four 2SK34 on a 9 V battery.
//
//   in     220k, 50n, 220k to the 4.3 V of a zener; a follower that gains 1.21 (100k over 470k)
//   phase  four times: 100k and 100k round the minus side, 50n into the plus side and from there 100k // a FET to the 4.3 V. The fourth
//          has 2k2 over 1k inside its feedback, which makes it 3.2 times louder: with the first divider the shifted sound is 1.96 times the guitar
//   out    guitar by 22k, shifted by 100n and 33k, 47k and 100k to ground. That 33k is what makes the two about equal, so the notches are deep
//   sweep  a Schmitt trigger (33k, 220k) that charges and empties 10u by 27k + RATE 1M: a triangle of 0.9 V, of which a third gets to
//          the gates (10u, 1M, 470k) around the volts of the BIAS trimmer
//
// The two drawings do not agree. This is the older one, by hand. The one of 2003 has 22k and 1u at the output, which makes the shifted sound
// twice the guitar and fills the notches in, and 4.7u in the sweep, twice as fast.
// A FET here is a resistor only for small sounds: played hard, its current bends, and the notches with it. That is solved, by hand: the
// current of a square-law FET at both signs is beta/2 (over+^2 - (over - v)+^2). tests/test_footphaser.cpp has the audio path whole beside it.
// Chosen: the 2SK34 (1.1 V to close, 1.2 mA; the makers picked four alike), op-amps that stop 1 V short of the battery, the trimmer where
// the sweep is widest without resting. Left out: that switched on it loads the guitar with some 40k, noise, a flat battery.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class FootPhaser
{
public:
    struct Params { double rate = 0.4, bias = 0.5; };      // 0..1

    void prepare (double sampleRate)
    {
        fs = sampleRate; const double k = 2.0 * fs; gc = k * 50e-9; gi = 1.0 / (440e3 + 1.0 / gc); go = 1.0 / (33e3 + 1.0 / (k * 100e-9)); reset();
    }
    void reset()
    {
        now = want; tune(); tri = 0.0; high = true; c8 = -wiper; gate = wiper; ci = co = 0.0; for (auto& m : mem) m = 0.0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (fs <= 0) return;
        const auto glide = [] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); return true; };
        const bool r = glide (now.rate, p.rate), b = glide (now.bias, p.bias); if (r || b) tune();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        sweep();
        const double i = gi * (x - ci); ci += 2.0 * i / gc;      // the 50n of the input
        double v = rail (220e3 * i * (1.0 + 100.0 / 470.0));
        const double over = held > 0 ? 0.0 : gate + kClose;
        for (int n = 0; n < 4; ++n) { const double p = plus (v, n, over); v = 2.0 * p - v; if (n == 3) v = 3.2 * v + (v - p) * 0.022; v = rail (v); }
        // the output: the shifted sound by its capacitor, the guitar straight
        const double y = (x / 22e3 + go * (v - co)) / (1.0 / 22e3 + go + 1.0 / 47e3 + 1.0 / 100e3); co += go * (v - co - y) / (fs * 100e-9);
        return y;
    }
    double swing() const { return std::clamp (0.5 + tri / kSwing, 0.0, 1.0); }      // where the sweep is, 0..1: 1 is the notches high up
    void hold (double ohms) { held = ohms; }                                         // for the test: resistors for FETs
    double ohms() const { const double o = gate + kClose; return 1.0 / (1e-5 + kBeta * std::max (o, 0.0)); }      // what a small sound sees

private:
    static constexpr double kClose = 1.1, kBeta = 2.0 * 1.2e-3 / (1.1 * 1.1), kUp = 3.7, kDown = -3.3, kSwing = 0.913;      // all volts from the 4.3
    static double rail (double v) { return std::clamp (v, kDown, kUp); }
    void tune()
    {
        const double r = 27e3 * std::pow (1027.0 / 27.0, 1.0 - now.rate); lag = 1.0 / (fs * r * 10e-6);      // the pot is logarithmic
        const double was = wiper; wiper = -kClose + 0.175 + 0.5 * (now.bias - 0.5); c8 += was - wiper;      // the 10u would take fifteen seconds to follow the trimmer: here it has
    }
    void sweep()
    {
        const double t = 33.0 / 253.0 * (high ? kUp : kDown); if (high ? tri >= t : tri <= t) high = ! high;
        const double i = (tri - c8 - wiper) / 1.495e6, dt = 1.0 / fs; tri += lag * ((high ? kUp : kDown) - tri) - i * dt / 10e-6; c8 += i * dt / 10e-6; gate = wiper + 495e3 * i;
    }
    // the plus side of a phase stage: 50n from the stage before, 100k and the FET
    double plus (double e, int n, double over)
    {
        const double g = gc + 1e-5 + (held > 0 ? 1.0 / held : 0.0), j = gc * e + mem[n]; double v;
        if (held > 0) v = j / g;
        else
        {
            const double a = over > 0 ? over * over : 0.0, k = 0.5 * kBeta * a + g * over - j;
            if (k <= 0.0) v = (j - 0.5 * kBeta * a) / g; else v = over - 2.0 * k / (g + std::sqrt (g * g + 2.0 * kBeta * k));
        }
        const double c = gc * (e - v) + mem[n]; mem[n] = -(gc * (e - v) + c); return v;
    }
    Params want, now; double fs = 0, gc = 0, gi = 0, go = 0, ci = 0, co = 0, mem[4] {}, tri = 0, c8 = 0, gate = 0, wiper = 0, lag = 0, held = 0; bool high = true;
};
} // namespace decade
