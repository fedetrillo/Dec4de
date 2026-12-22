// SquareWave measured: gain along INTENSITY, distortion, bandwidth, slewing, silence after a reset, cost
#include "../Source/dsp/SquareWave.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double fs = 96000;
struct R { double amp, rms, thd, h2, h3; };
static R tone (SquareWave a, double f, double pk)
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
static SquareWave at (double o, double i) { SquareWave a; a.set ({ o, i }); a.prepare (fs); return a; }
int main()
{
    for (double rate : { 96000.0, 384000.0 })
    {
        fs = rate; printf ("---- %.0f Hz\n", rate);
        for (double i : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { printf ("intensity %4.1f:", 10 * i); for (double x : { 0.0005, 0.01, 0.05, 0.3 }) { auto r = tone (at (1, i), 220, x); printf ("  %5.1f mV -> %3.0f mVrms (x%.1f) thd %2.0f", 1000 * x, 1000 * r.rms, r.amp / x, r.thd); } printf ("\n"); }
        printf ("response at 0.1 mV, dB re 400 Hz, intensity 0 / 5 / 10\n"); double ref[3]; for (int k = 0; k < 3; ++k) ref[k] = tone (at (1, k * 0.5), 400, 1e-4).amp;
        for (double f : { 30., 80., 200., 1000., 3000., 6000., 12000. }) { printf ("%6.0f", f); for (int k = 0; k < 3; ++k) printf ("%7.1f", 20 * std::log10 (tone (at (1, k * 0.5), f, 1e-4).amp / ref[k])); printf ("\n"); }
        auto a = at (1, 1); double most = 0, last = 0, pk = 0; for (int n = 0; n < (int) (0.2 * fs); ++n) { a.process (0.3 * std::sin (2 * M_PI * 1000 * n / fs)); most = std::max (most, std::abs (a.opamp() - last) * fs * 1e-6); last = a.opamp(); }
        a.reset(); for (int n = 0; n < 20000; ++n) pk = std::max (pk, std::abs (a.process (0.0))); printf ("fastest slope %.2f V/us, silence after reset %.1g V\n", most, pk);
        double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int n = 0; n < (int) fs; ++n) acc += a.process (0.2 * std::sin (0.0144 * n));
        printf ("cost %.1f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
    }
}
