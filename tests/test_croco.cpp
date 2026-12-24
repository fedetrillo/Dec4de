// CR0C0 5 circuit checks: bias, gains with the FET shut and open, TONE, power, tremolo rate and depth, tempo lock, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_croco.cpp -o test_croco
#include "../Source/dsp/CrocoAmp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::CrocoAmp;
static const double w0 = 6.283185307179586;
static CrocoAmp::Params knobs (double v, double t, double sp = 0.5, double d = 0.5, bool tr = false)
{
    CrocoAmp::Params p; p.vol1 = v; p.tone = t; p.speed = sp; p.depth = d; p.tremolo = tr; return p;
}
static void set (CrocoAmp& a, const CrocoAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (CrocoAmp& a, double fs, double f, double in, double secs = 0.1)
{
    a.reset(); const int per = std::max (2, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 3 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= 2 * n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    CrocoAmp a; a.setParams (knobs (0.5, 0.5));
    const auto tp = std::chrono::steady_clock::now(); a.prepare (96000); printf ("  prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report(); printf ("  Q1 %.3f / %.3f, Q2 emitter %.3f, Q3 emitter %.3f (= A at rest), Q2 collector %.1f, bias %.3f, rails %.1f / %.1f; idle output %.5f V; steps %d\n", r.b1, r.c1, r.e2, r.e3, r.c2, r.vf, r.B, r.vr, drift, a.worst);
    check (drift < 0.01 && std::abs (r.e3 - 0.4) < 0.02, "bias: 400 mA");
    printf ("  gain at 500 Hz by VOLUME:"); for (double v : { 0., 0.1, 0.3, 0.5, 0.7, 0.9, 1. }) { set (a, knobs (v, 0.5)); printf (" %.1f:%.1f", v, sine (a, 96000, 500, 1e-5).dB); } printf (" dB\n");
    for (double t : { 0., 0.25, 0.5, 1. }) { set (a, knobs (0.5, t)); printf ("  TONE %4.2f", t); for (double f : { 40., 80., 100., 150., 300., 600., 1200., 2500., 5000., 10000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 1e-5).dB); printf ("\n"); }
    set (a, knobs (0.6, 1)); double best = 0; printf ("  VOLUME 6, 500 Hz:"); for (double x : { 0.001, 0.003, 0.006, 0.01, 0.015, 0.02, 0.03, 0.1, 0.5 }) { const auto l = sine (a, 96000, 500, x); const double W = l.rms * l.rms / 3; if (l.thd < 10) best = std::max (best, W); printf ("  %.3f V: %.2f W %.1f %%", x, W, l.thd); } printf ("\n  about %.1f W under 10 %%\n", best);
    check (best > 2.5 && best < 7, "power");
    for (double sp : { 0., 0.5, 1. }) for (double d : { 0., 0.3, 0.6, 1. })
    {   // envelope of a small tone, one value per ms
        set (a, knobs (0.4, 0.7, sp, d, true)); std::vector<double> env; double m = 0; for (int i = 0; i < 96000 * 4; ++i) { m = std::max (m, std::abs (a.process (2e-4 * std::sin (w0 * 1000 * i / 96000)))); if (i % 96 == 95) { env.push_back (m); m = 0; } }
        double lo = 1e9, hi = 0; for (size_t i = 1000; i < env.size(); ++i) { lo = std::min (lo, env[i]); hi = std::max (hi, env[i]); }
        int n = 0, first = 0, last = 0; const double mid = std::sqrt (lo * hi); for (size_t i = 1001; i < env.size(); ++i) if (env[i] >= mid && env[i - 1] < mid) { if (! n) first = (int) i; last = (int) i; ++n; }
        printf ("  SPEED %2.0f DEPTH %2.0f: %5.1f dB, %.2f Hz, gate %.2f\n", sp * 10, d * 10, 20 * std::log10 (hi / lo), n > 1 ? 1000.0 * (n - 1) / (last - first) : 0.0, a.report().gate);
    }
    printf ("  its own rate half way: %.2f Hz\n", a.freeRate());
    for (double hz : { 0.5, 2., 8., 16. }) { auto p = knobs (0.4, 0.7, 0.5, 0.7, true); p.syncHz = hz; set (a, p); double late = 0; for (int i = 0; i < 96000 * 12; ++i) { if (i % 64 == 0) { a.steerTremolo (i / 96000. * hz); if (i > 96000 * 8) { const double e = a.phase() - i / 96000. * hz; late = std::max (late, std::abs (e - std::round (e))); } } a.process (0); } printf ("  locked to %.1f Hz: off by %.3f cycles at most\n", hz, late); check (late < 0.06, "tempo"); }
    CrocoAmp hq; hq.prepare (192000); for (auto* x : { &a, &hq }) set (*x, knobs (0.5, 0.6)); printf ("  96 / 192 kHz:");
    for (double f : { 80., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, 96000, f, 1e-5).dB, y = sine (hq, 192000, f, 1e-5).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1, "sample rate"); } printf ("\n");
    double mx = 0; unsigned q = 7; bool fin = true; auto p = knobs (1, 1, 1, 1, true); set (a, p); a.worst = 0;
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.vol1 = (q >> 8 & 255) / 255.; p.vol2 = (q >> 16 & 255) / 255.; p.tone = (q >> 24) / 255.; p.speed = 1 - p.tone; p.depth = p.vol2; p.in2 = (i / 9000) % 2; p.in1 = (i / 9000) % 3; p.tremolo = (i / 20000) % 2; a.setParams (p); }
        q = q * 1664525u + 1013904223u; const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
    }
    printf ("  abuse: max %.1f V, rail %.1f, steps %d\n", mx, a.supply(), a.worst); check (fin && mx < 60, "abuse");
    for (double x : { 0.02, 0.5 }) { set (a, knobs (0.7, 0.6, 0.5, 0.6, true)); const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (x * std::sin (i * 0.02) * std::sin (i * 0.0001)); printf ("  CPU at 96 kHz, %.2f V: %.1f %%  (%g)\n", x, 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0); }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
