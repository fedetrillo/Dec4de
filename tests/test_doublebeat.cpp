// DoubleBeat measured: rest voltages, the sweep of the wah, level and distortion with every tone, SUSTAIN, moves in silence, cost
#include "../Source/dsp/DoubleBeat.h"
#include <chrono>
#include <cstdio>
using namespace decade; using P = DoubleBeat::Params;
static const double fs = 96000;
static DoubleBeat at (P p) { DoubleBeat a; a.set (p); a.prepare (fs); return a; }
struct R { double amp, rms, thd; double m[8]; };
static R tone (DoubleBeat a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.25 * fs); double c[8][2] {}, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 8; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    R r {}; double d = 0; for (int h = 1; h < 8; ++h) { r.m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += r.m[h] * r.m[h]; }
    r.amp = r.m[1]; r.rms = std::sqrt (std::max (0.0, sq - dc * dc)); r.thd = 100 * std::sqrt (d) / r.m[1]; return r;
}
int main()
{
    auto b = at ({}); b.process (0.0);
    printf ("fuzz: Q1 b %.2f e %.2f c %.2f | Q2 e %.2f c %.2f | Q3 b %.2f e %.2f c %.2f\n", b.volts (0, "b1"), b.volts (0, "e1"), b.volts (0, "c1"), b.volts (0, "e2"), b.volts (0, "c2"), b.volts (0, "b3"), b.volts (0, "e3"), b.volts (0, "c3"));
    printf ("wah: b %.3f e %.3f c %.2f | follower b %.2f e %.2f\n", b.volts (1, "b"), b.volts (1, "e"), b.volts (1, "c"), b.volts (1, "b2"), b.volts (1, "e2"));
    for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        const auto q = at ({ p, 0.7, 1, 0, false, true }); printf ("pedal %4.2f, dB at 2 mV:", p); double best = 0, bf = 0, all[60]; int n = 0;
        for (double f = 80; f < 8000; f *= std::pow (2.0, 1.0 / 6)) { all[n] = tone (q, f, 0.002).amp / 0.002; if (all[n] > best) { best = all[n]; bf = f; } ++n; }
        for (int i = 0; i < n; i += 3) printf (" %5.1f", 20 * std::log10 (all[i])); printf ("  peak %.0f Hz %.1f dB\n", bf, 20 * std::log10 (best));
    }
    const char* names[] { "sine", "square", "spikes" };
    for (bool w : { false, true }) for (int t = 0; t < 3; ++t) { printf ("wah %d %-6s 220 Hz:", w, names[t]); for (double x : { 0.0005, 0.002, 0.01, 0.1, 0.5 }) { auto r = tone (at ({ 0.4, 0.7, 1, 0, true, w, t }), 220, x); printf ("  %5.1f mV -> %5.0f mVrms thd %3.0f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n"); }
    for (double s : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { printf ("sustain %.2f:", s); for (double x : { 0.0002, 0.001, 0.005, 0.02, 0.1, 0.4 }) { auto r = tone (at ({ 0.4, s, 1, 0, true, false }), 220, x); printf ("  %5.1f -> %5.0f %3.0f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n"); }
    {   auto r = tone (at ({ 0.4, 0.7, 1, 0, true, false }), 220, 0.1); printf ("harmonics of 100 mV, dB:"); for (int h = 1; h < 8; ++h) printf (" %.0f", 20 * std::log10 (r.m[h] / r.m[1])); printf ("\n"); }
    {   auto q = at ({ 0.4, 0.7, 1, 0, false, false }); double d = 0; for (int i = 0; i < 5000; ++i) { const double x = std::sin (0.03 * i); d = std::max (d, std::abs (q.process (x) - x)); } printf ("both switches out, difference from the guitar: %g\n", d); }
    {   double pk = 0, step = 0, last = 0; auto q = at ({}); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 9000.0), 0.5 + 0.5 * std::sin (i / 7000.0), 0.5, 0, i / 12000 % 3 != 1, i / 17000 % 3 != 1, i / 9000 % 3 }); const double y = q.process (0); pk = std::max (pk, std::abs (y)); step = std::max (step, std::abs (y - last)); last = y; } printf ("everything moved in silence: %.2f mV, step %.3f mV\n", 1000 * pk, 1000 * step);
        P t0 { 0.1, 0.5, 0.5, 1.0, true, true }; auto t = at (t0); printf ("TOUCH on a dying note:"); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) t.set (t0); t.process (0.4 * std::exp (-2.0 * i / fs) * std::sin (0.0144 * i)); if (i % 19200 == 9600) printf (" %.2f", t.pushed()); } printf ("\n"); }
    for (int m = 0; m < 3; ++m) { auto q = at ({ 0.3, 0.7, 0.5, 0, m > 0, true }); double acc = 0, worst = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) { if (m == 2 && i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.7, 0.5, 0, true, true }); const double y = q.process (0.2 * std::sin (0.0144 * i)); acc += y; worst = std::max (worst, std::abs (y)); }
        printf ("%s: %.1f %% at 96 kHz (peak %.2f V, %g)\n", m == 0 ? "wah" : m == 1 ? "fuzz and wah" : "both, pedal moving", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), worst, acc); }
}
