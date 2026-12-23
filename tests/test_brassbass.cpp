// BrassBass measured: rest voltages, the ring, level and harmonics along SENSITIVITY, the two filters, the clean path, silence, switches, cost
#include "../Source/dsp/BrassBass.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double h[9], rms; };
static R tone (BrassBass a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.5 * fs); double c[9][2] {}, sq = 0, dc = 0; R r;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 9; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    for (int h = 1; h < 9; ++h) r.h[h] = std::hypot (c[h][0], c[h][1]);
    r.rms = std::sqrt (std::max (0.0, sq - dc * dc)); return r;
}
static BrassBass at (double brass, double sens, double bass, bool b2 = false, bool h2 = false, bool full = false) { BrassBass a; a.set ({ brass, sens, bass, b2, h2, full }); a.prepare (fs); return a; }
int main()
{
    for (bool h : { false, true })
    {
        auto a = at (1, 0.5, 0.5, false, h); a.process (0); printf ("HARMONIC %d rest: Q1 b %.2f e %.2f c %.2f | Q4 b %.2f c %.2f | Q5 e %.2f c %.2f | Q7 b %.2f e %.2f | Q6 b %.2f e %.2f c %.2f | Q2 b %.2f c %.2f Q3 e %.2f\n", h + 1, a.volts (0, "b"), a.volts (0, "e"), a.volts (0, "c"),
            a.volts (1, "b4"), a.volts (1, "c4"), a.volts (1, "e5"), a.volts (1, "c5"), a.volts (2, "b7"), a.volts (2, "e7"), a.volts (2, "b6"), a.volts (2, "e6"), a.volts (2, "c6"), a.volts (3, "b2"), a.volts (3, "c2"), a.volts (3, "e3"));
        double pk = 0; for (int i = 0; i < 96000; ++i) pk = std::max (pk, std::abs (a.process (0))); printf ("  silence %.2g V\n", pk);
    }
    for (bool full : { false, true }) { printf ("the clean path, BASS VOL. full, BODY %s: ", full ? "FULL" : "1971"); for (double f : { 20.0, 41.0, 82.0, 400.0, 2000.0, 8000.0 }) printf (" %.0f Hz %.1f dB", f, 20 * std::log10 (tone (at (0, 0, 1, false, false, full), f, 0.05).h[1] / 0.05)); printf ("\n"); }
    for (int m = 0; m < 4; ++m)
    {
        printf ("BRASS %d HARMONIC %d, BRASS VOL. full, no bass; harmonics 1 to 8 in mV\n", 1 + (m & 1), 1 + (m >> 1));
        for (double s : { 0.1, 0.5, 1.0 }) for (double x : { 0.01, 0.05, 0.3 }) { auto r = tone (at (1, s, 0, m & 1, m > 1), 82, x); printf ("  sens %2.0f, %3.0f mV: rms %5.1f |", 10 * s, 1000 * x, 1000 * r.rms); for (int h = 1; h < 9; ++h) printf (" %6.1f", 1000 * r.h[h]); printf ("\n"); }
    }
    for (bool full : { false, true }) { printf ("a played string along the neck (0.1 V, sensitivity 7), BODY %s: ", full ? "FULL" : "1971"); for (double f : { 41.0, 82.0, 165.0, 330.0, 660.0 }) { auto r = tone (at (1, 0.7, 0, false, false, full), f, 0.1); printf (" %.0f Hz %.0f mV (1: %.0f 2: %.0f 4: %.0f)", f, 1000 * r.rms, 1000 * r.h[1], 1000 * r.h[2], 1000 * r.h[4]); } printf ("\n"); }
    { auto a = at (1, 0.7, 0); for (int i = 0; i < 96000; ++i) a.process (0.1 * std::sin (2 * M_PI * 82 * i / fs)); printf ("ring and secondary over a cycle, V:"); for (int i = 0; i < 1171; ++i) { a.process (0.1 * std::sin (2 * M_PI * 82 * (i + 96000) / fs)); if (i % 60 == 0) printf (" %.2f/%.2f", a.volts (1, "top") - a.volts (1, "tap"), a.volts (1, "sec")); } printf ("\n"); }
    for (int w = 0; w < 6; ++w)
    {
        auto a = at (0.7, 0.5, 0.5); double last = 0, jump = 0, pk = 0; for (int i = 0; i < 96000; ++i) { if (i % 32 == 0) { const bool on = i > 48000; a.set ({ w == 2 ? (on ? 1.0 : 0.0) : 0.7, w == 3 ? (on ? 1.0 : 0.0) : 0.5, 0.5, w == 0 && on, w == 1 && on, w == 5 && on }); } const double y = a.process (0); if (i > 1000) jump = std::max (jump, std::abs (y - last)); pk = std::max (pk, std::abs (y)); last = y; }
        printf ("in silence, %s: peak %.2g V, step %.2g V\n", w == 0 ? "BRASS 1 to 2" : w == 1 ? "HARMONIC 1 to 2" : w == 2 ? "BRASS VOL. up" : w == 3 ? "SENSITIVITY up" : w == 5 ? "BODY to FULL" : "nothing", pk, jump);
    }
    {   // coming back from anywhere: at rest at once
        auto a = at (0.2, 0.5, 0.5); for (int i = 0; i < 9600; ++i) { if (i % 32 == 0) a.set ({ 0.8, 1, 1, true, true, true }); a.process (0.3 * std::sin (0.01 * i)); } a.reset(); double pk = 0; for (int i = 0; i < 9600; ++i) pk = std::max (pk, std::abs (a.process (0))); printf ("silence after reset %.2g V\n", pk);
    }
    auto a = at (0.7, 0.7, 0.5); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0054 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
