// TubeScreamer against what its parts say: gain at 1 kHz and the 720 Hz corner, clipping level, TONE, cost
#include "../Source/dsp/TubeScreamer.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double amp, rms, thd; };
static R tone (TubeScreamer a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.2 * fs); double c[6][2] {}, sq = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (sq), 100 * std::sqrt (d) / m[1] };
}
static TubeScreamer at (double d, double t, double l) { TubeScreamer a; a.set ({ d, t, l }); a.prepare (fs); return a; }
// the same network by hand, small signal
static double paper (double f, double d, double t)
{
    using C = std::complex<double>; const C s (0, 2 * M_PI * f); auto par = [] (C a, C b) { return a * b / (a + b); };
    const double A = (std::pow (32.0, d) - 1) / 31, rd = 51e3 + 500e3 * A, x = 2 * t - 1, k = 0.5 + 0.5 * std::copysign (std::pow (std::abs (x), 0.32), x), ra = std::max (1.0, 20e3 * k), rb = std::max (1.0, 20e3 * (1 - k));
    const C hin = 470e3 / (472e3 + 1.0 / (s * 22e-9)) * 0.99 * (10e3 / (10e3 + 60.0 + 1.0 / (s * 1e-6))), g1 = 1.0 + par (rd, 1.0 / (s * 47e-12)) / (4.7e3 + 1.0 / (s * 47e-9));
    // the tone op-amp holds both ends of the pot at the same voltage
    const C zw = 220.0 + 1.0 / (s * 220e-9), v = 1.0 / (1.0 + zw * (1 / ra + 1 / rb)), ia = (1.0 - zw * (1 / ra + 1 / rb) * v) / ra, ib = (1.0 - zw * (1 / ra + 1 / rb) * v) / rb;
    const C p2 = (1.0 / 1050.0) / (1.0 / 1050.0 + s * 220e-9 + 1.0 / 10e3 + ia);
    return std::abs (hin * g1 * p2 * (1.0 + 1e3 * ib) * (100e3 / (101e3 + 50.0 + 1.0 / (s * 1e-6))));
}
int main()
{
    double worst = 0; printf ("small signal, dB (circuit / by hand)\n");
    for (double f : { 50., 100., 250., 720., 1500., 3000., 6000., 12000. }) { printf ("%6.0f", f); for (auto [d, t] : { std::pair { 0.0, 0.5 }, { 0.5, 0.0 }, { 0.5, 0.5 }, { 0.5, 1.0 }, { 1.0, 0.5 } }) { const double a = 20 * std::log10 (tone (at (d, t, 1), f, 1e-5).amp / 1e-5), b = 20 * std::log10 (paper (f, d, t)); worst = std::max (worst, std::abs (a - b)); printf ("  %5.1f/%5.1f", a, b); } printf ("\n"); }
    printf ("largest difference %.2f dB\n", worst);
    for (double d : { 0.0, 0.5, 1.0 }) { printf ("drive %4.1f:", 10 * d); for (double x : { 0.01, 0.05, 0.2, 0.5 }) { auto r = tone (at (d, 0.5, 1), 400, x); printf ("  %.2f V -> %.0f mVrms thd %.1f", x, 1000 * r.rms, r.thd); } printf ("\n"); }
    auto a = at (0.7, 0.5, 1); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
