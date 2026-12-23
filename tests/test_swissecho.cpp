// Swiss echo: voltages, levels, response, repeats, times. g++ -O2 -std=c++17 tests/test_swissecho.cpp ; parts 1..4 can run side by side
#include "../Source/dsp/SwissEcho.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
using namespace decade;
static const double fs = 96000.0;
using P = SwissEcho::Params;
struct Lv { double out, bus, rec, play, thd; };
static P base() { P p; p.wow = p.wear = p.hiss = 0; p.duration = 0; p.strength = 0; return p; }
static Lv level (const P& p, double f, double vrms)
{
    static SwissEcho e; static bool once = false; e.set (p); if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> hh[6] {}, m[3] {}; const int n0 = (int) (.5 * fs), n = (int) (std::max (1.0, std::round (.15 * f)) / f * fs);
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
        SwissEcho e; e.prepare (fs); const auto i = e.idle();
        printf ("volts at rest (printed): input %.0f (110) k %.2f   record %.0f (110) k %.2f, %.0f (13?) k %.2f   playback %.0f (90), %.0f (110) k %.2f\n", i.p1, i.k1, i.p2, i.k2, i.p3, i.k3, i.p4, i.p5, i.k5);
        for (double mv : { 5., 15., 50., 100., 200., 500. })
        {
            auto p = base(); const auto d = level (p, 1000, mv * 1e-3); p.dry = 0; p.strength = 1; const auto w = level (p, 1000, mv * 1e-3); p.strength = .6; const auto w6 = level (p, 1000, mv * 1e-3); p.modulation = 1; const auto r = level (p, 1000, mv * 1e-3);
            printf ("%5.0f mV: bus %6.2f V  original %.3f V thd %4.1f %%   head %5.2f V  playback %5.2f V  echo at 10: %.3f V thd %4.1f %%, at 6: %.3f V   MODULATION at 10: head %5.1f V, echo at 6 %.3f V\n", mv, d.bus, d.out, d.thd, w.rec, w.play, w.out, w.thd, w6.out, r.rec, r.out);
        }
    }
    if (on (2))
    {
        printf ("\nresponse, dB re 1 kHz\n    Hz   original   to the head   echo   echo dark\n"); double ref[4];
        auto row = [&] (double f, double* r) { auto p = base(); const auto a = level (p, f, .01); r[0] = a.out; r[1] = a.rec; p.dry = 0; p.strength = .6; r[2] = level (p, f, .01).out; p.tone = 0; r[3] = level (p, f, .01).out; };
        row (1000, ref); printf ("dark at 1 kHz: %.1f dB\n", 20 * std::log10 (ref[3] / ref[2]));
        for (double f : { 30., 50., 100., 200., 400., 1000., 2000., 4000., 6000., 8000., 12000. }) { double r[4]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 4; ++k) printf (" %9.1f", 20 * std::log10 (r[k] / ref[k])); printf ("\n"); }
    }
    if (on (3))
    {
        printf ("\nDURATION: echoes above -40 dB, level of the last\n");
        for (double d : { .2, .4, .6, .7, .8, .9, 1. })
        {
            auto p = base(); p.dry = 0; p.strength = .6; p.duration = d; SwissEcho e; e.set (p); e.prepare (fs); const double T = .001 * SwissEcho::timeMs (0, false); double pk[40] {};
            for (int i = 0; i < 8 * fs; ++i) { const double x = i < .02 * fs ? .05 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / T + .3); if (k < 40) pk[k] = std::max (pk[k], std::abs (o[0])); }
            int c = 0; for (int k = 1; k < 34; ++k) c += pk[k] > pk[1] * .01; printf ("  %3.1f: %2d, first %.3f V, last %.4f V\n", d * 10, c, pk[1], pk[33]);
        }
    }
    if (on (4))
    {
        for (int b : { 0, 1 }) { auto p = base(); p.strength = .6; p.dry = 0; p.playB = b; for (auto& k : p.head) k = true; SwissEcho e; e.set (p); e.prepare (fs); printf ("playback head %c, all three keys:", b ? 'B' : 'A'); double y[3] {}; int at[3] {}; for (int i = 0; i < .8 * fs; ++i) { const double x = i == 100 ? .2 : 0; double a[2] { x, x }, o[2]; e.process (a, o); for (int k = 0; k < 3; ++k) { const double ms = i / fs * 1000 - SwissEcho::timeMs (k, b); if (std::abs (ms) < 20 && std::abs (o[0]) > y[k]) { y[k] = std::abs (o[0]); at[k] = i; } } } for (int k = 0; k < 3; ++k) printf ("  %.1f ms (%.1f) %.4f V", (at[k] - 100) / fs * 1000, SwissEcho::timeMs (k, b), y[k]); printf ("\n"); }
        auto p = base(); p.strength = .7; p.duration = .6; p.stereo = true; p.head[1] = true; p.wow = p.wear = p.hiss = .3; SwissEcho e; e.set (p); e.prepare (fs); const auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .05 * std::sin (.02 * i), a[2] { x, x }, o[2]; if (i % 32 == 0) e.set (p); e.process (a, o); m = std::max (m, std::abs (o[0])); }
        printf ("cpu, stereo at 96 kHz: %.1f %%  (peak %.2f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m);
    }
}
