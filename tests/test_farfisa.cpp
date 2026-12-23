// test_farfisa.cpp - FarfisaSprings.h against the figures printed on the drawing SE-41, and its pots, tail, noise at rest and cost
#include "../Source/dsp/FarfisaSprings.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    const double fs = 96000; FarfisaSprings s; FarfisaSprings::Params p; p.volume = 1; p.bass = 1; p.treble = 1; p.reverb = 0;
    s.set (p); s.prepare (fs); double rest = 0; for (int i = 0; i < 9600; ++i) rest = std::max (rest, std::abs (s.process (0)));
    auto v = [&] (int k, const char* n) { return -s.stage (k).nodeVoltage (n); };
    std::printf ("rest: supply %.2f V (11), TR1 collector %.2f, TR3 %.1f mA, middle of the pair %.2f (10), TR4 %.2f mA, TR2 collector %.2f, TR6 collector %.2f, output %.1e V\n",
                 v (1, "v"), v (0, "c"), (v (1, "v") - v (1, "e")) / 0.015, v (1, "m"), (20 - v (1, "e4")) / 0.015, v (2, "c"), v (2, "rc"), rest);
    for (double a : { 0.03, 0.06, 0.15, 0.3, 0.6 })
    {
        s.reset(); double lo[5], hi[5]; for (int k = 0; k < 5; ++k) { lo[k] = 1e9; hi[k] = -1e9; }
        for (int i = 0; i < 19200; ++i) { const double y = s.process (0.5 * a * std::sin (2 * kPi * 1000 * i / fs)); if (i < 9600) continue; const double w[5] { v (0, "o"), v (1, "b"), v (1, "t"), v (2, "o"), y }; for (int k = 0; k < 5; ++k) { lo[k] = std::min (lo[k], w[k]); hi[k] = std::max (hi[k], w[k]); } }
        std::printf ("%3.0f mVpp in: TR1 %4.0f mVpp, base of TR3 %5.1f mVpp, tank %5.2f Vpp, TR2 %5.2f Vpp, output %5.2f Vpp%s\n", a * 1000, (hi[0] - lo[0]) * 1000, (hi[1] - lo[1]) * 1000, hi[2] - lo[2], hi[3] - lo[3], hi[4] - lo[4], a == 0.06 ? "   <- drawing: 350, 25, 1, 2" : "");
    }
    const double tones[] { 40, 80, 160, 320, 640, 1250, 2500, 5000, 10000 };
    for (auto bt : { std::pair<double, double> { .5, .5 }, { 0., .5 }, { 1., .5 }, { .5, 0. }, { .5, 1. }, { 1., 1. } })
    {
        p.bass = bt.first; p.treble = bt.second; p.volume = 1; s.set (p); s.reset(); std::printf ("BASS %2.0f TREBLE %2.0f:", p.bass * 10, p.treble * 10);
        for (double f : tones) { double a = 0; for (int i = 0; i < 19200; ++i) { const double y = s.process (0.01 * std::sin (2 * kPi * f * i / fs)); if (i > 14400) a = std::max (a, std::abs (y)); } std::printf (" %6.1f", db (a / 0.01)); } std::printf (" dB (40 Hz to 10 kHz)\n");
    }
    for (int k = 0; k < 6; ++k)
    {   // a burst of noise: what is left after it, per half second, and where in the spectrum
        p = {}; p.volume = 1; p.reverb = k == 0 ? 0.25 : k == 1 ? 0.5 : 1; p.locked = k == 3; p.direct = k == 4 ? 0 : 1; const double level = k == 5 ? 0.3 : 0.05; s.set (p); s.reset(); double e[6] {}, during = 0, band[4] {}; unsigned r = 1; OnePole l1, l2, l3; l1.setLowPass (fs, 300); l2.setLowPass (fs, 1000); l3.setLowPass (fs, 3000);
        for (int i = 0; i < (int) (3 * fs); ++i) { r = r * 1664525u + 1013904223u; const bool on = i < 0.1 * fs; const double y = s.process (on ? level * ((double) r / 2147483648.0 - 1.0) : 0.0); if (on) { during += y * y; continue; } if (i < 0.13 * fs) continue; e[(int) (i / (fs / 2))] += y * y; const double a = l1.lowPass (y), b = l2.lowPass (y), c = l3.lowPass (y); band[0] += a * a; band[1] += (b - a) * (b - a); band[2] += (c - b) * (c - b); band[3] += (y - c) * (y - c); }
        std::printf ("REVERB %4.1f%s%s %3.0f mV: during %6.1f, then", p.reverb * 10, p.locked ? " LOCKED" : "", p.direct == 0 ? " no DIRECT" : "", level * 1000, 10 * std::log10 (during / (0.1 * fs) + 1e-15)); for (double q : e) std::printf (" %6.1f", 10 * std::log10 (q / (fs / 2) + 1e-15)); std::printf (" dBV; <300 %.0f, <1k %.0f, <3k %.0f, above %.0f dB\n", 10 * std::log10 (band[0] + 1e-15), 10 * std::log10 (band[1] + 1e-15), 10 * std::log10 (band[2] + 1e-15), 10 * std::log10 (band[3] + 1e-15));
    }
    for (double rate : { 44100.0, 96000.0, 192000.0 })
    {
        p = {}; s.set (p); s.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) rate * 2; ++i) sum += s.process (0.15 * std::sin (i * 700.0 / rate) * std::sin (i * 6.0 / rate));
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); double top = 0; for (int i = 0; i < 20000; ++i) top = std::max (top, std::abs (s.process ((i / 100) & 1 ? 5.0 : -5.0)));
        std::printf ("at %.0f: cost %.1f %%, hit with 5 V: %.2f V (%g)\n", rate, 50 * secs, top, sum);
    }
}
