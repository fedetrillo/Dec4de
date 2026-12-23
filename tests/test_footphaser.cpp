// FootPhaser measured: its audio path against the whole circuit solved at once, the sweep, notches, distortion, moves, cost
#include "../Source/dsp/FootPhaser.h"
#include "../Source/dsp/CircuitStage.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static FootPhaser at (FootPhaser::Params p) { FootPhaser a; a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.3 * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
struct Whole      // as drawn, with resistors for the FETs; the 4.3 V is its zero
{
    CircuitStage k; int out;
    Whole (double cell, double mixR = 33e3, double mixC = 100e-9)
    {
        k.setInput ("in", 1.0); k.addResistor ("in", "a", 220e3); k.addCapacitor ("a", "p0", 50e-9); k.addResistor ("p0", "0", 220e3);
        k.addResistor ("m0", "0", 470e3); k.addResistor ("m0", "o0", 100e3); k.addOpAmp ("p0", "m0", "o0", 1e5, 4.0, 50.0);
        for (int i = 1; i < 5; ++i)
        {
            const auto z = std::to_string (i), w = "o" + std::to_string (i - 1); const std::string back = i == 4 ? "f" : "o" + z;
            k.addResistor (w, "m" + z, 100e3); k.addResistor ("m" + z, back, 100e3); k.addCapacitor (w, "p" + z, 50e-9); k.addResistor ("p" + z, "0", 100e3); k.addResistor ("p" + z, "0", cell);
            k.addOpAmp ("p" + z, "m" + z, "o" + z, 1e5, 4.0, 50.0);
        }
        k.addResistor ("o4", "f", 2.2e3); k.addResistor ("f", "0", 1e3); k.addCapacitor ("o4", "c", mixC); k.addResistor ("c", "out", mixR); k.addResistor ("out", "0", 100e3); k.addResistor ("out", "0", 47e3); k.addResistor ("in", "out", 22e3);
        k.finalise (fs); out = k.node ("out");
    }
};
int main()
{
    double worst = 0;
    for (double cell : { 1.5e3, 5e3, 30e3 })
    {
        printf ("FETs %4.1fk, dB (whole) [2003 drawing]:", cell / 1000);
        for (double f : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. })
        {
            auto a = at ({}); a.hold (cell); Whole w (cell), n (cell, 22e3, 1e-6); const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.02), q = tone ([&] (double x) { return w.k.process (x, w.out); }, f, 0.02), r = tone ([&] (double x) { return n.k.process (x, n.out); }, f, 0.02);
            printf (" %.1f(%.1f)[%.1f]", 20 * std::log10 (std::abs (p)), 20 * std::log10 (std::abs (q)), 20 * std::log10 (std::abs (r))); worst = std::max (worst, std::abs (p - q));
        }
        printf ("\n");
    }
    printf ("furthest apart: %.2f %% of the input\n", 100 * worst);
    for (double r : { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 }) for (double b : { 0.0, 0.5, 1.0 }) if (b == 0.5 || r == 0.4)
    {
        auto a = at ({ r, b }); double lo = 1e9, hi = 0, s0 = 1, s1 = 0; int ups = 0, first = 0, last = 0; double was = a.swing(); const int n = (int) (20 * fs);
        for (int i = 0; i < n; ++i) { a.process (0); const double s = a.swing(); if (i > fs) { lo = std::min (lo, a.ohms()); hi = std::max (hi, a.ohms()); s0 = std::min (s0, s); s1 = std::max (s1, s); if (was < 0.5 && s >= 0.5) { if (! ups++) first = i; last = i; } } was = s; }
        const auto hz = [] (double o) { return 1 / (2 * M_PI * o * 50e-9); }; printf ("rate %.1f bias %.1f: %.2f Hz, FETs %.1fk to %.1fk, notches %.0f/%.0f to %.0f/%.0f Hz, light %.2f to %.2f\n", r, b, ups > 1 ? (ups - 1) * fs / (last - first) : 0, lo / 1e3, hi / 1e3, 0.414 * hz (hi), 2.414 * hz (hi), 0.414 * hz (lo), 2.414 * hz (lo), s0, s1);
    }
    for (double x : { 0.05, 0.2, 0.5, 1.0, 2.0 }) { double t; auto a = at ({ 0.0, 0.5 }); const auto p = tone ([&] (double s) { return a.process (s); }, 330, x, &t); printf ("%.2f V in: gain %.2f thd %.2f\n", x, std::abs (p), t); }
    {   double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0) }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.5 }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
