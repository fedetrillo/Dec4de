// The solid-state reverb unit: bias and current of the driver (ngspice on the same netlist in brackets), tone, blend, tail, cost.
// g++ -O2 -std=c++17 -o t tests/test_blendsprings.cpp && ./t
#include "../Source/dsp/BlendSprings.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-9); }
int main()
{
    const double fs = 96000; BlendSprings s; BlendSprings::Params p;
    s.set (p); s.prepare (fs); for (int i = 0; i < 96; ++i) s.process (0);
    std::printf ("bias: base %.2f (4.28), collector %.2f (11.70), middle %.2f (10.82), low base %.2f (9.93)\n", s.volts ("b"), s.volts ("c"), s.volts ("m"), s.volts ("l"));
    const struct { double f, a, lo, hi; } ref[] { { 200, 0.02, -12.57, 12.60 }, { 200, 0.15, -266.8, 259.4 }, { 1000, 0.002, -1.73, 1.72 }, { 1000, 0.05, -124.3, 123.6 }, { 1000, 0.15, -376.2, 331.6 }, { 1000, 0.4, -672.9, 378.1 }, { 3000, 0.02, -47.3, 47.2 }, { 3000, 0.15, -333.2, 271.9 } };
    for (const auto& r : ref)
    {
        s.reset(); double lo = 0, hi = 0; for (int i = 0; i < 5760; ++i) { s.process (r.a * std::sin (2 * kPi * r.f * i / fs)); if (i > 3840) { lo = std::min (lo, s.coil()); hi = std::max (hi, s.coil()); } }
        std::printf ("coil, %4.0f Hz, %5.0f mV in: %7.2f to %6.2f mA (%.2f to %.2f)\n", r.f, r.a * 1000, lo * 1000, hi * 1000, r.lo, r.hi);
    }
    for (double b : { 0.0, 0.5, 1.0 })
    {
        p = {}; p.blend = b; p.kill = true; s.set (p); s.reset(); std::printf ("straight sound, BLEND %2.0f:", b * 10);
        for (double f : { 20.0, 100.0, 1000.0, 10000.0, 20000.0 }) { double a = 0; for (int i = 0; i < 19200; ++i) { const double y = s.process (0.05 * std::sin (2 * kPi * f * i / fs)); if (i > 9600) a = std::max (a, std::abs (y)); } std::printf (" %6.2f", db (a / 0.05)); } std::printf (" dB\n");
    }
    for (double t : { 0.0, 0.5, 1.0 }) for (double level : { 0.005, 0.05, 0.3 })
    {   // noise of 30 ms: what the springs give back, below and above 1 kHz
        p = {}; p.tone = t; p.gain = 1; s.set (p); s.reset(); double e[6] {}, low = 0, high = 0, top = 0; unsigned r = 1; OnePole lp; lp.setLowPass (fs, 1000);
        for (int i = 0; i < (int) (fs * 3); ++i) { r = r * 1664525u + 1013904223u; const double y = s.process (i < fs * 0.03 ? level * ((double) r / 2147483648.0 - 1.0) : 0.0); if (i > fs * 0.035) { e[(int) (i / (fs / 2))] += y * y; const double l = lp.lowPass (y); low += l * l; high += (y - l) * (y - l); top = std::max (top, std::abs (y)); } }
        std::printf ("TONE %2.0f, %3.0f mV: peak %6.2f mV, treble against bass %5.1f dB, half seconds:", t * 10, level * 1000, top * 1000, 10 * std::log10 (high / low)); for (double v : e) std::printf (" %6.1f", 10 * std::log10 (v / (fs / 2) + 1e-14)); std::printf (" dBV\n");
    }
    for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {   // cost, with a guitar-like tone that works the pair; and it stays finite when hit with 5 V
        p = {}; s.set (p); s.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) rate * 2; ++i) sum += s.process (0.2 * std::sin (i * 700.0 / rate) * std::sin (i * 6.0 / rate));
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); double top = 0; for (int i = 0; i < 20000; ++i) top = std::max (top, std::abs (s.process ((i / 100) & 1 ? 5.0 : -5.0)));
        std::printf ("at %.0f: cost %.1f %%, hit with 5 V: %.2f V (%g)\n", rate, 50 * secs, top, sum);
    }
}
