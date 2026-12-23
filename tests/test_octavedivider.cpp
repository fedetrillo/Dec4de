// OctaveDivider measured: which half of the notes it finds, the octave against the note, levels, the detector's filter, moves, silence, cost
#include "../Source/dsp/OctaveDivider.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000, pi = 3.14159265358979;
static OctaveDivider at (OctaveDivider::Params p) { OctaveDivider a; a.set (p); a.prepare (fs); return a; }
static double part (const std::vector<double>& y, size_t from, double f)      // Hann, amplitude
{
    double c = 0, s = 0; const size_t n = y.size() - from; for (size_t i = 0; i < n; ++i) { const double w = (1 - std::cos (2 * pi * i / n)) / n * y[from + i], p = 2 * pi * f * i / fs; c += w * std::cos (p); s += w * std::sin (p); } return 2 * std::hypot (c, s);
}
static double dB (double x) { return 20 * std::log10 (x + 1e-12); }
int main()
{
    printf ("sine, effect alone at 10: octave below, note, 3/2 of it in dBV, and flips per cycle (1 is right)\n");
    for (double f : { 31.0, 41.2, 55.0, 82.4, 110.0, 196.0, 330.0, 659.0, 987.0, 1319.0 }) for (double v : { 0.01, 0.1, 0.4 })
    {
        auto a = at ({ 0, 1, 0 }); std::vector<double> y; int flips = 0; bool was = false;
        for (int i = 0; i < 2 * (int) fs; ++i) { y.push_back (a.process (v * std::sin (2 * pi * f * i / fs))); if (i >= (int) fs) flips += a.high() != was; was = a.high(); }
        printf ("%s%6.1f Hz %3.0f mV: %6.1f %6.1f %6.1f  %.3f", v < 0.02 ? "" : "  |", f, 1000 * v, dB (part (y, fs, f / 2)), dB (part (y, fs, f)), dB (part (y, fs, 1.5 * f)), flips / f); if (v > 0.3) printf ("\n");
    }
    printf ("plucked string (12 harmonics, inharmonic, 0.3 V): share of the first two seconds with one flip per cycle, A / B\n");
    for (double f : { 41.2, 82.4, 110.0, 146.8, 196.0, 246.9, 329.6, 440.0, 659.0 }) { printf ("%6.1f Hz:", f); for (bool inv : { false, true })
    {
        auto a = at ({ 0.5, 0.5, 0, inv }); int good = 0, all = 0, flips = 0; bool was = false; const int w = (int) (fs * 8 / f);
        for (int i = 0; i < 2 * (int) fs; ++i)
        {
            const double t = i / fs; double x = 0; for (int k = 1; k <= 12; ++k) x += 0.3 * std::sin (0.13 * pi * k) / k * std::exp (-t * (0.8 + 0.5 * k)) * std::sin (2 * pi * f * k * std::sqrt (1 + 2e-4 * k * k) * t);
            a.process (x); flips += a.high() != was; was = a.high(); if (i % w == w - 1) { ++all; good += std::abs (flips - 8) <= 1; flips = 0; }
        }
        printf (" %3d %%", 100 * good / all); } printf ("\n"); }
    printf ("straight at 1 kHz by DIRECT:"); for (int k = 0; k <= 10; k += 1) { auto a = at ({ k / 10.0, 0 }); std::vector<double> y; for (int i = 0; i < 48000; ++i) y.push_back (a.process (0.1 * std::sin (2 * pi * 1000 * i / fs))); printf (" %.1f", dB (part (y, 24000, 1000) / 0.1)); } printf (" dB\n");
    printf ("bright string, second harmonic twice the note, 0.3 V: flips per cycle by TRACK 0, 3, 5, 7, 10\n"); for (double f : { 82.4, 146.8, 246.9, 440.0 }) { printf ("%6.1f Hz:", f); for (double t : { 0.0, 0.3, 0.5, 0.7, 1.0 }) { auto a = at ({ 0, 1, t }); int flips = 0; bool was = false; for (int i = 0; i < 2 * (int) fs; ++i) { const double w = 2 * pi * f * i / fs; a.process (0.1 * std::sin (w) + 0.2 * std::sin (2 * w + 1) + 0.1 * std::sin (3 * w + 2) + 0.1 * std::sin (5 * w)); if (i >= (int) fs) flips += a.high() != was; was = a.high(); } printf (" %.2f", flips / f); } printf ("\n"); }
    { auto a = at ({ 1, 1 }); double pk = 0, jump = 0, l = 0; for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5 + 0.5 * std::sin (i / 9000.0), 0.5 - 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 5000.0), i / 12000 % 2 == 1 }); pk = std::max (pk, std::abs (a.process (0))); }
      for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5, 1, 0, i / 12000 % 2 == 1 }); const double y = a.process (0.2 * std::sin (2 * pi * 110 * i / fs)); if (i > 9600) jump = std::max (jump, std::abs (y - l)); l = y; } printf ("everything moved in silence: %.3f mV; POLARITY thrown on a note: biggest step %.1f mV at 96 kHz\n", 1000 * pk, 1000 * jump); }
    { auto a = at ({ 1, 1 }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 10 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("%.2f %% at 96 kHz (%g)\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
