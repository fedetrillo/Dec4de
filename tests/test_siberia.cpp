// S1B3R14 (hybrid 200 W bass amp): idle voltages, gains, knobs, power, response, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_siberia.cpp && ./t
#include "../Source/dsp/SiberiaAmp.h"
#include <chrono>
#include <cstdio>
#include <functional>
using decade::SiberiaAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;

struct Tone { double rms, thd; };
// level and distortion of what `probe` reads while a sine plays
static Tone sine (SiberiaAmp& a, double fs, double f, double v, std::function<double (double)> probe)
{
    const int per = (int) std::lround (fs / f), n = per * std::max (4, (int) (0.1 * f)); f = fs / per;
    for (int i = 0; i < std::max (n, (int) (0.4 * fs)) / per * per; ++i) a.process (v * std::sin (pi2 * f * i / fs));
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
    { double g, p, i = SiberiaAmp::tube (-1.5, 250, g, p); std::printf ("6N2P-EV at 250 V, -1.5 V: %.2f mA, %.2f mA/V, mu %.1f (sheet 2.3, 2.1, 97.5)\n", i * 1e3, g * 1e3, g / p); check (std::abs (g / p / 97.5 - 1) < 0.06 && std::abs (i / 2.3e-3 - 1) < 0.15, "valve"); }
    SiberiaAmp a; SiberiaAmp::Params p;
    auto t0 = std::chrono::steady_clock::now(); a.setParams (p); a.prepare (fs);
    std::printf ("prepare %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1e3);
    auto r = a.report();
    std::printf ("idle: valve supply %.0f, plate %.0f, cathode %.2f (%.2f mA); follower grid %.1f cathode %.1f tap %.1f; rails +%.1f -%.1f; out %.2g\n", r.hv, r.plate, r.cath, r.cath / 1.5, r.g2, r.k2, r.tap, r.vp, r.vn, r.out);
    check (std::abs (r.vp - 50) < 1.5 && std::abs (r.out) < 1e-6 && r.plate > 90 && r.plate < 170, "idle point");

    auto level = [&] (double f, double v, auto get) { return sine (a, fs, f, v, [&, get] (double) { return get (a.report()); }).rms / (v / std::sqrt (2.0)); };
    std::printf ("gains at 1 kHz, all at noon: valve x%.1f, EQ out %.3f, wiper %.4f, tap %.4f, speaker x%.2f\n", level (1000, .01, [] (auto q) { return q.plate; }), level (1000, .01, [] (auto q) { return q.eq; }),
                 level (1000, .01, [] (auto q) { return q.wiper; }), level (1000, .01, [] (auto q) { return q.tap; }), level (1000, .01, [] (auto q) { return q.out; }));

    p.volume = 1; p.treble = p.himid = p.lomid = p.bass = 1; a.setParams (p); double wMax = 0, thd100 = 1;
    std::printf ("  in V    W into 4 ohm   THD     rails  LED mA  (1 kHz)\n");
    for (double x : { 0.01, 0.02, 0.05, 0.075, 0.1, 0.12, 0.2, 0.3, 0.5, 1.0, 3.0 })
    {
        auto t = sine (a, fs, 1000, x, [] (double y) { return y; }); const double w = t.rms * t.rms / 4; wMax = std::max (wMax, w); if (w < 120) thd100 = t.thd;
        double led = 0; for (int i = 0; i < 960; ++i) { a.process (x * std::sin (pi2 * i / 96)); led = std::max (led, a.ledCurrent()); }
        std::printf ("  %5.2f  %8.2f  %7.3f%%  %5.1f  %6.2f\n", x, w, 100 * t.thd, a.rails(), led * 1e3);
    }
    check (wMax > 200 && wMax < 420, "power"); check (thd100 < 0.03, "only the valve's distortion below the rails");
    {   // power at the edge: everything on ten, raise until the rails add to the 2 % of the valve
        double best = 0; SiberiaAmp b; SiberiaAmp::Params q; q.volume = 1; q.treble = q.himid = q.lomid = q.bass = 1; b.prepare (fs); b.setParams (q);
        for (double x = 0.02; x < 0.2; x *= 1.03) { auto t = sine (b, fs, 1000, x, [] (double y) { return y; }); if (t.thd > 0.03) break; best = t.rms * t.rms / 4; }
        std::printf ("power at 3%%: %.0f W, rails %.1f V\n", best, b.rails()); check (best > 170 && best < 230, "200 W into 4 ohm");
    }

    std::printf ("response, dB against 1 kHz at noon:\n        f   noon   T10    T0   HM10   HM0   LM10   LM0   B10    B0   bright  all10\n");
    SiberiaAmp::Params q[11]; for (auto& x : q) { x.volume = 0.5; }
    q[1].treble = 1; q[2].treble = 0; q[3].himid = 1; q[4].himid = 0; q[5].lomid = 1; q[6].lomid = 0; q[7].bass = 1; q[8].bass = 0; q[9].bright = true; q[10].treble = q[10].himid = q[10].lomid = q[10].bass = 1;
    double ref = 0; for (double f : { 1000.0, 20.0, 40.0, 80.0, 150.0, 300.0, 600.0, 1000.001, 2000.0, 4000.0, 8000.0, 16000.0 })
    {
        if (ref != 0) std::printf ("  %7.0f", f);
        for (int k = 0; k < 11; ++k) { a.setParams (q[k]); const double m = sine (a, fs, f, 0.002, [] (double y) { return y; }).rms; if (ref == 0) { ref = m; break; } std::printf (" %6.1f", db (m / ref)); }
        if (ref != 0) std::printf ("\n");
    }
    { SiberiaAmp::Params z; z.volume = 1; z.treble = z.himid = z.lomid = z.bass = 0; a.setParams (z); const double m = sine (a, fs, 1000, 0.1, [] (double y) { return y; }).rms; std::printf ("all four at zero: %.2g V rms\n", m); }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })     // everything on ten, hammered, then left alone
    {
        SiberiaAmp b; SiberiaAmp::Params m; m.treble = m.himid = m.lomid = m.bass = m.volume = 1; m.bright = true; b.prepare (rate); b.setParams (m);
        double pk = 0, tail = 0; bool fin = true;
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / 200 % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (4 * rate); ++i) { const double y = b.process (0); if (i > 3.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V\n", rate, pk, tail);
        check (fin && pk < 60 && tail < 0.05, "stable");
    }
    p = {}; p.volume = 0.7; a.setParams (p); a.reset(); t0 = std::chrono::steady_clock::now(); double acc = 0;
    for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (0.2 * std::sin (pi2 * 110 * i / fs));
    std::printf ("cpu %.1f%% of a core at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc * 0);
    return bad;
}
