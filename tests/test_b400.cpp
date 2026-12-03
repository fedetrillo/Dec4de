#include "../Source/dsp/Bass400Preamp.h"
#include "../Source/dsp/Filters.h"
#include <cstdio>
#include <chrono>
using namespace decade;
template <class Ch, class P> double gainAt (double f, const P& p, double amp = 1e-3, double fs = 96000)
{
    Ch d; d.prepare (fs); d.setParams (p);
    int n = (int) (fs * 0.6); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i) { double x = amp * std::sin (2 * kPi * f * i / fs); double y = d.process (x); if (i > n / 2) { s += y * y; ss += x * x; } }
    return 10 * std::log10 (s / ss);
}
const double F[] = { 40, 100, 300, 600, 1200, 2500, 5000, 10000 };
template <class Ch, class P> void row (const char* name, const P& p)
{
    std::printf ("%-28s", name);
    for (double f : F) std::printf (" %6.1f", gainAt<Ch> (f, p));
    std::printf ("\n");
}
int main()
{
    { Bass400Ch1 c; c.prepare (96000);
      std::printf ("CH1 bias: b5=%.2f c5=%.2f e5=%.2f e6=%.2f\n", c.stageGain().nodeVoltage ("b5"), c.stageGain().nodeVoltage ("c5"), c.stageGain().nodeVoltage ("e5"), c.stageGain().nodeVoltage ("e6")); }
    { Bass400Ch2 c; c.prepare (96000);
      std::printf ("CH2 bias: b5=%.2f c5=%.2f e5=%.2f e6=%.2f\n", c.stage().nodeVoltage ("b5"), c.stage().nodeVoltage ("c5"), c.stage().nodeVoltage ("e5"), c.stage().nodeVoltage ("e6")); }
    std::printf ("%-28s", "gain dB @"); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    Bass400Ch1::Params p1;
    row<Bass400Ch1> ("ch1 all 5", p1);
    p1.volume = 1; row<Bass400Ch1> ("ch1 vol 10", p1);
    p1.volume = 0.2; row<Bass400Ch1> ("ch1 vol 2", p1); p1.volume = 0.5;
    p1.slope = 0; row<Bass400Ch1> ("ch1 slope 0", p1);
    p1.slope = 1; row<Bass400Ch1> ("ch1 slope 10", p1); p1.slope = 0.5;
    for (auto& b : p1.band) b = 1.0; row<Bass400Ch1> ("ch1 bands all 10", p1);
    for (auto& b : p1.band) b = 0.0; row<Bass400Ch1> ("ch1 bands all 0", p1);
    for (int k = 0; k < 6; ++k) { for (auto& b : p1.band) b = 0.5; p1.band[(size_t) k] = 1.0; char nm[40]; std::snprintf (nm, 40, "ch1 band %d = 10", k); row<Bass400Ch1> (nm, p1); }
    for (auto& b : p1.band) b = 0.5;
    p1.band[2] = 0.0; row<Bass400Ch1> ("ch1 600 = 0", p1); p1.band[2] = 0.5;
    Bass400Ch2::Params p2;
    row<Bass400Ch2> ("ch2 all 5", p2);
    p2.volume = 1; row<Bass400Ch2> ("ch2 vol 10", p2); p2.volume = 0.5;
    p2.middle = 0; row<Bass400Ch2> ("ch2 mid 0", p2);
    p2.middle = 1; row<Bass400Ch2> ("ch2 mid 10", p2); p2.middle = 0.5;
    p2.bass = 1; row<Bass400Ch2> ("ch2 bass 10", p2);
    p2.bass = 0; row<Bass400Ch2> ("ch2 bass 0", p2); p2.bass = 0.5;
    p2.treble = 1; row<Bass400Ch2> ("ch2 treb 10", p2);
    p2.treble = 0; row<Bass400Ch2> ("ch2 treb 0", p2); p2.treble = 0.5;

    // large signal: peaks, convergence, CPU at 176.4k
    const double fs = 176400;
    for (int ch = 1; ch <= 2; ++ch)
      for (double harm : { 0.0, 1.0 })
        for (double lvl : { 0.1, 0.5, 1.5 })
        {
            if (ch == 2 && harm > 0) continue;
            Bass400Ch1 c1; Bass400Ch2 c2;
            Bass400Ch1::Params q1; q1.volume = 0.8; q1.harmonics = harm; q1.level = 0.8;
            Bass400Ch2::Params q2; q2.volume = 0.8;
            if (ch == 1) { c1.prepare (fs); c1.setParams (q1); } else { c2.prepare (fs); c2.setParams (q2); }
            double pk = 0; int mx = 0; long tot = 0, bad = 0; int N = (int) fs;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; ++i)
            {
                double x = lvl * std::sin (2 * kPi * 55 * i / fs) * std::exp (-(double) (i % 44100) / 30000.0);
                double y = ch == 1 ? c1.process (x) : c2.process (x);
                pk = std::max (pk, std::abs (y));
                int it = ch == 1 ? std::max (c1.stageA().lastIterations(), c1.stageA().lastIterations()) : c2.stage().lastIterations();
                double er = ch == 1 ? std::max (c1.stageA().lastError(), c1.stageA().lastError()) : c2.stage().lastError();
                tot += it; mx = std::max (mx, it); if (it >= 100 && er > 1e-6) ++bad;
            }
            double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("ch%d harm=%.0f in=%.1fV peak=%.2fV avgIt=%.2f max=%d nonconv=%ld cpu=%.0f%%\n", ch, harm, lvl, pk, (double) tot / N, mx, bad, 100 * sec);
        }
}
