// test_supro.cpp - SuproSprings.h against the voltages written on its drawing; levels, RANGE, INTENSITY, the pedal, noise at rest and cost
#include "../Source/dsp/SuproSprings.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    const double fs = 96000; SuproSprings s; SuproSprings::Params p; int bad = 0; auto check = [&] (bool ok, const char* what) { if (! ok) { ++bad; std::printf ("FAIL: %s\n", what); } };
    s.set (p); s.prepare (fs); double rest = 0; for (int i = 0; i < 96000; ++i) rest = std::max (rest, std::abs (s.process (0)));
    { const auto q = s.probe(); const double got[] { q.p1, q.k1, q.p3, q.k3, q.p4, q.k4, q.s2 }, said[] { 65, 1.18, 123, 14.96, 98.9, 0.94, 210.7 };
      std::printf ("at rest (drawing):"); for (int i = 0; i < 7; ++i) { std::printf (" %.2f (%g)", got[i], said[i]); check (std::abs (got[i] / said[i] - 1) < 0.15, "a voltage is off by more than 15 %"); } std::printf ("; output %.1e V\n", rest); check (rest < 1e-4, "not quiet at rest"); }
    // straight sound, INTENSITY off: gain, response, clipping
    p.intensity = 0; s.set (p); s.reset(); std::printf ("straight, dB:");
    for (double f : { 40., 80., 160., 320., 640., 1250., 2500., 5000., 10000. }) { double a = 0; for (int i = 0; i < 19200; ++i) { const double y = s.process (0.05 * std::sin (2 * kPi * f * i / fs)); if (i > 9600) a = std::max (a, std::abs (y)); } std::printf (" %.0f:%.1f", f, db (a / 0.05)); } std::printf ("\n");
    p.intensity = 0.5;
    for (double in : { 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0 })
    {
        s.set (p); s.reset(); double c = 0, hi = -1e9, lo = 1e9, sn = 0, cs = 0, sq = 0; for (int i = 0; i < 38400; ++i) { const double y = s.process (in * std::sin (2 * kPi * 500 * i / fs)); if (i < 19200) continue; const auto q = s.probe(); c = std::max (c, std::abs (q.coil)); hi = std::max (hi, q.p3); lo = std::min (lo, q.p3); const double z = q.p1; sn += z * std::sin (2 * kPi * 500 * i / fs); cs += z * std::cos (2 * kPi * 500 * i / fs); sq += y * y; }
        std::printf ("%.2f V in: V1a %.1f V, V1b %.0f..%.0f V, coil %.2f mA, out %.3f Vrms\n", in, 2 * std::hypot (sn, cs) / 19200, lo, hi, 1e3 * c, std::sqrt (sq / 19200));
    }
    const char* names[] { "BASS", "NORMAL", "TREBLE" }; double tail[3] {};
    for (int k = 0; k < 9; ++k)
    {   // a burst of noise, then what is left per half second, and where in the spectrum. 6: pedal down after the burst, 7: INTENSITY off, 8: no straight sound
        p = {}; p.intensity = k < 3 ? 0.5 : k == 3 ? 0.1 : k == 4 ? 0.3 : k == 7 ? 0 : 1; p.range = k < 3 ? k : 1; p.dry = k == 8 ? 0 : 1; s.set (p); s.reset(); double e[5] {}, during = 0, band[4] {}; unsigned r = 1; OnePole l1, l2, l3; l1.setLowPass (fs, 300); l2.setLowPass (fs, 1000); l3.setLowPass (fs, 2500);
        for (int i = 0; i < (int) (2.5 * fs); ++i) { r = r * 1664525u + 1013904223u; const bool on = i < 0.1 * fs; if (k == 6 && i == (int) (0.1 * fs)) { p.springs = false; s.set (p); } const double v = s.process (on ? 0.1 * ((double) r / 2147483648.0 - 1.0) : 0.0); if (on) { during += v * v; continue; } if (i < 0.13 * fs) continue; e[(int) (i / (fs / 2))] += v * v; const double a = l1.lowPass (v), b = l2.lowPass (v), c = l3.lowPass (v); band[0] += a * a; band[1] += (b - a) * (b - a); band[2] += (c - b) * (c - b); band[3] += (v - c) * (v - c); }
        std::printf ("INTENSITY %4.1f %-6s%s: during %6.1f, then", p.intensity * 10, names[p.range], k == 6 ? " PEDAL" : k == 8 ? " NO DRY" : "", 10 * std::log10 (during / (0.1 * fs) + 1e-15)); for (double q : e) std::printf (" %6.1f", 10 * std::log10 (q / (fs / 2) + 1e-15)); std::printf (" dBV; <300 %.0f, <1k %.0f, <2k5 %.0f, above %.0f dB\n", 10 * std::log10 (band[0] + 1e-15), 10 * std::log10 (band[1] + 1e-15), 10 * std::log10 (band[2] + 1e-15), 10 * std::log10 (band[3] + 1e-15));
        if (k < 3) tail[k] = 10 * std::log10 ((band[2] + band[3]) / (band[0] + band[1])); if (k == 6) check (e[1] > 1e-9, "the pedal should leave the tail"); if (k == 7) check (e[0] / (fs / 2) < 1e-9, "INTENSITY off should cut the springs");
    }
    check (tail[0] < tail[1] - 6, "BASS should be darker than NORMAL"); check (tail[2] > tail[1], "TREBLE should be brighter than NORMAL");
    for (double rate : { 44100., 96000., 192000. })
    {
        p = {}; s.set (p); s.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) rate * 2; ++i) sum += s.process (0.15 * std::sin (i * 700. / rate) * std::sin (i * 6. / rate));
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); double top = 0; for (int i = 0; i < 20000; ++i) { p.range = (i / 700) % 3; s.set (p); top = std::max (top, std::abs (s.process ((i / 100) & 1 ? 5. : -5.))); }
        std::printf ("at %.0f: cost %.1f %%, hit with 5 V: %.2f V (%g)\n", rate, 50 * secs, top, sum); check (std::isfinite (sum) && top < 60, "blows up");
    }
    std::printf (bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
