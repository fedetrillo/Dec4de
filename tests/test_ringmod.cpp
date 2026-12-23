// RingMod measured: pitch, size and purity of the oscillator, what comes out of a tone, the mixer, the squelch, moves, cost
#include "../Source/dsp/RingMod.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
static RingMod at (RingMod::Params p) { RingMod a; a.set (p); a.prepare (fs); return a; }
static double bin (const std::vector<double>& y, double f) { double s = 0, c = 0, w = 0; const size_t n = y.size(); for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * i / n), p = 2 * M_PI * f * i / fs; s += h * y[i] * std::sin (p); c += h * y[i] * std::cos (p); w += h; } return 2 * std::hypot (s, c) / w; }
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    for (bool high : { false, true }) for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        RingMod::Params q; q.high = high; q.pitch = p; auto a = at (q); std::vector<double> y; int turns = 0; double first = 0, last = 0, was = 0, pk = 0, start = 0;
        for (int i = 0; i < 4 * (int) fs; ++i)
        {
            const double v = a.carrier(); if (std::abs (v) > start && i < 0.05 * fs) start = std::abs (v); if (i < 2 * fs) { was = v; continue; }
            y.push_back (v); pk = std::max (pk, std::abs (v)); if (was < 0 && v >= 0) { const double t = i - v / (v - was); if (turns++ == 0) first = t; last = t; } was = v;
        }
        const double f = (turns - 1) * fs / (last - first); double d = 0; for (int h = 2; h < 8; ++h) d += std::pow (bin (y, h * f), 2);
        printf ("%s pitch %.2f: %.1f Hz (drawing %.1f), %.2f V peak, harmonics %.1f %%, first 50 ms up to %.2f V\n", high ? "HIGH" : "LOW ", p, f, a.hertz(), pk, 100 * std::sqrt (d) / bin (y, f), start);
    }
    for (double vol : { 0.5, 1.0 }) for (double x : { 0.02, 0.1, 0.3 })
    {
        RingMod::Params q; q.volume = vol; auto a = at (q); std::vector<double> y; for (int i = 0; i < 2 * (int) fs; ++i) { const double v = a.process (x * std::sin (2 * M_PI * 440 * i / fs)); if (i >= fs) y.push_back (v); }
        // the pitch as it runs: the zeners raise it by a tenth
        double f = 0, best = 0; for (double c = a.hertz() * 1.02; c < a.hertz() * 1.14; c += 0.25) if (const double v = bin (y, c + 440); v > best) { best = v; f = c; }
        printf ("volume %.1f, 440 Hz at %3.0f mV, carrier %.0f: sum %.0f mV, difference %.0f mV, guitar left %.1f dB, carrier left %.1f dB\n", vol, 1000 * x, f, 1000 * best, 1000 * bin (y, std::abs (f - 440)), db (bin (y, 440) / best), db (bin (y, f) / best));
    }
    printf ("mixer, 220 Hz 50 mV, volume 5, V rms:"); for (double m : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { RingMod::Params q; q.modulation = m; auto a = at (q); double s = 0; for (int i = 0; i < 2 * (int) fs; ++i) { const double v = a.process (0.05 * std::sin (2 * M_PI * 220 * i / fs)); if (i >= fs) s += v * v / fs; } printf (" %.3f", std::sqrt (s)); } printf ("\n");
    for (double sq : { 0.0, 0.3, 0.5, 0.7, 1.0 })
    {
        RingMod::Params q; q.squelch = sq; auto a = at (q); double pk = 0; for (int i = 0; i < (int) fs; ++i) { const double v = a.process (0); if (i > fs / 2) pk = std::max (pk, std::abs (v)); }
        printf ("squelch %.1f: silence %.1f dBV, gate %.1f V; a dying note, dB every 200 ms:", sq, db (pk), a.gateVolts()); double s = 0;
        for (int i = 0; i < 3 * (int) fs; ++i) { const double v = a.process (0.2 * std::exp (-2.5 * i / fs) * std::sin (2 * M_PI * 220 * i / fs)); s += v * v; if (i % 19200 == 19199) { printf (" %.0f", 10 * std::log10 (s / 19200 + 1e-12)); s = 0; } } printf ("\n");
    }
    { RingMod::Params q; auto a = at (q); double j = 0, pk = 0, was = 0; for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) { q.volume = 0.5 + 0.5 * std::sin (i / 9000.0); q.pitch = 0.5 + 0.5 * std::sin (i / 7000.0); q.high = i / 24000 % 2; q.on = i / 17000 % 2; a.set (q); } const double v = a.process (0); j = std::max (j, std::abs (v - was)); was = v; pk = std::max (pk, std::abs (v)); } printf ("everything moved in silence: peak %.1f mV, step %.2f mV\n", 1000 * pk, 1000 * j); }
    { RingMod::Params q; q.touch = 1; q.pitch = 0.2; auto a = at (q); printf ("TOUCH on a dying note, Hz:"); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) a.set (q); a.process (0.4 * std::exp (-2.0 * i / fs) * std::sin (0.0144 * i)); if (i % 19200 == 9600) printf (" %.0f", a.hertz()); } printf ("\n"); }
    { auto a = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost: %.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
