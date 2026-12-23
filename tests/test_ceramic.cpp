// The three-valve box with ceramic blocks at the ends of its springs: voltages at rest against the drawing, both sounds, the pan, the footswitch, cost.
// g++ -O2 -std=c++17 -o t tests/test_ceramic.cpp && ./t          ./t in.f32 out.f32 reverb dry strong gain springs: mono floats at 96 kHz
#include "../Source/dsp/CeramicSprings.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main (int argc, char** argv)
{
    const double fs = 96000; CeramicSprings s; CeramicSprings::Params p;
    if (argc > 7)
    {
        FILE* a = std::fopen (argv[1], "rb"); FILE* b = std::fopen (argv[2], "wb"); p = { atof (argv[3]), atof (argv[4]), atoi (argv[7]) != 0, atoi (argv[5]) != 0 }; const double g = atof (argv[6]); s.set (p); s.prepare (fs);
        float x; while (std::fread (&x, 4, 1, a) == 1) { x = (float) s.process (g * x); std::fwrite (&x, 4, 1, b); } std::fclose (a); std::fclose (b); return 0;
    }
    s.set (p); s.prepare (fs); double top = 0; for (int i = 0; i < 480000; ++i) top = std::max (top, std::abs (s.process (0)));
    std::printf ("at rest (drawing): V1 plate %.0f (120) cathode %.2f (1.25), 6C4 plate %.0f (120) cathode %.2f (6), follower %.2f (2.8), supply %.0f (235), out %.1f dBV\n", s.plate1(), s.cathode1(), s.plate2(), s.cathode2(), s.cathode3(), s.supply(), db (top));
    for (bool strong : { false, true }) for (double lv : { 0.02, 0.1, 0.5 })
    {
        std::printf ("straight, REVERB 0, %s %4.2f V:", strong ? "STRONG" : "NORMAL", lv);
        for (double f : { 40.0, 200.0, 1000.0, 5000.0, 15000.0 })
        {
            p = {}; p.reverb = 0; p.strong = strong; s.set (p); s.prepare (fs); double c = 0, d = 0, e = 0, m = 0; const int N = 48000;
            for (int i = 0; i < N; ++i) { const double w = 2 * kPi * f * i / fs, y = s.process (lv * std::sin (w)); if (i >= N / 2) { c += y * std::cos (w); d += y * std::sin (w); e += y * y; m += y; } }
            m /= N / 2; const double a = 2 * std::hypot (c, d) / (N / 2); std::printf ("  %5.0f Hz %5.1f dB (%.1f %%)", f, db (a / lv), 100 * std::sqrt (std::max (0.0, e / (N / 2) - m * m - a * a / 2) / (a * a / 2)));
        }
        std::printf ("\n");
    }
    for (double lv : { 0.02, 0.1, 0.5 })
    {
        p = {}; p.reverb = 1; s.set (p); s.prepare (fs); double e[7] {}, k = 0, h = 0; unsigned r = 1;
        for (int i = 0; i < (int) (fs * 3.5); ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (i < fs * 0.05 ? lv * ((double) r / 2147483648.0 - 1.0) : 0.0); e[(int) (i / (fs / 2))] += y * y; k = std::max (k, std::abs (s.driven())); h = std::max (h, std::abs (s.heard())); }
        std::printf ("springs, burst of %.2f V: block %5.1f V, far block %6.1f mV, half seconds:", lv, k, h * 1e3); for (double v : e) std::printf (" %5.1f", 10 * std::log10 (v / (fs / 2) + 1e-14)); std::printf (" dBV\n");
    }
    for (double rv : { 0.0, 0.1, 0.3, 0.5, 0.7, 0.9, 1.0 })      // the pan: long noise, each side alone
    {
        double lev[2]; for (int side = 0; side < 2; ++side) { p = {}; p.reverb = rv; p.dry = side; p.springs = ! side; s.set (p); s.prepare (fs); double e = 0; unsigned r = 1; for (int i = 0; i < 192000; ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (0.05 * ((double) r / 2147483648.0 - 1.0)); if (i > 96000) e += y * y; } lev[side] = 10 * std::log10 (e / 96000 + 1e-14); }
        std::printf ("REVERB %4.1f: springs %6.1f, straight %6.1f dBV\n", rv * 10, lev[0], lev[1]);
    }
    {
        p = {}; s.set (p); s.prepare (fs); double a = 0, tail = 0; bool ok = true; for (int i = 0; i < (int) (fs * 8); ++i) { const double y = s.process (i < fs * 2 ? 5.0 * std::sin (2 * kPi * 110 * i / fs) : 0); ok = ok && std::isfinite (y); a = std::max (a, std::abs (y)); if (i > fs * 7) tail = std::max (tail, std::abs (y)); }
        std::printf ("5 V in: %s, peak %.1f V, five seconds after %.1f dBV\n", ok ? "finite" : "BROKEN", a, db (tail));
        p = {}; s.set (p); s.prepare (fs); double jump = 0; for (int i = 0; i < 480000; ++i) { if (i % 24000 == 0) { p.springs = ! p.springs; p.strong = (i / 48000) & 1; p.reverb = (i / 24000 % 4) / 3.0; p.dry = (i / 24000 % 3) / 2.0; s.set (p); } jump = std::max (jump, std::abs (s.process (0))); }
        std::printf ("controls thrown about in silence: %.1f dBV\n", db (jump));
        p = {}; p.reverb = 1; s.set (p); s.prepare (fs); double loud = 0, shut = 0; for (int i = 0; i < 96000; ++i) { if (i == 48000) { p.springs = false; s.set (p); } const double y = std::abs (s.process (i < 48000 ? 0.1 * std::sin (i * 0.03) : 0)); if (i < 48000) loud = std::max (loud, y); if (i > 52000) shut = std::max (shut, y); }
        std::printf ("footswitch: springs %.1f dBV, grounded %.1f dBV\n", db (loud), db (shut));
    }
    p = {}; s.set (p); s.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += s.process (0.3 * std::sin (i * 0.02) * std::sin (i * 0.0001));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
