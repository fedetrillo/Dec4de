// BucketReverb.h - an analogue reverb on one bucket-brigade chip with six outputs (MN3011, clocked by an MN3101), after the application circuit
// of its data sheet as Chuck D. Bones drew it in 2022 ("BBD Reverb", rev. 0.3).
//
//   in      a follower, which is also the straight sound; then 47k, 56k, 33k with 2n7, 2n7, 220p round an op-amp: a low-pass of three poles, 3 kHz
//   chip    3328 buckets in a row, two for each sample of the clock. The sound can be heard after 396, 662, 1194, 1726, 2790 and all of them:
//           the first walls of a room. With the clock at 15 kHz that is 13 to 109 ms
//   out     the six together, the early ones louder (100k, 110k, 120k, 130k, 150k, 160k), and two more of those low-passes
//   DECAY   the last output goes back in: 10k + 4n7, 47n, the pot (250k), 10n, 120k. Turned over, and never quite as loud as it came out
//   DELAY   the resistor of the clock, 10k to 110k, with 130p
//   REVERB  a 50k pot between the straight sound and the reverb: at the end there is only reverb
//   drift   a slow peak detector (attack 0.1 s, release 2 s) leans on the clock's threshold: play hard and the room stretches some 2 %
// The resistors and capacitors are one network, solved exactly; the chip samples when its clock says, between our samples too, and holds until the next.
//
// Added, all at rest in the middle or at 0: SIZE (the 130p, which its author meant to enlarge), TONE (the capacitors of the three low-passes),
// how much DRIFT, how much HISS, and a wait before the chip.
// From the data sheets: the outputs, 0.4 % of distortion at 0.78 V and 2.5 % at 1 V, -3 dB at 10 kHz with a clock of 40 kHz, 0.4 mV of noise; the table
// of the clock, which fits 4.4 (R + 4k3) C. Not there: that 9 V in place of 15 leave 9/15 of the headroom, the 3k of the outputs, that each holds for a
// whole clock, that the noise grows along the row, and where the clock's threshold is (0.42 of its supply).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace decade
{
// the chip: volts in, six outputs in volts, each averaged over our sample
class BucketRow
{
public:
    static constexpr int kTaps = 6, kCells = 1664;                 // a sample takes two buckets
    static constexpr int stages (int tap) { static constexpr int n[kTaps] { 396, 662, 1194, 1726, 2790, 3328 }; return n[tap]; }
    void prepare (double rate, std::uint32_t s) { fs = rate; seed0 = s; reset(); }
    void reset() { cell.fill (0.0); held.fill (0.0); out.fill (0.0); at = 0; ph = last = 0.0; seed = seed0; }
    void clock (double hz) { step = hz / fs; }
    void hiss (double times) { noisy = times * kNoise; }
    const std::array<double, kTaps>& process (double x)
    {
        const double was = ph; ph += step; const int n = (int) ph; ph -= n;
        if (n == 0) { out = held; last = x; return out; }
        out.fill (0.0); double from = 0.0;
        for (int k = 0; k < n; ++k)
        {
            const double t = std::clamp (((double) (k + 1) - was) / step, 0.0, 1.0);
            for (int i = 0; i < kTaps; ++i) out[(size_t) i] += (t - from) * held[(size_t) i];
            from = t; cell[(size_t) at] = shape (last + (x - last) * t);
            for (int i = 0; i < kTaps; ++i)
            {   // what each bucket leaves behind: a little treble at every step
                const int d = stages (i) / 2; const double a = kLeft * stages (i);
                held[(size_t) i] = (1.0 - a) * back (d - 1) + 0.5 * a * (back (d - 2) + back (d)) + noisy * std::sqrt (stages (i) / 3328.0) * noise();
            }
            if (++at == kSize) at = 0;
        }
        for (int i = 0; i < kTaps; ++i) out[(size_t) i] += (1.0 - from) * held[(size_t) i];
        last = x; return out;
    }
    static double shape (double x)
    {
        const double r = std::abs (x) / kRoom, r2 = r * r, r4 = r2 * r2;
        return x / std::sqrt (std::sqrt (std::sqrt (1.0 + r4 * r4)));       // clean until close to the ceiling
    }
    static constexpr double kRoom = 0.90, kNoise = 0.0008, kLeft = 5.0e-5;  // V, V in each sample, of a sample in each bucket
private:
    static constexpr int kSize = kCells + 1;
    double back (int d) const { int i = at - d; if (i < 0) i += kSize; return cell[(size_t) i]; }      // d clocks ago
    double noise() { double s = 0; for (int i = 0; i < 3; ++i) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; s += (double) seed * (2.0 / 4294967296.0) - 1.0; } return s; }      // rms 1
    std::array<double, kSize> cell {}; std::array<double, kTaps> held {}, out {}; int at = 0; double fs = 96000, step = 0.3, ph = 0, last = 0, noisy = kNoise; std::uint32_t seed = 1, seed0 = 1;
};

class BucketReverb
{
public:
    struct Params { double reverb = 0.5, decay = 0.5, delay = 0.75, dry = 1.0, size = 0.5, tone = 0.5, drift = 0.5, hiss = 0.5, wait = 0.0; };      // 0..1; wait in seconds
    static constexpr int kTaps = BucketRow::kTaps;
    static double clockAt (double delay, double size) { return 1.0 / (4.4 * (14.3e3 + 100e3 * delay) * kTiming * std::pow (2.0, 2.0 * size - 1.0)); }
    static double secondsAt (int tap, double hz) { return 0.5 * BucketRow::stages (tap) / hz; }

    // a second unit: its parts are not quite the same
    void twin() { slower = 1.062; seed = 40503u; }
    void prepare (double rate)
    {
        fs = rate; row.prepare (fs, seed); early.assign ((size_t) (0.21 * fs) + 8, 0.0f); soft = 1.0 - std::exp (-kEvery / (0.02 * fs)); slide = 1.0 - std::exp (-kEvery / (0.12 * fs)); fall = std::exp (-1.0 / (0.06 * fs)); reset();
    }
    void reset()
    {
        p = want; j.fill (0.0); tap.fill (0.0); heard.fill (0.0); row.reset(); std::fill (early.begin(), early.end(), 0.0f); head = 0; tick = 0; edge = push = 0.0; waited = want.wait * fs; tune (true);
    }
    void set (const Params& n) { want = n; }

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (++tick >= kEvery) { tick = 0; tune (false); }
        early[(size_t) head] = (float) x; double r = (double) head - waited; if (r < 0) r += (double) early.size();
        const int a = (int) r, size = (int) early.size(); const double f = r - a, u = early[(size_t) a] + f * (early[(size_t) ((a + 1) % size)] - early[(size_t) a]);
        const double go = waited < 1.0 ? x : u; if (++head == size) head = 0;
        // the peak detector: 47n and 22k in, 470k back, a diode and 10k into 10u, which empties through 470k and, by way of the clock, 330k
        edge += (go - edge) / (fs * 22e3 * 47e-9); const double top = 470.0 / 22.0 * (edge - go);
        push += top > push ? (2.9 - push) / (fs * 0.1) : -(push / 470e3 + (push + 1.0) / 330e3) / (fs * 10e-6); push = std::clamp (push, 0.0, 2.9);

        double sum = 0.0; for (int i = 0; i < kTaps; ++i) sum += tap[(size_t) i] / (kMix[i] * kSum);
        const std::array<double, kSources> in { go, tap[5], sum, p.dry * x }; std::array<double, kCaps> v; std::array<double, kOuts> o;
        for (int i = 0; i < kCaps + kOuts; ++i) { double s = 0; for (int k = 0; k < kSources; ++k) s += T[i][k] * in[(size_t) k]; for (int k = 0; k < kCaps; ++k) s += T[i][kSources + k] * j[(size_t) k]; if (i < kCaps) v[(size_t) i] = s; else o[(size_t) (i - kCaps)] = s; }
        for (int i = 0; i < kCaps; ++i) j[(size_t) i] = 2.0 * capG[(size_t) i] * v[(size_t) i] - j[(size_t) i];
        tap = row.process (std::clamp (o[0], -3.8, 3.8));
        for (int i = 0; i < kTaps; ++i) heard[(size_t) i] = std::max (std::abs (tap[(size_t) i]), heard[(size_t) i] * fall);
        return std::clamp (o[1], -3.8, 3.8);
    }
    double level (int t) const { return heard[(size_t) t]; }        // volts at each output of the chip: for the picture
    double clockNow() const { return hz; }

private:
    enum { a_, B_, i1, IN, k_, t_, w_, f_, n_, i2, c_, d_, e_, i3, g_, h_, z_, kNodes };
    static constexpr int kSources = 4, kCaps = 12, kOuts = 2, kAll = kNodes + 3, kEvery = 32;
    static constexpr double kTiming = 130e-12, kMix[kTaps] { 100e3, 110e3, 120e3, 130e3, 150e3, 160e3 };
    static constexpr double kSum = 1 / 100e3 + 1 / 110e3 + 1 / 120e3 + 1 / 130e3 + 1 / 150e3 + 1 / 160e3;
    struct Cap { int a, b; double farads; };
    // how long the clock takes, when the detector pushes its threshold (330k against 47k; both gates on 8.4 V)
    static double period (double pushed) { const double v = (0.42 * 8.4 * 377.0 - (4.5 + pushed) * 47.0) / (330.0 * 8.4); return std::log ((1.0 + v) / v) + std::log ((2.0 - v) / (1.0 - v)); }
    void tune (bool jump)
    {
        const double c = jump ? 1.0 : soft, s = jump ? 1.0 : slide; bool moved = jump; auto go = [&] (double& a, double to) { if (std::abs (to - a) < 1.0e-6) { a = to; return; } a += c * (to - a); moved = true; };
        go (p.reverb, want.reverb); go (p.decay, want.decay); go (p.tone, want.tone);
        p.dry += c * (want.dry - p.dry); p.hiss += c * (want.hiss - p.hiss); p.drift += c * (want.drift - p.drift); p.delay += s * (want.delay - p.delay); p.size += s * (want.size - p.size); waited += s * (want.wait * fs - waited);
        static const double rest = period (0.0); hz = clockAt (p.delay, p.size) / (slower * (1.0 + 4.0 * p.drift * p.drift * (period (push) / rest - 1.0)));
        row.clock (hz); row.hiss (4.0 * p.hiss * p.hiss); if (moved) solve();
    }
    void solve()
    {
        static constexpr int kCols = kAll + kSources + kCaps; std::array<std::array<double, kCols>, kAll> m {};
        const double cut = std::pow (2.6, 1.0 - 2.0 * p.tone);
        const std::array<Cap, kCaps> cc { { { a_, -1, 2.7e-9 * cut }, { B_, -1, 2.7e-9 * cut }, { i1, IN, 220e-12 * cut }, { k_, -1, 4.7e-9 }, { k_, t_, 47e-9 }, { w_, f_, 10e-9 },
                                            { n_, -1, 2.2e-9 * cut }, { i2, c_, 220e-12 * cut }, { d_, -1, 2.7e-9 * cut }, { e_, -1, 2.7e-9 * cut }, { i3, g_, 220e-12 * cut }, { g_, h_, 1e-6 } } };
        auto con = [&] (int a, int b, double gg) { if (a >= 0) m[(size_t) a][(size_t) a] += gg; if (b >= 0) m[(size_t) b][(size_t) b] += gg; if (a >= 0 && b >= 0) { m[(size_t) a][(size_t) b] -= gg; m[(size_t) b][(size_t) a] -= gg; } };
        auto res = [&] (int a, int b, double ohms) { con (a, b, 1.0 / ohms); };
        auto src = [&] (int k, int a, double ohms) { m[(size_t) a][(size_t) a] += 1.0 / ohms; m[(size_t) a][(size_t) (kAll + k)] += 1.0 / ohms; };
        src (0, a_, 47e3); res (a_, B_, 56e3); res (B_, i1, 33e3); res (B_, IN, 47e3 + 56e3);      // the gain trimmer where the chip gives back what it was given
        src (1, k_, 13e3); res (t_, w_, 250e3 * (1.0 - p.decay) + 1.0); res (w_, -1, 250e3 * p.decay + 1.0); res (f_, B_, 120e3);
        src (2, n_, 1.0 / kSum); res (n_, i2, 33e3); res (n_, c_, 100e3);
        res (c_, d_, 47e3); res (d_, e_, 56e3); res (e_, i3, 33e3); res (e_, g_, 100e3);
        res (h_, z_, 50e3 * (1.0 - p.reverb) + 1.0); src (3, z_, 50e3 * p.reverb + 1.0);
        for (int k = 0; k < kCaps; ++k)
        {
            const auto& q = cc[(size_t) k]; const double gg = capG[(size_t) k] = 2.0 * fs * q.farads; con (q.a, q.b, gg);
            m[(size_t) q.a][(size_t) (kAll + kSources + k)] += 1.0; if (q.b >= 0) m[(size_t) q.b][(size_t) (kAll + kSources + k)] -= 1.0;
        }
        const int amps[3][2] { { i1, IN }, { i2, c_ }, { i3, g_ } };
        for (int k = 0; k < 3; ++k) { m[(size_t) amps[k][1]][(size_t) (kNodes + k)] = 1.0; m[(size_t) (kNodes + k)][(size_t) amps[k][0]] = 1.0; }       // its input stays at the middle, its output gives whatever that takes
        for (int c = 0; c < kAll; ++c)
        {
            int best = c; for (int r = c + 1; r < kAll; ++r) if (std::abs (m[(size_t) r][(size_t) c]) > std::abs (m[(size_t) best][(size_t) c])) best = r;
            std::swap (m[(size_t) c], m[(size_t) best]); const double d = 1.0 / m[(size_t) c][(size_t) c]; for (int k = c; k < kCols; ++k) m[(size_t) c][(size_t) k] *= d;
            for (int r = 0; r < kAll; ++r) if (r != c) if (const double q = m[(size_t) r][(size_t) c]; q != 0.0) for (int k = c; k < kCols; ++k) m[(size_t) r][(size_t) k] -= q * m[(size_t) c][(size_t) k];
        }
        auto volt = [&] (int node, int k) { return node < 0 ? 0.0 : m[(size_t) node][(size_t) (kAll + k)]; };
        const int outs[kOuts] { IN, z_ };
        for (int k = 0; k < kSources + kCaps; ++k)
        {
            for (int i = 0; i < kCaps; ++i) T[i][k] = volt (cc[(size_t) i].a, k) - volt (cc[(size_t) i].b, k);
            for (int i = 0; i < kOuts; ++i) T[kCaps + i][k] = volt (outs[i], k);
        }
    }
    double T[kCaps + kOuts][kSources + kCaps] {}; std::array<double, kCaps> capG {}, j {}; std::array<double, kTaps> tap {}, heard {};
    BucketRow row; Params p, want; std::vector<float> early; int head = 0, tick = 0;
    double fs = 96000, soft = 1, slide = 1, fall = 0, waited = 0, edge = 0, push = 0, hz = 20000, slower = 1.0; std::uint32_t seed = 2463534242u;
};
} // namespace decade
