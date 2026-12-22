// Sinmarc B 2160 C: idle voltages against the drawing, sensitivity, power, response, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_sinmarc.cpp && ./t
#include "../Source/dsp/SinmarcAmp.h"
#include <chrono>
#include <cstdio>
using decade::SinmarcAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;

struct Tone { double rms, thd; };
static Tone sine (SinmarcAmp& a, double fs, double f, double v)
{
    const int per = (int) std::lround (fs / f), n = per * std::max (4, (int) (0.1 * f)); f = fs / per;
    for (int i = 0; i < std::max (n, (int) (0.4 * fs)) / per * per; ++i) a.process (v * std::sin (pi2 * f * i / fs));
    double c[10] {}, d[10] {}, sum = 0, sq = 0;
    for (int i = 0; i < n; ++i)
    {
        const double y = a.process (v * std::sin (pi2 * f * i / fs)); sum += y; sq += y * y;
        for (int k = 1; k < 10; ++k) { c[k] += y * std::cos (pi2 * k * f * i / fs); d[k] += y * std::sin (pi2 * k * f * i / fs); }
    }
    double hh = 0; for (int k = 2; k < 10; ++k) hh += c[k] * c[k] + d[k] * d[k];
    return { std::sqrt (std::max (0.0, sq / n - sum * sum / n / n)), std::sqrt (hh / (c[1] * c[1] + d[1] * d[1])) };
}

int main()
{
    const double fs = 96000;
    SinmarcAmp a; SinmarcAmp::Params p; p.ch[1].on = true;
    auto t0 = std::chrono::steady_clock::now(); a.setParams (p); a.prepare (fs);
    std::printf ("prepare %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1e3);
    for (int i = 0; i < 3 * fs; ++i) a.process (0);
    const auto r = a.report();
    struct { const char* n; double got, want; } v[] { { "A", r.A, 545 }, { "B", r.B, 540 }, { "C", r.C, 430 }, { "D", r.D, 390 }, { "E", r.E, 325 },
        { "CB 1 plate", r.v1p, 215 }, { "CB 1 cath", r.v1k, 1.75 }, { "CB 2 plate", r.v2p, 215 }, { "CB 2 cath", r.v2k, 1.75 }, { "CB 3 plate", r.v3p, 230 }, { "CB 3 cath", r.v3k, 1.7 },
        { "GB 1 plate", r.g1p, 230 }, { "GB 1 cath", r.g1k, 1.7 }, { "GB 2 plate", r.g2p, 230 }, { "GB 2 cath", r.g2k, 1.7 },
        { "PI plate A", r.piA, 320 }, { "PI plate B", r.piB, 310 }, { "PI cath", r.piK, 34 }, { "PI joint", r.joint, 31.7 }, { "bias", r.bias, -46 } };
    bool dc = true;
    for (auto& x : v) { const double e = x.got / x.want - 1; dc = dc && std::abs (e) < 0.2; std::printf ("  %-10s %7.2f  drawing %6.1f  %+5.0f%%\n", x.n, x.got, x.want, 100 * e); }
    std::printf ("  EL34 %.1f / %.1f mA\n", 1e3 * r.i1, 1e3 * r.i2); check (dc, "idle voltages within 20% of the drawing");

    for (int c = 0; c < 2; ++c)      // the drawing: 7.5 mV at 1 kHz gives 24.5 V at 8 ohm
    {
        SinmarcAmp::Params q; q.ch[c] = { 1, 1, 1, true, false }; a.setParams (q); a.reset();
        std::printf ("channel %d, everything on ten, 1 kHz:", c + 1);
        for (double x : { 0.001, 0.0025, 0.005, 0.0075, 0.015, 0.03 }) { auto t = sine (a, fs, 1000, x); std::printf ("  %.1f mV %.1f V (%.1f%%)", 1e3 * x, t.rms, 100 * t.thd); }
        std::printf ("\n");
    }
    a.setParams (p); a.reset();
    std::printf ("  in V    W into 8 ohm   THD    (channel 2, 1 kHz, at noon)\n"); double w5 = 0, thd = 0;
    for (double x : { 0.01, 0.03, 0.06, 0.1, 0.15, 0.2, 0.28, 0.32, 0.36, 0.5, 1.0, 3.0 }) { auto t = sine (a, fs, 1000, x); const double w = t.rms * t.rms / 8; if (t.thd < 0.05) w5 = std::max (w5, w); if (w < 40) thd = t.thd;
        std::printf ("  %5.2f  %8.2f  %7.2f%%  A %.0f V\n", x, w, 100 * t.thd, a.report().A); }
    check (thd < 0.05, "clean below 40 W"); check (w5 > 60 && w5 < 95, "power below 5% distortion (the drawing: 24.5 V at 8 ohm, 75 W)");

    std::printf ("response, dB re each channel's 1 kHz at noon\n");
    for (int c = 0; c < 2; ++c)
    {
        std::printf ("  ch %d  f    noon    bass+   bass-   treb+   treb-   vol 2\n", c + 1);
        SinmarcAmp::Params q[6]; for (auto& x : q) x.ch[c] = { 0.4, 0.5, 0.5, true, false };
        q[1].ch[c].bass = 1; q[2].ch[c].bass = 0; q[3].ch[c].treble = 1; q[4].ch[c].treble = 0; q[5].ch[c].volume = 0.2;
        a.setParams (q[0]); a.reset(); const double ref = sine (a, fs, 1000, 0.003).rms;
        for (double f : { 30.0, 50.0, 80.0, 120.0, 200.0, 350.0, 600.0, 1000.0, 2000.0, 4000.0, 8000.0, 14000.0 })
        {
            std::printf ("  %7.0f", f);
            for (auto& x : q) { a.setParams (x); std::printf (" %7.1f", 20 * std::log10 (sine (a, fs, f, 0.003).rms / ref)); }
            std::printf ("\n");
        }
    }
    for (int flip = 0; flip < 2; ++flip)
    {
        SinmarcAmp::Params q; q.ch[0] = q.ch[1] = { 0.4, 0.5, 0.5, true, false }; q.flip = flip; a.setParams (q); a.reset();
        std::printf ("both channels, %s:", flip ? "second turned round" : "as wired");
        for (double f : { 50.0, 100.0, 200.0, 400.0, 1000.0, 3000.0 }) std::printf ("  %.0f Hz %.2f V", f, sine (a, fs, f, 0.003).rms);
        std::printf ("\n");
    }
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })     // everything on ten, hammered, then left alone
    {
        SinmarcAmp b; SinmarcAmp::Params m; m.ch[0] = m.ch[1] = { 1, 1, 1, true, false }; b.prepare (rate); b.setParams (m);
        double pk = 0, tail = 0; bool fin = true;
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / 200 % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (6 * rate); ++i) { const double y = b.process (0); if (i > 5.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V, idle %.0f mA\n", rate, pk, tail, 1e3 * b.report().i1);
        check (fin && pk < 100 && tail < 0.05, "stable");
    }
    for (int both = 0; both < 2; ++both)
    {
        SinmarcAmp::Params q; q.ch[1].on = true; q.ch[0].on = both; a.setParams (q); a.reset(); double acc = 0;
        t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (0.2 * std::sin (pi2 * 110 * i / fs));
        std::printf ("cpu %.1f%% of a core at 96 kHz, %d channel(s) (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), both + 1, acc * 0);
    }
    return bad;
}
