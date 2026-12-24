// P1GNO1SE: operating point, small-signal response, drive, battery sag and cost of both versions.
//   c++ -O2 -std=c++17 -I Source tests/test_pignose.cpp -o /tmp/test_pignose && /tmp/test_pignose
#include "../Source/dsp/PignosePreamp.h"
#include <cstdio>
#include <chrono>
using namespace decade;
static const double kPI = 3.14159265358979323846;

static double gainAt (PignoseAmp::Version v, PignoseAmp::Params p, double f, double fs, double amp = 1e-4)
{
    PignoseAmp t; t.setParams (p); t.prepare (fs, v);
    for (int i = 0; i < (int) (fs * 0.05); ++i) t.process (0.0);
    const int n = (int) (fs * 0.3); double s = 0, ss = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = amp * std::sin (2 * kPI * f * i / fs), y = t.process (x) * PignoseAmp::kTapRatio;
        if (i > n / 2) { s += y * y; ss += x * x; }
    }
    return 10 * std::log10 (s / ss + 1e-30);
}

int main()
{
    const double fs = 96000;
    const char* nm[2] { "GE", "SI" };
    for (int v = 0; v < 2; ++v)
    {
        PignoseAmp a; a.prepare (fs, (PignoseAmp::Version) v);
        for (int i = 0; i < 20000; ++i) a.process (0.0);
        std::printf ("%s  vcc %.2f  Q1 c %.2f  Q2 c %.2f  bias %.3f  output stage %.1f mA\n", nm[v],
                     std::abs (a.nodeVoltage ("vcc")), std::abs (a.nodeVoltage ("c1")), std::abs (a.nodeVoltage ("c2")),
                     std::abs (a.nodeVoltage ("ct1")), 1000 * std::abs (a.nodeVoltage ("eo")) / (v ? 2.2 : 1.0));
    }

    const double F[] = { 40, 80, 160, 320, 640, 1280, 2560, 5120, 10240, 20000 };
    std::printf ("\nsmall-signal gain to the speaker, 0.1 mV in (dB)\n%-16s", ""); for (double f : F) std::printf (" %6.0f", f); std::printf ("\n");
    for (int v = 0; v < 2; ++v)
        for (double vol : { 0.25, 0.5, 0.75, 1.0 })
        {
            PignoseAmp::Params p; p.volume = vol;
            std::printf ("%s vol %4.2f     ", nm[v], vol);
            for (double f : F) std::printf (" %6.1f", gainAt ((PignoseAmp::Version) v, p, f, fs));
            std::printf ("\n");
        }

    std::printf ("\nlarge signal (196 Hz, 0.15 V pk guitar), speaker Vpk / THD-ish, cpu at 96 kHz\n");
    for (int v = 0; v < 2; ++v)
        for (double bat : { 1.0, 0.3 })
            for (double vol : { 0.2, 0.4, 0.6, 0.8, 1.0 })
            {
                PignoseAmp::Params p; p.volume = vol; p.battery = bat;
                PignoseAmp t; t.setParams (p); t.prepare (fs, (PignoseAmp::Version) v);
                double pk = 0, vmin = 1e9; const int n = (int) (fs * 0.5);
                double s1 = 0, c1 = 0, tot = 0; int cnt = 0;
                auto t0 = std::chrono::steady_clock::now();
                for (int i = 0; i < n; ++i)
                {
                    const double y = t.process (0.15 * std::sin (2 * kPI * 196 * i / fs)) * PignoseAmp::kTapRatio;
                    if (i > n / 2)
                    {
                        pk = std::max (pk, std::abs (y)); if ((i & 63) == 0) vmin = std::min (vmin, std::abs (t.nodeVoltage ("vcc")));
                        const double ph = 2 * kPI * 196 * i / fs; s1 += y * std::sin (ph); c1 += y * std::cos (ph); tot += y * y; ++cnt;
                    }
                }
                double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                const double fund = 2 * (s1 * s1 + c1 * c1) / ((double) cnt * cnt), rms2 = tot / cnt;
                const double thd = std::sqrt (std::max (0.0, rms2 - fund) / (fund + 1e-30));
                std::printf ("%s bat %.1f vol %.1f: %5.2f Vpk  THD %5.1f %%  vcc min %.2f  cpu %.1f%%\n", nm[v], bat, vol, pk, 100 * thd, vmin, 100 * sec / 0.5);
            }
}
