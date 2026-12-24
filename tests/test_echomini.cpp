// 3CH0 M1N1: the model against the service manual (February 1973). g++ -O2 -std=c++17 tests/test_echomini.cpp
//   paragraph 3.6 sensitivity, picture 5 (tone control), picture 6 (over the tape), 3.12 repeats, delay times
#include "../Source/dsp/EchoMini.h"
#include <cstdio>
#include <complex>
using namespace decade;
static const double fs = 96000.0;
using P = EchoMini::Params;

static double level (EchoMini& e, double f, double vrms, double settle, double sec = 0.4, double* thd = nullptr)
{
    std::complex<double> h[6] {}; const int n0 = (int) (settle * fs), n = (int) (std::round (sec * f) / f * fs);
    for (int i = 0; i < n0 + n; ++i)
    {
        const double x = vrms * std::sqrt (2.0) * std::sin (2 * kPi * f * i / fs);
        double a[2] { x, x }, z[2] {}, o[2]; e.process (a, z, o);
        if (i >= n0) for (int k = 1; k < 6; ++k) h[k] += o[0] * std::polar (1.0, -2 * kPi * f * k * i / fs);
    }
    if (thd) { double s = 0; for (int k = 2; k < 6; ++k) s += std::norm (h[k]); *thd = std::sqrt (s / std::norm (h[1])) * 100; }
    return std::abs (h[1]) * 2.0 / n / std::sqrt (2.0);
}
static P base() { P p; p.vol1 = 1; p.vol2 = 0; p.strength = 0; p.duration = 0; p.wow = p.wear = p.hiss = 0; p.timeMs = 60; return p; }

int main()
{
    const double F[] { 20, 50, 100, 200, 300, 500, 800, 1000, 1500, 2000, 5000, 10000, 20000 };
    const double c1[] { 17.4,17.5,17.5,16.4,15.2,13,9.8,8.2,5,2.7,-4.8,-9.4,-12 };
    const double c2[] { 12.6,12.6,12.6,11.3,9.6,6,1.2,.1,1.3,3.6,7,8.8,12.4 };
    const double c3[] { 3.1,3.1,2.7,1,-.6,1.2,6,8.2,11.3,12.9,15.7,17.4,21 };
    const double cT[] { -9,-1,2,4,4.6,4.7,3.4,2.9,3.2,3.6,3.2,1.5,-22 };
    { auto p = base(); EchoMini e; e.set (p); e.prepare (fs); double t; double v = level (e, 1000, 0.030, .3, .4, &t); printf ("30 mV, 1 kHz, tone in the middle: %.0f mV (manual: 800..1200), THD %.2f %% (< 1)\n", v * 1000, t); }
    printf ("\npicture 5 (dB, 10 mV in, 0 dB = curve 2 at 1 kHz)\n  Hz    bass meas  mid meas  treble meas\n");
    { double ref = 0; { auto p = base(); EchoMini e; e.set (p); e.prepare (fs); ref = level (e, 1000, .01, .3); }
      for (int i = 0; i < 13; ++i) { double r[3]; for (int k = 0; k < 3; ++k) { auto p = base(); p.tone = k == 0 ? 0 : k == 1 ? .5 : 1; EchoMini e; e.set (p); e.prepare (fs); r[k] = 20 * std::log10 (level (e, F[i], .01, .3) / ref); }
        printf ("%6.0f %6.1f %5.1f %6.1f %5.1f %6.1f %5.1f\n", F[i], r[0], c1[i], r[1], c2[i], r[2], c3[i]); } }
    printf ("\npicture 6 (over the tape, relative to 1 kHz)\n");
    { auto tape = [&] (double f) { auto p = base(); p.strength = 1; p.echoTone = 1; double a, b; { EchoMini e; e.set (p); e.prepare (fs); p.dry = 0; e.set (p); a = level (e, f, .004, .5); }
          { p.strength = 0; p.dry = 1; EchoMini e; e.set (p); e.prepare (fs); b = level (e, f, .004, .5); } return 20 * std::log10 (a / b); };
      const double r = tape (1000); printf ("echo against dry at 1 kHz, STRENGTH full: %.1f dB\n", r);
      for (int i = 0; i < 13; ++i) printf ("%6.0f %6.1f %5.1f\n", F[i], tape (F[i]) - r, cT[i] - 2.9); }
    printf ("\nrepeats: a 20 ms 500 Hz burst, 200 ms apart, echoes above -40 dB by DURATION (manual: about 10 at a normal setting, > 20, then it howls)\n");
    for (double d : { .3, .4, .5, .6, .7, .75, .8, .85, .9, .95, 1.0 })
    {
        auto p = base(); p.vol1 = .5; p.strength = 1; p.duration = d; p.timeMs = 200; p.dry = 0; EchoMini e; e.set (p); e.prepare (fs);
        std::vector<double> pk (100, 0.0);
        for (int i = 0; i < (int) (fs * 20); ++i)
        {
            const double x = i < .02 * fs ? .1 * std::sin (2 * kPi * 500 * i / fs) : 0; double a[2] { x, x }, z[2] {}, o[2]; e.process (a, z, o);
            const int k = (int) ((i / fs + .1) / .2); if (k < 100) pk[(size_t) k] = std::max (pk[(size_t) k], std::abs (o[0]));
        }
        int cnt = 0; for (int k = 1; k < 100; ++k) if (pk[(size_t) k] > pk[1] * 1e-2) ++cnt;
        printf ("  %.2f: %2d echoes, first %.2f V, after 19 s %.3f V\n", d, cnt, pk[1], pk[99]);
    }
    for (double ms : { 60.0, 360.0, 1440.0 })
    {
        auto p = base(); p.vol1 = .5; p.strength = 1; p.timeMs = ms; p.dry = 0; EchoMini e; e.set (p); e.prepare (fs);
        double best = 0; int at = 0; for (int i = 0; i < 2 * fs; ++i) { double x = i == 1000 ? .5 : 0; double a[2] { x, x }, z[2] {}, o[2]; e.process (a, z, o); if (std::abs (o[0]) > best) { best = std::abs (o[0]); at = i; } }
        printf ("time %.0f ms -> %.2f ms\n", ms, (at - 1000) / fs * 1000);
    }
    {   // slide 100 -> 300 ms while a 500 Hz tone plays: pitch heard, every 100 ms
        auto p = base(); p.vol1 = .5; p.strength = 1; p.timeMs = 100; p.dry = 0; EchoMini e; e.set (p); e.prepare (fs);
        printf ("slide 100 -> 300 ms at t = 0.5 s, 500 Hz:"); int z0 = 0; double prev = 0;
        for (int i = 0; i < 2 * fs; ++i) { if (i == (int) (.5 * fs)) { p.timeMs = 300; } if (i % 32 == 0) e.set (p); if (i == (int) (1.3 * fs)) p.motor = false;
            double x = .1 * std::sin (2 * kPi * 500 * i / fs); double a[2] { x, x }, z[2] {}, o[2]; e.process (a, z, o); if (o[0] > 0 && prev <= 0) ++z0; prev = o[0]; if ((i + 1) % 9600 == 0) { printf (" %d", z0 * 10); z0 = 0; } }
        printf (" Hz (motor off at 1.3 s)\n");
    }
}
