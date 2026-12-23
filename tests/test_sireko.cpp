// The small Maestro tape echo: voltages, levels, response, repeats, times. g++ -O2 -std=c++17 tests/test_sireko.cpp ; parts 1..4 can run side by side
#include "../Source/dsp/Sireko.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static const double fs = 96000.0;
using P = Sireko::Params;
struct Lv { double out, dry, rec, play, thd; };
static P base() { P p; p.wow = p.wear = p.hiss = 0; p.sustain = 0; p.volume = 0; p.timeMs = 100; return p; }
static Lv level (const P& p, double f, double vrms)
{
    static Sireko e; static bool once = false; e.set (p); if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> hh[6] {}, m[3] {}; const int n0 = (int) (.5 * fs), n = (int) (std::max (1.0, std::round (.15 * f)) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs); double a[2] { x, x }, o[2]; e.process (a, o);
        if (i >= n0) { const auto w = std::polar (1.0, -2 * kPi * f * i / fs); auto z = w; for (int k = 1; k < 6; ++k, z *= w) hh[k] += o[0] * z; const double q[3] { e.vDry, e.vHead, e.vPlay }; for (int k = 0; k < 3; ++k) m[k] += q[k] * w; }
    }
    auto r = [n] (std::complex<double> c) { return std::abs (c) * 2 / n / std::sqrt (2.0); }; double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (hh[k]);
    return { r (hh[1]), r (m[0]), r (m[1]), r (m[2]), 100 * std::sqrt (s / std::norm (hh[1])) };
}
int main (int argc, char** argv)
{
    const int part = argc > 1 ? atoi (argv[1]) : 0; auto on = [part] (int k) { return ! part || part == k; };
    if (on (1))
    {
        Sireko e; e.prepare (fs); const auto i = e.idle();
        printf ("volts at rest (printed): Q1 c %.1f (3.0) b %.2f (1.2) e %.2f (0.6)   Q2 c %.1f (13) e %.2f (2.4)   Q3 c %.1f (10) b %.2f (0.9) e %.2f (0.25)   Q4 c %.1f (11.8) b %.2f (1.2) e %.2f (0.6)\n", i.c1, i.b1, i.e1, i.c2, i.e2, i.c3, i.b3, i.e3, i.c4, i.b4, i.e4);
        for (double mv : { 1., 3., 10., 20., 50., 100., 200., 500. })
        {
            auto p = base(); const auto d = level (p, 1000, mv * 1e-3); p.volume = 1; const auto w = level (p, 1000, mv * 1e-3); p.volume = .5; p.dry = 0; const auto w5 = level (p, 1000, mv * 1e-3); p.dry = 1; p.pedal = false; const auto d5 = level (p, 1000, mv * 1e-3);
            printf ("%4.0f mV: Q3 %6.3f V, original %.3f V thd %4.1f %%   head %5.2f V   playback %5.2f V, echo at 10 %.3f V thd %4.1f %%   ECHO VOL at 5: original %.3f, echo %.3f\n", mv, d.dry, d.out, d.thd, w.rec, w.play, w.out, w.thd, d5.out, w5.out);
        }
    }
    if (on (2))
    {
        printf ("\nresponse, dB re 1 kHz\n    Hz  original  to the head  echo\n"); double ref[3];
        auto row = [&] (double f, double* r) { auto p = base(); const auto a = level (p, f, .003); r[0] = a.out; r[1] = a.rec; p.volume = 1; r[2] = level (p, f, .003).out; };
        row (1000, ref); for (double f : { 30., 50., 100., 200., 400., 700., 1000., 2000., 3000., 4000., 6000., 8000., 12000. }) { double r[3]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 3; ++k) printf (" %9.1f", 20 * std::log10 (r[k] / ref[k])); printf ("\n"); }
    }
    if (on (3))
    {
        printf ("\nSUSTAIN: echoes above -40 dB, level of the last\n");
        for (double d : { .2, .4, .5, .6, .7, .8, .9, 1. })
        {
            auto p = base(); p.dry = 0; p.volume = .5; p.sustain = d; p.timeMs = 200; Sireko e; e.set (p); e.prepare (fs); double pk[40] {};
            for (int i = 0; i < 7 * fs; ++i) { const double x = i < .02 * fs ? .02 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / .2 + .3); if (k < 40) pk[k] = std::max (pk[k], std::abs (o[0])); }
            int c = 0; for (int k = 1; k < 34; ++k) c += pk[k] > pk[1] * .01; printf ("  %3.1f: %2d, first %.3f V, second %.3f, last %.4f V\n", d * 10, c, pk[1], pk[2], pk[33]);
        }
    }
    if (on (4))
    {
        for (double ms : { 80., 350., 700. }) { auto p = base(); p.volume = .5; p.dry = 0; p.timeMs = ms; Sireko e; e.set (p); e.prepare (fs); double b = 0; int at = 0; for (int i = 0; i < fs; ++i) { double x = i >= 1000 && i < 1010 ? .02 : 0; double a[2] { x, x }, o[2]; e.process (a, o); if (std::abs (o[0]) > b) { b = std::abs (o[0]); at = i; } } printf ("time %.0f: %.1f ms\n", ms, (at - 1005) / fs * 1e3); }
        {   // sliding the head while it plays: the largest step, and the new time afterwards
            auto p = base(); p.volume = .5; p.dry = 0; p.timeMs = 700; Sireko e; e.set (p); e.prepare (fs); double was = 0, step = 0, steady = 0; for (int i = 0; i < 5 * fs; ++i) { if (i == (int) (2 * fs)) { p.timeMs = 80; e.set (p); } if (i == (int) (3.5 * fs)) { p.timeMs = 500; e.set (p); } double x = .005 * std::sin (2 * kPi * 300 * i / fs); double a[2] { x, x }, o[2]; e.process (a, o); auto& big = i < 2 * fs ? steady : step; if (i > 1.2 * fs) big = std::max (big, std::abs (o[0] - was)); was = o[0]; }
            printf ("sliding the head: largest step %.4f V, standing still %.4f V\n", step, steady);
        }
        auto p = base(); p.volume = .5; p.sustain = .5; p.stereo = true; p.wow = p.wear = p.hiss = .3; Sireko e; e.set (p); e.prepare (fs); const auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .05 * std::sin (.02 * i); double a[2] { x, x }, o[2]; e.process (a, o); m = std::max (m, std::abs (o[0])); }
        printf ("cpu, stereo at 96 kHz: %.1f %%  (peak %.2f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m);
    }
}
