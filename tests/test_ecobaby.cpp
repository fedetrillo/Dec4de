// Eco Baby: voltages, levels, response, repeats, time. g++ -O2 -std=c++17 tests/test_ecobaby.cpp ; parts 1..4 can run side by side
#include "../Source/dsp/EcoBaby.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static const double fs = 96000.0;
using P = EcoBaby::Params;
struct Lv { double out, orig, rec, play, thd; };
static P base() { P p; p.wow = p.wear = p.hiss = 0; p.repeats = 0; p.echo = 0; return p; }
static Lv level (const P& p, double f, double vrms, double settle = .5, double sec = .15)
{
    static EcoBaby e; static bool once = false; e.set (p); if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> h[6] {}, m[3] {}; const int n0 = (int) (settle * fs), n = (int) (std::max (1.0, std::round (sec * f)) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs); double a[2] { x, x }, o[2]; e.process (a, o);
        if (i >= n0) { const auto w = std::polar (1.0, -2 * kPi * f * i / fs); auto z = w; for (int k = 1; k < 6; ++k, z *= w) h[k] += o[0] * z; const double q[3] { e.vIn, e.vRec, e.vPlay }; for (int k = 0; k < 3; ++k) m[k] += q[k] * w; }
    }
    auto r = [n] (std::complex<double> c) { return std::abs (c) * 2 / n / std::sqrt (2.0); }; double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (h[k]);
    return { r (h[1]), r (m[0]), r (m[1]), r (m[2]), 100 * std::sqrt (s / std::norm (h[1])) };
}
int main (int argc, char** argv)
{
    const int part = argc > 1 ? atoi (argv[1]) : 0; auto on = [part] (int k) { return ! part || part == k; };
    if (on (1))
    {
        EcoBaby e; e.prepare (fs); const auto i = e.idle();
        printf ("volts at rest (printed): I plate %.0f (95)   II plate %.0f (120) k %.2f (0.7)   III plate %.0f (170) k %.2f (1.5)   IV plate %.0f (90), %.0f (120)   output plate %.0f (120) k %.2f (1)\n", i.p1, i.p2, i.k2, i.p3, i.k3, i.p4a, i.p4b, i.pOut, i.kOut);
        for (double mv : { 2., 5., 10., 20., 50., 100., 200., 500. })
        {
            auto p = base(); const auto d = level (p, 1000, mv * 1e-3); p.dry = 0; p.echo = 1; const auto w = level (p, 1000, mv * 1e-3); p.echo = .6; const auto w5 = level (p, 1000, mv * 1e-3); p.record = 1; const auto r = level (p, 1000, mv * 1e-3);
            printf ("%5.0f mV: plate I %6.2f V  original %.3f V thd %4.1f %%   head %5.2f V  playback %5.2f V  echo at 10: %.3f V thd %4.1f %%, at 6: %.3f V   RECORD at 10: head %5.1f V, echo at 6 %.3f V\n", mv, d.orig, d.out, d.thd, w.rec, w.play, w.out, w.thd, w5.out, r.rec, r.out);
        }
    }
    if (on (2))
    {
        printf ("\nresponse, dB re 1 kHz\n    Hz   original   to the head   echo   echo dark\n"); double ref[4];
        auto row = [&] (double f, double* r) { auto p = base(); const auto a = level (p, f, .005); r[0] = a.out; r[1] = a.rec; p.dry = 0; p.echo = .6; r[2] = level (p, f, .005).out; p.tone = 0; r[3] = level (p, f, .005).out; };
        row (1000, ref); for (double f : { 30., 50., 100., 200., 400., 1000., 2000., 4000., 6000., 8000., 12000. }) { double r[4]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 4; ++k) printf (" %9.1f", 20 * std::log10 (r[k] / ref[k])); printf ("\n"); }
    }
    if (on (3))
    {
        printf ("\nREPEATS: echoes above -40 dB, level of the last\n");
        for (double d : { .2, .4, .6, .7, .8, .9, 1. })
        {
            auto p = base(); p.dry = 0; p.echo = .6; p.repeats = d; EcoBaby e; e.set (p); e.prepare (fs); const double T = .001 * EcoBaby::kStockMs; double pk[40] {};
            for (int i = 0; i < 9 * fs; ++i) { const double x = i < .02 * fs ? .02 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / T + .3); if (k < 40) pk[k] = std::max (pk[k], std::abs (o[0])); }
            int c = 0; for (int k = 1; k < 34; ++k) c += pk[k] > pk[1] * .01; printf ("  %3.1f: %2d, first %.3f V, last %.4f V\n", d * 10, c, pk[1], pk[33]);
        }
    }
    if (on (4))
    {
        for (double ms : { 100., 263., 500. }) { auto p = base(); p.echo = .6; p.dry = 0; p.timeMs = ms; EcoBaby e; e.set (p); e.prepare (fs); double b = 0; int at = 0; for (int i = 0; i < fs; ++i) { double x = i == 1000 ? .1 : 0; double a[2] { x, x }, o[2]; e.process (a, o); if (std::abs (o[0]) > b) { b = std::abs (o[0]); at = i; } } printf ("time %.0f: %.1f ms\n", ms, (at - 1000) / fs * 1e3); }
        auto p = base(); p.echo = .7; p.repeats = .6; p.stereo = true; p.wow = p.wear = p.hiss = .3; EcoBaby e; e.set (p); e.prepare (fs); const auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .1 * std::sin (.02 * i); double a[2] { x, x }, o[2]; e.process (a, o); m = std::max (m, std::abs (o[0])); }
        printf ("cpu, stereo at 96 kHz: %.1f %%  (peak %.2f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m);
    }
}
