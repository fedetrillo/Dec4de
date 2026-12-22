// Echolette NG 4: levels, response, repeats, times. g++ -O2 -std=c++17 tests/test_echong4.cpp ; parts 1..4 can run side by side
#include "../Source/dsp/EchoNg4.h"
#include <cstdio>
#include <cstdlib>
#include <complex>
#include <chrono>
using namespace decade;
static const double fs = 96000.0;
using P = EchoNg4::Params;
struct Lv { double out, ef, rec, k, thd; };
static P base() { P p; p.wow = p.wear = p.hiss = 0; p.duration = 0; p.strength = 0; p.head[0] = 1; return p; }
static Lv level (const P& p, double f, double vrms, double settle = .4, double sec = .15)
{
    static EchoNg4 e; static bool once = false; e.set (p); if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> h[6] {}, m[3] {}; const int n0 = (int) (settle * fs), n = (int) (std::max (1.0, std::round (sec * f)) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs); double a[2] { x, x }, o[2]; e.process (a, o);
        if (i >= n0) { const auto w = std::polar (1.0, -2 * kPi * f * i / fs); auto z = w; for (int k = 1; k < 6; ++k, z *= w) h[k] += o[0] * z; const double q[3] { e.vEf, e.vRec, e.vK }; for (int k = 0; k < 3; ++k) m[k] += q[k] * w; }
    }
    auto r = [n] (std::complex<double> c) { return std::abs (c) * 2 / n / std::sqrt (2.0); }; double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (h[k]);
    return { r (h[1]), r (m[0]), r (m[1]), r (m[2]), 100 * std::sqrt (s / std::norm (h[1])) };
}
int main (int argc, char** argv)
{
    const int part = argc > 1 ? atoi (argv[1]) : 0; auto on = [part] (int k) { return ! part || part == k; };
    if (on (1))
    {
        { EchoNg4 e; e.prepare (fs); auto i = e.idle(); printf ("idle V: EF86 screen %.0f plate %.0f   record %.0f k %.2f   playback %.0f k %.2f, %.0f k %.2f\n", i.vs, i.efPlate, i.recPlate, i.recK, i.pA, i.kA, i.pB, i.kB); }
        for (double mv : { 1., 5., 10., 20., 50., 100., 200. }) { auto p = base(); auto d = level (p, 1000, mv * 1e-3); p.dry = 0; p.strength = 1; auto w = level (p, 1000, mv * 1e-3); p.strength = .5; auto w5 = level (p, 1000, mv * 1e-3);
            printf ("%5.0f mV: EF86 %6.2f V  record plate %5.2f V  original %.3f V thd %4.1f %%   echo at 10: %.3f V thd %4.1f %%, at 5: %.3f V\n", mv, d.ef, d.rec, d.out, d.thd, w.out, w.thd, w5.out); }
    }
    if (on (2))
    {
        printf ("\nresponse, dB re 1 kHz (archive: original 50 - 16000, echo 50 - 12000 Hz at -3 dB)\n    Hz   original  echo 44   echo 22   echo dark\n"); double ref[4];
        auto row = [&] (double f, double* r) { auto p = base(); r[0] = level (p, f, .002).out; p.dry = 0; p.strength = .6; r[1] = level (p, f, .002).out; p.fast = false; r[2] = level (p, f, .002, .6).out; p.fast = true; p.echoTone = 0; r[3] = level (p, f, .002).out; };
        row (1000, ref); for (double f : { 30., 50., 100., 200., 400., 1000., 2000., 4000., 8000., 12000., 16000. }) { double r[4]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 4; ++k) printf (" %9.1f", 20 * std::log10 (r[k] / ref[k])); printf ("\n"); }
    }
    if (on (3))
    {
        printf ("\nrepeats (head 3, key 2), STRENGTH / DURATION: echoes above -40 dB, level of the last\n");
        for (double st : { .5, .75, 1. }) for (double d : { .3, .6, .8, 1. })
        {
            auto p = base(); p.head[0] = 0; p.head[2] = 1; p.dry = 0; p.strength = st; p.duration = d; EchoNg4 e; e.set (p); e.prepare (fs); const double T = .001 * EchoNg4::echoMs (2, true); double pk[50] {};
            for (int i = 0; i < 9 * fs; ++i) { const double x = i < .02 * fs ? .007 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / T + .3); if (k < 50) pk[k] = std::max (pk[k], std::abs (o[0])); }
            int c = 0; for (int k = 1; k < 45; ++k) c += pk[k] > pk[1] * .01; printf ("  %3.1f / %3.1f: %2d, first %.3f V, last %.4f V\n", st * 10, d * 10, c, pk[1], pk[44]);
        }
    }
    if (on (4))
    {
        printf ("\ntimes, ms:"); for (int f = 1; f >= 0; --f) for (int k = 0; k < 3; ++k)
        {
            auto p = base(); p.strength = .6; p.dry = 0; p.fast = f; for (int j = 0; j < 3; ++j) p.head[j] = j == k; EchoNg4 e; e.set (p); e.prepare (fs); double b = 0; int at = 0;
            for (int i = 0; i < fs / 2; ++i) { double x = i == 1000 ? .1 : 0; double a[2] { x, x }, o[2]; e.process (a, o); if (std::abs (o[0]) > b) { b = std::abs (o[0]); at = i; } } printf ("  key %d head %d: %.1f (%.0f)", f ? 2 : 1, k + 1, (at - 1000) / fs * 1e3, EchoNg4::echoMs (k, f));
        }
        auto p = base(); p.head[1] = p.head[2] = .7; p.strength = .7; p.duration = .6; p.stereo = true; EchoNg4 e; e.set (p); e.prepare (fs); auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .02 * std::sin (.02 * i); double a[2] { x, x }, o[2]; e.process (a, o); m = std::max (m, std::abs (o[0])); }
        printf ("\ncpu, stereo at 96 kHz: %.1f %%  (peak %.2f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m);
    }
}
