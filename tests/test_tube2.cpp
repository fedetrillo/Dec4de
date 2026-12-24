// TUB3 II preamp: small-signal response per channel, tube gains, harmonics, Newton cost.
//   c++ -O2 -std=c++17 -I Source tests/test_tube2.cpp -o /tmp/test_tube2 && /tmp/test_tube2
#include "../Source/dsp/Tube2Preamp.h"
#include <cstdio>
#include <chrono>
using namespace decade;

static double gainAt (int ch, Tube2Preamp::Params p, double f, double fs, double amp = 1e-3)
{
    Tube2Preamp t (ch); t.setParams (p); t.prepare (fs);
    const int n = (int) (fs * 0.5); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = amp * std::sin (2 * kPi * f * i / fs), y = t.process (x);
        if (i > n / 2) { s += y * y; ss += x * x; }
    }
    return 10 * std::log10 (s / ss + 1e-30);
}

int main()
{
    const double fs = 96000;
    std::printf ("tube gains: V1a clean %.1f  V1a lead %.1f  V1b %.1f\n",
                 Tube2Preamp (0).tubeGain (0), Tube2Preamp (2).tubeGain (0), Tube2Preamp (0).tubeGain (1));
    const double F[] = { 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
    std::printf ("\nsmall-signal gain, 1 mV in (dB)\n%-30s", ""); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    auto row = [&] (const char* nm, int ch, Tube2Preamp::Params p)
    {
        std::printf ("%-30s", nm);
        for (double f : F) std::printf (" %6.1f", gainAt (ch, p, f, fs));
        std::printf ("\n");
    };
    Tube2Preamp::Params d;
    row ("CLEAN vol5 tone flat", 0, d);
    { auto p = d; p.bass = 1; p.mid = 0; p.treble = 1; row ("CLEAN scoop", 0, p); }
    { auto p = d; p.bass = 0; p.mid = 1; p.treble = 0; row ("CLEAN mids", 0, p); }
    row ("CRUNCH gain5", 1, d);
    { auto p = d; p.gain = 0.1; row ("CRUNCH gain1", 1, p); }
    row ("LEAD gain5 voice5", 2, d);
    { auto p = d; p.voicing = 0; row ("LEAD voice0", 2, p); }
    { auto p = d; p.voicing = 1; row ("LEAD voice10", 2, p); }

    std::printf ("\nlarge signal (196 Hz, 0.15 V pk)\n");
    for (int ch = 0; ch < 3; ++ch)
        for (double g : { 0.2, 0.5, 1.0 })
        {
            Tube2Preamp t (ch); auto p = d; p.gain = g; p.volume = ch == 0 ? g : 0.5; t.setParams (p); t.prepare (fs);
            const int N = (int) fs; std::vector<double> y (N); long it = 0; int mx = 0;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; ++i)
            {
                y[i] = t.process (0.15 * std::sin (2 * kPi * 196 * i / fs));
                it += t.frontStage().lastIterations(); mx = std::max (mx, t.frontStage().lastIterations());
            }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            double h[6] = {}, pk = 0;
            for (int i = N / 2; i < N; ++i) pk = std::max (pk, std::abs (y[i]));
            for (int k = 1; k <= 5; ++k)
            {
                double re = 0, im = 0;
                for (int i = N / 2; i < N; ++i) { re += y[i] * std::cos (2 * kPi * k * 196 * i / fs); im += y[i] * std::sin (2 * kPi * k * 196 * i / fs); }
                h[k] = std::hypot (re, im) / (N / 4);
            }
            std::printf ("ch%d gain %.1f: out %.2f Vpk  H2 %4.0f%%  H3 %4.0f%%  avgIt %.2f max %d  cpu@96k %.1f%%\n",
                         ch + 1, g, pk, 100 * h[2] / h[1], 100 * h[3] / h[1], (double) it / N, mx, 100 * sec);
        }
}
