#include "../Source/dsp/HoneyPreamp.h"
#include "../Source/dsp/Filters.h"
#include <cstdio>
#include <chrono>
using namespace decade;
int main()
{
    const double fs = 96000;
    const double F[] = { 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
    std::printf ("small-signal gain to TDA input (dB)\n%-22s", ""); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    auto row = [&] (const char* nm, HoneyPreamp::Params p)
    {
        std::printf ("%-22s", nm);
        for (double f : F)
        {
            HoneyPreamp h; h.setParams (p); h.prepare (fs);
            int n = (int) (fs * 0.4); double s = 0, ss = 0;
            for (int i = 0; i < n; ++i) { double x = 1e-4 * std::sin (2 * kPi * f * i / fs); double y = h.process (x); if (i > n / 2) { s += y * y; ss += x * x; } }
            std::printf (" %6.1f", 10 * std::log10 (s / ss));
        }
        std::printf ("\n");
    };
    row ("od0 tone.5 vol.5", { 0.0, 0.5, 0.5 });
    row ("od1 tone.5 vol.5", { 1.0, 0.5, 0.5 });
    row ("od.3 tone0", { 0.3, 0.0, 0.5 });
    row ("od.3 tone1", { 0.3, 1.0, 0.5 });
    row ("od.3 tone.5 vol1", { 0.3, 0.5, 1.0 });
    // large signal through the TDA: harmonics and convergence
    for (double od : { 0.0, 0.3, 1.0 })
    {
        HoneyPreamp h; h.setParams ({ od, 0.5, 0.5 }); h.prepare (fs); Tda7052 pa; pa.prepare (fs); pa.setBattery (1.0);
        int N = (int) fs; std::vector<double> y (N); long it = 0; int mx = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { double x = 0.15 * std::sin (2 * kPi * 196 * i / fs); y[i] = pa.process (h.process (x)); it += h.stage().lastIterations(); mx = std::max (mx, h.stage().lastIterations()); }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        double hh[6] = {}; for (int k = 1; k <= 5; ++k) { double re = 0, im = 0; for (int i = N / 2; i < N; ++i) { re += y[i] * std::cos (2 * kPi * k * 196 * i / fs); im += y[i] * std::sin (2 * kPi * k * 196 * i / fs); } hh[k] = std::hypot (re, im) / (N / 4); }
        std::printf ("od %.1f: speaker %.2f Vpk(fund)  H2 %4.0f%%  H3 %4.0f%%  avgIt %.2f max %d cpu@96k %.1f%%\n", od, hh[1], 100 * hh[2] / hh[1], 100 * hh[3] / hh[1], (double) it / N, mx, 100 * sec);
    }
}
