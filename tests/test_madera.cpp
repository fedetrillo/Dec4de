// M4DER4 1000 circuit checks: idle voltages against the drawing, tone controls, power, feedback, reverb, tremolo, sample rate, abuse, speed.
//   g++ -O3 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_madera.cpp -o test_madera
#include "../Source/dsp/MaderaAmp.h"
#include <chrono>
#include <cstdio>
using decade::MaderaAmp;
static const double w0 = 6.283185307179586;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static MaderaAmp::Params one (double v, double t = .5, double b = .5, double m = .5) { MaderaAmp::Params p; auto& c = p.ch[0]; c.on = true; c.volume = v; c.treble = t; c.bass = b; p.middle = m; p.presence = 0; return p; }
static MaderaAmp::Params two (double v, double t = .5, double b = .5) { MaderaAmp::Params p; auto& c = p.ch[1]; c.on = true; c.volume = v; c.treble = t; c.bass = b; p.presence = 0; return p; }
static void set (MaderaAmp& a, const MaderaAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd, phase; };
static Level sine (MaderaAmp& a, double fs, double f, double in, double secs = 0.12)
{
    a.reset(); const int per = std::max (4, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e), std::atan2 (re, im) * 360 / w0 };
}
int main()
{
    const double fs = 96000;
    MaderaAmp a; a.setParams (one (0.5));
    const auto tp = std::chrono::steady_clock::now(); a.prepare (fs); std::printf ("prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    { MaderaAmp::Params p = one (.5); p.ch[1].on = true; set (a, p); }
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report(); double worst = 0;
    struct { const char* n; double got, want; } v[] { { "A", r.A, 630 }, { "B", r.B, 300 }, { "C", r.C, 285 }, { "D", r.D, 245 }, { "E", r.E, 227 }, { "I plate", r.v1p, 110 }, { "I follower", r.cf, 100 }, { "I V2 plate", r.v2p, 188 }, { "I V2 cath", r.v2k, 1.37 },
        { "II 1 plate", r.w1p, 135 }, { "II 1 cath", r.w1k, 1.1 }, { "II 2 plate", r.w2p, 135 }, { "II 2 cath", r.w2k, 1.1 }, { "II 3 cath", r.w3k, 1.1 }, { "pair cath", r.pk, 25 }, { "EL34 grid", r.g, -31.5 } };
    for (auto& x : v) { std::printf ("  %-12s %7.2f  drawing %6.2f  %+5.0f%%\n", x.n, x.got, x.want, 100 * (x.got / x.want - 1)); worst = std::max (worst, std::abs (x.got / x.want - 1)); }
    std::printf ("  pair plates %.0f %.0f, EL34 %.1f / %.1f mA, at rest the speaker moves %.5f V\n", r.pA, r.pB, 1e3 * r.i1, 1e3 * r.i2, drift);
    check (worst < 0.36 /* the drawing's plates and cathodes disagree by that much themselves */ && drift < 0.03, "idle point");

    auto curve = [&] (const char* n, MaderaAmp::Params p) { set (a, p); std::printf ("  %-13s", n); for (double f : { 40., 80., 150., 300., 600., 1200., 2500., 5000., 10000. }) std::printf (" %5.0f:%+5.1f", f, sine (a, fs, f, 1e-4).dB); std::printf ("\n"); };
    curve ("I noon", one (.5)); { auto p = one (.5); p.ch[0].bright = true; curve ("I bright", p); p = one (.5); p.presence = 1; curve ("I presence 10", p); }
    curve ("I bass 10", one (.5, .5, 1)); curve ("I bass 0", one (.5, .5, 0)); curve ("I mid 10", one (.5, .5, .5, 1)); curve ("I mid 0", one (.5, .5, .5, 0)); curve ("I treble 10", one (.5, 1)); curve ("I treble 0", one (.5, 0));
    curve ("II noon", two (.5)); { auto p = two (.5); p.ch[1].bright = true; curve ("II bright", p); }
    curve ("II bass 10", two (.5, .5, 1)); curve ("II bass 0", two (.5, .5, 0)); curve ("II treble 10", two (.5, 1)); curve ("II treble 0", two (.5, 0));
    { set (a, one (.5)); const double p1 = sine (a, fs, 700, 1e-4).phase; set (a, two (.5)); const double p2 = sine (a, fs, 700, 1e-4).phase; std::printf ("  phase at 700 Hz: I %.0f, II %.0f\n", p1, p2); }

    for (int c = 0; c < 2; ++c)
    {
        set (a, c ? two (0.6, .5, .5) : one (0.6, .5, .5, 1)); double best = 0, top = 0;
        for (double x : { 0.01, 0.02, 0.04, 0.06, 0.08, 0.1, 0.13, 0.2, 0.4, 1. }) { const auto l = sine (a, fs, 400, x, 0.3); const double w = l.rms * l.rms / 8; top = std::max (top, w); if (l.thd < 5) best = std::max (best, w); std::printf ("  %s %.2f V in: %5.1f W  THD %5.2f %%  A %.0f B %.0f V\n", c ? "II" : "I ", x, w, l.thd, a.supply(), a.report().B); }
        std::printf ("  %.0f W under 5 %%, %.0f W flat out\n", best, top); if (c == 0) check (best > 45 && top > 80 && top < 150, "a hundred watts");
    }
    { set (a, one (.5)); const double with = sine (a, fs, 1000, 1e-4).dB; MaderaAmp o; o.feedback = 1e-6; o.setParams (one (.5)); o.prepare (fs); const double fb = sine (o, fs, 1000, 1e-4).dB - with; std::printf ("  feedback at 1 kHz: %.1f dB\n", fb); check (fb > 2 && fb < 12, "feedback"); }

    {   // reverb: a click, and what is left of it later; tremolo: how deep and how fast
        auto p = two (.5); p.reverb = .5; p.send = .5; set (a, p); for (double q : { .25, .5, 1. }) { p.reverb = q; set (a, p); double e[5] {}; for (int i = 0; i < 288000; ++i) { const double y = a.process (i < 3000 ? 0.003 * std::sin (i * .05) : 0); const int k = i < 4800 ? 0 : i < 24000 ? 1 : i < 96000 ? 2 : i < 192000 ? 3 : 4; e[k] = std::max (e[k], std::abs (y)); }
        std::printf ("  reverb %.2f: note %.2f V, then %.3f %.3f %.4f %.5f\n", q, e[0], e[1], e[2], e[3], e[4]); if (q == .5) check (e[1] > 0.02 * e[0] && e[4] < 0.2 * e[1], "springs"); }
        for (double x : { 0., .5, 1. }) for (double sp : { 0., 1. })
        {
            p = two (.4); p.intensity = x; p.speed = sp; set (a, p); double lo = 1e9, hi = 0, m = 0; for (int i = 0; i < 192000; ++i) { m = std::max (m, std::abs (a.process (0.002 * std::sin (w0 * 960 * i / fs)))); if (i % 200 == 199) { if (i > 40000) { lo = std::min (lo, m); hi = std::max (hi, m); } m = 0; } }
            std::printf ("  tremolo %.1f, speed %.0f: %.1f dB at %.1f Hz\n", x, sp, 20 * std::log10 (hi / lo), a.tremoloRate()); if (x == 0) check (hi / lo < 1.03, "INTENSIDAD 0 leaves it alone"); if (x == 1) check (hi / lo > 2.5, "tremolo");
        }
    }
    MaderaAmp hq; hq.prepare (192000); for (int c = 0; c < 2; ++c) { for (auto* x : { &a, &hq }) set (*x, c ? two (.5) : one (.5)); double off = 0; std::printf ("  96 / 192 kHz:");
    for (double f : { 60., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, fs, f, 1e-4).dB, y = sine (hq, 192000, f, 1e-4).dB; std::printf ("  %.0f: %.1f/%.1f", f, x, y); off = std::max (off, std::abs (x - y)); } std::printf ("\n"); check (off < 1, "sample rate"); }

    for (double rate : { 44100., 88200., 96000., 192000. })
    {
        MaderaAmp z; auto p = one (1); p.ch[1].on = true; z.setParams (p); z.prepare (rate); double mx = 0; unsigned q = 7; bool fin = true;
        for (int i = 0; i < 300000; ++i)
        {
            if (i % 256 == 0) { q = q * 1664525u + 1013904223u; auto u = [&] (int k) { return (q >> k & 255) / 255.; }; for (int c = 0; c < 2; ++c) { p.ch[c].volume = u (8); p.ch[c].treble = u (16); p.ch[c].bass = u (24); p.ch[c].bright = q >> 9 & 1; p.ch[c].on = (q >> (17 + c) & 3) != 0; } p.middle = u (12); p.presence = u (20); p.reverb = u (10); p.send = u (14); p.intensity = u (18); p.standby = i > 130000 && i < 200000; z.setParams (p); }
            q = q * 1664525u + 1013904223u; const double y = z.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
        }
        double tail = 0; p = one (.5); z.setParams (p); for (int i = 0; i < (int) (3 * rate); ++i) { const double y = z.process (0); if (i > 2.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("  abuse at %.0f: max %.1f V, A %.0f, quiet again to %.4f V\n", rate, mx, z.supply(), tail); check (fin && mx < 130 && tail < 0.05, "abuse");
    }
    for (int c = 0; c < 3; ++c) { auto p = c == 0 ? one (.7) : two (.7); if (c == 2) { p = one (.7); p.ch[1] = two (.7).ch[1]; } p.reverb = c ? .5 : 0; set (a, p); const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001)); std::printf ("  CPU at 96 kHz, %s: %.1f %%  (%g)\n", c == 0 ? "I" : c == 1 ? "II" : "both", 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0); }
    std::printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
