// The stage reverb: how much, how long, what a kick does. g++ -O2 -std=c++17 -o t tests/test_springs.cpp && ./t
#include "../Source/dsp/StageSprings.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double e, int n) { return 10 * std::log10 (e / n + 1e-14); }
int main()
{
    const double fs = 96000; StageSprings s; StageSprings::Params p;
    for (bool old : { false, true }) for (double dwell : { 0.1, 0.4, 0.7, 1.0 })
    {
        p = {}; p.old = old; p.dwell = dwell; p.direct = 0; s.set (p); s.prepare (fs); double e[8] {}, top = 0; unsigned r = 1;
        for (int i = 0; i < (int) (fs * 4); ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (i < fs * 0.03 ? 0.3 * ((double) r / 2147483648.0 - 1.0) : 0.0); e[(int) (i / (fs / 2))] += y * y; top = std::max (top, std::abs (y)); }
        std::printf ("%s DWELL %4.1f: peak %.3f V, half seconds:", old ? "1976" : "2017", dwell * 10, top); for (double v : e) std::printf (" %5.1f", db (v, (int) (fs / 2))); std::printf (" dBV\n");
    }
    for (double f : { 80.0, 200.0, 1000.0, 3000.0, 8000.0 })
    {
        p = {}; p.reverb = 0; double g[2]; for (int m = 0; m < 2; ++m) { p.old = m; s.set (p); s.prepare (fs); double a = 0; for (int i = 0; i < 48000; ++i) { const double y = s.process (0.1 * std::sin (2 * kPi * f * i / fs)); if (i > 24000) a = std::max (a, std::abs (y)); } g[m] = 20 * std::log10 (a / 0.1); }
        std::printf ("direct at %5.0f Hz: %.2f dB (2017), %.2f dB (1976)\n", f, g[0], g[1]);
    }
    for (double k : { 0.0, 0.5, 1.0 }) for (double t : { 0.0, 0.5, 1.0 })
    {
        p = {}; p.kick = k; p.tension = t; s.set (p); s.prepare (fs); double e[6] {}, top = 0, sw = 0;
        for (int i = 0; i < (int) (fs * 3); ++i) { if (i == 960) s.kick(); const double y = s.process (0); e[(int) (i / (fs / 2))] += y * y; top = std::max (top, std::abs (y)); sw = std::max (sw, std::abs (s.swinging())); }
        std::printf ("KICK %4.1f TENSION %4.1f: peak %.2f V, swing %.2f, half seconds:", k * 10, t * 10, top, sw); for (double v : e) std::printf (" %5.1f", db (v, (int) (fs / 2))); std::printf (" dBV\n");
    }
    p = {}; s.set (p); s.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += s.process (0.1 * std::sin (i * 0.02));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
