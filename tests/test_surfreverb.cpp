// The valve reverb box 6G15: its voltages at rest against the drawing, the straight sound at every MIXER, the springs, the pedal, cost.
// g++ -O2 -std=c++17 -o t tests/test_surfreverb.cpp && ./t
#include "../Source/dsp/SurfReverb.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
int main()
{
    const double fs = 96000; SurfReverb s; SurfReverb::Params p; s.set (p); s.prepare (fs); double top = 0; for (int i = 0; i < 96000; ++i) top = std::max (top, std::abs (s.process (0)));
    const char* name[] { "V1a plate", "V1a cathode", "V1b plate", "V1b cathode", "6K6 plate", "6K6 cathode", "V2a plate", "V2a cathode", "V2b cathode" }; const double drawn[] { 105, 1.8, 120, 2, 285, 24, 160, 1.2, 130 };
    for (int i = 0; i < 9; ++i) std::printf ("%-12s %6.1f V   drawing %5.1f   %+4.0f %%\n", name[i], s.at (i), drawn[i], 100 * (s.at (i) / drawn[i] - 1));
    std::printf ("silence %.1f dBV\n", db (top));
    // the straight sound, the pedal down; then the last valve alone cannot be seen from outside, so the springs come as noise below
    for (double m : { 0.0, 0.5, 1.0 }) for (double t : { 0.0, 1.0 })
    {
        std::printf ("straight, MIXER %4.1f TONE %4.1f:", m * 10, t * 10);
        for (double f : { 40.0, 200.0, 1000.0, 5000.0, 15000.0 })
        {
            p = {}; p.mixer = m; p.tone = t; p.kill = true; s.set (p); s.prepare (fs); double c = 0, d = 0, e = 0; const int L = 48000;
            for (int i = 0; i < L; ++i) { const double w = 2 * kPi * f * i / fs, y = s.process (0.2 * std::sin (w)); if (i >= L / 2) { c += y * std::cos (w); d += y * std::sin (w); e += y * y; } }
            const double a = 2 * std::hypot (c, d) / (L / 2); std::printf ("  %5.0f Hz %6.1f dB (%.2f %%)", f, db (a / 0.2), 100 * std::sqrt (std::max (0.0, e / (L / 2) - a * a / 2) / (a * a / 2))); if (f == 1000.0 && m == 0.0 && d < 0) std::printf (" INVERTED");
        }
        std::printf ("\n");
    }
    for (double dw : { 0.0, 0.2, 0.5, 1.0 }) for (double lv : { 0.05, 0.5 })
    {
        p = {}; p.dry = 0; p.dwell = dw; s.set (p); s.prepare (fs); double e[7] {}, coil = 0, t = 0; unsigned r = 1;
        for (int i = 0; i < (int) (fs * 3.5); ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (i < fs * 0.05 ? lv * ((double) r / 2147483648.0 - 1.0) : 0.0); e[(int) (i / (fs / 2))] += y * y; coil = std::max (coil, std::abs (s.at (9))); t = std::max (t, std::abs (s.at (10))); }
        std::printf ("springs alone, DWELL %4.1f in %.2f V: coil %5.0f mA, springs %5.1f mV, half seconds:", dw * 10, lv, coil * 1e3, t * 1e3); for (double v : e) std::printf (" %5.1f", 10 * std::log10 (v / (fs / 2) + 1e-14)); std::printf (" dBV\n");
    }
    for (double t : { 0.0, 0.5, 1.0 })      // TONE in bands, white noise
    {
        p = {}; p.dry = 0; p.tone = t; p.mixer = 1; s.set (p); s.prepare (fs); std::printf ("springs alone, TONE %4.1f:", t * 10); const double band[] { 125, 250, 500, 1000, 2000, 4000 }; Biquad b[6], l[6]; double e[6] {}; for (int k = 0; k < 6; ++k) { b[k].setHighPass (fs, band[k] / 1.41, 0.7); l[k].setLowPass (fs, band[k] * 1.41, 0.7); }
        unsigned r = 1; for (int i = 0; i < 96000 * 4; ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (0.05 * ((double) r / 2147483648.0 - 1.0)); for (int k = 0; k < 6; ++k) { const double q = l[k].process (b[k].process (y)); if (i > 96000) e[k] += q * q; } }
        for (int k = 0; k < 6; ++k) std::printf ("  %4.0f Hz %6.1f", band[k], 10 * std::log10 (e[k] / 288000 + 1e-14)); std::printf (" dBV\n");
    }
    {   // hard use, and every control thrown about without a sound
        p = {}; p.dwell = p.mixer = p.tone = 1; s.set (p); s.prepare (fs); double a = 0, tail = 0; bool ok = true; for (int i = 0; i < (int) (fs * 8); ++i) { const double y = s.process (i < fs * 2 ? 3.0 * std::sin (2 * kPi * 110 * i / fs) : 0); ok = ok && std::isfinite (y); a = std::max (a, std::abs (y)); if (i > fs * 7) tail = std::max (tail, std::abs (y)); }
        std::printf ("all up, 3 V in: %s, peak %.1f V, five seconds after %.1f dBV\n", ok ? "finite" : "BROKEN", a, db (tail));
        p = {}; s.set (p); s.prepare (fs); double jump = 0; for (int i = 0; i < 480000; ++i) { if (i % 24000 == 0) { const int k = i / 24000; p.kill = k & 1; p.mixer = (k % 4) / 3.0; p.dwell = (k % 3) / 2.0; p.tone = (k % 5) / 4.0; p.dry = (k / 2) & 1; s.set (p); } jump = std::max (jump, std::abs (s.process (0))); }
        std::printf ("controls thrown about in silence: %.1f dBV\n", db (jump));
        p = {}; p.dry = 0; s.set (p); s.prepare (fs); double loud = 0, shut = 0; for (int i = 0; i < 96000; ++i) { if (i == 48000) { p.kill = true; s.set (p); } const double y = std::abs (s.process (i < 48000 ? 0.3 * std::sin (i * 0.03) : 0)); if (i < 48000) loud = std::max (loud, y); if (i > 60000) shut = std::max (shut, y); }
        std::printf ("cut-off pedal: springs %.1f dBV, grounded %.1f dBV\n", db (loud), db (shut));
    }
    p = {}; s.set (p); s.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += s.process (0.3 * std::sin (i * 0.02) * std::sin (i * 0.0001));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
