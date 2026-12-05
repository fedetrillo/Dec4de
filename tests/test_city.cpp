#include "../Source/dsp/CityAmp.h"
#include <cstdio>
#include <chrono>
using namespace decade;
int main()
{
    const double fs = 96000;
    CityPreamp pre; pre.prepare (fs);
    std::printf ("stage gains: V1 %.1f  V2 %.1f  V3 %.1f  V4 %.1f\n", pre.stageGain (0), pre.stageGain (1), pre.stageGain (2), pre.stageGain (3));
    auto run = [&] (const char* nm, CityPreamp::Params p, double amp, double f0 = 110.0)
    {
        CityPreamp pr; pr.setParams (p); pr.prepare (fs);
        CityPowerAmp pa; pa.prepare (fs); pa.setPresence (p.presence); pa.setSag (0.3);
        const int N = (int) fs; std::vector<double> y (N), d (N);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { const double x = amp * std::sin (2 * 3.14159265 * f0 * i / fs); d[i] = pr.process (x); y[i] = pa.process (d[i]); }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        double h[6] = {}, pk = 0, dpk = 0;
        for (int k = 1; k <= 5; ++k) { double re = 0, im = 0; for (int i = N / 2; i < N; ++i) { re += y[i] * std::cos (2 * 3.14159265 * k * f0 * i / fs); im += y[i] * std::sin (2 * 3.14159265 * k * f0 * i / fs); } h[k] = std::hypot (re, im) / (N / 4); }
        for (int i = N / 2; i < N; ++i) { pk = std::max (pk, std::abs (y[i])); dpk = std::max (dpk, std::abs (d[i])); }
        double thd = std::sqrt (h[2]*h[2] + h[3]*h[3] + h[4]*h[4] + h[5]*h[5]) / h[1];
        std::printf ("%-28s in %.2fV  driver %6.1fVpk  spk %5.1fVpk  THD %5.1f%%  H2 %4.1f%% H3 %4.1f%%  cpu %.1f%%  finite %d\n",
                     nm, amp, dpk, pk, 100 * thd, 100 * h[2] / h[1], 100 * h[3] / h[1], 100 * sec, std::isfinite (pk) ? 1 : 0);
    };
    CityPreamp::Params fede; // defaults are the owner's settings, bridged
    run ("Fede bridged soft", fede, 0.05);
    run ("Fede bridged", fede, 0.25);
    run ("Fede bridged hard", fede, 0.6);
    CityPreamp::Params n = fede; n.useBrilliant = false; n.middle = n.bass = n.treble = 0.5;
    for (double v : { 0.2, 0.35, 0.5, 0.7, 1.0 }) { n.normal = v; char b[64]; std::snprintf (b, 64, "Normal %.0f flat", v * 10); run (b, n, 0.25); }
    CityPreamp::Params b = fede; b.useNormal = false; b.brilliant = 0.6;
    run ("Brilliant 6", b, 0.25);
    // small-signal response of the whole amp (presence 0 / 1)
    for (double pr : { 0.0, 1.0 })
    {
        std::printf ("response presence %.0f:", pr);
        for (double f : { 40.0, 100.0, 300.0, 1000.0, 3000.0, 6000.0, 10000.0 })
        {
            CityPreamp::Params q = n; q.normal = 0.3; q.presence = pr;
            CityPreamp p2; p2.setParams (q); p2.prepare (fs); CityPowerAmp pa; pa.prepare (fs); pa.setPresence (pr);
            double s = 0; const int N = (int) (fs * 0.3);
            for (int i = 0; i < N; ++i) { double y = pa.process (p2.process (0.01 * std::sin (2 * 3.14159265 * f * i / fs))); if (i > N / 2) s += y * y; }
            std::printf (" %5.0f:%5.1f", f, 10 * std::log10 (s / (N / 2) * 2) );
        }
        std::printf ("\n");
    }
}
