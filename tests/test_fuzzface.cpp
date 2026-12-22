// FuzzFace measured: rest voltages along BIAS, gain and distortion, FUZZ, the two outputs, silence after a reset, cost
#include "../Source/dsp/FuzzFace.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double amp, rms, thd, h2, h3; };
static R tone (FuzzFace a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.4 * fs); double c[6][2] {}, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (std::max (0.0, sq - dc * dc)), 100 * std::sqrt (d) / m[1], 100 * m[2] / m[1], 100 * m[3] / m[1] };
}
static FuzzFace at (double v, double f, double b, bool proper = false) { FuzzFace a; a.set ({ v, f, b }); a.prepare (fs, proper); return a; }
int main()
{
    for (double b : { 0.0, 0.3, 0.55, 0.8, 1.0 })
    {
        auto a = at (1, 1, b); a.process (0.0); printf ("bias %4.1f: Q1 b %.3f c %.3f | Q2 e %.3f c %.2f |", 10 * b, a.volts ("b1"), a.volts ("c1"), a.volts ("e2"), a.volts ("c2"));
        double pk = 0; for (int i = 0; i < 24000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf (" silence %.1g V |", pk);
        for (double x : { 0.002, 0.01, 0.05, 0.3 }) { auto r = tone (a, 220, x); printf ("  %3.0f mV -> %3.0f mVrms thd %2.0f (h2 %2.0f h3 %2.0f)", 1000 * x, 1000 * r.rms, r.thd, r.h2, r.h3); } printf ("\n");
    }
    for (double f : { 0.0, 0.5, 0.9, 1.0 }) { auto a = at (1, f, 1); printf ("fuzz %4.1f:", 10 * f); for (double x : { 0.002, 0.01, 0.05, 0.3 }) { auto r = tone (a, 220, x); printf ("  %3.0f mV -> %3.0f mVrms thd %2.0f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n"); }
    printf ("response at 1 mV, dB re 1 kHz: Hz, chaos vol 10, chaos vol 5, proper vol 10, proper vol 5\n"); FuzzFace a[4] { at (1, 1, 1), at (0.5, 1, 1), at (1, 1, 1, true), at (0.5, 1, 1, true) }; double ref = tone (a[0], 1000, 0.001).amp;
    for (double f : { 30., 80., 200., 500., 1000., 4000., 12000. }) { printf ("%6.0f", f); for (auto& s : a) printf ("%7.1f", 20 * std::log10 (tone (s, f, 0.001).amp / ref)); printf ("\n"); }
    double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a[0].process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
