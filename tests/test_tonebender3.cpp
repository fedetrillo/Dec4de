// ToneBender3 measured: rest voltages, gain and distortion against level and FUZZ, TONE, a decaying note, cost
#include "../Source/dsp/ToneBender3.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
using P = ToneBender3::Params;
static const double fs = 96000;
struct R { double amp, rms, thd, h2, h3; };
static R tone (ToneBender3 a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.4 * fs); double c[6][2] {}, sq = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6]; for (int h = 1; h < 6; ++h) m[h] = std::hypot (c[h][0], c[h][1]);
    return { m[1], std::sqrt (sq), 100 * std::sqrt (m[2] * m[2] + m[3] * m[3] + m[4] * m[4] + m[5] * m[5]) / m[1], 100 * m[2] / m[1], 100 * m[3] / m[1] };
}
static ToneBender3 at (P p) { ToneBender3 a; a.set (p); a.prepare (fs); return a; }
int main()
{
    { auto a = at ({}); a.process (0.0); printf ("rest: Q1 b %.2f e %.2f | c %.2f | Q2 e %.2f | Q3 b %.3f c %.2f | divider %.2f   (GGG: 1.7 1.6 | 3.4 | 1.4 | 0.02 4.2)\n", a.volts ("b1"), a.volts ("e1"), a.volts ("c"), a.volts ("e2"), a.volts ("b3"), a.volts ("c3"), a.volts ("m"));
      double pk = 0; for (int i = 0; i < 48000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf ("silence after reset: %.2g V\n", pk); }
    for (double f : { 0.0, 0.5, 1.0 })
    {
        printf ("fuzz %4.1f:", f * 10); auto a = at ({ 1.0, 0.5, f });
        for (double x : { 0.001, 0.003, 0.01, 0.05, 0.2, 0.5 }) { auto r = tone (a, 220, x); printf ("  %3.0f mV -> %4.0f mVrms thd %3.0f (h2 %3.0f h3 %3.0f)", 1000 * x, 1000 * r.rms, r.thd, r.h2, r.h3); }
        printf ("\n");
    }
    printf ("TONE, 1 mV, fuzz 5, dB re 1 kHz at 5\n   Hz"); std::vector<ToneBender3> as; for (double t : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { as.push_back (at ({ 1.0, t, 0.5 })); printf ("%8.2f", t); }
    const double ref = tone (as[2], 1000, 0.001).amp; printf ("\n");
    for (double f : { 40., 80., 160., 320., 640., 1000., 2000., 4000., 8000., 14000. }) { printf ("%5.0f", f); for (auto& a : as) printf ("%8.1f", 20 * std::log10 (tone (a, f, 0.001).amp / ref)); printf ("\n"); }
    auto a = at ({ 1.0, 0.5, 0.7 }); double acc = 0; const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < (int) fs * 2; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost: %.1f %% of a core per channel at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
