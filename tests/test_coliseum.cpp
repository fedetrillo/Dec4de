// C0L1S3UM (transistor bass amp of the seventies): idle voltages, gains, knobs, power, response, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_coliseum.cpp && ./t
#include "../Source/dsp/ColiseumAmp.h"
#include <chrono>
#include <cstdio>
#include <functional>
using decade::ColiseumAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;

struct Tone { double rms, thd; };
static Tone sine (ColiseumAmp& a, double fs, double f, double v, std::function<double (double)> probe)
{
    const int per = (int) std::lround (fs / f), n = per * std::max (4, (int) (0.1 * f)); f = fs / per;
    for (int i = 0; i < std::max (n, (int) (0.3 * fs)) / per * per; ++i) a.process (v * std::sin (pi2 * f * i / fs));
    double c[10] {}, d[10] {}, sum = 0, sq = 0;
    for (int i = 0; i < n; ++i)
    {
        const double y = probe (a.process (v * std::sin (pi2 * f * i / fs))); sum += y; sq += y * y;
        for (int k = 1; k < 10; ++k) { c[k] += y * std::cos (pi2 * k * f * i / fs); d[k] += y * std::sin (pi2 * k * f * i / fs); }
    }
    double hh = 0; for (int k = 2; k < 10; ++k) hh += c[k] * c[k] + d[k] * d[k];
    return { std::sqrt (std::max (0.0, sq / n - sum * sum / n / n)), std::sqrt (hh / (c[1] * c[1] + d[1] * d[1])) };
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }

int main()
{
    const double fs = 96000;
    ColiseumAmp a; ColiseumAmp::Params p;
    auto t0 = std::chrono::steady_clock::now(); a.setParams (p); a.prepare (fs);
    std::printf ("prepare %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1e3);
    auto r = a.report();
    std::printf ("idle: FET source %.2f, first output %.2f; collectors %.1f %.1f %.1f %.1f, adder %.1f; rails +%.1f -%.1f; out %.2g\n", r.source, r.first, r.c[0], r.c[1], r.c[2], r.c[3], r.c[4], r.vp, r.vn, r.out);
    check (std::abs (r.vp - 50) < 1.5 && std::abs (r.out) < 1e-6 && r.first > 0 && r.first < 8, "idle point");
    for (double c : r.c) check (c > 5 && c < 16, "collector has room both ways");

    auto level = [&] (double f, double v, auto get) { return sine (a, fs, f, v, [&, get] (double) { return get (a.report()); }).rms / (v / std::sqrt (2.0)); };
    std::printf ("first stage, x:   40 Hz  %.1f   200 Hz %.1f   1 kHz %.1f   5 kHz %.1f\n", level (40, .01, [] (auto q) { return q.first; }), level (200, .01, [] (auto q) { return q.first; }), level (1000, .01, [] (auto q) { return q.first; }), level (5000, .01, [] (auto q) { return q.first; }));
    p.brite = true; a.setParams (p);
    std::printf ("  on BRITE:       40 Hz  %.1f   200 Hz %.1f   1 kHz %.1f   5 kHz %.1f\n", level (40, .01, [] (auto q) { return q.first; }), level (200, .01, [] (auto q) { return q.first; }), level (1000, .01, [] (auto q) { return q.first; }), level (5000, .01, [] (auto q) { return q.first; }));
    p.brite = false; p.input2 = true; a.setParams (p); const double two = level (1000, .01, [] (auto q) { return q.first; });
    p.input2 = false; a.setParams (p); const double one = level (1000, .01, [] (auto q) { return q.first; });
    std::printf ("INPUT 2 against INPUT 1: %.2f dB\n", db (two / one)); check (std::abs (db (two / one) + 6.02) < 0.2, "INPUT 2 is 6 dB down");

    std::printf ("  in V   W into 4 ohm    THD    rails  first  adder  (100 Hz, VOLUME 5, tone at noon)\n");
    p = {}; a.setParams (p);
    for (double x : { 0.01, 0.03, 0.05, 0.1, 0.2, 0.3, 0.5, 1.0, 3.0 })
    {
        auto t = sine (a, fs, 100, x, [] (double y) { return y; }); double f1 = 0, su = 0;
        for (int i = 0; i < 960; ++i) { a.process (x * std::sin (pi2 * i / 960)); auto q = a.report(); f1 = std::max (f1, std::abs (q.first - r.first)); su = std::max (su, std::abs (q.c[4] - r.c[4])); }
        std::printf ("  %5.2f  %8.2f  %8.2f%%  %5.1f  %5.1f  %5.1f\n", x, t.rms * t.rms / 4, 100 * t.thd, a.rails(), f1, su);
    }
    for (double cabs : { 1.0, 2.0 })      // clean power at 1 kHz, MID alone so that nothing before it clips
    {
        ColiseumAmp b; ColiseumAmp::Params q; q.volume = 0.8; b.prepare (fs); b.setParams (q); b.setSpeaker (cabs); double best = 0, th = 0;
        for (double x = 0.003; x < 0.5; x *= 1.04) { auto t = sine (b, fs, 400, x, [] (double y) { return y; }); if (t.thd > 0.05) break; best = t.rms * t.rms * cabs / 4; th = t.thd; }
        std::printf ("power into %.0f ohm: %.0f W (%.1f%%), rails %.1f V\n", 4 / cabs, best, th * 100, b.rails());
        check (cabs < 2 ? best > 160 && best < 250 : best > 270 && best < 370, "power");
    }

    std::printf ("response, dB against 1 kHz at noon:\n        f   noon  brite   LB10    LB0   HB10    HB0    M10     M0    MHI    T10     T0    THI\n");
    ColiseumAmp::Params q[12]; q[1].brite = true; q[2].lobass = 1; q[3].lobass = 0; q[4].hibass = 1; q[5].hibass = 0; q[6].mid = 1; q[7].mid = 0; q[8].midHi = true; q[9].treble = 1; q[10].treble = 0; q[11].trebleHi = true;
    double ref = 0; for (double f : { 1000.0, 20.0, 30.0, 50.0, 80.0, 120.0, 200.0, 300.0, 500.0, 700.0, 1000.001, 2000.0, 4000.0, 8000.0, 12000.0 })
    {
        if (ref != 0) std::printf ("  %7.0f", f);
        for (int k = 0; k < 12; ++k) { a.setParams (q[k]); const double m = sine (a, fs, f, 0.001, [] (double y) { return y; }).rms; if (ref == 0) { ref = m; break; } std::printf (" %6.1f", db (m / ref)); }
        if (ref != 0) std::printf ("\n");
    }
    std::printf ("each band alone, dB:\n        f     LO     HI    MID   TREB\n");
    for (double f : { 20.0, 30.0, 50.0, 80.0, 120.0, 200.0, 300.0, 500.0, 700.0, 1000.0, 2000.0, 4000.0, 8000.0 })
    {
        std::printf ("  %7.0f", f);
        for (int k = 0; k < 4; ++k) { ColiseumAmp::Params z; z.lobass = k == 0; z.hibass = k == 1; z.mid = k == 2; z.treble = k == 3; a.setParams (z); std::printf (" %6.1f", db (sine (a, fs, f, 0.001, [] (double y) { return y; }).rms / ref)); }
        std::printf ("\n");
    }
    { ColiseumAmp::Params z; z.lobass = z.hibass = z.mid = z.treble = 0; a.setParams (z); const double m = sine (a, fs, 1000, 0.1, [] (double y) { return y; }).rms; std::printf ("all four at zero: %.2g V rms\n", m); check (m < 0.2, "silence with the four bands at zero"); }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })     // everything on ten, hammered, then left alone
    {
        ColiseumAmp b; ColiseumAmp::Params m; m.volume = m.lobass = m.hibass = m.mid = m.treble = 1; m.trebleHi = m.midHi = true; b.prepare (rate); b.setParams (m);
        double pk = 0, tail = 0; bool fin = true; const int half = (int) (rate / 240);
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / half % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (4 * rate); ++i) { const double y = b.process (0); if (i > 3.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V\n", rate, pk, tail);
        check (fin && pk < 60 && tail < 0.05, "stable");
    }
    for (double x : { 0.05, 0.5 })
    {
        p = {}; p.volume = 0.7; a.setParams (p); a.reset(); t0 = std::chrono::steady_clock::now(); double acc = 0;
        for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (x * std::sin (pi2 * 110 * i / fs));
        std::printf ("cpu %.1f%% of a core at 96 kHz, %.2f V in (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), x, acc * 0);
    }
    return bad;
}
