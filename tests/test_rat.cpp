#include "../Source/dsp/Rat.h"
#include <cstdio>
#include <chrono>
#include <vector>
using namespace decade;
int main()
{
    const double fs = 96000;
    for (double d : { 0.0, 0.3, 0.6, 1.0 })
    {
        Rat r; r.setParams ({ d, 0.3, 1.0 }); r.prepare (fs);
        // small-signal gain at 1 kHz and large-signal behaviour at 196 Hz
        double s = 0; int N = (int) (fs * 0.3);
        for (int i = 0; i < N; ++i) { double y = r.process (1e-4 * std::sin (2 * 3.14159265 * 1000 * i / fs)); if (i > N / 2) s += y * y; }
        Rat r2; r2.setParams ({ d, 0.3, 1.0 }); r2.prepare (fs);
        N = (int) fs; std::vector<double> y (N); long it = 0; int mx = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { y[i] = r2.process (0.2 * std::sin (2 * 3.14159265 * 196 * i / fs)); it += r2.stage().lastIterations(); mx = std::max (mx, r2.stage().lastIterations()); }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        double pk = 0; for (int i = N / 2; i < N; ++i) pk = std::max (pk, std::abs (y[i]));
        std::printf ("dist %.1f: gain@1k %6.1f dB   0.2V@196Hz -> %.2f Vpk   avgIt %.2f max %d   cpu %.1f%%\n",
                     d, 10 * std::log10 (s / (N * 0.15 / 2) / (1e-8 / 2)), pk, (double) it / N, mx, 100 * sec);
    }
    // filter sweep (response at 0.01 V, distortion 0)
    for (double f : { 0.0, 0.5, 1.0 })
    {
        std::printf ("filter %.1f:", f);
        for (double hz : { 100.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
        {
            Rat r; r.setParams ({ 0.0, f, 1.0 }); r.prepare (fs);
            double s = 0; int N = (int) (fs * 0.2);
            for (int i = 0; i < N; ++i) { double y = r.process (0.01 * std::sin (2 * 3.14159265 * hz * i / fs)); if (i > N / 2) s += y * y; }
            std::printf (" %5.0f:%5.1f", hz, 10 * std::log10 (s / (N / 2) * 2 / 1e-4));
        }
        std::printf ("\n");
    }
}
