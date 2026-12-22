// Sferasound board checks: gains, speeds, run-up, delay range, muting, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno tests/test_sferasound.cpp -o test_sferasound
#include "../Source/dsp/Sferasound.h"
#include <chrono>
#include <cstdio>
using decade::Sferasound;
static const double w0 = 6.283185307179586;
int main()
{
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    for (double fs : { 88200., 96000., 192000. })
    {
        Sferasound a; Sferasound::Params p; p.on = false; a.setParams (p); a.prepare (fs);
        printf ("  %.0f Hz. dry gain:", fs);
        for (double f : { 50., 200., 1000., 5000., 10000. })
        {
            double re = 0, im = 0; const int n = (int) (0.2 * fs);
            for (int i = 0; i < 2 * n; ++i) { const double y = a.process (0.05 * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); } }
            const double g = 2 * std::hypot (re, im) / n / 0.05; printf (" %.0f:%.2f", f, g); if (f == 1000.) check (std::abs (g - 6.5) < 0.7, "dry gain");
        }
        printf ("\n");
        for (double sp : { 0., 0.1, 0.2, 0.3, 0.5, 0.7, 1., -1. })
        {
            p.on = true; p.fast = sp < 0; p.speed = std::max (0., sp); a.setParams (p); a.reset();
            double lo = 1, hi = 0, vl = 99, vh = -99; for (int i = 0; i < (int) (6 * fs); ++i) { a.process (0); if (i > 2 * fs) { lo = std::min (lo, a.delay()); hi = std::max (hi, a.delay()); vl = std::min (vl, a.sweep()); vh = std::max (vh, a.sweep()); } }
            printf ("   %s %.1f: %.2f Hz, delay %.2f - %.2f ms, treble %+.1f / %+.1f dB\n", sp < 0 ? "FAST" : "slow", p.speed, a.rate(), 1e3 * lo, 1e3 * hi, 3.3 * vl, 3.3 * vh);
            check (a.rate() > 0.4 && a.rate() < 9 && hi < 0.012, "rotor");
            if (sp == 0) check (std::abs (a.rate() - 0.556) < 0.08, "slow speed");
            if (sp < 0) check (std::abs (a.rate() - 5.6) < 0.5, "fast speed");
        }
        p.speed = 0; p.fast = false; a.setParams (p); a.reset(); p.fast = true; a.setParams (p); printf ("   run-up:");
        for (int i = 0; i < (int) (4 * fs); ++i) { a.process (0); if (i % (int) (0.5 * fs) == 0) printf (" %.2f", a.rate()); }
        p.fast = false; a.setParams (p); printf ("\n   slowing:"); for (int i = 0; i < (int) (8 * fs); ++i) { a.process (0); if (i % (int) fs == 0) printf (" %.2f", a.rate()); } printf ("\n");
        double e[2] {}, q = 0; for (int o = 0; o < 2; ++o) { p.on = o; a.setParams (p); a.reset(); unsigned r = 1; double z = 0; for (int i = 0; i < (int) (4 * fs); ++i) { r = r * 1664525u + 1013904223u; z += 0.1 * ((r >> 12) / 1048576. * 2 - 1 - z); q = a.process (0.2 * z); e[o] += q * q; } }
        printf ("   on / off loudness %+.1f dB\n", 10 * std::log10 (e[1] / e[0]));
    }
    Sferasound a; a.prepare (96000); Sferasound::Params p; double mx = 0; bool fin = true; unsigned r = 3;
    for (int i = 0; i < 960000; ++i) { r = r * 1664525u + 1013904223u; if (i % 700 == 0) { p.speed = (r >> 8 & 255) / 255.; p.depth = (r >> 16 & 255) / 255.; p.on = r >> 25 & 1; p.fast = r >> 27 & 1; a.setParams (p); } const double y = a.process (8.0 * ((r >> 12) / 1048576. * 2 - 1)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y)); }
    printf ("  abuse: max %.2f V\n", mx); check (fin && mx < 1, "abuse");
    const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 960000; ++i) sink += a.process (0.1 * std::sin (i * 0.02));
    printf ("  CPU at 96 kHz %.1f %%  (%g)\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0);
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
