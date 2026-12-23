// The valve reverb with a handle: its voltages at rest against the measured ones, the straight sound, the springs, the footswitch, cost.
// g++ -O2 -std=c++17 -o t tests/test_suitcase.cpp && ./t
#include "../Source/dsp/SuitcaseReverb.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    const double fs = 96000; SuitcaseReverb s; SuitcaseReverb::Params p; s.set (p); s.prepare (fs); double top = 0; for (int i = 0; i < 96000; ++i) top = std::max (top, std::abs (s.process (0)));
    std::printf ("at rest: plates %.1f and %.1f V (measured 59 and 63), 6AQ5 cathode %.2f V (9), out %.1f dBV\n", s.plate1(), s.plate2(), s.cathode6(), db (top));
    for (double nv : { 0.0, 0.1, 0.5, 1.0 }) for (bool mike : { false, true })
    {
        std::printf ("straight, NORM %4.1f %s:", nv * 10, mike ? "MIKE " : "INSTR");
        for (double f : { 40.0, 200.0, 1000.0, 5000.0, 15000.0 })
        {
            p = {}; p.normal = nv; p.mike = mike; p.intensity = 0; s.set (p); s.prepare (fs); double c = 0, d = 0, e = 0; const int N = 48000;
            for (int i = 0; i < N; ++i) { const double w = 2 * kPi * f * i / fs, y = s.process (0.2 * std::sin (w)); if (i >= N / 2) { c += y * std::cos (w); d += y * std::sin (w); e += y * y; } }
            const double a = 2 * std::hypot (c, d) / (N / 2); std::printf ("  %5.0f Hz %6.1f dB (%.1f %%)", f, db (a / 0.2), 100 * std::sqrt (std::max (0.0, e / (N / 2) - a * a / 2) / (a * a / 2)));
            if (f == 1000.0 && nv == 0.5 && d < 0) std::printf (" INVERTED");
        }
        std::printf ("\n");
    }
    for (double iv : { 0.3, 0.5, 1.0 }) for (double dw : { 0.3, 1.0 }) for (double lv : { 0.05, 0.5 })
    {
        p = {}; p.normal = 0; p.intensity = iv; p.dwell = dw; s.set (p); s.prepare (fs); double e[7] {}, coil = 0, t = 0; unsigned r = 1;
        for (int i = 0; i < (int) (fs * 3.5); ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (i < fs * 0.05 ? lv * ((double) r / 2147483648.0 - 1.0) : 0.0); e[(int) (i / (fs / 2))] += y * y; coil = std::max (coil, std::abs (s.coil())); t = std::max (t, std::abs (s.tankOut())); }
        std::printf ("springs, INTENSITY %4.1f DWELL %4.1f in %.2f V: coil %4.1f mA, grid %5.1f mV, half seconds:", iv * 10, dw * 10, lv, coil * 1e3, t * 1e3); for (double v : e) std::printf (" %5.1f", 10 * std::log10 (v / (fs / 2) + 1e-14)); std::printf (" dBV\n");
    }
    {   // hard use: finite, bounded, no runaway with every pot up; the footswitch and both pots thrown about without a bang
        p = {}; p.normal = p.intensity = 1; p.mike = true; s.set (p); s.prepare (fs); double a = 0, tail = 0; bool ok = true; for (int i = 0; i < (int) (fs * 8); ++i) { const double y = s.process (i < fs * 2 ? 2.0 * std::sin (2 * kPi * 110 * i / fs) : 0); ok = ok && std::isfinite (y); a = std::max (a, std::abs (y)); if (i > fs * 7) tail = std::max (tail, std::abs (y)); }
        std::printf ("all up, 2 V in: %s, peak %.1f V, five seconds after %.1f dBV\n", ok ? "finite" : "BROKEN", a, db (tail));
        p = {}; s.set (p); s.prepare (fs); double jump = 0; for (int i = 0; i < 480000; ++i) { if (i % 24000 == 0) { p.springs = ! p.springs; p.mike = (i / 48000) & 1; p.normal = (i / 24000 % 4) / 3.0; p.dwell = (i / 24000 % 3) / 2.0; s.set (p); } jump = std::max (jump, std::abs (s.process (0))); }
        std::printf ("controls thrown about in silence: %.1f dBV\n", db (jump));
        p = {}; p.normal = 0; s.set (p); s.prepare (fs); double loud = 0, shut = 0; for (int i = 0; i < 96000; ++i) { if (i == 48000) { p.springs = false; s.set (p); } const double y = std::abs (s.process (i < 48000 ? 0.3 * std::sin (i * 0.03) : 0)); if (i < 48000) loud = std::max (loud, y); if (i > 52000) shut = std::max (shut, y); }
        std::printf ("footswitch: springs %.1f dBV, grounded %.1f dBV\n", db (loud), db (shut));
    }
    p = {}; s.set (p); s.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += s.process (0.3 * std::sin (i * 0.02) * std::sin (i * 0.0001));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
