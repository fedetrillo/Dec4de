// SP3CTR4 circuit checks: idle voltages against the drawing, tone controls, power, feedback, sample rate, abuse, speed.
//   g++ -O3 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_spectra.cpp -o test_spectra
#include "../Source/dsp/SpectraAmp.h"
#include <chrono>
#include <cstdio>
using decade::SpectraAmp;
static const double w0 = 6.283185307179586;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static SpectraAmp::Params knobs (double v, double t, double b, double c) { SpectraAmp::Params p; p.volume = v; p.treble = t; p.bass = b; p.contour = c; return p; }
static void set (SpectraAmp& a, const SpectraAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (SpectraAmp& a, double fs, double f, double in, double secs = 0.12)
{
    a.reset(); const int per = std::max (4, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    const double fs = 96000;
    SpectraAmp a; a.setParams (knobs (0.5, 0.5, 0.5, 0.5));
    const auto tp = std::chrono::steady_clock::now(); a.prepare (fs); std::printf ("prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report(); double worst = 0;
    struct { const char* n; double got, want; } v[] { { "before choke", r.raw, 500 }, { "A", r.A, 480 }, { "B", r.B, 425 }, { "C", r.C, 320 }, { "V1a plate", r.v1ap, 195 }, { "V1a cath", r.v1ak, 1.5 }, { "V1b plate", r.v1bp, 195 }, { "V1b cath", r.v1bk, 1.5 },
        { "V2a cath", r.v2k, 0.75 }, { "V2a screen", r.v2s, 35 }, { "V2a plate", r.v2p, 75 }, { "V2b plate", r.v2bp, 340 }, { "V2b cath", r.v2bk, 90 }, { "KT88 grid", r.g1, -55 } };
    for (auto& x : v) { std::printf ("  %-12s %7.2f  drawing %6.2f  %+5.0f%%\n", x.n, x.got, x.want, 100 * (x.got / x.want - 1)); worst = std::max (worst, std::abs (x.got / x.want - 1)); }
    std::printf ("  KT88 %.0f / %.0f mA, screens %.1f mA, at rest the speaker moves %.5f V\n", 1e3 * r.i1, 1e3 * r.i2, 1e3 * r.is, drift);
    check (worst < 0.2 && drift < 0.02, "idle point");

    std::printf ("gain at 1 kHz by VOLUME:"); for (double x : { 0., 0.2, 0.4, 0.5, 0.6, 0.8, 1. }) { set (a, knobs (x, .5, .5, .5)); std::printf (" %.1f:%.1f", x, sine (a, fs, 1000, 1e-4).dB); } std::printf (" dB\n");
    auto curve = [&] (const char* n, SpectraAmp::Params p) { set (a, p); std::printf ("  %-11s", n); for (double f : { 40., 80., 150., 300., 600., 1200., 2500., 5000., 10000., 16000. }) std::printf (" %5.0f:%+5.1f", f, sine (a, fs, f, 1e-4).dB); std::printf ("\n"); };
    curve ("noon", knobs (.5, .5, .5, .5)); curve ("volume 10", knobs (1, .5, .5, .5));
    curve ("treble 10", knobs (.5, 1, .5, .5)); curve ("treble 0", knobs (.5, 0, .5, .5)); curve ("bass 10", knobs (.5, .5, 1, .5)); curve ("bass 0", knobs (.5, .5, 0, .5)); curve ("contour 10", knobs (.5, .5, .5, 1)); curve ("contour 0", knobs (.5, .5, .5, 0));

    // power, at a VOLUME where the preamp stays clean
    set (a, knobs (0.45, 0.5, 0.5, 1)); double best = 0, top = 0;
    for (double x : { 0.02, 0.05, 0.07, 0.08, 0.09, 0.1, 0.12, 0.15, 0.2, 0.4, 1. }) { const auto l = sine (a, fs, 400, x, 0.4); const double w = l.rms * l.rms / 8; top = std::max (top, w); if (l.thd < 5) best = std::max (best, w); std::printf ("  %.2f V in: %5.1f W  THD %5.2f %%  A %.0f V  grid %.2f\n", x, w, l.thd, a.supply(), a.report().pentGrid); }
    std::printf ("  %.0f W under 5 %%, %.0f W flat out\n", best, top); check (best > 48 && best < 85, "sixty watts");
    { set (a, knobs (.5, .5, .5, .5)); const double with = sine (a, fs, 1000, 1e-4).dB; SpectraAmp o; o.feedback = 1e-6; o.setParams (knobs (.5, .5, .5, .5)); o.prepare (fs); const double fb = sine (o, fs, 1000, 1e-4).dB - with; std::printf ("  feedback at 1 kHz: %.1f dB\n", fb); check (fb > 12 && fb < 26, "feedback"); }

    SpectraAmp hq; hq.prepare (192000); for (auto* x : { &a, &hq }) set (*x, knobs (.5, .6, .5, .5)); double off = 0; std::printf ("  96 / 192 kHz:");
    for (double f : { 60., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, fs, f, 1e-4).dB, y = sine (hq, 192000, f, 1e-4).dB; std::printf ("  %.0f: %.1f/%.1f", f, x, y); off = std::max (off, std::abs (x - y)); } std::printf ("\n"); check (off < 1, "sample rate");

    for (double rate : { 44100., 88200., 96000., 192000. })
    {
        SpectraAmp z; auto p = knobs (1, 1, 1, 1); z.setParams (p); z.prepare (rate); double mx = 0; unsigned q = 7; bool fin = true;
        for (int i = 0; i < 480000; ++i)
        {
            if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.volume = (q >> 8 & 255) / 255.; p.treble = (q >> 16 & 255) / 255.; p.bass = (q >> 24) / 255.; p.contour = 1 - p.volume; p.standby = i > 200000 && i < 330000; z.setParams (p); }
            q = q * 1664525u + 1013904223u; const double y = z.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
        }
        double tail = 0; p.volume = 0.5; z.setParams (p); for (int i = 0; i < (int) (2 * rate); ++i) { const double y = z.process (0); if (i > 1.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("  abuse at %.0f: max %.1f V, A %.0f, quiet again to %.4f V\n", rate, mx, z.supply(), tail); check (fin && mx < 110 && tail < 0.05, "abuse");
    }
    for (double x : { 0.05, 0.3 }) { set (a, knobs (.7, .5, .5, .5)); const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (x * std::sin (i * 0.02) * std::sin (i * 0.0001)); std::printf ("  CPU at 96 kHz, %.2f V: %.1f %%  (%g)\n", x, 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0); }
    std::printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
