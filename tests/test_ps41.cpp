// PS4-1: small-signal response per control, drive behaviour and cost.
//   c++ -O2 -std=c++17 -I Source tests/test_ps41.cpp -o /tmp/test_ps41 && /tmp/test_ps41
#include "../Source/dsp/Ps41Preamp.h"
#include <cstdio>
#include <chrono>
using namespace decade;
static const double kPI = 3.14159265358979323846;

static double gainAt (Ps41Preamp::Params p, double f, double fs, double amp = 1e-4)
{
    Ps41Preamp t; t.setParams (p); t.prepare (fs);
    const int n = (int) (fs * 0.4); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = amp * std::sin (2 * kPI * f * i / fs), y = t.process (x);
        if (i > n / 2) { s += y * y; ss += x * x; }
    }
    return 10 * std::log10 (s / ss + 1e-30);
}

int main()
{
    const double fs = 96000;
    const double F[] = { 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
    std::printf ("small-signal gain, 0.1 mV in (dB)\n%-22s", ""); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    auto row = [&] (const char* nm, Ps41Preamp::Params p)
    {
        std::printf ("%-22s", nm);
        for (double f : F) std::printf (" %6.1f", gainAt (p, f, fs));
        std::printf ("\n");
    };
    Ps41Preamp::Params d;
    row ("all at noon", d);
    for (double v : { 0.0, 1.0 }) { auto p = d; p.preamp = v; char b[40]; std::snprintf (b, 40, "preamp %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.buzz = v; char b[40]; std::snprintf (b, 40, "buzz %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.punch = v; char b[40]; std::snprintf (b, 40, "punch %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.crunch = v; char b[40]; std::snprintf (b, 40, "crunch %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.drive = v; char b[40]; std::snprintf (b, 40, "drive %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.low = v; char b[40]; std::snprintf (b, 40, "low %.0f", v); row (b, p); }
    for (double v : { 0.0, 1.0 }) { auto p = d; p.high = v; char b[40]; std::snprintf (b, 40, "high %.0f", v); row (b, p); }
    for (double v : { 0.0, 0.25, 0.75, 1.0 }) { auto p = d; p.level = v; char b[40]; std::snprintf (b, 40, "level %.2f", v); row (b, p); }
    { auto p = d; p.mix = true; row ("mix on", p); }
    { auto p = d; p.preamp = p.crunch = p.drive = 0; row ("all gain at 0", p); }

    std::printf ("\nlarge signal (196 Hz, 0.2 V pk), output Vpk\n");
    for (double g : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        Ps41Preamp::Params p; p.preamp = p.crunch = p.drive = g;
        Ps41Preamp t; t.setParams (p); t.prepare (fs);
        double pk = 0; const int n = (int) (fs * 0.5);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { double y = t.process (0.2 * std::sin (2 * kPI * 196 * i / fs)); if (i > n / 2) pk = std::max (pk, std::abs (y)); }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("gains %.2f: %.2f Vpk  cpu@96k %.1f%%\n", g, pk, 100 * sec / 0.5);
    }
}
