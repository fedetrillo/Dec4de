// SixPhaser measured: its audio path against the whole circuit solved at once, the speeds and their glide, notches, distortion, moves, cost
#include "../Source/dsp/SixPhaser.h"
#include "../Source/dsp/CircuitStage.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static SixPhaser at (SixPhaser::Params p) { SixPhaser a; a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.3 * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
struct Whole      // as drawn, with resistors for the FETs; the follower is an ideal one
{
    CircuitStage k; int out;
    explicit Whole (double cell)
    {
        k.setInput ("in", 1.0); k.addCapacitor ("in", "a", 0.33e-6); k.addResistor ("a", "0", 33e3); k.addOpAmp ("a", "o0", "o0", 1e5, 14.0, 50.0);
        for (int i = 1; i < 7; ++i)
        {
            const auto z = std::to_string (i), w = "o" + std::to_string (i - 1);
            k.addResistor (w, "m" + z, 100e3); k.addResistor ("m" + z, "o" + z, 100e3); k.addCapacitor (w, "p" + z, 10e-9); k.addResistor ("p" + z, "0", 100e3); k.addResistor ("p" + z, "0", cell);
            k.addOpAmp ("p" + z, "m" + z, "o" + z, 1e5, 13.5, 50.0);
        }
        k.addResistor ("o0", "s", 4.7e3); k.addResistor ("o6", "s", 4.7e3); k.addResistor ("s", "out", 500); k.addResistor ("out", "0", 10e3);
        k.finalise (fs); out = k.node ("out");
    }
};
int main()
{
    double worst = 0;
    for (double cell : { 3e3, 10e3, 50e3 })
    {
        printf ("FETs %4.1fk, dB (whole):", cell / 1000);
        for (double f : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. })
        {
            auto a = at ({}); a.hold (cell); Whole w (cell); const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.02), q = tone ([&] (double x) { return w.k.process (x, w.out); }, f, 0.02);
            printf (" %.1f(%.1f)", 20 * std::log10 (std::abs (p)), 20 * std::log10 (std::abs (q))); worst = std::max (worst, std::abs (p - q));
        }
        printf ("\n");
    }
    printf ("furthest apart: %.2f %% of the input\n", 100 * worst);
    struct Row { const char* n; SixPhaser::Params p; };
    for (const Row& r : { Row { "slow", {} }, { "medium", { 0, 0.5, 0.5, true } }, { "fast", { 0, 0.5, 0.5, false, true } }, { "both", { 0, 0.5, 0.5, true, true } }, { "speed 2.5", { 0.25 } }, { "speed 5", { 0.5 } }, { "speed 7.5", { 0.75 } }, { "speed 10", { 1.0 } }, { "depth 0", { 0, 0 } }, { "depth 10", { 0, 1.0 } }, { "bias 0", { 0, 0.5, 0 } }, { "bias 10", { 0, 0.5, 1.0 } } })
    {
        auto a = at (r.p); double lo = 1e9, hi = 0; int n = (int) (20 * fs), rests = 0, ups = 0, first = 0, last = 0; double was = 0, mean = 0;
        for (int i = 0; i < n; ++i) { a.process (0); const double c = a.corner(); if (i > 4 * fs) { lo = std::min (lo, c); hi = std::max (hi, c); if (c < 160) ++rests; } if (i == n - 1) mean = std::sqrt (lo * hi); }
        for (int i = 0; i < n; ++i) { a.process (0); const double c = a.corner(); if (was < mean && c >= mean) { if (! ups++) first = i; last = i; } was = c; }
        printf ("%-10s %.2f V, %.2f Hz (%.2f), middle notch %.0f to %.0f Hz, at rest %.0f %%\n", r.n, a.volts(), SixPhaser::hz (a.volts()), ups > 1 ? (ups - 1) * fs / (last - first) : 0.0, lo, hi, 100.0 * rests / (16 * fs));
    }
    {   auto a = at ({}); SixPhaser::Params p; const double slow = a.volts(); p.fast = true; double t[2] {}; a.set (p); const double fast = at (p).volts();
        for (int i = 0; ! t[0]; ++i) { a.process (0); if (a.volts() > slow + 0.9 * (fast - slow)) t[0] = i / fs; } p.fast = false; for (int i = 0; i < 8 * fs; ++i) a.process (0); a.set (p); for (int i = 0; ! t[1]; ++i) { a.process (0); if (a.volts() < slow + 0.1 * (fast - slow)) t[1] = i / fs; }
        printf ("nine tenths of the way: slow to fast %.1f s, fast to slow %.1f s\n", t[0], t[1]); }
    for (double x : { 0.05, 0.2, 0.5, 1.0, 2.0 }) { double t; auto a = at ({ 0.0, 0.0, 0.5 }); const auto p = tone ([&] (double s) { return a.process (s); }, 330, x, &t); printf ("%.2f V in: gain %.2f thd %.2f\n", x, std::abs (p), t); }
    {   double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0), 0.5 + 0.5 * std::sin (i / 5000.0), i % 20000 < 9000, i % 30000 < 9000 }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0) }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
