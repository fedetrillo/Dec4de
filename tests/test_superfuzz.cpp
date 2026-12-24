// SuperFuzz measured: rest voltages, the octave against the note along OCTAVE and level, the two tones, how a dying note lets go, silence, cost
#include "../Source/dsp/SuperFuzz.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double rms, h[6]; };
static R tone (SuperFuzz a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (1.0 * fs); double c[6][2] {}, sq = 0, dc = 0; R r {};
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    for (int h = 1; h < 6; ++h) r.h[h] = std::hypot (c[h][0], c[h][1]);
    r.rms = std::sqrt (std::max (0.0, sq - dc * dc)); return r;
}
static SuperFuzz at (double bal, double exp, double oct, bool scoop) { SuperFuzz a; a.set ({ bal, exp, oct, scoop }); a.prepare (fs); return a; }
static double db (double v) { return 20 * std::log10 (std::max (v, 1e-9)); }
int main()
{
    {
        auto a = at (1, 1, 1, true); a.process (0); printf ("rest: Q1 b %.2f e %.2f c %.2f | Q2 e %.2f | Q3 b %.2f e %.2f c %.2f | Q4 b %.3f Q5 b %.3f e %.3f c %.2f | Q6 b %.2f e %.2f c %.2f\n", a.volts (0, "b1"), a.volts (0, "e1"), a.volts (0, "c1"), a.volts (0, "e2"), a.volts (1, "b3"), a.volts (1, "e3"), a.volts (1, "c3"), a.volts (1, "b4"), a.volts (1, "b5"), a.volts (1, "e"), a.volts (1, "c"), a.volts (2, "b6"), a.volts (2, "e6"), a.volts (2, "c6"));
        double pk = 0; for (int i = 0; i < 96000; ++i) pk = std::max (pk, std::abs (a.process (0.0))); printf ("silence: %.1g V, %.1g V at the end\n", pk, a.process (0.0));
    }
    for (double o : { 0.0, 0.3, 0.6, 0.9, 1.0 }) { printf ("OCTAVE %2.0f, 330 Hz:", 10 * o); for (double x : { 0.003, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at (1, 1, o, false), 330, x); printf ("  %4.0f mV -> %4.0f mVrms, h1/h2 %5.1f dB", 1000 * x, 1000 * r.rms, db (r.h[1] / r.h[2])); } printf ("\n"); }
    for (double e : { 0.0, 0.5, 1.0 }) { printf ("EXPANDER %2.0f:", 10 * e); for (double x : { 0.003, 0.01, 0.03, 0.1, 0.3 }) printf ("  %4.0f mV -> %4.0f mVrms", 1000 * x, 1000 * tone (at (1, e, 1, false), 330, x).rms); printf ("\n"); }
    for (bool s : { false, true }) { printf (s ? "scoop:" : "full: "); for (double f : { 41.0, 82.0, 165.0, 330.0, 660.0, 1320.0, 2640.0, 5280.0 }) printf ("  %5.0f Hz %5.1f", f, db (tone (at (1, 0, 0, s), f, 2e-4).h[1] / 2e-4)); printf (" dB\n"); }
    { auto a = at (1, 1, 1, true); double sq = 0; int n = 0; printf ("a 110 Hz note dying from 0.3 V, 6 dB every 0.25 s, mVrms:"); for (int i = 0; i < 4 * (int) fs; ++i) { const double t = i / fs, y = a.process (0.3 * std::pow (2.0, -4 * t) * std::sin (2 * M_PI * 110 * t)); sq += y * y; if (++n == (int) fs / 4) { printf (" %.0f", 1000 * std::sqrt (sq / n)); sq = 0; n = 0; } } printf ("\n"); }
    { auto a = at (0.5, 1, 1, true); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
    { auto a = at (0.5, 1, 0, true); double last = 0, jump = 0; for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 32 == 0) a.set ({ 0.5, 1.0, i > 48000 ? 1.0 : 0.0, i / 24000 % 2 == 0 }); const double y = a.process (0); jump = std::max (jump, std::abs (y - last)); last = y; } printf ("turning OCTAVE and TONE in silence: biggest step %.1g V\n", jump); }
}
