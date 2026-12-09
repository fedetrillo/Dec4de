// Quick checks of MastersPreamp: idle point, gain staging, frequency response, levels.
#include "../Source/dsp/MastersPreamp.h"
#include <cstdio>
using namespace decade;
static const char* names[] = { "crunch", "cream", "metal", "bass" };
int main()
{
    const double fs = 96000.0;
    for (int m = 0; m < 4; ++m)
    {
        MastersPreamp p; MastersPreamp::Params q; q.model = m;
        p.setParams (q); p.prepare (fs);
        // settle
        for (int i = 0; i < (int) (fs * 2); ++i) p.process (0.0);
        printf ("%s idle %.1f mA\n", names[m], p.idle() * 1e3);
        for (double amp : { 0.01, 0.05, 0.2, 1.0 })
            for (double gain : { 0.2, 0.5, 1.0 })
            {
                q.gain = gain; p.setParams (q);
                double pk = 0, rms = 0, mean = 0; int n = (int) (fs * 0.5);
                for (int i = 0; i < n; ++i)
                {
                    const double y = p.process (amp * std::sin (2 * M_PI * 440.0 * i / fs));
                    if (i > n / 2) { pk = std::max (pk, std::abs (y)); rms += y * y; mean += y; }
                }
                rms = std::sqrt (rms / (n / 2)); mean /= (n / 2);
                printf ("  in %.2f V gain %.1f -> pk %7.3f rms %7.3f crest %.2f dc %.3f\n", amp, gain, pk, rms, pk / std::max (rms, 1e-12), mean);
            }
        // small signal response at gain 0.5
        q.gain = 0.5; p.setParams (q);
        printf ("  resp:");
        for (double f : { 60.0, 120.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
        {
            double rms = 0; int n = (int) (fs * 0.3);
            for (int i = 0; i < n; ++i) { const double y = p.process (0.002 * std::sin (2 * M_PI * f * i / fs)); if (i > n / 2) rms += y * y; }
            printf (" %g:%.1f", f, 20 * std::log10 (std::sqrt (rms / (n / 2)) + 1e-12));
        }
        printf ("\n");
    }
}
