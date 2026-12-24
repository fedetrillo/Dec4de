// test_rainbowsprings.cpp - RainbowSprings.h against the figures in the service manual of the RA-500, and its pot, tail, switch, rest and cost
#include "../Source/dsp/RainbowSprings.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    const double fs = 96000; RainbowSprings s; RainbowSprings::Params p; p.time = 0;
    s.set (p); s.prepare (fs); double rest = 0; for (int i = 0; i < 9600; ++i) { double l = 0, r = 0; s.process (l, r, false); rest = std::max (rest, std::abs (l)); }
    auto v = [&] (int k, const char* n) { return s.stage (k).nodeVoltage (n); };
    std::printf ("rest: driver TR507 collector %.2f V, TR508 %.2f mA, middle of the pair %.2f of 29, TR509 %.2f mA; TR503 collector %.2f, TR505 collector %.2f emitter %.2f; output %.1e V\n",
                 v (0, "c1"), v (0, "e2") / 0.18, v (0, "m"), (v (0, "eu") - v (0, "m")) / 0.015, v (1, "rc"), v (1, "c"), v (1, "e"), rest);
    for (double a : { 0.05, 0.2, 1.0, 3.0, 5.0 })
    {   // a 1 kHz tone at both inputs, in volts RMS, pot down: output, third and second harmonic, what the coil gets
        s.reset(); double re[4] {}, im[4] {}, sum = 0, top = 0, volts = 0; const int n = 9600;
        for (int i = 0; i < 4 * n; ++i)
        {
            const double x = a * std::sqrt (2.0) * std::sin (2 * kPi * 1000 * i / fs); double l = x, r = x; s.process (l, r, false); if (i < 3 * n) continue;
            sum += l * l; top = std::max (top, std::abs (s.coil())); volts = std::max (volts, std::abs (v (0, "o"))); for (int h = 1; h < 4; ++h) { re[h] += l * std::cos (2 * kPi * 1000 * h * i / fs); im[h] += l * std::sin (2 * kPi * 1000 * h * i / fs); }
        }
        auto mag = [&] (int h) { return std::hypot (re[h], im[h]); };
        std::printf ("%4.0f mV in: %5.0f mV out, distortion %.3f %%; driver %.2f V peak, coil %.0f mA%s\n", a * 1000, 1000 * std::sqrt (sum / n), 100 * std::hypot (mag (2), mag (3)) / mag (1), volts, top * 1000, a == 0.2 ? "   <- manual: 300 mV, less than 0.2 %" : a == 3.0 ? "   <- manual: the most it takes" : "");
    }
    std::printf ("straight sound, pot down:"); for (double f : { 20., 100., 1000., 10000., 20000., 30000. }) { s.reset(); double a = 0; for (int i = 0; i < 38400; ++i) { double l = 0.1 * std::sin (2 * kPi * f * i / fs), r = l; s.process (l, r, false); if (i > 28800) a = std::max (a, std::abs (l)); } std::printf (" %.1f", db (a / 0.1)); } std::printf (" dB at 20 100 1k 10k 20k 30k (manual: +-2 dB)\n");
    for (int path = 0; path < 5; ++path) for (double time : { 0.06, 0.25, 0.5, 1.0 })
    {   // octave of noise around 1 kHz for two seconds, then silence: loudness of the springs beside the straight sound, and how long until 60 dB less
        if (path != RainbowSprings::both && time != 1.0) continue;
        p = {}; p.path = (RainbowSprings::Path) path; p.time = time; double level[2], sides[2] {}, t60 = 0;
        for (int d = 0; d < 2; ++d)
        {
            p.dry = d; s.set (p); s.reset(); unsigned r = 1; Biquad lo[2], hi[2]; for (auto& b : lo) b.setLowPass (fs, 1410, 0.9); for (auto& b : hi) b.setHighPass (fs, 707, 0.9);
            double on = 0; const int stop = (int) (2 * fs), w = 4800; double e = 0, a = 0, b = 0; int n = 0, m = 0, last = 0;
            for (int i = 0; i < (int) (9 * fs); ++i)
            {
                r = r * 1664525u + 1013904223u; double x = i < stop ? 0.4 * ((double) r / 2147483648.0 - 1.0) : 0.0; for (auto& f : lo) x = f.process (x); for (auto& f : hi) x = f.process (x);
                double l = x, q = x; s.process (l, q, false); if (i > stop / 2 && i < stop) { on += l * l; ++m; a += l * l; b += q * q; }
                if (i >= stop) { e += l * l; if (++n == w) { if (10 * std::log10 (e / w + 1e-20) > 10 * std::log10 (on / m) - 60) last = i; e = 0; n = 0; } }
            }
            level[d] = 10 * std::log10 (on / m + 1e-20); if (d == 1) t60 = (last - stop) / fs; else { sides[0] = 10 * std::log10 (a / m + 1e-20); sides[1] = 10 * std::log10 (b / m + 1e-20); }
        }
        const char* names[] { "B", "A", "OFF", "A>B", "B>A" };
        std::printf ("%-3s TIME %4.1f: springs %6.1f dBV (left %.1f, right %.1f), with the straight sound %6.1f; gone after %.2f s%s\n", names[path], time * 10, level[0], sides[0], sides[1], level[1], t60, path == 2 && time == 1.0 ? "   <- manual: 3.2" : path == 2 && time == 0.06 ? "   <- manual: 1.9 at the least" : "");
    }
    for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 }) for (bool mono : { false, true })
    {
        p = {}; s.set (p); s.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) rate * 2; ++i) { double l = 0.15 * std::sin (i * 700.0 / rate) * std::sin (i * 6.0 / rate), r = l; s.process (l, r, mono); sum += l; }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); double top = 0; for (int i = 0; i < 20000; ++i) { double l = (i / 100) & 1 ? 9.0 : -9.0, r = l; s.process (l, r, mono); top = std::max (top, std::abs (l)); }
        std::printf ("at %.0f %s: cost %.1f %%, hit with 9 V: %.2f V (%g)\n", rate, mono ? "mono  " : "stereo", 50 * secs, top, sum);
    }
}
