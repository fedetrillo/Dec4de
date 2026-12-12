// RIFF'S HUG circuit checks: gain / harmonics / CPU vs SUSTAIN, small-signal tone response.
//   g++ -O2 -std=c++17 tests/test_riffshug.cpp -o /tmp/rh/test && /tmp/rh/test
#include "../Source/dsp/RiffsHug.h"
#include <cstdio>
#include <chrono>
#include <vector>
using namespace decade;
static constexpr double kPi = 3.14159265358979323846;
int main()
{
    for (double fs : { 96000.0, 192000.0 })
    for (double sus : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        RiffsHug m; m.setParams ({ 1.0, sus, 0.5, true }); m.prepare (fs);
        int N = (int) fs * 2, mx = 0; long it = 0; double pk = 0, p3 = 0, e = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i)
        {
            const double env = std::exp (-(double) (i % (int) fs) / (0.5 * fs));
            const double x = 0.15 * env * std::sin (2 * kPi * 196 * i / fs);
            const double y = m.process (x); it += m.stage().lastIterations(); mx = std::max (mx, m.stage().lastIterations());
            if (i > N / 2) { pk = std::max (pk, std::abs (y)); e += y * y; p3 = std::max (p3, std::abs (m.ic2())); }
        }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("fs %.0f sustain %.2f: out pk %.3f V rms %.3f  ic2 pk %.2f  avgIt %.2f max %d  cpu %.1f%%\n", fs, sus, pk, std::sqrt (e / (N / 2)), p3, (double) it / N, mx, 100 * sec / 2);
    }
    // small-signal response (tiny input, sustain 0) per tone setting
    for (int mode = 0; mode < 4; ++mode)
    {
        std::printf ("%s:", mode == 3 ? "tone OFF" : mode == 0 ? "tone 0" : mode == 1 ? "tone 5" : "tone 10");
        for (double f : { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0 })
        {
            RiffsHug m; m.setParams ({ 1.0, 0.0, mode == 0 ? 0.0 : mode == 1 ? 0.5 : 1.0, mode != 3 }); const double fs = 96000; m.prepare (fs);
            double a = 1e-5, e = 0; int N = (int) fs / 2;
            for (int i = 0; i < N; ++i) { double y = m.process (a * std::sin (2 * kPi * f * i / fs)); if (i > N / 2) e += y * y; }
            std::printf (" %5.0f:%+5.1f", f, 20 * std::log10 (std::sqrt (2 * e / (N / 2)) / a));
        }
        std::printf ("\n");
    }
}
