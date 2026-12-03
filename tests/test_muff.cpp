#include "../Source/dsp/BigMuff.h"
#include "../Source/dsp/Filters.h"
#include <cstdio>
#include <chrono>
using namespace decade;
int main()
{
    const double fs = 96000;
    { BigMuff m; m.prepare (fs); m.process (0);
      std::printf ("bias: vcc=%.2f c2=%.2f b2=%.2f c3=%.2f b3=%.2f\n", m.stage().nodeVoltage ("vcc"), m.stage().nodeVoltage ("c2"), m.stage().nodeVoltage ("b2"), m.stage().nodeVoltage ("c3"), m.stage().nodeVoltage ("b3")); }
    for (double g : { 0.0, 0.5, 0.8, 1.0 }) { BigMuff m; m.setParams ({ 0.6, 0.5, g }); m.prepare (fs); m.process (0);
      std::printf ("gate %.1f: vcc=%.2f c2=%.2f c3=%.2f\n", g, m.stage().nodeVoltage ("vcc"), m.stage().nodeVoltage ("c2"), m.stage().nodeVoltage ("c3")); }
    // level / distortion vs sustain, with a decaying bass-guitar-ish note
    for (double sus : { 0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 })
    {
        BigMuff m; m.setParams ({ sus, 0.5, 0.0 }); m.prepare (fs);
        double ein = 0, eout = 0; int N = (int) fs * 2, mx = 0; long it = 0;
        std::vector<double> y (N);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i)
        {
            const double env = std::exp (-(double) (i % (int) fs) / (0.5 * fs));
            const double x = 0.15 * env * std::sin (2 * kPi * 110 * i / fs);
            y[i] = m.process (x); it += m.stage().lastIterations(); mx = std::max (mx, m.stage().lastIterations());
            if (i > N / 2) { ein += x * x; eout += y[i] * y[i]; }
        }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        // THD of the steady part at the start of the second note
        double h[6] = {}; int s0 = (int) fs + 2000, n = 9600;
        for (int k = 1; k <= 5; ++k) { double re = 0, im = 0; for (int i = s0; i < s0 + n; ++i) { re += y[i] * std::cos (2 * kPi * k * 110 * i / fs); im += y[i] * std::sin (2 * kPi * k * 110 * i / fs); } h[k] = std::hypot (re, im); }
        std::printf ("sustain %.2f: out/in %+5.1f dB  H3/H1 %5.1f%%  H5/H1 %5.1f%%  avgIt %.2f max %d  cpu@96k %.1f%%\n", sus,
                     10 * std::log10 (eout / ein), 100 * h[3] / h[1], 100 * h[5] / h[1], (double) it / N, mx, 100 * sec / 2);
    }
}
