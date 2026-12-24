// Dynacord Bass-King I: idle voltages against the drawing, gains, power, response, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_bassking.cpp && ./t
#include "../Source/dsp/BassKingAmp.h"
#include <chrono>
#include <cstdio>
#include <functional>
using decade::BassKingAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;

struct Tone { double rms, thd; };
// level and distortion of what `probe` reads while a sine plays
static Tone sine (BassKingAmp& a, double fs, double f, double v, std::function<double (double)> probe)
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

int main()
{
    const double fs = 96000;
    BassKingAmp a; BassKingAmp::Params p; p.ch[1].on = true;
    auto t0 = std::chrono::steady_clock::now(); a.setParams (p); a.prepare (fs);
    std::printf ("prepare %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1e3);
    auto r = a.report();
    struct { const char* n; double got, want; } v[] { { "V1a plate", r.v1ap, 120 }, { "V1a cath", r.v1ak, 9.8 }, { "V1b plate", r.v1bp, 190 }, { "V1b cath", r.v1bk, 1.0 },
        { "V3 plate", r.v3p, 170 }, { "V3 cath", r.v3k, 1.2 }, { "V2a plate", r.v2p, 140 }, { "V2a cath", r.v2k, 1.1 }, { "V4a cath", r.v4k, 36 }, { "V4b plate", r.v4bp, 160 },
        { "V4b cath", r.v4bk, 0.9 }, { "V5a plate", r.v5p, 150 }, { "V5a cath", r.v5k, 2.7 }, { "V5b plate", r.invP, 320 }, { "V5b cath", r.invK, 83 }, { "EL34 grid", r.g1, -34 },
        { "EL34 mA", r.i1 * 1e3, 25 }, { "D", r.D, 410 }, { "S", r.S, 405 } };
    for (auto& x : v) std::printf ("  %-10s %7.2f  drawing %6.1f  %+5.0f%%\n", x.n, x.got, x.want, 100 * (x.got / x.want - 1));

    // signal levels at 1 kHz with everything at noon, against the ones printed
    p.ch[1].volume = 0.5; p.master = 0.6; a.setParams (p);
    auto P = [&] (auto f) { return sine (a, fs, 1000, 0.03, [&, f] (double) { return f (a.report()); }).rms; };
    const double g[] { P ([] (auto q) { return q.v1ap; }), P ([] (auto q) { return q.v1bp; }), P ([] (auto q) { return q.v3p; }), P ([] (auto q) { return q.v2p; }), P ([] (auto q) { return q.v4k; }),
                       P ([] (auto q) { return q.y; }), P ([] (auto q) { return q.v4bp; }), P ([] (auto q) { return q.v5p; }), P ([] (auto q) { return q.g1; }), P ([] (auto q) { return q.out16; }) };
    const char* gn[] { "V1a plate", "V1b plate", "V3a plate", "V2a plate", "V4a cath", "limiter", "V4b plate", "V5a plate", "EL34 grid", "16 ohm" };
    for (int i = 0; i < 10; ++i) std::printf ("  %-10s %8.4f V rms\n", gn[i], g[i]);
    std::printf ("limiter -> 16 ohm: x%.1f (drawing 25 V / 0.3 V = 83); V2a plate -> limiter %.3f (0.3/3.7 = 0.081)\n", g[9] / g[5], g[5] / g[3]);

    std::printf ("  in V    W into 8 ohm   THD    (1 kHz)\n"); double wMax = 0, thd20 = 0;
    for (double x : { 0.01, 0.03, 0.06, 0.1, 0.2, 0.4, 1.0, 3.0 }) { auto t = sine (a, fs, 1000, x, [] (double y) { return y; }); const double w = t.rms * t.rms / 8; wMax = std::max (wMax, w); if (w < 25) thd20 = t.thd;
        std::printf ("  %5.2f  %8.2f  %7.3f%%  D %.0f V\n", x, w, 100 * t.thd, a.report().D); }
    check (thd20 < 0.015, "clean below 25 W"); check (wMax > 40 && wMax < 100, "power");

    std::printf ("response, dB re 1 kHz:  f     flat   ch bass+  ch bass-  ch treb+  ch treb-  M bass+  M bass-  M treb+  M treb-\n");
    BassKingAmp::Params q[9]; for (auto& x : q) { x = p; x.ch[1].volume = 0.3; }
    q[1].ch[1].bass = 1; q[2].ch[1].bass = 0; q[3].ch[1].treble = 1; q[4].ch[1].treble = 0; q[5].mbass = 1; q[6].mbass = 0; q[7].mtreble = 1; q[8].mtreble = 0;
    a.setParams (q[0]); a.reset();
    double ref = 0; for (double f : { 1000.0, 30.0, 70.0, 100.0, 200.0, 500.0, 1000.001, 2000.0, 5000.0, 10000.0, 16000.0 })
    {
        if (ref != 0) std::printf ("  %7.0f", f);
        for (int k = 0; k < 9; ++k) { a.setParams (q[k]); const double m = sine (a, fs, f, 0.01, [] (double y) { return y; }).rms; if (ref == 0) { ref = m; break; } std::printf (" %8.1f", 20 * std::log10 (m / ref)); }
        if (ref != 0 ) std::printf ("\n");
    }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })     // everything on ten, hammered, then left alone
    {
        BassKingAmp b; BassKingAmp::Params m; m.ch[1] = { 1, 1, 1, 0, true }; m.master = m.mbass = m.mtreble = 1; b.prepare (rate); b.setParams (m);
        double pk = 0, tail = 0; bool fin = true;
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / 200 % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (3 * rate); ++i) { const double y = b.process (0); if (i > 2.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V, idle %.0f mA\n", rate, pk, tail, 1e3 * b.report().i1);
        check (fin && pk < 75 && tail < 0.05, "stable");
    }
    t0 = std::chrono::steady_clock::now(); double acc = 0;
    p.ch[1].volume = 0.6; a.setParams (p);
    for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (0.2 * std::sin (pi2 * 110 * i / fs));
    std::printf ("cpu %.1f%% of a core at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc * 0);
    return bad;
}
