// The light-cell compressor: what goes in against what comes out, its tone, and how fast it moves. g++ -O2 -std=c++17 -o t tests/test_optocomp.cpp && ./t
#include "../Source/dsp/OptoComp.h"
#include <chrono>
#include <cstdio>
using namespace decade;
int main()
{
    const double fs = 96000; OptoComp c; OptoComp::Params p; p.level = 1;
    for (bool full : { false, true }) for (double s : { 0.0, 0.5, 1.0 })
    {
        std::printf ("%s SUSTAIN %4.1f, mV in -> out peak (cell, k):", full ? "FULL " : "STOCK", s * 10);
        for (double mv : { 0.5, 2.0, 10.0, 50.0, 200.0, 800.0 })
        {
            p.sustain = s; p.full = full; c.set (p); c.prepare (fs); double a = 0; for (int i = 0; i < 144000; ++i) { const double y = c.process (mv * 1e-3 * std::sin (2 * kPi * 440 * i / fs)); if (i > 130000) a = std::max (a, std::abs (y)); }
            std::printf ("  %g -> %.1f (%.1f)", mv, a * 1000, c.resistance() / 1000);
        }
        std::printf ("\n");
    }
    for (double mv : { 0.3, 50.0 })
    {
        std::printf ("tone at %.1f mV, SUSTAIN 10:", mv); for (double f : { 60.0, 120.0, 250.0, 1000.0, 3000.0, 8000.0 })
        { p = {}; p.level = p.sustain = 1; c.set (p); c.prepare (fs); double a = 0; for (int i = 0; i < 144000; ++i) { const double y = c.process (mv * 1e-3 * std::sin (2 * kPi * f * i / fs)); if (i > 130000) a = std::max (a, std::abs (y)); } std::printf ("  %.0f Hz %.1f dB", f, 20 * std::log10 (a / mv * 1000)); }
        std::printf ("\n");
    }
    p = {}; p.level = 1; p.sustain = 0.7; c.set (p); c.prepare (fs); std::printf ("a loud note from 0 to 0.5 s, then the same at a twentieth; peak every 25 ms, mV:");
    double a = 0; for (int i = 0; i < 96000; ++i) { const double y = c.process ((i < 48000 ? 0.2 : 0.01) * std::sin (2 * kPi * 440 * i / fs)); a = std::max (a, std::abs (y)); if (i % 2400 == 2399) { std::printf (" %.0f", a * 1000); a = 0; } }
    std::printf ("\n"); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += c.process (0.1 * std::sin (i * 0.02));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
