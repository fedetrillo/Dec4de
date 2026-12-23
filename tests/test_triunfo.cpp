// TR1UNF0 3D circuit checks: idle point, tone, balance of the pair, power, reverb, tremolo, sample rate, abuse, speed.
//   g++ -O3 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_triunfo.cpp -o test_triunfo
#include "../Source/dsp/TriunfoAmp.h"
#include <chrono>
#include <cstdio>
using decade::TriunfoAmp;
static const double w0 = 6.283185307179586;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static TriunfoAmp::Params knobs (double v, double t = .5) { TriunfoAmp::Params p; p.volume = v; p.tone = t; return p; }
static void set (TriunfoAmp& a, const TriunfoAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (TriunfoAmp& a, double fs, double f, double in, double secs = 0.1)
{
    a.reset(); const int per = std::max (4, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    const double fs = 96000; TriunfoAmp a;
    const auto tp = std::chrono::steady_clock::now(); a.prepare (fs); std::printf ("prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    std::printf ("  supply %.0f %.0f %.0f %.0f V\n  V1a %.0f / %.2f   V1b %.0f / %.2f (grid %.2f)   send %.0f   recovery %.0f / %.2f, %.0f\n  pair: cathodes %.1f, joint %.1f, plates %.0f %.0f\n  EL84 %.1f V, %.1f %.1f mA, screens %.1f mA, %.1f W each; at rest the speaker moves %.5f V\n",
        r.R, r.A, r.B, r.C, r.p1, r.k1, r.p2, r.k2, r.g2, r.send, r.p3, r.k3, r.p3b, r.pk, r.joint, r.pA, r.pB, r.k, 1e3 * r.i1, 1e3 * r.i2, 1e3 * r.is, (r.A - r.k) * r.i1, drift);
    check (r.A > 280 && r.A < 330 && r.k > 9 && r.k < 12.5 && drift < 0.05 /* the oscillator pulls at the supply, below 10 Hz */, "idle point");
    auto curve = [&] (const char* n, TriunfoAmp::Params p) { set (a, p); std::printf ("  %-13s", n); for (double f : { 40., 80., 150., 300., 600., 1200., 2500., 5000., 10000. }) std::printf (" %5.0f:%+5.1f", f, sine (a, fs, f, 1e-4).dB); std::printf ("\n"); };
    curve ("noon", knobs (.5)); curve ("tone 0", knobs (.5, 0)); curve ("tone 2.5", knobs (.5, .25)); curve ("tone 7.5", knobs (.5, .75)); curve ("tone 10", knobs (.5, 1)); curve ("volume 10", knobs (1)); curve ("vol 3 tone 10", knobs (.3, 1));
    {   // both halves of the pair
        set (a, knobs (.5)); double c[3] {}, sn[3] {};
        for (int i = 0; i < 48000; ++i) { a.process (0.002 * std::sin (w0 * 600 * i / fs)); if (i >= 24000) { const auto q = a.report(); const double v[3] { q.node, q.gA, q.gB }; for (int k = 0; k < 3; ++k) { c[k] += v[k] * std::cos (w0 * 600 * i / fs); sn[k] += v[k] * std::sin (w0 * 600 * i / fs); } } }
        const double gA = std::hypot (c[1], sn[1]) / std::hypot (c[0], sn[0]), gB = std::hypot (c[2], sn[2]) / std::hypot (c[0], sn[0]); std::printf ("  the pair gives %.2f and %.2f\n", gA, gB); check (std::abs (gA / gB - 1) < 0.15, "the pair is balanced");
    }
    set (a, knobs (.6)); double best = 0, top = 0;
    for (double x : { 0.01, 0.02, 0.04, 0.06, 0.08, 0.1, 0.15, 0.3, 1. }) { const auto l = sine (a, fs, 400, x, 0.25); const double w = l.rms * l.rms / 8; top = std::max (top, w); if (l.thd < 10) best = std::max (best, w); const auto q = a.report(); std::printf ("  %.2f V in: %5.2f W  THD %5.2f %%  A %.0f k %.1f\n", x, w, l.thd, q.A, q.k); }
    std::printf ("  %.1f W under 10 %%, %.1f W flat out\n", best, top); check (best > 7 && top < 25, "ten watts");

    for (double q : { .25, .5, 1. })
    {
        auto p = knobs (.5); p.reverb = q; set (a, p); double e[5] {}; for (int i = 0; i < 288000; ++i) { const double y = a.process (i < 3000 ? 0.004 * std::sin (i * .05) : 0); const int k = i < 4800 ? 0 : i < 24000 ? 1 : i < 96000 ? 2 : i < 192000 ? 3 : 4; e[k] = std::max (e[k], std::abs (y)); }
        std::printf ("  reverb %.2f: note %.2f V, then %.3f %.3f %.4f %.5f\n", q, e[0], e[1], e[2], e[3], e[4]); if (q == .5) check (e[1] > 0.03 * e[0] && e[4] < 0.2 * e[1], "springs");
    }
    for (double x : { 0., .3, .6, 1. }) for (double sp : { 0., .5, 1. }) for (double sync : { 0., 4. })
    {
        if (sync > 0 && (sp != .5 || x != .6)) continue;
        auto p = knobs (.4); p.depth = x; p.speed = sp; p.syncHz = sync; set (a, p); for (int i = 0; i < 96000; ++i) a.process (0);
        double lo = 1e9, hi = 0, m = 0, ref = 0; int cr = 0; double prev = 0, rate = 0; int c0 = 0, c1 = 0; prev = 0;
        for (int i = 0; i < 288000; ++i) { if (sync > 0) a.steerTremolo (std::fmod (i / fs * sync, 1.0)); m = std::max (m, std::abs (a.process (0.004 * std::sin (w0 * 960 * i / fs)))); const double b = a.phase(); if (i > 144000 && b < prev - .5) { if (! cr++) c0 = i; c1 = i; } prev = b; if (i % 200 == 199) { if (i > 40000) { lo = std::min (lo, m); hi = std::max (hi, m); } if (sync > 0 && i > 192000 && std::fmod (i / fs * sync, 1.0) < .06) ref = std::max (ref, m); m = 0; } }
        rate = cr > 1 ? (cr - 1) * fs / (c1 - c0) : 0;
        std::printf ("  tremolo %.1f, speed %.1f%s: %.1f dB at %.2f Hz", x, sp, sync > 0 ? " sync 4 Hz" : "", 20 * std::log10 (hi / lo), rate); if (sync > 0) std::printf (", on the beat %.1f dB under the top", 20 * std::log10 (hi / ref)); std::printf ("\n");
        if (x == 0 && sp == 0) check (hi / lo < 1.03, "DEPTH 0 leaves it alone"); if (x == 1 && sp == 1) check (hi / lo > 2.5, "tremolo"); if (sync > 0) check (std::abs (rate - 4) < .05 && hi / ref < 1.12, "sync");
    }
    { auto p = knobs (.4); p.depth = .8; set (a, p); p.tremolo = false; a.setParams (p); for (int i = 0; i < 288000; ++i) a.process (0); double lo = 1e9, hi = -1e9; auto look = [&] (int n) { lo = 1e9; hi = -1e9; for (int i = 0; i < n; ++i) { a.process (0); const double b = a.report().bias; lo = std::min (lo, b); hi = std::max (hi, b); } return hi - lo; };
      const double off = look (48000); p.tremolo = true; a.setParams (p); double t = 0; while (t < 5 && look (9600) < 40) t += .1; std::printf ("  footswitch off: %.3f V left; on again after %.1f s\n", off, t); check (off < 0.5 && t < 2.5, "footswitch"); }

    TriunfoAmp hq; hq.prepare (192000); for (auto* x : { &a, &hq }) set (*x, knobs (.5)); double off = 0; std::printf ("  96 / 192 kHz:");
    for (double f : { 60., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, fs, f, 1e-4).dB, y = sine (hq, 192000, f, 1e-4).dB; std::printf ("  %.0f: %.1f/%.1f", f, x, y); off = std::max (off, std::abs (x - y)); } std::printf ("\n"); check (off < 1, "sample rate");

    for (double rate : { 44100., 88200., 96000., 192000. })
    {
        TriunfoAmp z; auto p = knobs (1); z.setParams (p); z.prepare (rate); double mx = 0; unsigned q = 7; bool fin = true;
        for (int i = 0; i < 300000; ++i)
        {
            if (i % 256 == 0) { q = q * 1664525u + 1013904223u; auto u = [&] (int k) { return (q >> k & 255) / 255.; }; p.volume = u (8); p.tone = u (16); p.reverb = u (24); p.speed = u (10); p.depth = u (12); p.low = q >> 9 & 1; p.tremolo = (q >> 17 & 3) != 0; p.syncHz = (q >> 20 & 3) == 0 ? 3 : 0; z.setParams (p); }
            q = q * 1664525u + 1013904223u; const double y = z.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
        }
        double tail = 0; p = knobs (.5); z.setParams (p); for (int i = 0; i < (int) (3 * rate); ++i) { const double y = z.process (0); if (i > 2.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("  abuse at %.0f: max %.1f V, A %.0f, quiet again to %.4f V\n", rate, mx, z.supply(), tail); check (fin && mx < 60 && tail < 0.05, "abuse");
    }
    for (int c = 0; c < 2; ++c) { auto p = knobs (.7); if (c) { p.reverb = .5; p.depth = .6; } set (a, p); const auto t0 = std::chrono::steady_clock::now(); double y = 0; for (int i = 0; i < 288000; ++i) y += a.process (0.2 * std::sin (w0 * 220 * i / fs) * (1 + std::sin (i * .0002))); std::printf ("  %s: %.1f %% of one core at 96 kHz (%g)\n", c ? "with reverb and tremolo" : "dry", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 3, y * 0); }
    std::printf (bad ? "%d FAILED\n" : "all ok\n", bad); return bad;
}
