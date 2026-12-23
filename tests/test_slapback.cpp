// Slap back echo: levels, response, delay, folding, repeats. g++ -O2 -std=c++17 tests/test_slapback.cpp
#include "../Source/dsp/SlapBack.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <memory>
using namespace decade; static const double fs = 96000.0;
static double tone (const SlapBack::Params& p, double f, double v, double at = 0, double* thd = nullptr)
{
    static auto c = std::make_unique<SlapBack>(); c->set (p); c->prepare (fs); std::complex<double> h, h2, h3; if (at == 0) at = f; const int n0 = (int) (.4 * fs), n = (int) (std::round (.4 * f) / f * fs);
    for (int i = 0; i < n0 + n; ++i) { const double y = c->process (v * std::sin (2 * kPi * f * i / fs)); if (i >= n0) { h += y * std::polar (1.0, -2 * kPi * at * i / fs); h2 += y * std::polar (1.0, -4 * kPi * f * i / fs); h3 += y * std::polar (1.0, -6 * kPi * f * i / fs); } }
    if (thd) *thd = 100 * std::sqrt ((std::norm (h2) + std::norm (h3)) / std::norm (h)); return std::abs (h) * 2 / n;
}
int main()
{
    SlapBack::Params dry, wet, open; dry.blend = 0; wet.blend = 1; open = wet; open.filter = false;
    printf ("gain at 200 Hz: straight x%.2f, echo x%.2f\n    Hz  straight   echo   echo, FILTER off (dB)\n", tone (dry, 200, .05) / .05, tone (wet, 200, .05) / .05);
    for (double f : { 30., 60., 100., 200., 400., 800., 1000., 1500., 2000., 3000., 5000., 8000. }) { printf ("%6.0f", f); for (auto& p : { dry, wet, open }) printf (" %8.1f", 20 * std::log10 (tone (p, f, .05) / .05)); printf ("\n"); }
    for (double v : { .05, .1, .25, .5, 1. }) { double a, b; tone (dry, 300, v, 0, &a); const double e = tone (wet, 300, v, 0, &b); printf ("%.2f V in: distortion straight %.2f %%, echo %.2f %% (%.2f V)\n", v, a, b, e); }
    printf ("5 kHz in, FILTER off: %.1f dB at %.0f Hz, folded; %.1f dB at 5 kHz\n", 20 * std::log10 (tone (open, 5000, .2, 512 / .065 - 5000) / .2), 512 / .065 - 5000, 20 * std::log10 (tone (open, 5000, .2) / .2));
    for (double ms : { 45., 65., 100., 250., 1500. }) { auto p = open; p.ms = ms; SlapBack c; c.set (p); c.prepare (fs); double m = 0; int at = 0; for (int i = 0; i < 3 * fs; ++i) { const double y = std::abs (c.process (i >= 1000 && i < 1050 ? .3 : 0)); if (y > m) { m = y; at = i; } } printf ("delay %.0f ms: %.1f ms\n", ms, (at - 1025) / fs * 1e3); }
    for (double r : { 0., .3, .6, .8, 1. }) { auto p = wet; p.repeats = r; p.ms = 100; SlapBack c; c.set (p); c.prepare (fs); double pk[60] {}; for (int i = 0; i < 6 * fs; ++i) { const double y = std::abs (c.process (i < 2000 ? .1 * std::sin (.05 * i) : 0)); const int k = (int) (i / fs / .1); pk[k] = std::max (pk[k], y); } int n = 0; for (int k = 1; k < 58; ++k) n += pk[k] > .01 * pk[1]; printf ("REPEATS %.0f: %d echoes above -40 dB, last %.4f V\n", r * 10, n, pk[57]); }
    { SlapBack c; c.prepare (fs); auto t = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < 10 * fs; ++i) s += c.process (.1 * std::sin (.02 * i)); printf ("cpu at 96 kHz: %.2f %% (%g)\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), s); }
}
