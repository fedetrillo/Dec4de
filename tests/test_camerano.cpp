// C4MER4N0 circuit checks: idle voltages and signal levels against the drawing, power, tone, tremolo, reverb, stability, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_camerano.cpp -o test_camerano
#include "../Source/dsp/CameranoAmp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::CameranoAmp;
static const double w0 = 6.283185307179586;
static CameranoAmp::Params knobs (int ch, double v, double t = 0.5, double b = 0.5)
{
    CameranoAmp::Params p; p.in1 = ch != 2; p.in2 = ch != 1; p.vol1 = p.vol2 = v; p.treble = t; p.bass = b; p.reverb = 0; return p;
}
static void set (CameranoAmp& a, const CameranoAmp::Params& p) { for (int i = 0; i < 40; ++i) a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (CameranoAmp& a, double fs, double f, double in, double secs = 0.2)
{
    a.reset(); const int per = std::max (1, (int) std::lround (secs * f)); const int n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0;
    for (int i = 0; i < 2 * n; ++i)
    {
        const double y = a.process (in * std::sin (w0 * f * i / fs));
        if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; }
    }
    const double A = 2 * std::hypot (re, im) / n; e /= n;
    return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}

int main()
{
    int bad = 0;
    auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    CameranoAmp a; { auto p = knobs (3, 0.5); p.trem1 = true; p.depth = 0; a.setParams (p); } a.prepare (96000);
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    struct V { const char* n; double got, chart; };
    for (auto& x : std::vector<V> { { "TR1 emit", r.e1, 4.1 }, { "TR2 emit", r.e2, 20.5 }, { "TR3 emit", r.e3, 21 }, { "TR4 emit", r.e4, 3.9 }, { "TR10 emit", r.e10, 11 }, { "TR10 coll", r.c10, 4.2 },
             { "TR11 emit", r.e11, 11 }, { "TR11 coll", r.c11, 5.3 }, { "TR12 base", r.b12, 9 }, { "TR12 emit", r.e12, 8.5 }, { "TR12 coll", r.c12, 30 }, { "supply", r.B, 59 }, { "middle", r.mid, 29.5 } })
    { const double e = 100 * (x.got / x.chart - 1); printf ("  %-10s %6.2f  drawing %6.2f  %+5.1f %%\n", x.n, x.got, x.chart, e); check (std::abs (e) < 20, x.n); }
    printf ("  TR2 coll %.1f, TR16 coll %.1f, output pair %.0f mA, TR12 %.0f mA, idle output %.5f V\n", r.c2, r.c16, 1e3 * r.idle, 1e3 * r.i12, drift); check (drift < 0.05, "idle");
    for (int ch = 1; ch < 3; ++ch)
    {
        set (a, knobs (ch, 1)); printf ("  channel %d, 1 kHz, VOLUME 10:\n", ch);
        for (double mv : { 0.5, 1., 2., 5., 10., 24., 50., 100., 300., 1000. })
        { const auto l = sine (a, 96000, 1000, mv * 1.414e-3, 0.15); printf ("   %6.1f mV rms: %5.1f W, THD %4.1f %%, supply %.0f V\n", mv, l.rms * l.rms / 4, l.thd, a.supply()); }
    }
    { CameranoAmp o; o.feedback = 0; o.setParams (knobs (1, 0.7)); o.prepare (96000); set (a, knobs (1, 0.7)); set (o, knobs (1, 0.7));
      printf ("  feedback: "); for (double f : { 60., 200., 1000., 5000., 10000. }) printf (" %.0f Hz %.1f dB", f, sine (o, 96000, f, 1e-5).dB - sine (a, 96000, f, 1e-5).dB); printf ("\n"); }
    auto curve = [&] (const char* n, CameranoAmp::Params p) { set (a, p); const double z = sine (a, 96000, 300, 2e-4).dB; printf ("  %-14s", n); for (double f : { 40., 70., 150., 300., 700., 1500., 3000., 5000., 10000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 2e-4, 0.12).dB - z); printf ("   (300 Hz: %.1f dB)\n", z); };
    curve ("I normal", knobs (1, 0.7)); { auto p = knobs (1, 0.7); p.organ = true; curve ("organ all", p); p.tabMedium = p.tabTreble = false; curve ("organ bass", p); p.tabBass = false; p.tabMedium = true; curve ("organ medium", p); p.tabMedium = false; p.tabTreble = true; curve ("organ treble", p); }
    curve ("II flat", knobs (2, 0.5)); curve ("II treble 10", knobs (2, 0.5, 1)); curve ("II treble 0", knobs (2, 0.5, 0)); curve ("II bass 10", knobs (2, 0.5, 0.5, 1)); curve ("II bass 0", knobs (2, 0.5, 0.5, 0));
    { auto p = knobs (2, 0.5); p.trem2 = true; p.tremPedal = false; curve ("through trem", p); }
    for (double d : { 0., 0.25, 0.5, 0.75, 1. })
    {
        auto p = knobs (2, 0.5); p.trem2 = true; p.depth = d; set (a, p); double hi = 0, lo = 1e9, e = 0, xl = 99, xh = 0, at = 0;
        for (int i = 0; i < 144000; ++i) { const double y = a.process (0.002 * std::sin (w0 * 1000 * i / 96000.)); e += y * y; xl = std::min (xl, a.report().x); xh = std::max (xh, a.report().x); if (i % 480 == 479) { if (i > 48000) { if (e > hi) { hi = e; at = a.cycle(); } lo = std::min (lo, e); } e = 0; } }
        printf ("  tremolo %.2f: loudest %.1f dB at %.2f, quietest %.1f dB, %.1f Hz, TR4 %.1f .. %.1f V\n", d, 10 * std::log10 (hi / 480), at, 10 * std::log10 (lo / 480), a.tremoloRate(), xl, xh);
    }
    { auto p = knobs (1, 0.8); double e[2]; for (int k = 0; k < 2; ++k) { p.reverb = k ? 1 : 0; set (a, p); unsigned q = 1; e[k] = 0; double lp = 0; for (int i = 0; i < 192000; ++i) { q = q * 1664525u + 1013904223u; lp += 0.1 * (((q >> 12) / 1048576. * 2 - 1) - lp); const double y = a.process (i < 96000 ? 0.002 * lp : 0); if ((k == 0) == (i < 96000) && (i > 48000) && i < 110000) e[k] += y * y; } } printf ("  reverb 10 against the dry sound at VOLUME 8: %.1f dB\n", 10 * std::log10 (e[1] / 14000 / (e[0] / 48000))); }
    for (double fs : { 88200., 96000., 192000. })
    {
        CameranoAmp b; b.prepare (fs); double tail = 0;
        for (auto p : { knobs (3, 1, 1, 1), knobs (3, 0.5) }) { set (b, p); double mx = 0; for (int i = 0; i < (int) fs; ++i) { const double y = b.process (i < 8 ? 1e-4 : 0); if (i > 0.8 * fs) mx = std::max (mx, std::abs (y)); } tail = std::max (tail, mx); }
        printf ("  click at %.0f Hz, last 0.2 s: %.4f V\n", fs, tail); check (tail < 0.05, "self-oscillation");
    }
    { CameranoAmp hq; hq.prepare (192000); printf ("  96 / 192 kHz:"); for (auto* x : { &a, &hq }) set (*x, knobs (2, 0.5));
      for (double f : { 80., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, 96000, f, 2e-4).dB, y = sine (hq, 192000, f, 2e-4).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1.0, "sample rate"); } printf ("\n"); }
    double mx = 0, big = 0; unsigned q = 7; auto p = knobs (3, 1, 1, 1); p.depth = 1; p.reverb = 1; set (a, p); bool finite = true;
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.vol1 = p.vol2 = (q >> 8 & 255) / 255.; p.treble = p.bass = (q >> 16 & 255) / 255.; p.organ = q & 64; p.tabBass = q & 128; p.trem1 = q & 32; p.trem2 = q & 256; p.tremPedal = q & 512; p.reverbPedal = q & 1024; p.low1 = q & 2048; p.in1 = (i / 9000) % 3; a.setParams (p); }
        q = q * 1664525u + 1013904223u;
        const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005));
        finite = finite && std::isfinite (y); mx = std::max (mx, std::abs (y)); big = std::max (big, std::abs (a.report().mid - 30));
    }
    printf ("  abuse: max %.0f V, supply %.0f V, most iterations %d\n", mx, a.supply(), a.worst); check (finite && mx < 60 && a.supply() > 20 && a.supply() < 65, "abuse");
    p = knobs (1, 0.8); p.reverb = 0.4; p.trem1 = true; set (a, p);
    const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001));
    printf ("  CPU at 96 kHz, channel I, tremolo, reverb: %.1f %%  (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5, sink * 0);
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
