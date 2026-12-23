// ChainSaw against what its parts say: COLOR MIX by hand, resting voltages, gain, clipping, the lever while it sounds, cost
#include "../Source/dsp/ChainSaw.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade; using C = std::complex<double>;
static const double fs = 96000;
static ChainSaw at (double dist, double low, double high, bool old) { ChainSaw a; a.set ({ 1.0, low, high, dist, old }); a.prepare (fs); return a; }
struct R { double amp, rms; };
template <typename F> static R tone (F f, double hz, double pk)
{
    const int cyc = std::max (4, (int) (hz * 0.1)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.3 * fs); double s = 0, c = 0, q = 0;
    for (int i = 0; i < pre + N; ++i) { const double w = 2 * M_PI * cyc * i / N, y = f (pk * std::sin (w)); if (i >= pre) { s += y * std::sin (w) * 2 / N; c += y * std::cos (w) * 2 / N; q += y * y / N; } }
    return { std::hypot (s, c), std::sqrt (q) };
}
// the equaliser by hand: ideal op-amp, so both its inputs are at the same voltage
static double paper (double f, double lo, double hi, bool old)
{
    const C s (0, 2 * M_PI * f); auto coil = [&] (double c, double cg, double r, double rb, double g) { const C h = rb / (rb + 1.0 / (s * cg)), y = 1.0 / (rb + 1.0 / (s * cg)) + (1.0 - g * h) / r; return 1.0 / (s * c) + 1.0 / y; };
    const double e = old ? 10e3 : 5e3; const C zl = old ? coil (1.5e-6, 68e-9, 330, 100e3, 1) : coil (1.5e-6, 68e-9, 398, 100e3, 0.993);
    const C h1 = old ? coil (0.15e-6, 6.8e-9, 330, 82e3, 1) : coil (39e-9, 8.2e-9, 1068, 100e3, 0.993), h2 = old ? coil (0.1e-6, 4.7e-9, 330, 100e3, 1) : coil (22e-9, 1.2e-9, 398, 100e3, 0.993);
    C up = 0, un = 0; for (auto [k, z] : { std::pair<double, C> { lo, zl }, { hi, h1 * h2 / (h1 + h2) } }) { const double a = 1 + e * k, b = 1 + e * (1 - k); const C w = (1 / a + 1 / b) / (1 / a + 1 / b + 1.0 / z); up += (1.0 - w) / a; un += (1.0 - w) / b; }
    const C zf = 1.0 / (1 / 3.3e3 + s * (old ? 47e-12 : 10e-9)), v = 1.0 / (1.0 + 3.3e3 * up), o = v * (1.0 + zf * un);
    return std::abs (o * (old ? 10e3 / (20e3 + 1.0 / (s * 10e-6)) : 50e3 / (50e3 + 1.0 / (s * 1e-6))));
}
int main()
{
    double worst = 0;
    for (bool old : { false, true })
    {
        printf ("%s COLOR MIX, dB (circuit / by hand): low high = 5 5, 10 5, 5 10, 10 10, 0 0\n", old ? "83" : "93");
        for (double f : { 40., 87., 200., 500., 900., 1300., 2500., 5000., 9000. })
        {
            printf ("%6.0f", f);
            for (auto [l, h] : { std::pair { .5, .5 }, { 1., .5 }, { .5, 1. }, { 1., 1. }, { 0., 0. } }) { auto a = at (0.5, l, h, old); const double x = 20 * std::log10 (tone ([&] (double v) { return a.colorMix (old, v); }, f, 1e-3).amp / 1e-3), y = 20 * std::log10 (paper (f, l, h, old)); worst = std::max (worst, std::abs (x - y)); printf ("  %5.1f/%5.1f", x, y); }
            printf ("\n");
        }
    }
    printf ("largest difference %.2f dB\n", worst);
    { auto a = at (1, .5, .5, true); a.process (0); for (auto* n : { "va", "b1", "e1", "c1", "b2", "e2", "c2" }) printf ("%s %.2f V  ", n, a.volts (n)); printf ("\n"); }
    for (bool old : { false, true }) for (double d : { 0., .25, .5, 1. })
    {
        printf ("%s dist %4.1f:", old ? "83" : "93", 10 * d); int it = 0;
        for (double x : { 1e-5, 1e-3, 0.01, 0.05, 0.2, 0.5 }) { auto a = at (d, .5, .5, old); auto r = tone ([&] (double v) { const double y = a.process (v); it = std::max (it, a.iterations()); return y; }, 400, x); printf ("  %g V: %.2f mVrms", x, 1000 * r.rms); }
        printf ("  most steps %d\n", it);
    }
    for (bool old : { false, true }) { auto a = at (1, 1, 1, old); double m = 0; for (int i = 0; i < 96000; ++i) m = std::max (m, std::abs (a.process (0))); printf ("silence, everything up: %g V\n", m); }
    { auto a = at (.7, .5, .5, false); double last = 0, jump[2] {}; for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 32 == 0) a.set ({ 1, .5, .5, .7, i > 2 * fs && (i / 24000) % 2 == 1 }); const double y = a.process (0.1 * std::sin (0.01 * i)); if (i > 1000) { auto& j = jump[i > 2 * fs]; j = std::max (j, std::abs (y - last)); } last = y; } printf ("biggest step: 93 alone %.3f V, moving the lever %.3f V\n", jump[0], jump[1]); }
    for (bool old : { false, true }) { auto a = at (.8, .8, .8, old); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("%s cost %.1f %% per channel at 96 kHz (%g)\n", old ? "83" : "93", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
