// RandomFilter measured: peak, resonance and gain against the drawing's own sums, the filter following a note, the steps and their clock, moves, cost
#include "../Source/dsp/RandomFilter.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
using P = RandomFilter::Params;
static RandomFilter at (P p) { RandomFilter a; a.set (p); a.prepare (fs); return a; }
static double gain (RandomFilter a, double f, double pk)
{
    const int cyc = std::max (6, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.15 * fs); double s = 0, c = 0;
    for (int i = 0; i < pre + N; ++i) { const double w = 2 * M_PI * cyc * i / N, y = a.process (pk * std::sin (w)); if (i >= pre) { s += y * std::sin (w) * 2 / N; c += y * std::cos (w) * 2 / N; } }
    return std::hypot (s, c) / pk;
}
int main()
{
    // S/H with RANDOM at 0 stands still wherever CENTER puts it. By hand: Q = 314 / sqrt (31.3 x 30) = 10.2, and the peak 314 / 31.4 = 20 dB
    for (double c : { 0.0, 0.3, 0.4, 0.5, 0.7, 1.0 })
    {
        const auto a = at ({ 0.5, 0.5, 0.0, c, true }); const double f0 = a.frequency(); double best = 0, bf = 0;
        for (double k = 0.94; k < 1.06; k += 0.01) { const double g = gain (a, f0 * k, 0.0005); if (g > best) { best = g; bf = f0 * k; } }
        double lo = bf, hi = bf; while (gain (a, lo, 0.0005) > best * 0.7071) lo *= 0.995; while (gain (a, hi, 0.0005) > best * 0.7071) hi *= 1.005;
        printf ("center %.1f: should be %5.0f Hz, is %5.0f, Q %.1f, %.1f dB; at", c, f0, bf, bf / (hi - lo), 20 * std::log10 (best)); for (double x : { 0.02, 0.1, 0.5 }) printf (" %.0f mV %.1f dB", 1000 * x, 20 * std::log10 (gain (a, bf, x))); printf ("\n");
    }
    for (double r : { 0.0, 0.2, 0.5, 1.0 })
    {
        auto a = at ({ r, 0.5, 0.5, 0.5, false }); printf ("range %.1f, a 150 mV note dying, Hz every 100 ms:", r); a.process (0); printf (" (rest %.0f)", a.frequency());
        for (int i = 0; i < (int) (1.6 * fs); ++i) { a.process (0.15 * std::exp (-3.0 * i / fs) * std::sin (2 * M_PI * 110 * i / fs)); if (i % 9600 == 4800) printf (" %.0f", a.frequency()); } printf ("\n");
    }
    for (double s : { 0.0, 0.5, 1.0 }) for (double rnd : { 0.5, 1.0 })
    {
        auto a = at ({ 0.5, s, rnd, 0.4, true }); std::vector<double> f; double was = 0; int still = 0; bool counted = true;
        for (int i = 0; i < (int) (20 * fs); ++i) { a.process (0); if (i % 96) continue; const double q = a.frequency(); if (std::abs (q / was - 1) < 1e-4) { if (++still == 20 && ! counted) { f.push_back (q); counted = true; } } else { still = 0; counted = false; } was = q; }
        double lo = 1e9, hi = 0, m = 0; for (double q : f) { lo = std::min (lo, q); hi = std::max (hi, q); m += std::log (q) / f.size(); }
        printf ("speed %.1f random %.1f: %.2f a second (by hand %.2f), %.0f to %.0f Hz, middle %.0f:", s, rnd, f.size() / 20.0, a.stepsPerSecond(), lo, hi, std::exp (m)); for (int i = 0; i < 10 && i < (int) f.size(); ++i) printf (" %.0f", f[i]); printf ("\n");
    }
    {   double pk = 0, big = 0; auto a = at ({}); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.8, 1.0, 0.5 + 0.5 * std::sin (i / 9000.0), i / 9000 % 2 == 0 }); const double y = a.process (0); pk = std::max (pk, std::abs (y)); }
        printf ("everything moved in silence: %.3f mV\n", 1000 * pk);
        for (double r : { 48000.0, 96000.0, 192000.0, 384000.0 }) { RandomFilter b; b.set ({ 1.0, 1.0, 1.0, 1.0, true }); b.prepare (r); big = 0; for (int i = 0; i < (int) r; ++i) { const double y = b.process (std::sin (i * 2 * M_PI * 220 / r) > 0 ? 3.0 : -3.0); if (! (std::abs (y) < 1e3)) { printf ("BLOWN UP\n"); return 1; } big = std::max (big, std::abs (y)); } printf ("3 V square at %.0f kHz: %.1f V at most\n", r / 1000, big); } }
    for (bool h : { true, false }) { auto a = at ({ 0.5, 1.0, 0.8, 0.5, h }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("%s: %.1f %% at 96 kHz (%g)\n", h ? "steps" : "follower", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
