// ReverseFuzz measured: rest voltages and gain against the reverse beta, then FUZZ, TONE, silence and cost at the chosen one
#include "../Source/dsp/ReverseFuzz.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static double rmsOf (ReverseFuzz a, double f, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.5 * fs); double s = 0, c = 0, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i) { const double w = 2 * M_PI * cyc * i / N, y = a.process (pk * std::sin (w)); if (i >= pre) { dc += y / N; sq += y * y / N; s += y * std::sin (w) * 2 / N; c += y * std::cos (w) * 2 / N; } }
    const double all = std::max (0.0, sq - dc * dc), fund = 0.5 * (s * s + c * c); if (thd) *thd = 100 * std::sqrt (std::max (0.0, all - fund) / fund);
    return std::sqrt (all);
}
static ReverseFuzz at (double f, double t, double v, double beta = 4.0) { ReverseFuzz a; a.set ({ f, t, v }); a.prepare (fs, beta); return a; }
int main()
{
    {   // in pieces against all at once, over the same quarter second of a decaying chord
        ReverseFuzz p, w; p.set ({ 0.8, 0.6, 1 }); w.set ({ 0.8, 0.6, 1 }); auto t0 = std::chrono::steady_clock::now(); p.prepare (fs); printf ("prepare %.0f ms\n", 1000 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); w.prepare (fs, 4.0, true);
        double d = 0, s = 0; for (int i = 0; i < 24000; ++i) { const double t = i / fs, x = 0.15 * std::exp (-8 * t) * (std::sin (691 * t) + std::sin (1036 * t)), a = p.process (x), b = w.process (x); if (i > 2400) { d += (a - b) * (a - b); s += b * b; } }
        printf ("pieces against whole: %.1f dB\n", 10 * std::log10 (d / s));
    }
    for (double b : { 2.5, 4.0, 6.0 })
    {
        auto a = at (1, 0.5, 1, b); a.process (0); printf ("beta %4.1f: o", b); for (int n = 1; n < 8; ++n) printf (" %.2f", a.volts ("o" + std::to_string (n))); printf (" |");
        for (double x : { 0.001, 0.01, 0.05, 0.3 }) { double t; const double r = rmsOf (a, 220, x, &t); printf (" %3.0f mV -> %4.0f mV thd %3.0f", 1000 * x, 1000 * r, t); } printf ("\n");
    }
    for (double f : { 0.0, 0.5, 0.8, 0.95, 1.0 }) { auto a = at (f, 0.5, 1); printf ("fuzz %4.1f:", 10 * f); for (double x : { 0.001, 0.01, 0.05, 0.3 }) { double t; const double r = rmsOf (a, 220, x, &t); printf (" %3.0f mV -> %4.0f mV thd %3.0f", 1000 * x, 1000 * r, t); }
        double pk = 0; for (int i = 0; i < 48000; ++i) pk = std::max (pk, std::abs (a.process (0))); printf (" | silence %.1g V\n", pk); }
    printf ("0.2 mV in, dB re 1 kHz at tone 5: Hz, tone 0, 5, 10\n"); ReverseFuzz a[3] { at (1, 0, 1), at (1, 0.5, 1), at (1, 1, 1) }; const double ref = rmsOf (a[1], 1000, 0.0002);
    for (double f : { 40., 80., 200., 500., 1000., 2000., 4000., 10000. }) { printf ("%6.0f", f); for (auto& s : a) printf ("%7.1f", 20 * std::log10 (rmsOf (s, f, 0.0002) / ref)); printf ("\n"); }
    double acc = 0; auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a[1].process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
