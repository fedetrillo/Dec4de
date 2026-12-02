// Fuzz sanity: DC bias, convergence, CPU, level vs. settings.
#include "../Source/dsp/Fuzz.h"
#include <cstdio>
#include <chrono>
using namespace decade;
int main()
{
    const double fs = 176400;
    Fuzz f; f.prepare (fs);
    auto& st = f.stage();
    std::printf ("bias: c1=%.2f V  c2=%.2f V  e2=%.3f V  b1=%.3f V  vs=%.2f V\n",
        st.nodeVoltage ("c1"), st.nodeVoltage ("c2"), st.nodeVoltage ("e2"), st.nodeVoltage ("b1"), st.nodeVoltage ("vs"));
    struct C { const char* n; Fuzz::Params p; double lvl; } cs[] = {
        { "default 0.3V", { 0.8, 0.3, 0.7 }, 0.3 }, { "drive 0", { 0.0, 0.3, 0.7 }, 0.3 },
        { "gate max", { 0.8, 1.0, 0.7 }, 0.3 },     { "starved", { 0.8, 0.3, 0.0 }, 0.3 },
        { "quiet in", { 0.8, 0.3, 0.7 }, 0.02 },    { "hot 1V", { 1.0, 0.0, 1.0 }, 1.0 } };
    for (auto& k : cs)
    {
        Fuzz z; z.prepare (fs); z.setParams (k.p);
        double pk = 0, rms = 0; int maxIt = 0, bad = 0; long tot = 0;
        int N = (int) (fs * 1.5);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i)
        {
            double env = std::exp (-(double) (i % (int) (fs * 0.75)) / (fs * 0.25));
            double x = k.lvl * env * std::sin (2 * 3.14159265 * 110 * i / fs);
            double y = z.process (x);
            if (i > N / 3) { pk = std::max (pk, std::abs (y)); rms += y * y; }
            int it = z.stage().lastIterations(); tot += it; maxIt = std::max (maxIt, it);
            if (it >= 50 && z.stage().lastError() > 1e-6) ++bad;
        }
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("%-14s peak=%.3f V rms=%.4f avgIt=%.2f maxIt=%d nonconv=%d cpu=%.1f%%\n", k.n, pk,
                     std::sqrt (rms / (N * 2.0 / 3)), (double) tot / N, maxIt, bad, 100 * sec / 1.5);
    }
}
