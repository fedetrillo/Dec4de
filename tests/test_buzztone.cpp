// BuzzTone measured: rest voltages, level and distortion along DEPTH, response, how a dying note lets go, silence, cost
#include "../Source/dsp/BuzzTone.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double amp, rms, thd, h2, h3; };
static R tone (BuzzTone a, double f, double pk)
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
static BuzzTone at (double d) { BuzzTone a; a.set ({ d, 1.0 }); a.prepare (fs); return a; }
int main()
{
    for (double d : { 0.0, 0.5, 1.0 })
    {
        auto a = at (d); a.process (0.0); printf ("DEPTH %2.0f: Q1 b %.3f e %.3f c %.3f | Q2 b %.3f c %.3f | Q3 b %.3f c %.3f |", 10 * d, a.volts ("b1"), a.volts ("e1"), a.volts ("c1"), a.volts ("b2"), a.volts ("c2"), a.volts ("b3"), a.volts ("c3"));
        double pk = 0; for (int i = 0; i < 48000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf (" silence %.1g V\n     ", pk);
        for (double x : { 0.0005, 0.002, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at (d), 220, x); printf ("  %5.1f mV -> %3.0f mVrms thd %3.0f (h2 %.0f h3 %.0f)", 1000 * x, 1000 * r.rms, r.thd, r.h2, r.h3); } printf ("\n      gain dB with 0.1 mV:");
        for (double f : { 20.0, 40.0, 82.0, 220.0, 1000.0, 5000.0, 10000.0 }) printf ("  %.0f Hz %.1f", f, 20 * std::log10 (tone (at (d), f, 1e-4).amp / 1e-4));
        printf ("\n      a 110 Hz note dying from 0.3 V, 6 dB every 0.25 s, mVrms:"); auto b = at (d); double sq = 0; int n = 0; for (int i = 0; i < 3 * (int) fs; ++i) { const double t = i / fs, y = b.process (0.3 * std::pow (2.0, -4 * t) * std::sin (2 * M_PI * 110 * t)); sq += y * y; if (++n == (int) fs / 4) { printf (" %.0f", 1000 * std::sqrt (sq / n)); sq = 0; n = 0; } } printf ("\n");
    }
    auto a = at (1); double acc = 0, last = 0, jump = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
    auto q = at (0); for (int i = 0; i < (int) fs; ++i) { if (i % 32 == 0) q.set ({ i > 48000 ? 1.0 : 0.0, 1.0 }); const double y = q.process (0); if (i > 1000) jump = std::max (jump, std::abs (y - last)); last = y; } printf ("turning DEPTH in silence: biggest step %.1g V\n", jump);
}
