// Small-signal check of the circuit model against tests/ac_reference.py
// (independent complex-AC solve of the raw LiveSPICE netlist).
// Build: g++ -O2 -std=c++17 test_preamp.cpp -o test_preamp && ./test_preamp
#include "../Source/dsp/DecadePreamp.h"
#include <cstdio>
using namespace decade;
static double gainAt (double f, DecadePreamp::Params p, double fs = 192000)
{
    DecadePreamp d; d.prepare (fs); d.setParams (p);
    int n = (int) fs; double s = 0, ss = 0;
    for (int i = 0; i < n; ++i)
    {
        double x = 1e-4 * std::sin (2 * kPi * f * i / fs), y = d.process (x);
        if (i > n / 2) { s += y * y; ss += x * x; }
    }
    return 10 * std::log10 (s / ss);
}
int main()
{
    struct C { const char* n; DecadePreamp::Params p; } cs[] = {
        { "default NOR", { 0.5, 0.5, 0.5, 0.5, 0.5, false } }, { "default SAT", { 0.5, 0.5, 0.5, 0.5, 0.5, true } },
        { "pre=1 NOR", { 1, 0.5, 0.5, 0.5, 0.5, false } },     { "pre=0.2 NOR", { 0.2, 0.5, 0.5, 0.5, 0.5, false } },
        { "low=1", { 0.5, 1, 0.5, 0.5, 0.5, false } },          { "mid=0", { 0.5, 0.5, 0, 0.5, 0.5, false } },
        { "high=1", { 0.5, 0.5, 0.5, 1, 0.5, false } },         { "post=1", { 0.5, 0.5, 0.5, 0.5, 1, false } } };
    for (auto& c : cs)
    {
        std::printf ("%-12s", c.n);
        for (double f : { 100.0, 400.0, 1000.0, 3000.0 }) std::printf (" %8.2f", gainAt (f, c.p));
        std::printf ("\n");
    }
}
