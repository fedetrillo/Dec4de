// StarvedDrive against what its parts say: resting voltages, the op-amp and the tone controls by hand, clipping, the knobs while it sounds, cost
#include "../Source/dsp/StarvedDrive.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade; using C = std::complex<double>;
static StarvedDrive at (double drive, double hi, double lo, double fs = 96000) { StarvedDrive a; a.set ({ 1.0, hi, lo, drive }); a.prepare (fs); return a; }
struct R { double amp, rms, out, h2, h3; };
static R tone (StarvedDrive a, double f, double pk, double fs = 96000)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.4 * fs); double c[4][2] {}, o[2] {}, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { sq += y * y / N; dc += y / N; for (int h = 1; h < 4; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; if (h == 1) { o[0] += a.driven() * std::sin (w) * 2 / N; o[1] += a.driven() * std::cos (w) * 2 / N; } } }
    }
    auto m = [&] (int h) { return std::hypot (c[h][0], c[h][1]); };
    return { m (1), std::sqrt (std::max (0.0, sq - dc * dc)), std::hypot (o[0], o[1]), 100 * m (2) / m (1), 100 * m (3) / m (1) };
}
static double opamp (double f, double drive)
{
    const C s (0, 2 * M_PI * f); const double r = 50 + 500e3 * (std::pow (32.0, drive) - 1) / 31;
    return std::abs (1e6 / (1.011e6 + 1.0 / (s * 33e-9)) * (1.0 / (1.0 / r + s * 120e-12)) / (1.5e3 + 1.0 / (s * 5e-6)));
}
// from the second plate to the output, the plate as a source of zs: five nodes solved by hand (Gauss)
static double stack (double f, double hi, double lo, double zs)
{
    const C s (0, 2 * M_PI * f); C g[6][7] {}; enum { P, T, W, M, S, Q };
    auto y = [&] (int a, int b, C v) { g[a][a] += v; if (b >= 0) { g[b][b] += v; g[a][b] -= v; g[b][a] -= v; } }; auto r = [] (double x) { return 1.0 / std::max (50.0, x); };
    y (P, -1, 1 / zs); g[P][6] = 1 / zs; y (P, T, s * 330e-12); y (T, W, r (500e3 * (1 - hi))); y (W, M, r (500e3 * hi) + 1 / 220e3); y (W, -1, 1e-5);
    y (P, S, 1 / 22e3); y (S, M, s * 100e-9); y (S, Q, s * 47e-9); y (Q, -1, s * 47e-9); y (M, Q, r (100e3 * lo)); y (Q, -1, 1 / 2.2e3);
    for (int i = 0; i < 6; ++i) for (int k = 0; k < 6; ++k) if (k != i) { const C q = g[k][i] / g[i][i]; for (int j = 0; j < 7; ++j) g[k][j] -= q * g[i][j]; }
    return std::abs (g[W][6] / g[W][W]);
}
int main()
{
    { auto a = at (.5, .5, .5); a.process (0); using D = StarvedDrive; printf ("at rest, from V-: grid 1 %.3f V, plate 1 %.2f V, grid 2 %.3f V, plate 2 %.2f V, output %g V\n", a.volts (D::G1), a.volts (D::P1), a.volts (D::G2), a.volts (D::P2), a.volts (D::Out)); }
    double worst = 0; printf ("the op-amp, dB (circuit / by hand), drive 0 5 10\n");
    for (double f : { 40., 100., 400., 1000., 2650., 6000., 12000. }) { printf ("%6.0f", f); for (double d : { 0., .5, 1. }) { const double x = 20 * std::log10 (tone (at (d, .5, .5), f, 1e-5).out / 1e-5), y = 20 * std::log10 (opamp (f, d)); worst = std::max (worst, std::abs (x - y)); printf ("  %5.1f/%5.1f", x, y); } printf ("\n"); }
    printf ("largest difference %.2f dB\n", worst);
    // the plate's own resistance from the model at its resting point
    double gm, rp; { auto a = at (.5, .5, .5); a.process (0); double gg, gp; suprem::korenD (suprem::ECC83, a.volts (StarvedDrive::G2), a.volts (StarvedDrive::P2), gg, gp); gm = gg; rp = 1 / (gp + 1 / 68e3); } printf ("second valve: %.0f uA/V, source %.1fk, gain %.1f\n", gm * 1e6, rp / 1e3, gm * rp);
    printf ("HI and LO, dB (circuit / by hand; 1 kHz at 5 5 is 0): hi lo = 5 5, 10 5, 0 5, 5 10, 5 0\n"); worst = 0;
    auto whole = [&] (double f, double h, double l) { auto a = tone (at (.3, h, l), f, 1e-5); const C s (0, 2 * M_PI * f); return a.amp / a.out; };
    // what lies between the op-amp and the second plate does not move with the knobs: divide it out at 5 5
    for (double f : { 50., 100., 250., 500., 1000., 2500., 5000., 10000. })
    {
        const double base = whole (f, .5, .5) / stack (f, .5, .5, rp); printf ("%6.0f", f);
        for (auto [h, l] : { std::pair { .5, .5 }, { 1., .5 }, { 0., .5 }, { .5, 1. }, { .5, 0. } }) { const double x = 20 * std::log10 (whole (f, h, l) / base), y = 20 * std::log10 (stack (f, h, l, rp)); worst = std::max (worst, std::abs (x - y)); printf ("  %5.1f/%5.1f", x, y); }
        printf ("   (all of it %5.1f dB)\n", 20 * std::log10 (whole (f, .5, .5)));
    }
    printf ("largest difference %.2f dB\n", worst);
    for (double d : { 0., .25, .5, .75, 1. }) { printf ("drive %4.1f:", 10 * d); for (double x : { 1e-3, 0.01, 0.05, 0.2, 0.5 }) { auto r = tone (at (d, .5, .5), 400, x); printf ("  %g V: %.0f mV h2 %.0f%% h3 %.0f%%", x, 1000 * r.rms, r.h2, r.h3); } printf ("\n"); }
    for (double d : { .5, 1. }) { const auto a = tone (at (d, .5, .5), 400, .2), b = tone (at (d, .5, .5, 1536000), 400, .2, 1536000); printf ("96 kHz against 1.5 MHz, drive %.0f: %.1f / %.1f mV, h2 %.1f / %.1f, h3 %.1f / %.1f\n", 10 * d, 1000 * a.rms, 1000 * b.rms, a.h2, b.h2, a.h3, b.h3); }
    { auto a = at (1, 1, 1); double m = 0; for (int i = 0; i < 96000; ++i) m = std::max (m, std::abs (a.process (0))); printf ("silence, everything up: %g V\n", m); }
    { auto a = at (1, 1, 1); double m = 0; unsigned r = 1; bool ok = true; for (int i = 0; i < 960000; ++i) { r = r * 1664525u + 1013904223u; if (i % 32 == 0) a.set ({ 1, (r >> 8 & 255) / 255., (r >> 16 & 255) / 255., (r >> 24) / 255. }); const double y = a.process (((i / 48000) % 2 ? 8.0 : 0.3) * ((r >> 4 & 0xffff) / 32768. - 1)); ok = ok && std::isfinite (y); m = std::max (m, std::abs (y)); } printf ("noise up to 8 V with the knobs thrown about: %s, peak %.1f V\n", ok ? "holds" : "BREAKS", m); }
    { auto a = at (.7, .5, .5); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 96000; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
