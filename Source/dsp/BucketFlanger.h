// BucketFlanger.h - the big steel flanger of 1978 with a filter that stands still: Electro-Harmonix Deluxe Electric Mistress, from its drawing.
//
//   in      27n, 390k into a 741 that turns the guitar over (390k) and adds twice what comes back from COLOR
//   lift    33n, 100k -> 4558 (100k // 56p) with 240k + 300p from its output to its plus side: 7.7 dB more treble, from 1.5 kHz up
//   delay   SAD1024A, its two halves side by side on opposite clocks: 256 clocks long, whatever the clock
//   out     straight (0.1u, 160k) and delayed (160k) into the other 4558: 100k // 180p // (68k + 1n), which takes the 7.7 dB back off
//   COLOR   from that output by 68k // 33n and a 100k trimmer over the 10k pot, to the plus side of the 741: the peaks of the comb feed
//           themselves, the notches do not
//   sweep   two parts of a 324: a triangle, 16.5u by 3k9 + RATE 1M. A third of it goes to another part, which makes the piece of it above
//           1.67 V up to 5.5 times bigger (RANGE 100k // 0.22u, over 22k), then 33k, 1u
//   clock   those volts say how far 47p is charged by a 2N5087 before a 311 empties it, and a 4013 halves that: delay follows the volts
//   MATRIX  the switch takes the triangle away and puts 1.67 V in its place: RANGE is then the delay, by hand
//
// Everything is solved together at each sample, the loop round COLOR too; tests/test_bucketflanger.cpp has the audio path whole beside it.
// Trimmers: clock, 35 kHz at the far end of the widest sweep, as those who service them do; feedback, just short of a howl at COLOR 10;
// gain and balance, the deepest notches. Chosen: 14.5 V after the 27R, 0.8 V left in the 47p, 8p of wiring, 0.25 us for the 311, where the
// chip clips (1.6 V) and that it loses what holding each bucket loses. Left out: noise and what is left of the clock.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace decade
{
class BucketFlanger
{
public:
    struct Params { double rate = 0.4, range = 0.7, color = 0.5; bool matrix = false; };      // 0..1

    static constexpr double kTrim = 12.5e3;                                                  // the feedback trimmer; it howls at 10k

    void prepare (double sampleRate)
    {
        fs = sampleRate; int n = 1; while (n < (int) (0.0085 * fs) + 16) n <<= 1; line.assign ((size_t) n, 0.0); clocks.assign ((size_t) n, 1.0); mask = n - 1;
        const double t1 = 390e3 * 27e-9, t2 = 100e3 * 33e-9, t5 = 100e3 * 56e-12, ta = 100e3 * 300e-12, tb = 340e3 * 300e-12, t8 = 68e3 * 1e-9, t9 = 100e3 * 180e-12, t18 = 160e3 * 0.1e-6, t3 = 68e3 * 33e-9, total = 10e3 + kTrim;
        in.set (fs, 0, t1, 0, 1, t1, 0); couple.set (fs, 0, t2, 0, 1, t2, 0); straight.set (fs, 0, t18, 0, 1, t18, 0);
        lift.set (fs, 1, tb, 0, 1, t5 + tb - 2 * ta, t5 * (tb - ta)); mix.set (fs, 1, t8, 0, 1, t8 + 100e3 * 1e-9 + t9, t9 * t8);
        loop.set (fs, 10e3, 10e3 * t3, 0, total + 68e3, total * t3, 0); slow = 1.0 - std::exp (-1.0 / (0.033 * fs)); reset();
    }
    void reset()
    {
        now = want; tri = 0.5 * (kLow + kHigh); up = true; amplified = 0.0; held = 0.0; for (auto* f : { &in, &couple, &straight, &lift, &mix, &loop }) f->reset();
        volts = target (true); tune(); std::fill (line.begin(), line.end(), 0.0); std::fill (clocks.begin(), clocks.end(), step); w = 0; const int back = (int) std::ceil (kStages / step); r = (unsigned) -back; inside = back * step; tick = 0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (fs <= 0) return; now.matrix = p.matrix;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); }; glide (now.rate, p.rate); glide (now.range, p.range); glide (now.color, p.color);
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        sweep();
        // ---- the chip: what went in 256 clocks ago
        ++w; clocks[w & mask] = step; inside += step; while (inside - clocks[(r + 1) & mask] >= kStages) inside -= clocks[++r & mask];
        const double t = (inside - kStages) / clocks[(r + 1) & mask], a = line[(r - 1) & mask], b = line[r & mask], c = line[(r + 1) & mask], d = line[(r + 2) & mask];
        const double s = b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); held = s + leak * (held - s);
        const double wet = depth * held;
        // ---- everything else at once: y with the loop open, and how much of itself comes back
        const auto round = [&] (double y, bool keep)
        {
            const double pot = now.color * loop.at (y), u = rail (pot + in.at (pot - x)), h = couple.at (u), v = rail (-lift.at (h)), out = rail (-0.625 * mix.at (straight.at (v) + wet));
            if (keep) { loop.keep (y); in.keep (pot - x); couple.keep (u); lift.keep (h); mix.keep (straight.at (v) + wet); straight.keep (v); line[w & mask] = chip (v); }
            return out;
        };
        const double back = 0.625 * mix.b0 * straight.b0 * lift.b0 * couple.b0 * (1.0 + in.b0) * now.color * loop.b0; const double y = rail (round (0.0, false) / (1.0 - back));
        return round (y, true);
    }
    double ms() const { return 1000.0 * kStages / (step * fs); }                              // the delay now
    double swing() const { return std::clamp (std::log (ms() / 0.49) / std::log (7.3 / 0.49), 0.0, 1.0); }      // where the sweep is: 0 shortest, 1 longest
    void hold (double millis) { frozen = millis; tick = 0; }                                 // for the test
    void setDepth (double g) { depth = g; }                                                   // for the test: the gain trimmer

private:
    // a filter of first or second order from its (n0 + n1 s + n2 s^2) / (d0 + d1 s + d2 s^2): at() says what it would give, keep() moves on
    struct Section
    {
        double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (double fs, double n0, double n1, double n2, double d0, double d1, double d2)
        {
            const double k = 2 * fs, q = k * k, g = 1.0 / (d0 + d1 * k + d2 * q);
            if (n2 == 0 && d2 == 0) { b0 = (n0 + n1 * k) * g; b1 = (n0 - n1 * k) * g; a1 = (d0 - d1 * k) * g; b2 = a2 = 0; }
            else { b0 = (n0 + n1 * k + n2 * q) * g; b1 = 2 * (n0 - n2 * q) * g; b2 = (n0 - n1 * k + n2 * q) * g; a1 = 2 * (d0 - d2 * q) * g; a2 = (d0 - d1 * k + d2 * q) * g; }
        }
        void reset() { z1 = z2 = 0; }
        double at (double x) const { return b0 * x + z1; }
        void keep (double x) { const double y = at (x); z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; }
    };
    static constexpr double kStages = 256.0, kHalf = 6.56, kRest = 1.67, kLow = 4.38, kHigh = 8.74, kEmpty = 0.8, kFar = 10.1;
    static double rail (double v) { return std::clamp (v, -5.0, 5.0); }
    static double chip (double v) { const double a = std::abs (v), k = 0.96, l = 0.64; if (a <= k) return v; const double y = k + l * std::tanh ((a - k) / l); return v > 0 ? y : -y; }
    double target (bool still)      // the volts that RANGE makes; its 0.22u rounds what it adds
    {
        const double r = 100e3 * now.range, v = now.matrix ? kRest : 27.0 / 74.0 * tri, more = r / 22e3 * (now.matrix ? kRest : v - kRest);
        amplified += (still ? 1.0 : 1.0 / (1.0 + fs * r * 0.22e-6)) * (more - amplified); return std::clamp (v + amplified, 0.02, 13.1);
    }
    void sweep()
    {
        tri += (up ? lean : -lean); if (tri >= kHigh) up = false; else if (tri <= kLow) up = true;
        volts += slow * (target (false) - volts); if ((++tick & 7) == 1) tune();
    }
    void tune()
    {
        lean = kHalf / ((3.9e3 + 1e6 * (std::pow (30.0, 1.0 - now.rate) - 1.0) / 29.0) * 16.5e-6 * fs);
        const double period = 0.25e-6 + (1.0 / 70e3 - 0.25e-6) * std::max (0.05, volts - kEmpty) / (kFar - kEmpty), clock = frozen > 0 ? 1000 * kStages / frozen : 0.5 / period;
        step = clock / fs; leak = std::exp (-2 * 3.14159265358979 * 0.45 * std::max (step, 0.1));
    }
    Params want, now; double fs = 0, slow = 0, tri = 0, amplified = 0, volts = 0, lean = 0, step = 1, leak = 0, inside = 0, held = 0, depth = 1.0, frozen = 0; bool up = true;
    Section in, couple, straight, lift, mix, loop; std::vector<double> line, clocks; unsigned w = 0, r = 0, mask = 0, tick = 0;
};
} // namespace decade
