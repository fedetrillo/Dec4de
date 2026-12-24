// TailReverb.h - a reverb out of two echo chips side by side (PT2399), after the Valve Wizard's one-knob circuit of 2013.
//
//   in      a follower. From there 10k into the mixer, which is the straight sound, always on; and a J112, 10k and 15n into the node A
//   A       10n to ground, then half of the short chip's op-amps as a low-pass (15k, 10k, 2n2): 2.8 kHz. That goes into the short chip and,
//           turned over (10k, 1u, 10k + 1n), into the long one
//   chips   44000 bits of memory and one bit at a time: a comparator says up or down, an integrator follows it. How long it takes is the
//           resistor of pin 6: 4k7 = 84 ms, 17k2 = 227 ms. A slower clock means coarser steps: the grain and the way it bends come from there
//   back    10k from each, 1u, another low-pass (3.4 kHz), 4k7 into the node O, where 47n leaves about 1 kHz. O goes back to A through
//           22k + 100n, and to MIX (10k log), the only knob, and from there into the mixer
//   tails   the footswitch opens the J112, slowly (1M, 10n): nothing more goes in, and what is inside rings out. It even rings a bit
//           longer, because the 10k + 15n no longer load A
// The whole linear part is one network, solved exactly; the chips are clocked bit by bit.
//
// Added, all at rest in the middle or at 0: SIZE (both pin 6 resistors), DECAY (the 22k), TONE (the 47n), WOBBLE (the long chip's clock, as
// in the three-chip modules) and a wait before the chips.
// Stronger than the drawing, because there its tail hardly shows under the straight sound: 33n instead of 15n into A (more body), the chips
// driven twice as hard, 13 dB more of them at the output, a MIX that does not load the loop (it would last less the more it is turned up), a quieter comparator, and a DECAY that is the original's 22k at 3 and goes on to 14k5,
// just short of ringing for ever.
// Not on the drawing: how fast the integrators may move and the noise of the comparator, set for what the Valve Wizard measured on real chips
// (1 % of distortion with 100 mV at 1 kHz at the shortest delay, headroom 3.5 Vpp up to about 1 kHz), and that a chip does not turn the sound over.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

namespace decade
{
// one chip: volts in, volts out, a bit at a time
class EchoChip
{
public:
    static constexpr int kBits = 44000;
    static double secondsAt (double ohms) { return 0.0297 + 0.01146e-3 * ohms; }      // Electric Druid's fit to the data sheet
    void prepare (double rate, std::uint32_t s) { fs = rate; seed0 = s; bits.assign ((size_t) kBits, 0); reset(); }
    void reset() { for (int i = 0; i < kBits; ++i) bits[(size_t) i] = (std::uint8_t) (i & 1); at = 0; ph = follow = out = last = 0.0; seed = seed0; }
    void clock (double seconds) { step = kBits / (seconds * fs); leak = std::exp (-seconds / (kBits * kTau)); up = kSupply * (1.0 - leak); }
    void quiet (double volts) { hiss = volts; }                                       // a comparator with less noise than the one we measured against
    double process (double x)
    {
        x = std::clamp (x, -kRoom, kRoom);
        const double was = ph; ph += step; const int n = (int) ph; ph -= n; double sum = 0.0, y = out; const double slope = (x - last) / step; const double go[2] { -up, up };
        for (int k = 0; k < n; ++k)
        {
            const double in = last + slope * ((double) (k + 1) - was);
            const bool heard = bits[(size_t) at] != 0, now = in + hiss * noise() > follow;
            follow = leak * follow + go[now]; bits[(size_t) at] = now; if (++at == kBits) at = 0;
            sum += y; y = leak * y + go[heard];
        }
        last = x; const double mean = n > 0 ? 0.5 * (sum / n + (sum - out + y) / n) : y; out = y; return mean;      // over the whole of our sample
    }
    static constexpr double kSupply = 2.5, kRoom = 1.75, kTau = 5.6e3 * 100e-9, kHiss = 0.006;      // V, V, s, V
private:
    double noise() { double s = 0; for (int i = 0; i < 2; ++i) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; s += (double) seed * (2.0 / 4294967296.0) - 1.0; } return s; }
    std::vector<std::uint8_t> bits; int at = 0; double fs = 96000, step = 1, up = 0.02, leak = 1, ph = 0, follow = 0, out = 0, last = 0, hiss = kHiss; std::uint32_t seed = 1, seed0 = 1;
};

class TailReverb
{
public:
    struct Params { double mix = 0.5, dry = 1.0, size = 0.5, decay = 0.5, tone = 0.5, wobble = 0.0, wait = 0.0; bool on = true; };      // 0..1; wait in seconds
    static constexpr double kShort = 4700.0, kLong = 17200.0;       // pin 6

    // a second unit: its parts are not quite the same
    void twin() { shortBy = 1.047; longBy = 0.965; seed = 40503u; wobbleAt = 0.37; }
    void prepare (double rate)
    {
        fs = rate; chip[0].prepare (fs, seed); chip[1].prepare (fs, seed * 7u + 11u); early.assign ((size_t) (0.21 * fs) + 8, 0.0f); edge = 1.0 / (1.0 + 2.0 * fs * 10e3 * 1e-9); soft = 1.0 - std::exp (-kEvery / (0.02 * fs));
        gate = 1.0 - std::exp (-kEvery / (0.004 * fs)); slide = 1.0 - std::exp (-kEvery / (0.12 * fs)); fall = std::exp (-1.0 / (0.06 * fs)); reset();
    }
    void reset()
    {
        p = want; open = want.on ? 0.0 : 1.0; j.fill (0.0); from.fill (0.0); for (auto& c : chip) c.reset();
        std::fill (early.begin(), early.end(), 0.0f); head = 0; tick = 0; turn = wobbleAt; heard = straight = 0.0; waited = want.wait * fs; tune (true);
    }
    void set (const Params& n) { want = n; }

    // guitar volts in, volts at the output jack; not turned over, though the circuit does
    double process (double x)
    {
        if (++tick >= kEvery) { tick = 0; tune (false); }
        early[(size_t) head] = (float) x; double r = (double) head - waited; if (r < 0) r += (double) early.size();
        const int a = (int) r, size = (int) early.size(); const double f = r - a, u = early[(size_t) a] + f * (early[(size_t) ((a + 1) % size)] - early[(size_t) a]);
        const double go = waited < 1.0 ? x : u; if (++head == size) head = 0;
        const std::array<double, kSources> in { kDrive * go, from[0], from[1] };
        std::array<double, kCaps> v; std::array<double, kOuts> o;
        for (int i = 0; i < kCaps; ++i) { double s = 0; for (int k = 0; k < kSources; ++k) s += T[i][k] * in[(size_t) k]; for (int k = 0; k < kCaps; ++k) s += T[i][kSources + k] * j[(size_t) k]; v[(size_t) i] = s; }
        for (int i = 0; i < kOuts; ++i) { double s = 0; for (int k = 0; k < kSources; ++k) s += T[kCaps + i][k] * in[(size_t) k]; for (int k = 0; k < kCaps; ++k) s += T[kCaps + i][kSources + k] * j[(size_t) k]; o[(size_t) i] = s; }
        for (int i = 0; i < kCaps; ++i) j[(size_t) i] = 2.0 * capG[(size_t) i] * v[(size_t) i] - j[(size_t) i];
        for (int k = 0; k < 2; ++k) from[(size_t) k] = chip[k].process (o[(size_t) k] / std::sqrt (1.0 + o[(size_t) k] * o[(size_t) k] / (kSoft * kSoft)));      // the louder, the less goes round: a hard edge alone lets a loud tail hold itself up for ever
        heard = std::max (std::abs (o[3]), heard * fall);
        const double step = edge * (p.dry * x - straight), through = straight + step; straight = through + step;      // the mixer's 10k + 1n
        return std::clamp (through - kReturn * turned * o[2], -3.8, 3.8);
    }
    double tail() const { return heard; }                           // volts, as they come out of the chips: for the picture
    double seconds (int k) const { return time[k]; }

private:
    enum { g_, A, f_, O, P, M1, q_, M2, Q, s_, N, M3, W, T_, w_, y_, M4, E, kNodes };
    static constexpr int kSources = 3, kCaps = 13, kOuts = 4, kAll = kNodes + 4, kEvery = 32;
    struct Cap { int a, b; double farads; };
    std::array<Cap, kCaps> caps() const
    {
        const double c47 = 47e-9 * std::pow (10.0, 1.2 * (1.0 - 2.0 * p.tone) * (p.tone < 0.5 ? 0.45 : 1.0));      // 163n .. 47n .. 3n
        return { { { g_, A, 33e-9 }, { O, f_, 100e-9 }, { A, -1, 10e-9 }, { M1, P, 2.2e-9 }, { q_, M2, 1e-6 }, { M2, Q, 1e-9 }, { s_, N, 1e-6 }, { N, -1, 10e-9 },
                   { M3, W, 2.2e-9 }, { O, T_, 10e-6 }, { T_, -1, c47 }, { w_, y_, 10e-6 }, { M4, E, 1e-9 } } };
    }
    void tune (bool jump)
    {
        const double c = jump ? 1.0 : soft; bool moved = jump; auto go = [&] (double& a, double to, double k) { if (std::abs (to - a) < 1.0e-6) { a = to; return; } a += k * (to - a); moved = true; };
        p.mix += c * (want.mix - p.mix); turned = std::clamp ((std::exp (3.47 * p.mix) - 1.0) / (std::exp (3.47) - 1.0), 0.0, 1.0); go (p.decay, want.decay, c); go (p.tone, want.tone, c); go (open, want.on ? 0.0 : 1.0, jump ? 1.0 : gate);
        p.dry += c * (want.dry - p.dry); p.size += (jump ? 1.0 : slide) * (want.size - p.size); p.wobble += c * (want.wobble - p.wobble); waited += (jump ? 1.0 : slide) * (want.wait * fs - waited);
        turn += kEvery * 0.55 / fs; if (turn >= 1.0) turn -= 1.0;
        const double big = std::pow (1.9, 2.0 * p.size - 1.0), way = 1.0 + 0.012 * p.wobble * (std::sin (6.283185307 * turn) + 0.35 * std::sin (6.283185307 * std::fmod (turn * 1.0 + 0.3, 1.0) * 2.0));
        time[0] = shortBy * big * EchoChip::secondsAt (kShort); time[1] = longBy * big * way * EchoChip::secondsAt (kLong);
        for (int k = 0; k < 2; ++k) { chip[k].clock (time[k]); chip[k].quiet (kCalm * time[k]); }      // a step of the integrator grows with the time: much less noise than a quarter of it, and a tail ends as if cut
        if (moved) solve();
    }
    // every resistor, capacitor and op-amp at once: what each source and each capacitor puts on every capacitor and output
    void solve()
    {
        static constexpr int kCols = kAll + kSources + kCaps; std::array<std::array<double, kCols>, kAll> m {};
        const auto cc = caps();
        auto con = [&] (int a, int b, double gg) { if (a >= 0) m[(size_t) a][(size_t) a] += gg; if (b >= 0) m[(size_t) b][(size_t) b] += gg; if (a >= 0 && b >= 0) { m[(size_t) a][(size_t) b] -= gg; m[(size_t) b][(size_t) a] -= gg; } };
        auto res = [&] (int a, int b, double ohms) { con (a, b, 1.0 / ohms); };
        auto src = [&] (int k, int a, double ohms) { m[(size_t) a][(size_t) a] += 1.0 / ohms; m[(size_t) a][(size_t) (kAll + k)] += 1.0 / ohms; };
        const double fet = 50.0 * std::pow (10.0, 6.0 * open), back = p.decay < 0.3 ? kBack * std::pow (6.0, 1.0 - p.decay / 0.3) : p.decay < 0.5 ? kBack * std::pow (kMiddle / kBack, (p.decay - 0.3) / 0.2) : kMiddle * std::pow (kTop / kMiddle, 2.0 * p.decay - 1.0);
        src (0, g_, 10e3 + fet); res (f_, A, back); res (A, P, 15e3); res (A, M1, 10e3);
        res (P, q_, 10e3); res (M2, Q, 10e3);
        src (1, s_, 10e3); src (2, s_, 10e3); res (N, M3, 10e3); res (N, W, 10e3);
        res (W, O, 4.7e3); res (T_, w_, 1.0); res (w_, -1, 10e3); res (y_, M4, 10e3); res (M4, E, 10e3);
        for (int k = 0; k < kCaps; ++k)
        {
            const double gg = capG[(size_t) k] = 2.0 * fs * cc[(size_t) k].farads; con (cc[(size_t) k].a, cc[(size_t) k].b, gg);
            m[(size_t) cc[(size_t) k].a][(size_t) (kAll + kSources + k)] += 1.0; if (cc[(size_t) k].b >= 0) m[(size_t) cc[(size_t) k].b][(size_t) (kAll + kSources + k)] -= 1.0;
        }
        const int amps[4][2] { { M1, P }, { M2, Q }, { M3, W }, { M4, E } };
        for (int k = 0; k < 4; ++k) { m[(size_t) amps[k][1]][(size_t) (kNodes + k)] = 1.0; m[(size_t) (kNodes + k)][(size_t) amps[k][0]] = 1.0; }       // its input stays at the middle, its output gives whatever that takes
        for (int c = 0; c < kAll; ++c)
        {
            int best = c; for (int r = c + 1; r < kAll; ++r) if (std::abs (m[(size_t) r][(size_t) c]) > std::abs (m[(size_t) best][(size_t) c])) best = r;
            std::swap (m[(size_t) c], m[(size_t) best]); const double d = 1.0 / m[(size_t) c][(size_t) c]; for (int k = c; k < kCols; ++k) m[(size_t) c][(size_t) k] *= d;
            for (int r = 0; r < kAll; ++r) if (r != c) if (const double q = m[(size_t) r][(size_t) c]; q != 0.0) for (int k = c; k < kCols; ++k) m[(size_t) r][(size_t) k] -= q * m[(size_t) c][(size_t) k];
        }
        auto volt = [&] (int node, int k) { return node < 0 ? 0.0 : m[(size_t) node][(size_t) (kAll + k)]; };
        const int outs[kOuts] { P, Q, E, W };
        for (int k = 0; k < kSources + kCaps; ++k)
        {
            for (int i = 0; i < kCaps; ++i) T[i][k] = volt (cc[(size_t) i].a, k) - volt (cc[(size_t) i].b, k);
            for (int i = 0; i < kOuts; ++i) T[kCaps + i][k] = volt (outs[i], k);
        }
    }
    static constexpr double kBack = 22e3, kMiddle = 17.5e3, kTop = 14.5e3, kDrive = 2.0, kSoft = 1.7, kReturn = 2.25, kCalm = 0.0265;      // ohms, ohms, ohms, times, V, times, V per second
    double T[kCaps + kOuts][kSources + kCaps] {}; std::array<double, kCaps> capG {}, j {}; std::array<double, 2> from {};
    EchoChip chip[2]; Params p, want; std::vector<float> early; int head = 0, tick = 0;
    double fs = 96000, straight = 0, edge = 1, turned = 0, soft = 1, gate = 1, slide = 1, fall = 0, open = 0, waited = 0, turn = 0, wobbleAt = 0, heard = 0, shortBy = 1, longBy = 1, time[2] {}; std::uint32_t seed = 2463534242u;
};
} // namespace decade
