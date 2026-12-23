// 4GUD0 Y GR4V3 circuit checks: idle point, tone, power, feedback, both channels, bias drift, sample rate, abuse, speed.
//   g++ -O3 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_agudo.cpp -o test_agudo
//   test_agudo curves: gain (dB) and distortion at the settings that were compared with ngspice (within 0.2 dB to 1 kHz, 1.1 dB at 5 kHz)
#include "../Source/dsp/AgudoAmp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
using decade::AgudoAmp;
static const double w0 = 6.283185307179586;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
enum { B = 0, N = 1, Both = 2 };
static AgudoAmp::Params knobs (int ch, double v, double t = .5, double b = .5) { AgudoAmp::Params p; for (int c = 0; c < 2; ++c) p.ch[c] = { v, t, b, ch == Both || ch == c }; return p; }
static void set (AgudoAmp& a, const AgudoAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (AgudoAmp& a, double fs, double f, double in, double secs = 0.1)
{
    a.reset(); const int per = std::max (4, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main (int argc, char** argv)
{
    const double fs = 96000; AgudoAmp a;
    const auto tp = std::chrono::steady_clock::now(); a.prepare (fs); const double ms = 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count();
    auto curve = [&] (const char* n, AgudoAmp::Params p) { set (a, p); std::printf ("  %-15s", n); for (double f : { 40., 80., 150., 300., 600., 1200., 2500., 5000., 10000. }) std::printf (" %5.0f:%+5.1f", f, sine (a, fs, f, 1e-4).dB); std::printf ("\n"); };
    if (argc > 1 && ! std::strcmp (argv[1], "curves"))
    {
        curve ("bass", knobs (B, .5)); curve ("normal", knobs (N, .5)); curve ("bass 10/0", knobs (B, .8, 1, 0)); curve ("normal 0/10", knobs (N, .8, 0, 1)); curve ("both", knobs (Both, .5));
        for (double x : { .01, .03, .1 }) { set (a, knobs (B, .5)); const auto l = sine (a, fs, 200, x, .5); std::printf ("  bass, 200 Hz, %.2f V: %.2f V rms, %.2f %%\n", x, l.rms, l.thd); }
        return 0;
    }
    std::printf ("prepare %.0f ms\n", ms);
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    std::printf ("  supply %.0f %.0f (screens %.0f) %.0f %.0f %.0f V\n", r.R, r.A, r.vs, r.B, r.C[0], r.C[1]);
    for (int c = 0; c < 2; ++c) std::printf ("  channel %d: %.0f / %.2f, %.0f / %.2f V\n", c, r.p1[c], r.k1[c], r.p2[c], r.k2[c]);
    std::printf ("  pair: cathodes %.1f, plates %.0f %.0f\n  EL34 %.1f V, %.1f %.1f mA, screens %.1f mA; at rest the speaker moves %.5f V\n", r.pk, r.pA, r.pB, r.bias, 1e3 * r.i1, 1e3 * r.i2, 1e3 * r.is, drift);
    auto near = [] (double x, double printed) { return std::abs (x / printed - 1) < 0.13; };
    check (near (r.R, 470) && near (r.A, 460) && near (r.vs, 430) && near (r.B, 340) && near (r.C[0], 300) && near (r.C[1], 300) && near (r.p1[0], 160) && near (r.p1[1], 135)
           && near (r.p2[0], 160) && near (r.p2[1], 160) && near (r.pA, 245) && near (r.pB, 240) && near (r.pk, 25) && drift < 0.05, "the drawing's voltages");
    curve ("bass", knobs (B, .5)); curve ("bass, tr 0", knobs (B, .5, 0)); curve ("bass, tr 10", knobs (B, .5, 1)); curve ("bass, ba 0", knobs (B, .5, .5, 0)); curve ("bass, ba 10", knobs (B, .5, .5, 1));
    curve ("normal", knobs (N, .5)); curve ("normal, tr 0", knobs (N, .5, 0)); curve ("normal, tr 10", knobs (N, .5, 1)); curve ("normal, ba 10", knobs (N, .5, .5, 1)); curve ("both", knobs (Both, .5));
    a.feedback = 0; a.prepare (fs); curve ("bass, open", knobs (B, .5)); a.feedback = 1; a.prepare (fs);
    for (int ch : { B, N })
    {
        set (a, knobs (ch, .6)); double best = 0, top = 0;
        for (double x : { .005, .01, .02, .04, .07, .1, .2, .5, 1. }) { const auto l = sine (a, fs, ch == B ? 200 : 1000, x, 0.25); const double w = l.rms * l.rms / 8; top = std::max (top, w); if (l.thd < 10) best = std::max (best, w); const auto q = a.report(); std::printf ("  %s %.3f V in: %5.2f W  THD %5.2f %%  A %.0f bias %.1f\n", ch == B ? "bass  " : "normal", x, w, l.thd, q.A, q.bias); }
        std::printf ("  %.1f W under 10 %%, %.1f W flat out\n", best, top); if (ch == B) check (best > 38 && top < 95, "fifty watts");
    }
    {   // the bias after two seconds flat out, and back
        set (a, knobs (B, 1)); for (int i = 0; i < 192000; ++i) a.process (0.3 * std::sin (w0 * 110 * i / fs)); const double low = a.report().bias; for (int i = 0; i < 960000; ++i) a.process (0); const double back = a.report().bias;
        std::printf ("  bias %.1f after two seconds flat out, %.1f ten seconds later\n", low, back); check (low < -31 && back > -30.6, "the bias drifts and comes back");
    }
    {   // same way up
        const double b1 = sine (a, fs, 1500, 1e-4).dB; (void) b1; set (a, knobs (B, .5)); const double b = sine (a, fs, 1500, 1e-4).dB; set (a, knobs (N, .5)); const double n = sine (a, fs, 1500, 1e-4).dB; set (a, knobs (Both, .5)); const double t = sine (a, fs, 1500, 1e-4).dB;
        std::printf ("  1500 Hz: bass %.1f, normal %.1f, both %.1f dB\n", b, n, t); check (t > std::max (b, n) - 2.0, "the channels add up");
    }
    {   // sample rates
        double d[3]; int i = 0; for (double q : { 48000., 96000., 192000. }) { AgudoAmp b; b.prepare (q); set (b, knobs (B, .5)); d[i++] = sine (b, q, 1000, 1e-3).dB; } std::printf ("  1 kHz at 48 / 96 / 192 kHz: %.2f %.2f %.2f dB\n", d[0], d[1], d[2]); check (std::abs (d[0] - d[2]) < .5, "sample rate");
    }
    {   // abuse: noise and square waves, knobs jumping
        double mx = 0; bool fin = true; unsigned z = 1; auto rnd = [&] { z = z * 1664525u + 1013904223u; return (z >> 8) / 16777216.0; };
        for (double q : { 48000., 96000. }) { AgudoAmp b; b.prepare (q); for (int k = 0; k < 6000; ++k) { AgudoAmp::Params p; for (auto& c : p.ch) c = { rnd(), rnd(), rnd(), rnd() > .4 }; b.setParams (p); const double lv = rnd() < .1 ? 20 : 2 * rnd(); for (int i = 0; i < 32; ++i) { const double y = b.process (k & 1 ? lv * (rnd() - .5) : lv * (i & 8 ? 1 : -1)); fin &= std::isfinite (y); mx = std::max (mx, std::abs (y)); } } }
        std::printf ("  abuse: %.1f V at most\n", mx); check (fin && mx < 120, "abuse");
    }
    for (int ch : { B, Both })
    {
        set (a, knobs (ch, .7)); double t = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 480000; ++i) t += a.process (0.1 * std::sin (w0 * 110 * i / fs) + 0.08 * std::sin (w0 * 331 * i / fs));
        std::printf ("  %s, played hard: %.1f %% of a core at 96 kHz (%g)\n", ch == B ? "one channel" : "both", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5, t > 1e9 ? 1. : 0.);
    }
    std::printf ("%d failed\n", bad); return bad;
}
