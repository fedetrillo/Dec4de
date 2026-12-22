// ThreeVolt measured: rest voltages, level and distortion along FUZZ and HEAT, how a dying note lets go, silence, cost
#include "../Source/dsp/ThreeVolt.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double amp, rms, thd, h2, h3; };
static R tone (ThreeVolt a, double f, double pk)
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
static ThreeVolt at (double f, double h = 0.5) { ThreeVolt a; a.set ({ f, 1.0, h }); a.prepare (fs); return a; }
int main()
{
    for (double h : { 0.0, 0.5, 1.0 }) for (double f : { 0.0, 0.5, 1.0 })
    {
        auto a = at (f, h); a.process (0.0); printf ("HEAT %2.0f FUZZ %2.0f: Q1 b %.3f e %.3f | Q2 b %.3f c %.3f | Q3 b %.3f c %.3f |", 10 * h, 10 * f, a.volts ("b1"), a.volts ("e1"), a.volts ("b2"), a.volts ("c2"), a.volts ("b3"), a.volts ("c3"));
        double pk = 0; for (int i = 0; i < 48000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf (" silence %.1g V\n     ", pk);
        for (double x : { 0.002, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at (f, h), 220, x); printf ("  %4.0f mV -> %3.0f mVrms thd %3.0f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n");
        printf ("      a 110 Hz note dying from 0.3 V, 6 dB every 0.25 s, mVrms:"); auto b = at (f, h); double sq = 0; int n = 0; for (int i = 0; i < 2 * (int) fs; ++i) { const double t = i / fs, y = b.process (0.3 * std::pow (2.0, -4 * t) * std::sin (2 * M_PI * 110 * t)); sq += y * y; if (++n == (int) fs / 5) { printf (" %.0f", 1000 * std::sqrt (sq / n)); sq = 0; n = 0; } } printf ("\n");
    }
    auto a = at (1); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
