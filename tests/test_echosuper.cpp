// Echocord Super 62: the model against its schematic (voltages, levels) and manual. g++ -O2 -std=c++17 tests/test_echosuper.cpp
#include "../Source/dsp/EchoSuper.h"
#include <cstdio>
#include <cstdlib>
#include <complex>
#include <chrono>
using namespace decade;
static const double fs = 96000.0;
using P = EchoSuper::Params;
struct Lv { double out, bus, plate, choke, heads, play, thd; };
static P base() { P p; p.volume = 1; p.wow = p.wear = p.hiss = 0; p.duration = 0; p.strength = 0; return p; }
static Lv level (const P& p, double f, double vrms, double settle = .5, double sec = .2)
{
    static EchoSuper e; e.set (p); static bool once = false; if (! once) { e.prepare (fs); once = true; } e.reset();
    std::complex<double> h[6] {}, m[5] {}; const int n0 = (int) (settle * fs), n = (int) (std::max (1.0, std::round (sec * f)) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs); double a[2] { x, x }, o[2]; e.process (a, o);
        if (i >= n0) { const auto w = std::polar (1.0, -2 * kPi * f * i / fs); auto z = w; for (int k = 1; k < 6; ++k, z *= w) h[k] += o[0] * z;
                       const double q[5] { e.vBus, e.vPlate, e.vChoke, e.vHeads, e.vPlay }; for (int k = 0; k < 5; ++k) m[k] += q[k] * w; }
    }
    auto r = [n] (std::complex<double> c) { return std::abs (c) * 2 / n / std::sqrt (2.0); };
    double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (h[k]);
    return { r (h[1]), r (m[0]), r (m[1]), r (m[2]), r (m[3]), r (m[4]), 100 * std::sqrt (s / std::norm (h[1])) };
}
int main (int argc, char** argv)
{
    const int part = argc > 1 ? atoi (argv[1]) : 0; auto on = [part] (int k) { return part == 0 || part == k; };     // the parts can run side by side
    if (on (1)) {
    { EchoSuper e; e.prepare (fs); auto i = e.idle(); printf ("idle V: input %.0f (125)  V5a %.0f (70) k %.2f (0.6)  V5b %.0f (125)  V3b %.0f (105) k %.2f (0.9)  V3a %.0f (105)\n", i.p1, i.p5a, i.k5a, i.p5b, i.p3b, i.k3b, i.p3a); }
    { auto p = base(); p.reverb = true; p.strength = 1; auto v = level (p, 1000, .018, 1.0);
      printf ("18 mV, 1 kHz, reverb: bus %.0f mV (60)  plate %.0f mV (1100)  below choke %.1f V (10..14)  heads %.1f V (16..23.5)  playback %.1f V (14)  out %.2f V, thd %.2f %%\n", v.bus*1e3, v.plate*1e3, v.choke, v.heads, v.play, v.out, v.thd);
      p.reverb = false; v = level (p, 1000, .018, 1.0); printf ("  ECHO 1: heads %.1f V playback %.1f V out %.2f V\n", v.heads, v.play, v.out);
      p.dry = 0; double e1 = level (p, 1000, .018, 1.0).out; p.dry = 1; p.strength = 0; auto d = level (p, 1000, .018, 1.0); printf ("  original %.2f V (1.8), thd %.2f %%   echo at full STRENGTH %.2f V (about as loud)\n", d.out, d.thd, e1);
      p.strength = 1; p.dry = 0; for (double mv : { .002, .005, .01, .018, .04 }) { auto q = level (p, 1000, mv, 1.0); p.dry = 1; p.strength = 0; auto o = level (p, 1000, mv, 1.0); p.dry = 0; p.strength = 1; printf ("  %4.0f mV: heads %5.1f V pk, original %.2f V thd %.1f %%, echo %.2f V thd %.1f %%\n", mv * 1e3, q.heads * 1.414, o.out, o.thd, q.out, q.thd); } }
    }
    if (on (2)) {
    printf ("\nresponse, dB re 1 kHz\n    Hz   dry  dry bass  dry treb  heads  play amp   echo 44    echo 22   echo dark\n");
    const double F[] { 30, 50, 100, 200, 400, 1000, 2000, 4000, 8000, 12000, 16000 };
    auto row = [&] (double f, double* r) {
        auto p = base(); auto a = level (p, f, .002); r[0] = a.out; p.tone = 0; r[1] = level (p, f, .002).out; p.tone = 1; r[2] = level (p, f, .002).out; r[3] = a.heads / a.bus;
        p.tone = .5; p.strength = 1; p.dry = 0; a = level (p, f, .002); r[5] = a.out; r[4] = a.play / a.heads; p.presto = false; r[6] = level (p, f, .002).out; p.presto = true; p.echoTone = 0; r[7] = level (p, f, .002).out; };
    double ref[8]; row (1000, ref);
    for (double f : F) { double r[8]; row (f, r); printf ("%6.0f", f); for (int k = 0; k < 8; ++k) printf (" %8.1f", 20 * std::log10 (r[k] / (k == 1 || k == 2 ? ref[0] : ref[k]))); printf ("\n"); }
    }
    if (on (3)) {
    printf ("\nrepeats (ECHO 3, PRESTO): burst, echoes above -40 dB, level after 15 s\n");
    for (double d : { 0., .2, .4, .6, .7, .8, .9, 1. })
    {
        auto p = base(); p.volume = .5; p.strength = 1; p.dry = 0; p.duration = d; p.head[0] = false; p.head[2] = true; EchoSuper e; e.set (p); e.prepare (fs);
        const double T = .001 * EchoSuper::echoMs (2, true); std::vector<double> pk (60, 0.0);
        for (int i = 0; i < 16 * fs; ++i) { const double x = i < .02 * fs ? .06 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, o[2]; e.process (a, o); const int k = (int) (i / fs / T + .3); if (k < 60) pk[(size_t) k] = std::max (pk[(size_t) k], std::abs (o[0])); }
        int c = 0; for (int k = 1; k < 45; ++k) c += pk[(size_t) k] > pk[1] * .01; printf ("  %.1f: %2d, first %.3f V, last %.4f V\n", d, c, pk[1], pk[44]);
    }
    }
    if (on (4)) {
    printf ("\ntimes, ms:"); for (int pr = 1; pr >= 0; --pr) for (int k = 0; k < 3; ++k)
    {
        auto p = base(); p.volume = .5; p.strength = 1; p.dry = 0; p.presto = pr; for (int j = 0; j < 3; ++j) p.head[j] = j == k; EchoSuper e; e.set (p); e.prepare (fs);
        double b = 0; int at = 0; for (int i = 0; i < fs; ++i) { double x = i == 1000 ? .5 : 0; double a[2] { x, x }, o[2]; e.process (a, o); if (std::abs (o[0]) > b) { b = std::abs (o[0]); at = i; } } printf ("  %s %d: %.1f (%.1f)", pr ? "PRESTO" : "ADAGIO", k + 1, (at - 1000) / fs * 1e3, EchoSuper::echoMs (k, pr));
    }
    { auto p = base(); p.reverb = true; p.stereo = true; EchoSuper e; e.set (p); e.prepare (fs); auto t = std::chrono::steady_clock::now(); double m = 0; for (int i = 0; i < 2 * fs; ++i) { double x = .05 * std::sin (.02 * i); double a[2] { x, x }, o[2]; e.process (a, o); m = std::max (m, std::abs (o[0])); }
      printf ("\ncpu, stereo reverb at 96 kHz: %.1f %%  (peak %.1f V)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), m); }
    }
}
