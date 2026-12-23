// QuackFilter measured: still filter against the drawing's own numbers, a note opening and closing it, moves, extremes, cost
#include "../Source/dsp/QuackFilter.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
using P = QuackFilter::Params;
static QuackFilter at (P p, double r = fs) { QuackFilter a; a.set (p); a.prepare (r); return a; }
static double gain (QuackFilter a, double f, double pk)
{
    const int cyc = std::max (8, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.25 * fs); double s = 0, c = 0;
    for (int i = 0; i < pre + N; ++i) { const double w = 2 * M_PI * cyc * i / N, y = a.process (pk * std::sin (w)); if (i >= pre) { s += y * std::sin (w) * 2 / N; c += y * std::cos (w) * 2 / N; } }
    return std::hypot (s, c) / pk;
}
int main()
{
    // at rest, so softly that the lamp stays dark: 220k with 1n8 is 402 Hz, with 4n 181 Hz (the 10M of the dark cell adds 2 %); Q from 1.8 to 18
    for (bool hr : { false, true }) for (double q : { 0.0, 0.5, 1.0 })
    {
        P p; p.peak = q; p.gain = 0; p.highRange = hr; const auto a = at (p); const double f0 = a.frequency(), x = 1e-4; double best = 0, bf = f0;
        for (double k = 0.8; k < 1.25; k *= 1.005) { const double g = gain (a, f0 * k, x); if (g > best) { best = g; bf = f0 * k; } }
        double lo = bf, hi = bf; while (gain (a, lo, x) > best * 0.7071) lo *= 0.995; while (gain (a, hi, x) > best * 0.7071) hi *= 1.005;
        const double gi = 1 / 4.7e3, gb = 1 / (12e3 + 150e3 * (std::pow (100.0, q) - 1) / 99); printf ("RANGE %s PEAK %.1f: %3.0f Hz (drawing %3.0f), Q %4.1f (drawing %4.1f)", hr ? "HIGH" : "LOW ", q, bf, 1 / (2 * M_PI * 220e3 * (hr ? 1.8e-9 : 4e-9)), bf / (hi - lo), (gi + gb) / (2 * gb));
        for (int m = 0; m < 3; ++m) { P r = p; r.mode = m; const auto b = at (r); printf (" | %s", m == 0 ? "LP" : m == 1 ? "BP" : "HP"); for (double k : { 0.25, 1.0, 4.0 }) printf (" %5.1f", 20 * std::log10 (gain (b, f0 * k, x))); }
        printf ("\n");
    }
    for (int m = 0; m < 4; ++m) for (double g : { 0.3, 0.5, 0.8 }) for (double pk : { 0.05, 0.3 })
    {
        P p; p.gain = g; p.down = m == 1; p.highRange = m == 2; p.sweep = m == 3 ? 1.0 : 0.5; auto a = at (p); double top = 0;
        printf ("%-10s GAIN %.1f, %3.0f mV note, Hz:", m == 0 ? "up" : m == 1 ? "down" : m == 2 ? "high range" : "sweep 10", g, 1000 * pk);
        for (int i = 0; i < (int) (1.5 * fs); ++i)
        {
            const double t = i / fs; double x = 0; for (int h = 1; h < 14; ++h) x += std::sin (2 * M_PI * 147 * h * t) / h * std::exp (-(1.5 + 1.5 * h) * t); top = std::max (top, std::abs (a.process (0.6 * pk * x)));
            for (double ms : { 5, 20, 50, 100, 200, 400, 600, 800, 1000, 1400 }) if (i == (int) (ms * fs / 1000)) printf (" %5.0f", a.frequency());
        }
        printf ("  out %.2f V\n", top);
    }
    {   auto a = at ({}); double pk = 0; for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) { const double s = i / 7000.0; a.set ({ 0.5 + 0.5 * std::sin (s), 0.5 + 0.5 * std::sin (1.3 * s), 0.5 + 0.5 * std::cos (s), 0.5, i / 9000 % 3, i / 7000 % 2 == 0, i / 5000 % 2 == 0 }); } pk = std::max (pk, std::abs (a.process (0))); }
        printf ("everything moved in silence: %.2f mV\n", 1000 * pk);
        double jump = 0, was = 0, still = 0; for (int w = 0; w < 2; ++w) { auto b = at ({}); was = 0; for (int i = 0; i < 2 * (int) fs; ++i) { if (w && i % 4800 == 0) b.set ({ 0.5, 0.5, 0.5, 0.5, i / 4800 % 3, i / 9600 % 2 == 0, false }); const double y = b.process (0.1 * std::sin (0.0144 * i)); (w ? jump : still) = std::max (w ? jump : still, std::abs (y - was)); was = y; } } printf ("switches over a 220 Hz note: biggest step %.3f V (left alone %.3f)\n", jump, still); }
    for (double r : { 48000.0, 96000.0, 192000.0, 384000.0 }) for (int m = 0; m < 3; ++m) for (bool d : { false, true })
    {
        auto b = at ({ 1, 1, 1, 0.5, m, true, d }, r); double big = 0, tail = 0; for (int i = 0; i < (int) r; ++i) { const double y = b.process (std::sin (i * 2 * M_PI * 220 / r) > 0 ? 3.0 : -3.0); if (! (std::abs (y) < 1e3)) { printf ("BLOWN UP\n"); return 1; } big = std::max (big, std::abs (y)); }
        for (int i = 0; i < (int) (3 * r); ++i) { const double y = b.process (0); if (i > 2.8 * r) tail = std::max (tail, std::abs (y)); } printf ("3 V square at %.0f kHz, mode %d%s: %.1f V, three seconds later %.3f mV\n", r / 1000, m, d ? " down" : "", big, 1000 * tail);
    }
    auto a = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost: %.1f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
