// Ng51Pre measured: rest points, gain and distortion, TONE and BIAS, both supplies, cost
#include "../Source/dsp/Ng51Pre.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
using P = Ng51Pre::Params;
static const double fs = 96000;
struct R { double amp, thd, h2, h3, dc; bool ok; };
static void warm (Ng51Pre& a, const P& p) { a.set (p); a.prepare (fs); for (int i = 0; i < (int) (0.2 * fs); ++i) { if (i % 32 == 0) a.set (p); a.process (0.0); } }
static R tone (Ng51Pre a, const P& p, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.2 * fs); double c[6][2] {}, dc = 0; bool ok = true;
    for (int i = 0; i < pre + N; ++i)
    {
        if (i % 32 == 0) a.set (p);
        const double y = a.process (pk * std::sin (2 * kPi * cyc * i / N)); ok = ok && std::isfinite (y);
        if (i >= pre) { dc += y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * kPi * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6]; for (int h = 1; h < 6; ++h) m[h] = std::hypot (c[h][0], c[h][1]);
    return { m[1], 100 * std::sqrt (m[2] * m[2] + m[3] * m[3] + m[4] * m[4] + m[5] * m[5]) / m[1], 100 * m[2] / m[1], 100 * m[3] / m[1], dc, ok };
}
int main()
{
    for (bool low : { false, true }) for (double b : { 0.0, 0.5, 1.0 })
    {
        P p; p.lowVolts = low; p.bias = b; Ng51Pre a; warm (a, p);
        printf ("%s volts, bias %3.1f: grid %.2f plate %3.0f | %3.0f k %.2f | %3.0f k %.2f\n", low ? "low " : "high", b, a.grid (0), a.plate (0), a.plate (1), a.cathode (1), a.plate (2), a.cathode (2));
        for (double v : { 0.2, 0.5, 1.0 })
        {
            p.volume = v; warm (a, p); printf ("   volume %4.1f:", v * 10);
            for (double x : { 0.01, 0.05, 0.2, 0.5 }) { auto r = tone (a, p, 220, x); printf ("  %.2f V -> %.3f V thd %4.1f (h2 %4.1f h3 %4.1f)%s", x, r.amp, r.thd, r.h2, r.h3, r.ok ? "" : " NAN"); }
            printf ("\n");
        }
    }
    printf ("\nTONE at volume 5, 5 mV, dB re 1 kHz at 5\n   Hz"); double ref = 0; std::vector<Ng51Pre> as; std::vector<P> ps;
    for (double t : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { P p; p.tone = t; Ng51Pre a; warm (a, p); as.push_back (a); ps.push_back (p); printf ("%8.2f", t); }
    ref = tone (as[2], ps[2], 1000, 0.005).amp; printf ("\n");
    for (double f : { 40., 80., 160., 320., 640., 1000., 2000., 4000., 8000., 14000. }) { printf ("%5.0f", f); for (int k = 0; k < 5; ++k) printf ("%8.1f", 20 * std::log10 (tone (as[k], ps[k], f, 0.005).amp / ref)); printf ("\n"); }
    P p; Ng51Pre a; warm (a, p); double acc = 0; auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < (int) (2 * fs); ++i) { if (i % 32 == 0) a.set (p); acc += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0131)); }
    printf ("\ncpu at 96 kHz %.1f %% (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
