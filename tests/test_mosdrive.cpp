// MosDrive against what its parts say: the whole small-signal path by hand, both clippings, silence, moving knobs, cost
#include "../Source/dsp/MosDrive.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
struct R { double amp, rms, thd, top, bottom; };
static R tone (MosDrive a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.4 * fs); double c[6][2] {}, sq = 0, top = -9, bottom = 9;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i < pre) continue;
        sq += y * y / N; top = std::max (top, y); bottom = std::min (bottom, y);
        for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (sq), 100 * std::sqrt (d) / m[1], top, bottom };
}
static MosDrive at (double d, double b, double m, double t, double l) { MosDrive a; a.set ({ d, b, m, t, l }); a.prepare (fs); return a; }
static double dB (double x) { return 20 * std::log10 (x); }
// by hand: op-amps of gain 4000, the tone controls solved as three nodes (x, u, wiper)
static double paper (double f, double d, double b, double m, double t)
{
    using C = std::complex<double>; const C s (0, 2 * fs * std::tan (M_PI * f / fs)); auto par = [] (C a, C z) { return a * z / (a + z); }; auto cap = [&] (double c) { return 1.0 / (s * c); };
    auto log = [] (double k) { return (std::pow (32.0, k) - 1) / 31; }; auto amp = [] (C g) { return g / (1.0 + g / 4000.0); };
    const C in = 510e3 / (512e3 + cap (20e-9)) * 0.99 * 1e6 / (1e6 + 280.0 + cap (1e-6));
    const C g1 = amp (1.0 + par (par (std::max (1.0, 500e3 * log (d)), cap (51e-12)), 2 * 0.02585 * 1.752 / (2 * 2.52e-9)) / (2.7e3 + cap (220e-9)));
    const double ra = std::max (1.0, 250e3 * (1 - log (t))), rb = std::max (1.0, 250e3 * log (t));
    const C zm = cap (68e-9) + par (std::max (1.0, 50e3 * log (m)), cap (15e-9)), yb = 1.0 / (10e3 + 250e3 * log (b)), yc = 1.0 / cap (33e-9), yt = 1.0 / (ra + cap (330e-12));
    // x: (1 - x) / 47k = x / zm + (x - u) yc;  u: (x - u) yc = u yb + (u - w) / rb;  w: (1 - w) yt = (w - u) / rb + w / 1M
    const C ax = 1.0 / 47e3 + 1.0 / zm + yc, aw = yt + 1.0 / rb + 1e-6, au = yc + yb + 1.0 / rb;
    const C u = (yc * (1.0 / 47e3) / ax + yt / (rb * aw)) / (au - yc * yc / ax - 1.0 / (rb * rb * aw)), w = (yt + u / rb) / aw;
    return std::abs (in * g1 * w * amp (1.0 + par (47e3, cap (1e-9)) / (10e3 + cap (1e-6))) * 100e3 / (101e3 + cap (1e-6)) * 0.99);
}
int main()
{
    double worst = 0; printf ("small signal, dB (circuit / by hand): dist bass middle treble = 0 5 5 5, 5 5 5 5, 10 5 5 5, 5 10 0 10, 5 0 10 0, 5 10 10 10\n");
    for (double f : { 40., 82., 160., 300., 600., 1000., 2000., 4000., 8000. })
    {
        printf ("%6.0f", f);
        for (auto [d, b, m, t] : { std::array<double, 4> { 0, .5, .5, .5 }, { .5, .5, .5, .5 }, { 1, .5, .5, .5 }, { .5, 1, 0, 1 }, { .5, 0, 1, 0 }, { .5, 1, 1, 1 } })
        { const double x = dB (tone (at (d, b, m, t, 1), f, 1e-5).amp / 1e-5), y = dB (paper (f, d, b, m, t)); worst = std::max (worst, std::abs (x - y)); printf ("  %5.1f/%5.1f", x, y); }
        printf ("\n");
    }
    printf ("largest difference %.2f dB\n", worst);
    for (auto [d, e] : { std::pair { 0., .5 }, { .3, .5 }, { .6, .5 }, { 1., .5 }, { .6, 1. }, { 1., 1. } })
    {
        printf ("dist %4.1f, tone controls %4.1f:", 10 * d, 10 * e);
        for (double x : { 0.01, 0.05, 0.2, 0.5 }) { auto r = tone (at (d, e, e, e, 1), 400, x); printf ("  %.2f V -> %4.0f mV %4.1f %% (%.2f %.2f)", x, 1000 * r.rms, r.thd, r.bottom, r.top); } printf ("\n");
    }
    printf ("the rails of IC1A (-4.4, +4.25; the follower's floor is -3.86):");
    for (double e : { .5, .8, 1. }) for (double x : { 0.1, 0.5 }) { auto r = tone (at (1, .5, e, e, 1), 2000, x); printf ("  controls %.0f, %.1f V at 2 kHz (%.2f %.2f)", 10 * e, x, r.bottom, r.top); } printf ("\n");
    { auto a = at (1, 1, 1, 1, 1); double m = 0; for (int i = 0; i < (int) fs; ++i) m = std::max (m, std::abs (a.process (0))); printf ("silence, everything up: %g V\n", m); }
    {   // every knob swept end to end four times a second while a note sounds, and hard noise
        auto a = at (.5, .5, .5, .5, .5); double last = 0, jump = 0, rest = 0; int it = 0; unsigned r = 1;
        for (int i = 0; i < 4 * (int) fs; ++i)
        {
            const double k = i < 2 * fs ? .5 : .5 + .5 * std::sin (2 * M_PI * 4 * i / fs); if (i % 32 == 0) a.set ({ k, k, k, k, .5 });
            const double y = a.process (0.1 * std::sin (2 * M_PI * 220 * i / fs)); (i < 2 * fs ? rest : jump) = std::max (i < 2 * fs ? rest : jump, std::abs (y - last)); last = y;
        }
        for (int i = 0; i < (int) fs; ++i) { r = r * 1664525u + 1013904223u; const double y = a.process (2.0 * ((double) r / 2147483648.0 - 1.0)); it = std::max (it, a.iterations()); if (! std::isfinite (y) || std::abs (y) > 5) printf ("BLOWS UP\n"); }
        printf ("biggest step %.3f V still, %.3f V sweeping; most steps to solve %d\n", rest, jump, it);
    }
    auto a = at (0.7, 0.6, 0.6, 0.6, 1); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
