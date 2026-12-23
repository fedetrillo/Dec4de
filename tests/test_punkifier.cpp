// Punkifier measured: rest voltages, each side against level, SLAM, SPIKES, how a note dies, silence, cost
#include "../Source/dsp/Punkifier.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double rms, h[8]; };
static R tone (Punkifier a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) fs; double c[8][2] {}, sq = 0, dc = 0; R r {};
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 8; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    for (int h = 1; h < 8; ++h) r.h[h] = std::hypot (c[h][0], c[h][1]);
    r.rms = std::sqrt (std::max (0.0, sq - dc * dc)); return r;
}
static Punkifier at (double punk, double slam, double spikes, double menace) { Punkifier a; a.set ({ punk, slam, spikes, menace }); a.prepare (fs); return a; }
static double db (double v) { return 20 * std::log10 (std::max (v, 1e-9)); }
int main()
{
    {
        auto a = at (0.5, 1, 0.5, 1); a.process (0); printf ("rest: Q59 b %.3f c %.2f | Q58 b %.3f c %.2f | wiper %.2g\n", a.volts ("b1"), a.volts ("c1"), a.volts ("b2"), a.volts ("c2"), a.volts ("w"));
        double pk = 0; for (int i = 0; i < 96000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf ("silence: %.1g V\n", pk);
    }
    for (double p : { 0.0, 0.5, 1.0 }) { printf ("PUNK %2.0f, 220 Hz:", 10 * p); for (double x : { 0.003, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at (p, 0.6, 0.5, 1), 220, x); printf ("  %4.0f mV -> %4.0f mVrms, h2 %3.0f h3 %3.0f h7 %3.0f", 1000 * x, 1000 * r.rms, db (r.h[2] / r.h[1]), db (r.h[3] / r.h[1]), db (r.h[7] / r.h[1])); } printf ("\n"); }
    printf ("SLAM, gain at 1 kHz up to MENACE:"); for (double s : { 0.0, 0.25, 0.5, 0.75, 1.0 }) printf ("  %.0f: %.1f", 10 * s, tone (at (1, s, 0.5, 1), 1000, 5e-4).h[1] / 5e-4); printf ("\n");
    for (double s : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { printf ("SPIKES %4.1f, distortion side:", 10 * s); for (double f : { 82.0, 165.0, 330.0, 660.0, 1320.0, 2640.0, 5280.0, 10560.0 }) printf ("  %5.0f Hz %5.1f", f, db (tone (at (1, 0, s, 1), f, 0.02).h[1] / 0.02)); printf (" dB\n"); }
    for (double p : { 0.0, 0.5, 1.0 }) { auto a = at (p, 0.6, 0.5, 1); double sq = 0; int n = 0; printf ("PUNK %2.0f, 110 Hz dying from 0.3 V, 6 dB every 0.25 s, mVrms:", 10 * p); for (int i = 0; i < 4 * (int) fs; ++i) { const double t = i / fs, y = a.process (0.3 * std::pow (2.0, -4 * t) * std::sin (2 * M_PI * 110 * t)); sq += y * y; if (++n == (int) fs / 4) { printf (" %.0f", 1000 * std::sqrt (sq / n)); sq = 0; n = 0; } } printf ("\n"); }
    { auto a = at (0.5, 0.6, 0.5, 0.5); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
    { auto a = at (0, 0, 0, 1); double last = 0, jump = 0; for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 32 == 0) { const double t = i / 24000 % 2; a.set ({ t, t, t, 1 }); } const double y = a.process (0); jump = std::max (jump, std::abs (y - last)); last = y; } printf ("turning the pots in silence: biggest step %.1g V\n", jump); }
}
