// S4NS CL4SSIC: small-signal response per setting, drive behaviour and Newton cost.
//   c++ -O2 -std=c++17 -I Source tests/test_sans.cpp -o /tmp/test_sans && /tmp/test_sans
#include "../Source/dsp/SansPreamp.h"
#include <cstdio>
#include <chrono>
#include <vector>
using namespace decade;
static const double kPI = 3.14159265358979323846;

static double gainAt (SansPreamp::Params p, double f, double fs, double amp = 1e-4)
{
    SansPreamp t; t.setParams (p); t.prepare (fs);
    const int n = (int) (fs * 0.4); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = amp * std::sin (2 * kPI * f * i / fs), y = t.process (x);
        if (i > n / 2) { s += y * y; ss += x * x; }
    }
    return 10 * std::log10 (s / ss + 1e-30);
}

int main()
{
    const double fs = 96000;
    const double F[] = { 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
    std::printf ("small-signal gain, 0.1 mV in (dB)\n%-26s", ""); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    auto row = [&] (const char* nm, SansPreamp::Params p)
    {
        std::printf ("%-26s", nm);
        for (double f : F) std::printf (" %6.1f", gainAt (p, f, fs));
        std::printf ("\n");
    };
    SansPreamp::Params d;
    row ("norm, all 5", d);
    { auto p = d; p.input = SansPreamp::lead; row ("LEAD", p); }
    { auto p = d; p.input = SansPreamp::bass; row ("BASS", p); }
    { auto p = d; p.presence = 0; row ("presence 0", p); }
    { auto p = d; p.presence = 1; row ("presence 10", p); }
    { auto p = d; p.drive = 0.1; row ("drive 1", p); }
    { auto p = d; p.high = 0; row ("high 0", p); }
    { auto p = d; p.high = 1; row ("high 10", p); }
    const char* dn[] = { "mid boost 1", "mid boost 2", "low drive", "clean amp", "bright", "vintage tubes", "speaker edge", "close miking" };
    for (int k = 0; k < SansPreamp::kNumDips; ++k) { auto p = d; p.dip[k] = true; row (dn[k], p); }

    std::printf ("\nlarge signal (196 Hz, 0.2 V pk)\n");
    for (double dr : { 0.0, 0.3, 0.6, 1.0 })
        for (bool clean : { false, true })
        {
            SansPreamp t; auto p = d; p.drive = dr; p.dip[SansPreamp::cleanAmp] = clean; t.setParams (p); t.prepare (fs);
            const int N = (int) fs; std::vector<double> y (N); long it = 0; int mx = 0;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; ++i)
            {
                y[i] = t.process (0.2 * std::sin (2 * kPI * 196 * i / fs));
                it += t.frontStage().lastIterations(); mx = std::max (mx, t.frontStage().lastIterations());
            }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            double h[6] = {}, pk = 0;
            for (int i = N / 2; i < N; ++i) pk = std::max (pk, std::abs (y[i]));
            for (int k = 1; k <= 5; ++k)
            {
                double re = 0, im = 0;
                for (int i = N / 2; i < N; ++i) { re += y[i] * std::cos (2 * kPI * k * 196 * i / fs); im += y[i] * std::sin (2 * kPI * k * 196 * i / fs); }
                h[k] = std::hypot (re, im) / (N / 4);
            }
            std::printf ("drive %.1f clean %d: out %.2f Vpk  H2 %4.0f%%  H3 %4.0f%%  avgIt %.2f max %d  cpu@96k %.1f%%\n",
                         dr * 10, (int) clean, pk, 100 * h[2] / h[1], 100 * h[3] / h[1], (double) it / N, mx, 100 * sec);
        }
}
