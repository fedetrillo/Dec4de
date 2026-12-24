// test_pioneer.cpp - PioneerSprings.h: bias points against the drawing, gains against its resistors, TIME, one tank or two, the tail and the cost
#include "../Source/dsp/PioneerSprings.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace decade;
static double db (double v) { return 20 * std::log10 (std::abs (v) + 1e-12); }
int main()
{
    const double fs = 96000; auto a = std::make_unique<PioneerSprings>(), b = std::make_unique<PioneerSprings>(); auto& s = *a; auto& r = *b; PioneerSprings::Params p; p.time = 1; s.set (p); s.prepare (fs);
    double rest = 0; for (int i = 0; i < 9600; ++i) rest = std::max (rest, std::abs (s.process (0)));
    const double i1 = s.volts ("e") / 220, i2 = s.volts ("e2") / 150, all = i1 + 0.5e-3 + 2 * 1.5e-3 + 2 * 1.35e-3, reg = 35.0 * 27.0 / 33.8 - 0.65 - 220 * all;
    std::printf ("rest: Q201 %.2f mA, collector %.1f V; Q202 %.2f mA; middle of the pair %.1f V of 35; pair %.2f mA; the regulator gives %.1f V (drawing: 25); output %.1e V\n", i1 * 1e3, s.volts ("c"), i2 * 1e3, s.volts ("m"), (s.volts ("eu") - s.volts ("m")) / 39 * 1e3, reg, rest);
    std::printf ("driver, 0.1 V in (sum of both): coil mA, dB at 60 Hz to 8 kHz:"); p.time = 0; s.set (p);
    for (double f : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. }) { s.reset(); double t = 0; for (int i = 0; i < 24000; ++i) { s.process (0.1 * std::sin (2 * kPi * f * i / fs)); if (i > 12000) t = std::max (t, std::abs (s.coil())); } std::printf (" %.2f", t * 1e3); }
    std::printf ("\ncoil against level at 500 Hz, mA peak:"); for (double v : { 0.01, 0.1, 0.5, 1., 2., 4., 8. }) { s.reset(); double t = 0; for (int i = 0; i < 24000; ++i) { s.process (v * std::sin (2 * kPi * 500 * i / fs)); if (i > 12000) t = std::max (t, std::abs (s.coil())); } std::printf ("  %.2f V %.1f", v, t * 1e3); }
    std::printf ("\nstraight sound, dB:"); for (double f : { 20., 100., 1000., 10000., 20000. }) { s.reset(); double t = 0; for (int i = 0; i < 48000; ++i) { const double y = s.process (0.1 * std::sin (2 * kPi * f * i / fs)); if (i > 24000) t = std::max (t, std::abs (y)); } std::printf (" %.2f", db (t / 0.1)); } std::printf ("  (10k / 5k6 = 5.0)\n");
    for (double t : { 0.0, 0.3, 0.5, 0.7, 1.0, -1.0 })
    {   // a burst of noise and what is left after it
        p = {}; p.time = std::abs (t); p.off = t < 0; s.set (p); s.reset(); double e[6] {}, during = 0, band[4] {}; unsigned q = 1; OnePole l1, l2, l3; l1.setLowPass (fs, 300); l2.setLowPass (fs, 1000); l3.setLowPass (fs, 3000);
        for (int i = 0; i < (int) (3 * fs); ++i) { q = q * 1664525u + 1013904223u; const bool on = i < 0.1 * fs; const double y = s.process (on ? 0.1 * ((double) q / 2147483648.0 - 1.0) : 0.0); if (on) { during += y * y; continue; } if (i < 0.13 * fs) continue; e[(int) (i / (fs / 2))] += y * y; const double u = l1.lowPass (y), v = l2.lowPass (y), w = l3.lowPass (y); band[0] += u * u; band[1] += (v - u) * (v - u); band[2] += (w - v) * (w - v); band[3] += (y - w) * (y - w); }
        std::printf ("TIME %4.1f%s: during %6.1f, then", p.time * 10, p.off ? " OFF" : "", 10 * std::log10 (during / (0.1 * fs) + 1e-15)); for (double x : e) std::printf (" %6.1f", 10 * std::log10 (x / (fs / 2) + 1e-15)); std::printf (" dBV; <300 %.0f, <1k %.0f, <3k %.0f, above %.0f\n", 10 * std::log10 (band[0] + 1e-15), 10 * std::log10 (band[1] + 1e-15), 10 * std::log10 (band[2] + 1e-15), 10 * std::log10 (band[3] + 1e-15));
    }
    for (bool one : { true, false })
    {   // sound on the left only
        p = {}; p.time = 1; p.one = one; for (auto* e : { a.get(), b.get() }) { e->set (p); e->prepare (fs); } s.pair (true); r.share (&s); r.springs().twin(); r.reset(); double l = 0, rr = 0, d = 0; unsigned q = 1;
        for (int i = 0; i < (int) fs; ++i) { q = q * 1664525u + 1013904223u; const bool on = i < 0.1 * fs; const double y = s.process (on ? 0.1 * ((double) q / 2147483648.0 - 1.0) : 0.0), z = r.process (0); if (i < 0.13 * fs) continue; l += y * y; rr += z * z; d += (y - z) * (y - z); }
        std::printf ("%s: only the left played, tail left %.1f, right %.1f, difference %.1f dB\n", one ? "one tank " : "two tanks", 10 * std::log10 (l + 1e-15), 10 * std::log10 (rr + 1e-15), 10 * std::log10 (d + 1e-15));
    }
    s.pair (false);
    for (double rt : { 44100.0, 96000.0, 192000.0 })
    {
        p = {}; s.set (p); s.prepare (rt); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) rt * 2; ++i) sum += s.process (0.15 * std::sin (i * 700.0 / rt) * std::sin (i * 6.0 / rt));
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); double top = 0; for (int i = 0; i < 20000; ++i) top = std::max (top, std::abs (s.process ((i / 100) & 1 ? 20.0 : -20.0)));
        std::printf ("at %.0f: cost %.1f %%, hit with 20 V: %.2f V (%g)\n", rt, 50 * secs, top, sum);
    }
}
