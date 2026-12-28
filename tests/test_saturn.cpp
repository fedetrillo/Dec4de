// S4TURN 60 circuit checks: idle voltages against the drawing, power, tone, tremolo, reverb, stability, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_saturn.cpp -o test_saturn
#include "../Source/dsp/SaturnAmp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::SaturnAmp;
static const double w0 = 6.283185307179586;
static SaturnAmp::Params knobs (int ch, double v, double t = 0.5, double b = 0.5)
{
    SaturnAmp::Params p; for (int c = 0; c < 2; ++c) { p.ch[c].in = (ch >> c) & 1; p.ch[c].volume = v; p.ch[c].treble = t; p.ch[c].bass = b; } p.tremPedal = false; return p;
}
static void set (SaturnAmp& a, const SaturnAmp::Params& p) { for (int i = 0; i < 40; ++i) a.setParams (p); a.reset(); for (int i = 0; i < 20000; ++i) a.process (0); }
struct Level { double rms, dB, thd; };
static Level sine (SaturnAmp& a, double fs, double f, double in, double secs = 0.2)
{
    a.reset(); const int per = std::max (1, (int) std::lround (secs * f)); const int n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i)
    {
        const double y = a.process (in * std::sin (w0 * f * i / fs));
        if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; }
    }
    const double A = 2 * std::hypot (re, im) / n; dc /= n; e = e / n - dc * dc;
    return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}

int main()
{
    int bad = 0;
    auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    SaturnAmp a; a.setParams (knobs (3, 0.5)); a.prepare (96000);
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    struct V { const char* n; double got, chart; };
    for (auto& x : std::vector<V> { { "TR1 coll", r.c1, 10.5 }, { "TR1 emit", r.e1, 4 }, { "TR2 coll", r.c2, 10 }, { "TR8 emit", r.e8, 4 }, { "TR8 coll", r.c8, 17 }, { "TR9 base", r.b9, 26 } })
    { const double e = 100 * (x.got / x.chart - 1); printf ("  %-10s %6.2f  drawing %6.2f  %+5.1f %%\n", x.n, x.got, x.chart, e); check (std::abs (e) < 20, x.n); }
    printf ("  A %.1f, B %.1f, middle %.1f, TR2 emit %.2f, TR9 %.0f mA, output pair %.0f mA, idle output %.5f V\n", r.A, r.B, r.mid, r.e2, 1e3 * r.i9, 1e3 * r.idle, drift); check (drift < 0.05, "idle");
    for (int ch = 1; ch < 3; ++ch)
    {
        set (a, knobs (ch, 1)); printf ("  channel %d, 1 kHz, VOLUME 10:\n", ch);
        for (double mv : { 1., 5., 10., 20., 35., 50., 70., 100., 200., 500. })
        { const auto l = sine (a, 96000, 1000, mv * 1.414e-3, 0.15); printf ("   %6.1f mV rms: %5.1f W, THD %4.1f %%, supply %.0f V\n", mv, l.rms * l.rms / 7.5, l.thd, a.supply()); }
    }
    { SaturnAmp o; o.feedback = 0; o.setParams (knobs (1, 0.7)); o.prepare (96000); set (a, knobs (1, 0.7)); set (o, knobs (1, 0.7));
      printf ("  feedback: "); for (double f : { 60., 200., 1000., 5000., 10000. }) printf (" %.0f Hz %.1f dB", f, sine (o, 96000, f, 1e-3).dB - sine (a, 96000, f, 1e-3).dB); printf ("\n"); }
    auto curve = [&] (const char* n, SaturnAmp::Params p) { set (a, p); const double z = sine (a, 96000, 300, 1e-3).dB; printf ("  %-12s", n); for (double f : { 40., 70., 150., 300., 700., 1500., 3000., 5000., 10000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 1e-3, 0.12).dB - z); printf ("   (300 Hz: %.1f dB)\n", z); };
    for (int c = 1; c < 3; ++c)
    {
        printf ("  channel %d\n", c);
        curve ("5 / 5", knobs (c, 0.5)); curve ("treble 10", knobs (c, 0.5, 1)); curve ("treble 0", knobs (c, 0.5, 0)); curve ("bass 10", knobs (c, 0.5, 0.5, 1)); curve ("bass 0", knobs (c, 0.5, 0.5, 0)); curve ("all 10", knobs (c, 0.5, 1, 1)); curve ("volume 10", knobs (c, 1));
    }
    for (double d : { 0., 0.25, 0.5, 0.75, 0.9, 1. })
    {
        auto p = knobs (2, 0.5); p.tremPedal = true; p.ch[1].depth = d; set (a, p); double hi = 0, lo = 1e9, e = 0, at = 0;
        for (int i = 0; i < 192000; ++i) { const double y = a.process (0.005 * std::sin (w0 * 1000 * i / 96000.)); e += y * y; if (i % 480 == 479) { if (i > 48000) { if (e > hi) { hi = e; at = a.cycle(); } lo = std::min (lo, e); } e = 0; } }
        printf ("  tremolo %.2f: loudest %.1f dB at %.2f, quietest %.1f dB, %.1f Hz\n", d, 10 * std::log10 (hi / 480), at, 10 * std::log10 (lo / 480), a.tremoloRate());
    }
    for (double rv : { 0.3, 0.6, 1.0 }) { auto p = knobs (1, 0.6); double e[2]; for (int k = 0; k < 2; ++k) { p.ch[0].reverb = k ? rv : 0; set (a, p); unsigned q = 1; e[k] = 0; double lp = 0; for (int i = 0; i < 192000; ++i) { q = q * 1664525u + 1013904223u; lp += 0.1 * (((q >> 12) / 1048576. * 2 - 1) - lp); const double y = a.process (i < 96000 ? 0.02 * lp : 0); if ((k == 0) == (i < 96000) && (i > 48000) && i < 110000) e[k] += y * y; } } printf ("  reverb %.1f against the dry sound at VOLUME 6: %.1f dB\n", rv, 10 * std::log10 (e[1] / 14000 / (e[0] / 48000))); }
    for (double fs : { 88200., 96000., 192000. })
    {
        SaturnAmp b; b.setParams (knobs (3, 1, 1, 1)); b.prepare (fs); double tail = 0;
        for (auto p : { knobs (3, 1, 1, 1), knobs (3, 0.5) }) { set (b, p); double mx = 0; for (int i = 0; i < (int) fs; ++i) { const double y = b.process (i < 8 ? 1e-3 : 0); if (i > 0.8 * fs) mx = std::max (mx, std::abs (y)); } tail = std::max (tail, mx); }
        printf ("  click at %.0f Hz, last 0.2 s: %.4f V\n", fs, tail); check (tail < 0.05, "self-oscillation");
    }
    // started with REVERB open: it has to live, and to ring as loud as one whose REVERB was opened later
    for (double fs : { 22050., 44100., 96000. })
    {
        auto on = knobs (1, 0.5); on.ch[0].reverb = 0.5; SaturnAmp x, y; x.setParams (on); x.prepare (fs); y.setParams (knobs (1, 0.5)); y.prepare (fs); y.setParams (on); for (int i = 0; i < (int) fs; ++i) { x.process (0); y.process (0); }
        double e = 0, d = 0; for (int i = 0; i < (int) fs; ++i) { const double in = i < 200 ? 0.05 * std::sin (i * 0.1) : 0, p = x.process (in), q = y.process (in); if (i > 2000) { e += q * q; d += p * p; } }
        printf ("  started with REVERB open at %.0f Hz: %+.2f dB from opened later\n", fs, 10 * std::log10 (d / e)); check (std::abs (10 * std::log10 (d / e)) < 1.0, "start with REVERB open");
    }
    { SaturnAmp hq; hq.prepare (192000); printf ("  96 / 192 kHz:"); for (auto* x : { &a, &hq }) { set (*x, knobs (2, 0.5)); for (int i = 0; i < 200000; ++i) x->process (0); }
      for (double f : { 80., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, 96000, f, 1e-3).dB, y = sine (hq, 192000, f, 1e-3).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1.0, "sample rate"); } printf ("\n"); }
    double mx = 0; unsigned q = 7; auto p = knobs (3, 1, 1, 1); set (a, p); bool finite = true; a.worst = 0;
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; for (int c = 0; c < 2; ++c) { auto& k = p.ch[c]; k.volume = (q >> 8 & 255) / 255.; k.treble = k.bass = (q >> 16 & 255) / 255.; k.reverb = k.depth = (q >> 20 & 255) / 255.; k.low = q & (64 << c); k.in = (i / 9000 + c) % 3; } p.speed = (q >> 12 & 255) / 255.; p.tremPedal = q & 512; p.reverbPedal = q & 1024; a.setParams (p); }
        q = q * 1664525u + 1013904223u;
        const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005));
        finite = finite && std::isfinite (y); mx = std::max (mx, std::abs (y));
    }
    printf ("  abuse: max %.0f V, supply %.0f V, most iterations %d\n", mx, a.supply(), a.worst); check (finite && mx < 80 && a.supply() > 25 && a.supply() < 75, "abuse");
    for (int both = 0; both < 2; ++both)
    {
        p = knobs (both ? 3 : 1, 0.8); p.ch[0].reverb = 0.4; p.tremPedal = true; p.ch[0].depth = 0.6; set (a, p);
        const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001));
        printf ("  CPU at 96 kHz, %s, tremolo, reverb: %.1f %%  (%g)\n", both ? "both channels" : "one channel", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5, sink * 0);
    }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
