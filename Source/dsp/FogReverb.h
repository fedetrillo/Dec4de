// FogReverb.h - a reverb out of four echo chips (PT2399) that feed one another. A circuit of our own, not after any existing unit: the idea
// of crossed delays is that of Stautner and Puckette (1982) and Jot, here with the cheapest delay there is.
//
//   ring    every chip gets its own echo back less half of the sum of the four, which one op-amp gives to all. Nothing is lost or gained in that
//           crossing whatever the echoes are, so the tail thickens at once and does not ring at a note
//   chips   45, 56, 71 and 88 ms with SIZE in the middle; the resistor of pin 6 of the four moves together, 31 to 61 ms at the least, 117 to 229 at the most
//   way in  a low-pass of two poles before each chip and another after it, 4.5 kHz, for a chip of one bit is noisy above that
//   back    each return has a resistor that matches its chip's time, so that the four die away together; TONE is a capacitor to ground after them
//   sway    one oscillator with four outputs a quarter of a turn apart bends the four clocks, one up while its neighbour goes down. SPEED is its rate,
//           DEPTH how far: at the most 4.5 % of pitch each time round, or 5 % of the shortest time when it goes slowly
//   bloom   the sound goes into two of the chips and is heard at the other two: it comes in slowly
//   hush    the chips hiss: under 12 mV or so the last op-amp turns itself down as the tail goes, and with it the hiss
//   tails   the footswitch cuts the way in; what is inside rings out
#pragma once
#include "TailReverb.h"

namespace decade
{
class FogReverb
{
public:
    struct Params { double size = 0.5, time = 0.5, tone = 0.5, speed = 0.3, depth = 0.35, wait = 0.0; bool bloom = false, on = true; };      // 0..1; wait in seconds
    static constexpr int kChips = 4;
    static constexpr std::array<double, kChips> kTimes { 0.0450, 0.0563, 0.0709, 0.0881 };
    static double seconds (double knob) { return 0.5 * std::pow (24.0, knob); }                                       // to fall 60 dB: 0.5 .. 2.4 .. 12
    static double speedAt (double knob) { return 0.08 * std::pow (90.0, knob); }                                      // 0.08 .. 0.76 .. 7.2 Hz
    static double sizeAt (double knob) { return knob < 0.5 ? std::pow (0.69, 1.0 - 2.0 * knob) : std::pow (2.6, 2.0 * knob - 1.0); }

    void twin() { parts = { 1.043, 0.968, 1.027, 0.981 }; seed = 40503u; turn0 = 0.4; }                              // a second unit: its parts are not quite the same
    void prepare (double rate)
    {
        fs = rate; for (int k = 0; k < kChips; ++k) chip[(size_t) k].prepare (fs, seed * (std::uint32_t) (2 * k + 1) + 11u);
        early.assign ((size_t) (0.21 * fs) + 8, 0.0f); soft = 1.0 - std::exp (-kEvery / (0.02 * fs)); slide = 1.0 - std::exp (-kEvery / (0.12 * fs)); fall = std::exp (-1.0 / (0.06 * fs)); sink = std::exp (-1.0 / (0.12 * fs)); quick = 1.0 - std::exp (-1.0 / (0.004 * fs));
        for (int k = 0; k < 2; ++k) smooth[k].tune (fs, 4500.0, k == 0 ? 0.5412 : 1.3066); reset();
    }
    void reset() { for (auto& c : chip) c.reset(); std::fill (early.begin(), early.end(), 0.0f); for (auto& c : cell) c = {}; head = tick = 0; turn = turn0; loud = follow = hush = 0.0; echo.fill (0.0); tune (true); }
    void set (const Params& n) { want = n; }

    double process (double x)                                          // guitar volts in, volts of the reverb alone out
    {
        if (++tick >= kEvery) { tick = 0; tune (false); }
        const int size = (int) early.size(); early[(size_t) head] = (float) x; double r = (double) head - waited; if (r < 0) r += size;
        const int a = (int) r; const double f = r - a, late = early[(size_t) a] + f * (early[(size_t) ((a + 1) % size)] - early[(size_t) a]), go = open * (waited < 1.0 ? x : late); if (++head == size) head = 0;
        const double half = 0.5 * (echo[0] + echo[1] + echo[2] + echo[3]); double heard = 0.0;
        for (size_t k = 0; k < kChips; ++k)
        {
            Cell& c = cell[k]; double v = kIn * kSign[k] * (k < 2 ? 1.0 : 1.0 - bloom) * go + back[k] * (echo[k] - half);
            v = smooth[1].run (c.in, v); v = chip[k].process (v); v = smooth[0].run (c.out, v);
            c.dark += dark * (v - c.dark); c.slow += thin * (c.dark - c.slow); echo[k] = c.dark - c.slow;                    // TONE, then the coupling capacitor
            heard += kEar[k] * (k < 2 ? 1.0 - bloom : 1.0 + 0.41 * bloom) * echo[k];
        }
        loud = std::max (std::abs (heard), loud * fall); follow = std::max (std::abs (heard), follow * sink); const double up = std::min (1.0, follow / kFloor); hush += quick * (up * up - hush); return kOut * hush * heard;
    }
    double tail() const { return loud; }
private:
    struct State { double a = 0, b = 0; };
    struct Cell { State in, out; double dark = 0, slow = 0; };
    struct LowPass                                                     // an op-amp with two resistors and two capacitors
    {
        double g = 0, k = 1, d = 1; void tune (double rate, double hz, double q) { g = std::tan (3.14159265358979 * hz / rate); k = 1.0 / q; d = 1.0 / (1.0 + g * (g + k)); }
        double run (State& s, double x) const { const double hp = (x - (g + k) * s.a - s.b) * d, bp = g * hp + s.a, lp = g * bp + s.b; s.a = g * hp + bp; s.b = g * bp + lp; return lp; }
    };
    void tune (bool jump)
    {
        const double c = jump ? 1.0 : soft, s = jump ? 1.0 : slide; auto go = [] (double& a, double to, double by) { a += by * (to - a); };
        go (p.size, want.size, s); go (p.time, want.time, c); go (p.tone, want.tone, c); go (p.speed, want.speed, c); go (p.depth, want.depth, c); go (waited, want.wait * fs, s); go (open, want.on ? 1.0 : 0.0, c); go (bloom, want.bloom ? 1.0 : 0.0, c);
        const double hz = speedAt (p.speed); turn += kEvery * hz / fs; if (turn >= 1.0) turn -= 1.0; const double T = seconds (p.time), big = sizeAt (p.size), sway = std::min (0.05 * kTimes[0] * big, 0.045 / (6.283185307179586 * hz)) * p.depth * p.depth;
        for (size_t k = 0; k < kChips; ++k)
        {
            const double t = kTimes[k] * parts[k] * big, w = 6.283185307179586 * (turn + 0.25 * (double) k); chip[k].clock (t + sway * (std::sin (w) + 0.12 * std::sin (3.0 * w)));
            back[k] = std::pow (10.0, -3.0 * (t + 0.00012) / T);
        }
        dark = 1.0 - std::exp (-6.283185307179586 * 1100.0 * std::pow (9.0, p.tone) / fs); thin = 1.0 - std::exp (-6.283185307179586 * 45.0 / fs);
    }
    static constexpr int kEvery = 32; static constexpr double kIn = 1.4, kOut = 0.36, kFloor = 0.012; static constexpr std::array<double, kChips> kSign { 1, -1, 1, 1 }, kEar { 1, 1, -1, 1 };
    std::array<EchoChip, kChips> chip; std::array<Cell, kChips> cell {}; std::array<double, kChips> echo {}, back {}, parts { 1, 1, 1, 1 }; LowPass smooth[2]; Params p, want; std::vector<float> early; int head = 0, tick = 0;
    double follow = 0, hush = 0, sink = 0, quick = 1, fs = 96000, soft = 1, slide = 1, fall = 0, waited = 0, open = 1, bloom = 0, turn = 0, turn0 = 0, dark = 1, thin = 0, loud = 0; std::uint32_t seed = 2463534242u;
};
} // namespace decade
