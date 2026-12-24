// test_fogreverb.cpp - FogReverb.h: how long it lasts, how it builds up, its noise, what the footswitch and the knobs do, and what it costs
#include "../Source/dsp/FogReverb.h"
#include <chrono>
#include <cstdio>
using decade::FogReverb;
static double db (double v) { return 10 * std::log10 (v + 1e-16); }
static int failures = 0;
static void expect (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; }
struct Noise { unsigned r = 1; double operator()() { r = r * 1664525u + 1013904223u; return (double) r / 2147483648.0 - 1.0; } };
int main()
{
    const double fs = 96000; char text[300];
    for (double size : { 0.0, 0.5, 1.0 }) for (double time : { 0.2, 0.5, 0.8 })
    {   // noise in for half a second, then nothing
        FogReverb f; FogReverb::Params p; p.size = size; p.time = time; f.set (p); f.prepare (fs); Noise n; const double T = FogReverb::seconds (time); const int cell = (int) (0.1 * fs), cells = 5 + (int) (std::min (0.8 * T, 5.0) / 0.1); std::vector<double> e ((size_t) cells, 0.0);
        for (int i = 0; i < cell * cells; ++i) { const double y = f.process (i < 5 * cell ? 0.25 * n() : 0.0); e[(size_t) (i / cell)] += y * y / cell; }
        const int a = 6, b = std::max (a + 2, 5 + (int) (0.45 * T / 0.1)) < cells ? std::max (a + 2, 5 + (int) (0.45 * T / 0.1)) : cells - 1; const double rt = 60.0 * 0.1 * (b - a) / (db (e[(size_t) a]) - db (e[(size_t) b]));
        std::snprintf (text, 300, "SIZE %2.0f TIME %2.0f: %5.2f s (wanted %5.2f), level %.1f dBV", size * 10, time * 10, rt, T, db (e[4])); expect (rt > 0.55 * T && rt < 1.35 * T, text);
    }
    for (int bloom = 0; bloom < 2; ++bloom) for (double size : { 0.2, 0.5, 0.8 })
    {   // how it comes in after a click, and how even it is after that
        FogReverb f; FogReverb::Params p; p.size = size; p.bloom = bloom; p.time = 0.6; f.set (p); f.prepare (fs); const int cell = (int) (0.02 * fs); std::printf ("%s SIZE %.0f, every 20 ms:", bloom ? "BLOOM" : "     ", size * 10); double e = 0;
        for (int i = 0; i < 22 * cell; ++i) { const double y = f.process (i < 48 ? 1.5 : 0.0); e += y * y / cell; if (i % cell == cell - 1) { std::printf (" %.0f", db (e)); e = 0; } } std::printf ("\n");
    }
    {   // its own noise, against the reverb of a guitar at 0.25 V
        for (double time : { 0.5, 1.0 }) { FogReverb f; FogReverb::Params p; p.time = time; f.set (p); f.prepare (fs); double e = 0; for (int i = 0; i < 6 * 96000; ++i) { const double y = f.process (0.0); if (i > 5 * 96000) e += y * y / 96000; } std::snprintf (text, 300, "noise with TIME %2.0f: %.1f dBV", time * 10, db (e)); expect (db (e) < -55, text); }
    }
    {   // everything up and loud: it holds; then the footswitch
        FogReverb f; FogReverb::Params p; p.time = 1; p.tone = 1; p.depth = 1; p.speed = 1; p.size = 1; f.set (p); f.prepare (fs); Noise n; double top = 0, e[2] {}; for (int i = 0; i < 20 * 96000; ++i) { if (i == 8 * 96000) { p.on = false; f.set (p); } const double y = f.process (1.0 * n()); top = std::max (top, std::abs (y)); if (i > 7 * 96000 && i < 8 * 96000) e[0] += y * y / 96000; if (i > 19 * 96000) e[1] += y * y / 96000; }
        std::snprintf (text, 300, "all at 10: peak %.2f V, %.1f dBV, 11 s after the footswitch %.1f", top, db (e[0]), db (e[1])); expect (top < 6 && db (e[1]) < db (e[0]) - 25, text);
    }
    for (double rate : { 96000.0, 192000.0 }) { FogReverb f; f.set ({}); f.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < (int) rate * 4; ++i) s += f.process (0.1 * std::sin (i * 0.05)); std::printf ("cost at %.0f: %.2f %% (%g)\n", rate, 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), s); }
    std::printf ("%d failures\n", failures); return failures != 0;
}
