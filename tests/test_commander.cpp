// C0MM4NDER circuit checks: idle voltages and signal levels against the drawing, data sheet figures, stability, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_commander.cpp -o test_commander
#include "../Source/dsp/CommanderAmp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::CommanderAmp;
static const double w0 = 6.283185307179586;
static CommanderAmp::Params knobs (int ch, double v, double b, double t, double m)
{
    CommanderAmp::Params p; p.in1 = ch != 2; p.in2 = ch != 1; p.vol1 = p.vol2 = v; p.bass1 = p.bass2 = b; p.treble1 = p.treble2 = t; p.master = m; return p;
}
static void set (CommanderAmp& a, const CommanderAmp::Params& p) { for (int i = 0; i < 30; ++i) a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
template <typename F> static Level sine (CommanderAmp& a, double fs, double f, double in, double secs, F&& probe)
{
    a.reset(); const int per = (int) std::lround (secs * f); const int n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0;
    for (int i = 0; i < 2 * n; ++i)
    {
        const double y0 = a.process (in * std::sin (w0 * f * i / fs)); const double y = probe (y0);
        if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; }
    }
    const double A = 2 * std::hypot (re, im) / n; e /= n;
    return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
static Level sine (CommanderAmp& a, double fs, double f, double in, double secs = 0.3) { return sine (a, fs, f, in, secs, [] (double y) { return y; }); }

int main()
{
    int bad = 0;
    auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    CommanderAmp a; set (a, knobs (3, 0.5, 0.5, 0.5, 0.5)); a.prepare (96000);
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    struct V { const char* n; double got, chart; };
    for (auto& x : std::vector<V> { { "T100 coll", r.c100, 17 }, { "T100 emit", r.e100, 4.5 }, { "T101 coll", r.c101, 22 }, { "T102 coll", r.c102, 17 }, { "T103 coll", r.c103, 22 }, { "T104 coll", r.c104, 22 },
             { "T112 coll", r.c112, 18 }, { "V1 plate", r.v1p, 150 }, { "V1 cath", r.v1k, 2.5 }, { "V2 plate", r.v2p, 300 }, { "V2 cath", r.v2k, 80 }, { "EL34 grid", r.g1, -39 },
             { "plates", r.B, 620 }, { "screens", r.S, 365 }, { "ECC81 B+", r.C, 350 }, { "2 EL34 mA", 1e3 * r.i1, 50 } })
    { const double e = 100 * (x.got / x.chart - 1); printf ("  %-10s %7.1f  drawing %7.1f  %+5.1f %%\n", x.n, x.got, x.chart, e); check (std::abs (e) < 18, x.n); }
    printf ("  idle output %.5f V, unbalance %.2f mA\n", drift, 1e3 * (r.i1 - r.i2)); check (drift < 0.05, "idle");

    // signal levels, 1 kHz, 20 mV rms at the jack, everything up but the tone controls (the printed AC voltages).
    // The jack here has the guitar's 10k in series, the meter's generator does not: 24 mV make up for it
    const double in = 0.020 * 1.41421 * 120.0 / 110.0;
    for (int ch = 1; ch < 3; ++ch)
    {
        set (a, knobs (ch, 1, 0.5, 0.5, 1));
        auto ac = [&] (double (*pick) (const CommanderAmp::Report&)) { a.reset(); double lo = 1e9, hi = -1e9; for (int i = 0; i < 38400; ++i) { a.process (in * std::sin (w0 * 1000 * i / 96000.)); if (i > 28800) { const double v = pick (a.report()); lo = std::min (lo, v); hi = std::max (hi, v); } } return (hi - lo) / 2.82843 * 1000; };
        if (ch == 1) printf ("  I : T100 %.0f mV (160), T101 %.0f (270), T104 %.0f (4000)\n", ac ([] (auto& q) { return q.c100; }), ac ([] (auto& q) { return q.c101; }), ac ([] (auto& q) { return q.c104; }));
        else printf ("  II: T102 %.0f mV (160), T103 %.0f (1400), FET %.0f (50), T112 %.0f (290), T104 %.0f (4000), V1 plate %.0f (30000), V2 %.0f (30000)\n",
                     ac ([] (auto& q) { return q.c102; }), ac ([] (auto& q) { return q.c103; }), ac ([] (auto& q) { return q.node; }), ac ([] (auto& q) { return q.c112; }), ac ([] (auto& q) { return q.c104; }), ac ([] (auto& q) { return q.v1p; }), ac ([] (auto& q) { return q.v2p; }));
    }
    // power: continuous, and the first cycles
    set (a, knobs (1, 1, 0.5, 0.5, 1));
    for (double x : { 0.005, 0.01, 0.015, 0.02, 0.025, 0.03, 0.05, 0.3 })
    { const auto l = sine (a, 96000, 1000, x, 0.5); double pk = 0; a.reset(); for (int i = 0; i < 960; ++i) pk = std::max (pk, std::abs (a.process (x * std::sin (w0 * 1000 * i / 96000.)))); printf ("  %.3f V in: %5.1f W, THD %4.1f %%, first cycles %5.1f W, supply %.0f V\n", x, l.rms * l.rms / 8, l.thd, pk * pk / 16, a.supply()); }
    // feedback
    {
        CommanderAmp o; o.feedback = 0; o.prepare (96000);
        set (a, knobs (1, 0.3, 0.5, 0.5, 0.3)); set (o, knobs (1, 0.3, 0.5, 0.5, 0.3));
        printf ("  feedback at 1 kHz: %.1f dB\n", sine (o, 96000, 1000, 1e-3).dB - sine (a, 96000, 1000, 1e-3).dB);
    }
    auto curve = [&] (const char* n, CommanderAmp::Params p) { set (a, p); const double z = sine (a, 96000, 300, 1e-3).dB; printf ("  %-14s", n); for (double f : { 40., 70., 150., 300., 700., 1500., 3000., 5000., 10000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 1e-3, 0.15).dB - z); printf ("   (300 Hz: %.1f dB)\n", z); };
    curve ("flat", knobs (1, 0.5, 0.5, 0.5, 0.5)); curve ("treble 10", knobs (1, 0.5, 0.5, 1, 0.5)); curve ("treble 0", knobs (1, 0.5, 0.5, 0, 0.5));
    curve ("bass 10", knobs (1, 0.5, 1, 0.5, 0.5)); curve ("bass 0", knobs (1, 0.5, 0, 0.5, 0.5));
    { auto p = knobs (1, 0.5, 0.5, 0.5, 0.5); p.bright1 = true; curve ("bright", p); p.bright1 = false; p.beat = true; curve ("beat", p); }
    { auto p = knobs (2, 0.5, 0.5, 0.5, 0.5); curve ("II flat", p); }
    // vibrato: loudest and quietest 10 ms
    for (double d : { 0., 0.3, 0.5, 0.7, 1. })
    {
        auto p = knobs (2, 0.2, 0.5, 0.5, 0.3); p.vibrato = d; set (a, p); double hi = 0, lo = 1e9, e = 0;
        for (int i = 0; i < 192000; ++i) { const double y = a.process (0.01 * std::sin (w0 * 1000 * i / 96000.)); e += y * y; if (i % 960 == 959) { if (i > 48000) { hi = std::max (hi, e); lo = std::min (lo, e); } e = 0; } }
        printf ("  vibrato %.1f: loudest %.1f dB, quietest %.1f dB, %.1f Hz\n", d, 10 * std::log10 (hi / 960), 10 * std::log10 (lo / 960), a.vibratoRate());
    }
    // everything up, no signal but a click: it has to die away at every rate the plugin uses
    for (double fs : { 88200., 96000., 192000. })
    {
        CommanderAmp b; b.prepare (fs); double tail = 0;
        for (auto p : { knobs (3, 1, 1, 1, 1), knobs (3, 1, 0, 1, 1), knobs (3, 0.5, 0.5, 0.5, 0.5) })
        { p.bright1 = p.bright2 = true; set (b, p); double mx = 0; for (int i = 0; i < (int) fs; ++i) { const double y = b.process (i < 8 ? 1e-4 : 0); if (i > 0.8 * fs) mx = std::max (mx, std::abs (y)); } tail = std::max (tail, mx); }
        printf ("  click at %.0f Hz, last 0.2 s: %.4f V\n", fs, tail); check (tail < 0.05, "self-oscillation");
    }
    CommanderAmp hq; hq.prepare (192000);
    printf ("  response (dB) 96 / 192 kHz:");
    for (auto* x : { &a, &hq }) set (*x, knobs (1, 0.4, 0.5, 0.6, 0.4));
    for (double f : { 80., 200., 500., 1200., 3000., 6000., 10000. })
    { const double x = sine (a, 96000, f, 5e-4, 0.2).dB, y = sine (hq, 192000, f, 5e-4, 0.2).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1.0, "sample rate"); }
    printf ("\n");
    double mx = 0; unsigned q = 7; auto p = knobs (3, 1, 1, 1, 1); p.vibrato = 1; p.reverb = 1; set (a, p); bool finite = true;
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.vol1 = p.vol2 = (q >> 8 & 255) / 255.; p.treble1 = p.bass2 = (q >> 16 & 255) / 255.; p.master = (q >> 24) / 255.; p.beat = q & 64; p.bright1 = q & 128; p.bright2 = q & 32; p.in1 = (i / 9000) % 3; p.standby = (i / 48000) % 4 == 3; a.setParams (p); }
        q = q * 1664525u + 1013904223u;
        const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005));
        finite = finite && std::isfinite (y); mx = std::max (mx, std::abs (y));
    }
    printf ("  abuse: max %.0f V, supply %.0f V\n", mx, a.supply()); check (finite && mx < 150 && a.supply() > 20 && a.supply() < 700, "abuse");
    p = knobs (2, 0.6, 0.5, 0.5, 0.6); p.reverb = 0.4; p.vibrato = 0.5; set (a, p);
    const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001));
    printf ("  CPU at 96 kHz, channel II: %.1f %%  (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5, sink * 0);
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
