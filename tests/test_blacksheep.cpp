// BlackSheep against what its parts say: bias, the booster's and both voices' curves by hand, how it clips, silence, moving controls, cost
#include "../Source/dsp/BlackSheep.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade; using C = std::complex<double>;
static const double fs = 96000;
struct R { double amp, rms, thd, top, bottom; };
static R tone (BlackSheep a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.3 * fs); double c[6][2] {}, sq = 0, top = -9, bottom = 9;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i < pre) continue;
        sq += y * y / N; top = std::max (top, y); bottom = std::min (bottom, y);
        for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (sq), 100 * std::sqrt (d) / m[1], top, bottom };
}
static BlackSheep at (BlackSheep::Params p) { static const BlackSheep one = [] { BlackSheep b; b.prepare (fs); return b; }(); auto a = one; a.set (p); a.reset(); return a; }      // settled once
static double dB (double x) { return 20 * std::log10 (x); }
// small signal by hand: hybrid-pi transistors solved as a nodal system of our own
struct Net
{
    int n; std::vector<std::vector<C>> a; std::vector<C> b; Net (int k) : n (k), a ((size_t) k, std::vector<C> ((size_t) k)), b ((size_t) k) {}
    void y (int p, int q, C g) { if (p >= 0) a[p][p] += g; if (q >= 0) a[q][q] += g; if (p >= 0 && q >= 0) { a[p][q] -= g; a[q][p] -= g; } }
    void gm (int c, int e, int bb, double g) { for (auto [r, s] : { std::pair { c, 1. }, { e, -1. } }) if (r >= 0) { a[r][bb] += s * g; if (e >= 0) a[r][e] -= s * g; } }
    C solve (int out)
    {
        for (int i = 0; i < n; ++i) { int p = i; for (int r = i; r < n; ++r) if (std::abs (a[r][i]) > std::abs (a[p][i])) p = r; std::swap (a[i], a[p]); std::swap (b[i], b[p]);
            for (int r = 0; r < n; ++r) if (r != i) { const C f = a[r][i] / a[i][i]; for (int c = i; c < n; ++c) a[r][c] -= f * a[i][c]; b[r] -= f * b[i]; } }
        return b[out] / a[out][out];
    }
};
static double paper (double f, BlackSheep::Params p, double i1, double i2, double i3)
{
    enum { in, sw, sb, i, b1, c1, e1, s, t, out, b2, c2, e2, b3, c3, e3, A, N_, M, D, A1, P, W, Q, Y, V1, X1, count }; Net k (count); const C z (0, 2 * fs * std::tan (M_PI * f / fs)); auto r = [&] (int a, int b, double o) { k.y (a, b, 1 / o); }; auto c = [&] (int a, int b, double x) { k.y (a, b, z * x); };
    auto q = [&] (int b, int cc, int e, double ic, double beta) { const double g = ic / 0.02585; k.y (b, e, g / beta); k.gm (cc, e, b, g); };
    r (in, -1, 10e3); k.b[in] = 1 / 10e3; const double use = p.fuzz ? p.sustain : p.boost, idle = p.fuzz ? 110e3 : 101e3; r (in, sw, 1 + 1e5 * (1 - use)); r (sw, sb, 1 + 1e5 * use); r (sb, -1, p.fuzz ? 1e3 : 10e3); r (in, -1, idle);
    r (sw, i, 1e3); c (i, b1, 1e-6); r (V1, -1, 1e3); c (V1, -1, 47e-6); r (V1, b1, 100e3); r (b1, -1, 18e3); r (V1, c1, 10e3); c (c1, b1, 100e-12); q (b1, c1, e1, i1, 300); r (e1, -1, 1.8e3); c (e1, -1, 10e-6); c (c1, s, 1e-6);
    if (p.fuzz) { r (s, -1, 0.5e6); c (s, b2, 1e-6); r (t, -1, 220e3); } else { r (s, t, 1); r (s, -1, 1e6); r (t, -1, 220e3); c (b2, -1, 1e-6); }
    c (t, X1, 6.8e-9); r (X1, out, 10e3); r (b2, -1, 1e5); r (b2, -1, 15e3); r (c2, -1, 10e3); q (b2, c2, e2, i2, 200); r (e2, -1, 1.5e3); c (e2, -1, 10e-6); c (c2, b2, 4.7e-9);
    c (c2, b3, 1e-6); r (b3, -1, 1e5); r (b3, -1, 15e3); r (c3, -1, 10e3); q (b3, c3, e3, i3, 200); r (e3, -1, 1.5e3); c (e3, -1, 10e-6); c (c3, A, 1e-6);
    c (A, N_, 2.2e-9); r (A, M, 47e3); r (M, N_, 22e3); c (M, -1, 1e-7); r (A, D, 33e3); r (D, -1, 10e3); c (A, A1, 2.2e-9); r (A1, D, 47e3); r (p.scoop ? N_ : D, P, 1);
    r (P, W, 1 + 1e5 * (1 - p.tone)); r (W, -1, 1 + 1e5 * p.tone); c (P, W, 2.2e-9); const double v = (std::pow (32., p.volume) - 1) / 31; r (P, Q, 68e3); r (Q, Y, 1 + 1e5 * (1 - v)); r (Y, -1, 1 + 1e5 * v); r (Y, out, 47e3); r (out, -1, 1e6); c (out, -1, 500e-12);
    return std::abs (k.solve (out));
}
int main()
{
    setvbuf (stdout, nullptr, _IOLBF, 0);
    auto q = at ({}); q.process (0); const double i1 = q.volts ("e1") / 1.8e3 * 300 / 301, i2 = q.volts ("e2") / 1.5e3 * 200 / 201, i3 = q.volts ("e3") / 1.5e3 * 200 / 201;
    printf ("bias: Q1 b %.2f e %.2f c %.2f, Q2 b %.2f e %.2f c %.2f, Q3 b %.2f e %.2f c %.2f V\n", q.volts ("b1"), q.volts ("e1"), q.volts ("c1"), q.volts ("b2"), q.volts ("e2"), q.volts ("c2"), q.volts ("b3"), q.volts ("e3"), q.volts ("c3"));
    BlackSheep::Params full { .5, .5, 1, .5, true, false }, scoop = full, dark = full, bright = scoop, boost = full, boostUp = full; scoop.scoop = true; dark.tone = 0; bright.tone = 1; bright.scoop = true; boost.fuzz = false; boostUp.fuzz = false; boostUp.boost = 1; boostUp.volume = 0;
    double worst = 0; printf ("small signal, dB (circuit / by hand): full, scoop, full dark, scoop bright, booster 5, booster 10 with VOLUME 0\n");
    for (double f : { 41., 82., 165., 330., 660., 1320., 2600., 5200., 9000. })
    {
        printf ("%6.0f", f); for (auto& p : { full, scoop, dark, bright, boost, boostUp }) { const double pk = p.fuzz ? 1e-7 : 1e-4, x = dB (tone (at (p), f, pk).amp / pk), y = dB (paper (f, p, i1, i2, i3)); worst = std::max (worst, std::abs (x - y)); printf ("  %5.1f/%5.1f", x, y); } printf ("\n");
    }
    printf ("largest difference %.2f dB\n", worst);
    for (int m = 0; m < 3; ++m) for (double s : { 0., .3, .6, 1. })
    {
        BlackSheep::Params p { s, .6, 1, s, m < 2, m == 1 }; printf ("%s %4.1f:", m == 0 ? "full   " : m == 1 ? "scoop  " : "booster", 10 * s);
        for (double x : { 0.003, 0.03, 0.1, 0.4 }) { auto r = tone (at (p), 220, x); printf ("  %.3f V -> %4.0f mV %5.1f %% (%.2f %.2f)", x, 1000 * r.rms, r.thd, r.bottom, r.top); } printf ("\n");
    }
    { auto a = at ({ 1, 1, 1, 1, true, true }); double m = 0; for (int i = 0; i < (int) fs; ++i) m = std::max (m, std::abs (a.process (0))); printf ("silence, everything up: %g V\n", m); }
    {   // both switches worked in silence, once settled and right after a loud note
        for (int loud = 0; loud < 2; ++loud) { auto a = at ({ .7, .6, .5, .7, true, false }); double m = 0; for (int i = 0; i < 4 * (int) fs; ++i) { const int s = i / (int) (0.25 * fs); if (i % 32 == 0) a.set ({ .7, .6, .5, .7, s % 2 == 0, s % 4 > 1 }); const double y = a.process (loud ? 0.2 * std::sin (0.0144 * i) : 0.0); m = std::max (m, std::abs (y)); } printf ("%s, switching: peak %.4f V\n", loud ? "a note" : "silence", m); }
    }
    {   // every knob swept end to end four times a second while a note sounds, and hard noise
        auto a = at ({}); double last = 0, jump = 0, rest = 0; int it = 0; unsigned r = 1;
        for (int i = 0; i < 4 * (int) fs; ++i)
        {
            const double k = i < 2 * fs ? .5 : .5 + .5 * std::sin (2 * M_PI * 4 * i / fs); if (i % 32 == 0) a.set ({ k, k, .5, k, true, false });
            const double y = a.process (0.1 * std::sin (2 * M_PI * 220 * i / fs)); (i < 2 * fs ? rest : jump) = std::max (i < 2 * fs ? rest : jump, std::abs (y - last)); last = y;
        }
        for (int i = 0; i < (int) fs; ++i) { r = r * 1664525u + 1013904223u; const double y = a.process (2.0 * ((double) r / 2147483648.0 - 1.0)); it = std::max (it, a.iterations()); if (! std::isfinite (y) || std::abs (y) > 9) printf ("BLOWS UP\n"); }
        printf ("biggest step %.3f V still, %.3f V sweeping; most steps to solve %d\n", rest, jump, it);
    }
    for (bool f : { true, false }) { auto a = at ({ 1, .6, 1, 1, f, false }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
