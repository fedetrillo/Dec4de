// FuzzWahRepeat measured: rest voltages, the sweep of the wah, level and distortion with and without the fuzz, the chopper, moves, cost
#include "../Source/dsp/FuzzWahRepeat.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static FuzzWahRepeat at (FuzzWahRepeat::Params p) { FuzzWahRepeat a; a.set (p); a.prepare (fs); return a; }
struct R { double amp, rms, thd; };
static R tone (FuzzWahRepeat a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.25 * fs); double c[6][2] {}, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (std::max (0.0, sq - dc * dc)), 100 * std::sqrt (d) / m[1] };
}
int main()
{
    auto a = at ({}); a.set ({ 0.5, 0.5, 0.5, 0, true }); a.process (0.0); auto b = at ({ 0.5, 0.5, 0.5, 0, true }); b.process (0.0);
    printf ("fuzz: Q1 b %.2f e %.2f c %.2f | Q2 b %.3f c %.3f | Q3 b %.3f c %.3f\n", b.volts (1, "b1"), b.volts (1, "e1"), b.volts (1, "c1"), b.volts (1, "b2"), b.volts (1, "c2"), b.volts (1, "b3"), b.volts (1, "c3"));
    printf ("wah: supply %.2f fuzz supply %.2f | b %.3f e %.3f c %.2f | follower b %.2f e %.2f\n", b.volts (3, "s"), b.volts (3, "sf"), b.volts (3, "b"), b.volts (3, "e"), b.volts (3, "c"), b.volts (3, "b2"), b.volts (3, "e2"));
    for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        const auto q = at ({ p }); printf ("pedal %4.2f, dB at 20 mV:", p); double best = 0, bf = 0, all[60]; int n = 0;
        for (double f = 80; f < 8000; f *= std::pow (2.0, 1.0 / 6)) { all[n] = tone (q, f, 0.002).amp / 0.002; if (all[n] > best) { best = all[n]; bf = f; } ++n; }
        for (int i = 0; i < n; i += 3) printf (" %5.1f", 20 * std::log10 (all[i])); printf ("  peak %.0f Hz %.1f dB\n", bf, 20 * std::log10 (best));
    }
    for (bool fz : { false, true }) for (double bal : { 0.0, 0.5, 1.0 }) { if (! fz && bal > 0) continue; printf ("fuzz %d balance %.1f, 220 Hz:", fz, bal); for (double x : { 0.002, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at ({ 0.3, bal, 0.5, 0, fz }), 220, x); printf ("  %4.0f mV -> %4.0f mVrms thd %3.0f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n"); }
    for (double s : { 0.0, 0.3, 0.4, 0.5, 0.6, 0.7, 1.0 }) 
    {
        auto q = at ({ 0.5, 0.5, s }); const int n = (int) (12 * q.steps()); int turns = 0, first = 0, last = 0, shut = 0; bool was = false;
        for (int i = 0; i < n; ++i) { const bool on = q.shunt() > 1e-3; if (i > n / 3) { shut += on; if (on && ! was) { if (turns++ == 0) first = i; last = i; } } was = on; }
        printf ("speed %.2f: %.2f Hz, shut %.0f %%\n", s, (turns - 1) * q.steps() / (last - first), 150.0 * shut / n);
    }
    {   auto q = at ({ 0.3, 0.5, 0.5, 0, false, true }); printf ("chopped 220 Hz, dB every 25 ms:"); double sq = 0; for (int i = 0; i < (int) (1.6 * fs); ++i) { const double y = q.process (0.1 * std::sin (2 * M_PI * 220 * i / fs)); sq += y * y; if (i % 2400 == 2399) { if (i > 0.6 * fs) printf (" %.0f", 10 * std::log10 (sq / 2400 + 1e-12)); sq = 0; } } printf ("\n");
        auto z = at ({ 0.3, 0.5, 0.5, 0, false, true }); double pk = 0; for (int i = 0; i < 2 * (int) fs; ++i) pk = std::max (pk, std::abs (z.process (0))); printf ("its own ticks in silence: %.1f mV\n", 1000 * pk); }
    {   double pk = 0; auto q = at ({ 0.3 }); for (int i = 0; i < (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 9000.0), 0.5, 0.5, 0, i / 12000 % 2 == 1, i > 48000 }); const double y = q.process (0); pk = std::max (pk, std::abs (y)); } printf ("everything moved in silence: %.1f mV\n", 1000 * pk);
        auto t = at ({ 0.1, 0.5, 0.5, 1.0 }); printf ("TOUCH on a dying note:"); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) t.set ({ 0.1, 0.5, 0.5, 1.0 }); t.process (0.4 * std::exp (-2.0 * i / fs) * std::sin (0.0144 * i)); if (i % 19200 == 9600) printf (" %.2f", t.pushed()); } printf ("\n"); }
    for (int m = 0; m < 3; ++m) { auto q = at ({ 0.3, 0.5, 0.5, 0, m > 0, m > 1 }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) { if (m == 2 && i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.5, 0.5, 0, true, true }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
        printf ("%s: %.1f %% at 96 kHz (%g)\n", m == 0 ? "wah" : m == 1 ? "fuzz and wah" : "everything, pedal moving", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
