// SixPhaser.h - the mains phaser of 1971 with three coloured keys: six phase stages, three notches, and a sweep that takes its time to change speed.
//
//   in     0.33u, 10k and 33k to ground, a PNP follower (2N3638A) with 10k to +15 V
//   phase  six times: 100k and 100k round the minus side of half a 1458, 10n into the plus side and from there 100k // a FET to ground
//   out    guitar and shifted by 4.7k each, so the notches go all the way down; a FET that switches, 10k to ground
//   speed  a voltage on 220u: 1M to +15 V, 220k to -15 V, 10k to ground, and the keys: MEDIUM 100k to +15 V, FAST 4.7k. The 220u is why the
//          speed glides, two seconds or so; a PNP follower with 4.7k to +15 V hands it on, and its own 0.6 V are most of what SLOW runs on
//   sweep  that voltage into an integrator (150k, 0.33u) turned round by two FETs, and a Schmitt trigger (10k, 33k): a triangle of 4.1 V each way
//   gates  the triangle by its trimmer and the bias by its own, 33k each, into 4.7u: the fast sweep is rounder and three times shallower
//
// A FET is a resistor only for small sounds: see FootPhaser.h, solved the same way. tests/test_sixphaser.cpp has the audio path whole beside it.
// VARIABLE SPEED is on the last of these boxes and not in the drawing: here a third resistor beside the keys', from none at 0 to 4.7k at 10.
// Chosen: the FETs, "selected" in the drawing (2 V to close, 2 mA), the gain of the transistors (150), op-amps that stop at 13.5 V, both
// trimmers. Left out: that the input loads the guitar with 33k, that the follower gives way by 1 %, noise, the offset trimmer.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class SixPhaser
{
public:
    struct Params { double speed = 0.0, depth = 0.5, bias = 0.5; bool medium = false, fast = false; };      // 0..1

    void prepare (double sampleRate)
    {
        fs = sampleRate; gc = 2.0 * fs * 10e-9; gi = 1.0 / (1.0 / (2.0 * fs * 0.33e-6) + 33e3); reset();
    }
    // at rest: the speed where the keys want it, the sweep in its middle
    void reset()
    {
        now = want; tune(); base = 0.0; for (int i = 0; i < 60; ++i) base += 0.5 * ((push + current (base)) / pull - base);
        tri = 0.0; up = true; gate = rest; ci = 0.0; for (auto& m : mem) m = 0.0;
    }
    // every 32 samples or so: the pots glide, the keys do not need to
    void set (const Params& p)
    {
        want = p; if (fs <= 0) return;
        const auto glide = [] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); return true; };
        const bool s = glide (now.speed, p.speed), d = glide (now.depth, p.depth), b = glide (now.bias, p.bias), k = now.medium != p.medium || now.fast != p.fast;
        now.medium = p.medium; now.fast = p.fast; if (s || d || b || k) tune();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        sweep();
        const double i = gi * (x - ci); ci += 2.0 * i / (2.0 * fs * 0.33e-6); const double e = 33e3 * i;
        double v = e; const double over = held > 0 ? 0.0 : gate + kClose;
        for (int n = 0; n < 6; ++n) v = std::clamp (2.0 * plus (v, n, over) - v, -kRail, kRail);
        return 0.5 * (e + v) * 10.0 / (10.0 + 2.35 + 0.5);      // the 0.5k is the FET that switches
    }
    double corner() const { return 1.0 / (2.0 * 3.14159265358979 * 10e-9 * ohms()); }      // Hz: the middle notch; the others are 3.73 times below and above
    double ohms() const { return 1.0 / (1e-5 + kBeta * std::max (gate + kClose, 0.0)); }  // what a small sound sees
    double volts() const { return emitter (base); }                                        // what sets the speed
    static double hz (double volts) { return volts / (4.0 * 300e3 * 0.33e-6 * kTurn); }
    void hold (double o) { held = o; }                                                     // for the test: resistors for FETs

private:
    static constexpr double kClose = 2.0, kBeta = 2.0 * 2e-3 / (kClose * kClose), kRail = 13.5, kTurn = kRail * 10.0 / 33.0;
    static double emitter (double b) { double e = b + 0.65; for (int i = 0; i < 2; ++i) e = b + 0.65 + 0.026 * std::log (std::max (15.0 - e, 0.1) / 4.7); return e; }
    static double current (double b) { return (15.0 - emitter (b)) / 4.7e3 / 150.0; }      // out of the base of the follower, into the 220u
    void tune()
    {
        // the pot goes evenly in speed as one hears it, each step a ratio: the resistor that takes
        const double g = now.speed <= 0 ? 0.0 : (std::pow (1.0 + kMost / kLeast, now.speed) - 1.0) * kLeast, keys = g + (now.medium ? 1.0 / 100e3 : 0.0) + (now.fast ? 1.0 / 4.7e3 : 0.0);
        pull = 1.0 / 1e6 + 1.0 / 220e3 + 1.0 / 10e3 + keys; push = 15.0 * (1.0 / 1e6 + keys - 1.0 / 220e3);
        // the trimmers, over the part of their way that is of use, as seen from the 4.7u
        const double a = 0.2 * std::pow (now.depth, 1.5), centre = 0.13 + 0.5 * (now.bias - 0.5); part = a;
        const double ra = 33e3 + 10e3 * a * (1.0 - a); double b = 0.5, rb = 38e3;
        for (int i = 0; i < 8; ++i) { b = std::clamp ((kClose - centre) * (ra + rb) / ra / 7.5, 0.0, 1.0); rb = 33e3 + 10e3 * b * (2.0 - b) / 2.0; }
        share = rb / (ra + rb); rest = -7.5 * b * ra / (ra + rb); lag = (ra + rb) / (ra * rb) / 4.7e-6 / fs;
    }
    void sweep()
    {
        base += (push + current (base) - pull * base) / (220e-6 * fs);
        tri += (up ? 1.0 : -1.0) * emitter (base) / (300e3 * 0.33e-6 * fs); if (up ? tri >= kTurn : tri <= -kTurn) up = ! up;
        gate += lag * (rest + share * part * tri - gate);
    }
    // the plus side of a phase stage: 10n from the stage before, 100k and the FET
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
    static constexpr double kMost = 1.0 / 4.7e3, kLeast = 4e-6;      // the pot's resistor at 10, and how finely it starts
    Params want, now; double fs = 0, gc = 0, gi = 0, ci = 0, mem[6] {}, base = 0, push = 0, pull = 1, tri = 0, gate = 0, rest = 0, share = 0, part = 0, lag = 0, held = 0; bool up = true;
};
} // namespace decade
