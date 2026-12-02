// C3NTURY preamp checks: small-signal response vs. saturation, clipping, convergence, CPU
#include "../Source/dsp/CenturyPreamp.h"
#include "../Source/dsp/Filters.h"
#include <cstdio>
#include <chrono>
using namespace decade;
static double gainAt (double f, CenturyPreamp::Params p, double fs = 192000)
{
    CenturyPreamp d; d.prepare (fs); d.setParams (p);
    int n = (int) (fs * 1.0); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i) { double x = 1e-4 * std::sin (2 * kPi * f * i / fs); double y = d.process (x); if (i > n / 2) { s += y * y; ss += x * x; } }
    return 10 * std::log10 (s / ss);
}
int main()
{
    std::printf ("small-signal gain (dB) at 50, 200, 700, 1300, 2000, 5000 Hz\n");
    for (double pre : { 0.0, 0.5, 1.0 })
        for (double sat : { 0.0, 0.5, 1.0 })
        {
            std::printf ("pre=%.1f sat=%.1f :", pre, sat);
            for (double f : { 50.0, 200.0, 700.0, 1300.0, 2000.0, 5000.0 }) std::printf (" %6.1f", gainAt (f, { pre, sat }));
            std::printf ("\n");
        }
    const double fs = 176400;
    for (double sat : { 0.0, 0.5, 1.0 })
        for (double lvl : { 0.1, 0.5, 1.5 })
        {
            CenturyPreamp d; d.prepare (fs); d.setParams ({ 0.7, sat });
            double pk = 0; int bad = 0, mx = 0; long tot = 0; int N = (int) fs * 2;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; ++i)
            {
                double env = std::exp (-(double) (i % (int) (fs * 0.5)) / (fs * 0.2));
                double y = d.process (lvl * env * std::sin (2 * kPi * 55 * i / fs) + 0.3 * lvl * env * std::sin (2 * kPi * 440 * i / fs));
                pk = std::max (pk, std::abs (y));
                int it = d.stage().lastIterations(); tot += it; mx = std::max (mx, it);
                if (it >= 100 && d.stage().lastError() > 1e-6) ++bad;
            }
            double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("sat=%.1f in=%.1fV  peak=%.3fV avgIt=%.2f max=%d nonconv=%d cpu=%.1f%%\n", sat, lvl, pk, (double) tot / N, mx, bad, 100 * sec / 2);
        }
}
