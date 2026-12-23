// Meazzi: voltages, levels, response, keys, repeats, times. g++ -O2 -std=c++17 tests/test_meazzi.cpp ; parts 1..4 can run side by side
#include "../Source/dsp/Meazzi.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static const double fs = 96000.0;
using P = Meazzi::Params;
struct Lv { double out, bus, rec, play, thd; };
static P base() { P p; p.wow = p.wear = p.hiss = 0; p.repeat = 0; p.echo = 0; p.volume = 1; p.keyReverb = false; return p; }
static Lv level (const P& p, double f, double vrms)
{
    static Meazzi e; static bool once = false; e.set (p); if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> hh[6] {}, m[3] {}; const int n0 = (int) (.75 * fs), n = (int) (std::max (1.0, std::round (.1 * f)) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs); double a[2] { x, x }, o[2]; e.process (a, o);
        if (i >= n0) { const auto w = std::polar (1.0, -2 * kPi * f * i / fs); auto z = w; for (int k = 1; k < 6; ++k, z *= w) hh[k] += o[0] * z; const double q[3] { e.vBus, e.vHead, e.vPlay }; for (int k = 0; k < 3; ++k) m[k] += q[k] * w; }
    }
    auto r = [n] (std::complex<double> c) { return std::abs (c) * 2 / n / std::sqrt (2.0); }; double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (hh[k]);
    return { r (hh[1]), r (m[0]), r (m[1]), r (m[2]), 100 * std::sqrt (s / std::norm (hh[1])) };
}
int main (int argc, char** argv)
{
    const int part = argc > 1 ? atoi (argv[1]) : 0; auto on = [part] (int k) { return ! part || part == k; };
    if (on (1))
    {
        Meazzi e; e.prepare (fs); const auto i = e.idle();
        printf ("volts at rest (printed): MICRO %.0f (90)   record %.0f (125) k %.2f (1.13), %.0f (200) k %.2f (1.46)   playback %.0f (88)   repeats %.0f (51)   output %.0f k %.2f\n", i.mic, i.rec1, i.k1, i.rec2, i.k2, i.play, i.rep, i.out, i.kOut);
        for (double mv : { 5., 15., 50., 100., 200., 500. })
        {
            auto p = base(); const auto d = level (p, 1000, mv * 1e-3); p.dry = 0; p.echo = 1; const auto w = level (p, 1000, mv * 1e-3); p.micro = 1; const auto r = level (p, 1000, mv * 1e-3);
            printf ("%5.0f mV: bus %6.3f V  original %.3f V thd %4.1f %%   head %5.2f V  playback %5.3f V  echo %.3f V thd %4.1f %%   MICRO at 10: head %5.1f V, echo %.3f V\n", mv, d.bus, d.out, d.thd, w.rec, w.play, w.out, w.thd, r.rec, r.out);
        }
    }
    if (on (2))
    {
        printf ("\nresponse, dB re 1 kHz\n    Hz   original   to the head   echo   treble 10   treble 0   bass 10   bass 0\n"); double ref[7];
        auto row = [&] (double f, double* r) { auto p = base(); const auto a = level (p, f, .01); r[0] = a.out; r[1] = a.rec; p.dry = 0; p.echo = 1; r[2] = level (p, f, .01).out; p.dry = 1; p.echo = 0; for (int k = 0; k < 4; ++k) { p.treble = k == 0 ? 1 : k == 1 ? 0 : .5; p.bass = k == 2 ? 1 : k == 3 ? 0 : .5; r[3 + k] = level (p, f, .01).out; } };
        row (1000, ref); for (int k = 3; k < 7; ++k) printf ("%.1f ", 20 * std::log10 (ref[k] / ref[0])); printf ("dB at 1 kHz\n");
        for (double f : { 50., 100., 200., 400., 1000., 2000., 4000., 8000., 12000. }) { double r[7]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 7; ++k) printf (" %9.1f", 20 * std::log10 (r[k] / (k > 2 ? ref[0] : ref[k]))); printf ("\n"); }
    }
    if (on (3))
    {
        printf ("\nREPEAT: echoes above -40 dB, level of the last\n");
        for (int key : { 0, 1, 2 }) for (double d : { .2, .4, .6, .8, 1. })
        {
            auto p = base(); p.dry = 0; p.echo = 1; p.repeat = d; p.keyReverb = true; p.keyEcho = key == 0; p.keyHalo = key == 1; p.keyRepet = key == 2; Meazzi e; e.set (p); e.prepare (fs); const double T = .001 * Meazzi::kMs[key == 0 ? 5 : key == 1 ? 3 : 4]; double pk[40] {};
            for (int i = 0; i < 8 * fs; ++i) { const double x = i < .02 * fs ? .05 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / T + .3); if (k < 40) pk[k] = std::max (pk[k], std::abs (o[0])); }
            int c = 0; for (int k = 1; k < 13; ++k) c += pk[k] > pk[1] * .01; printf ("  %s %3.1f: %2d, first %.3f V, twelfth %.4f V\n", key == 0 ? "ECHO " : key == 1 ? "HALO " : "REPET", d * 10, c, pk[1], pk[12]);
        }
    }
    if (on (4))
    {
        auto p = base(); p.echo = 1; p.dry = 0; p.keyHalo = p.keyRepet = true; Meazzi e; e.set (p); e.prepare (fs); double y[6] {}; int at[6] {};
        for (int i = 0; i < .8 * fs; ++i) { const double x = i == 100 ? .2 : 0; double a[2] { x, x }, o[2]; e.process (a, o); for (int k = 0; k < 6; ++k) { const double ms = i / fs * 1000 - Meazzi::kMs[k]; if (std::abs (ms) < 20 && std::abs (o[0]) > y[k]) { y[k] = std::abs (o[0]); at[k] = i; } } }
        printf ("all keys:"); for (int k = 0; k < 6; ++k) printf ("  %.1f ms (%.0f) %.4f V", (at[k] - 100) / fs * 1000, Meazzi::kMs[k], y[k]); printf ("\n");
        p = P(); p.stereo = true; p.keyHalo = true; Meazzi f; f.set (p); f.prepare (fs); const auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .05 * std::sin (.02 * i), a[2] { x, x }, o[2]; if (i % 32 == 0) f.set (p); f.process (a, o); m = std::max (m, std::abs (o[0])); }
        printf ("cpu, stereo at 96 kHz: %.1f %%  (peak %.2f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m);
    }
}
