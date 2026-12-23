// TidePhaser measured: its audio path against the whole circuit solved at once, the sweep, notches, distortion, moves, cost
#include "../Source/dsp/TidePhaser.h"
#include "../Source/dsp/CircuitStage.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static TidePhaser at (TidePhaser::Params p) { TidePhaser a; a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.3 * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
struct Whole      // as drawn, with resistors for the TX-429D; the zener is its zero
{
    CircuitStage k; int out;
    Whole (double cell)
    {
        k.setInput ("in", 1.0); k.addCapacitor ("in", "a", 10e-9); k.addResistor ("a", "p0", 10e3); k.addResistor ("p0", "0", 1e6); k.addOpAmp ("p0", "o0", "o0", 1e5, 4.0, 50.0);
        for (int i = 1; i < 5; ++i)
        {
            const auto z = std::to_string (i), w = "o" + std::to_string (i - 1);
            k.addResistor (w, "m" + z, 10e3); k.addResistor ("m" + z, "o" + z, 10e3); k.addCapacitor (w, "p" + z, 10e-9); k.addResistor ("p" + z, "0", 110e3); k.addResistor ("p" + z, "0", cell);
            k.addOpAmp ("p" + z, "m" + z, "o" + z, 1e5, 4.0, 50.0);
        }
        k.addResistor ("o4", "m2", 33e3); k.addResistor ("o0", "s", 15e3); k.addResistor ("o4", "s", 15e3); k.addResistor ("s", "o", 10e3); k.addResistor ("t", "0", 10e3); k.addOpAmp ("t", "s", "o", 1e5, 4.0, 50.0);
        k.addCapacitor ("o", "c", 10e-6); k.addResistor ("c", "0", 10e3); k.addResistor ("c", "out", 470); k.addResistor ("out", "0", 1e6); k.finalise (fs); out = k.node ("out");
    }
};
int main()
{
    double worst = 0;
    for (double cell : { 3e3, 11e3, 60e3 })
    {
        printf ("cells %4.0fk, dB (whole):", cell / 1000);
        for (double f : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. })
        {
            auto a = at ({}); a.hold (cell); Whole w (cell); const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.02), q = tone ([&] (double x) { return w.k.process (x, w.out); }, f, 0.02);
            printf (" %.1f(%.1f)", 20 * std::log10 (std::abs (p)), 20 * std::log10 (std::abs (q))); worst = std::max (worst, std::abs (p - q));
        }
        printf ("\n");
        auto low = [&] (double f0, double f1) { double best = 1e9, bf = 0, top = 0, tf = 0; for (double f = f0; f < f1; f *= 1.02) { auto a = at ({}); a.hold (cell); const double m = std::abs (tone ([&] (double x) { return a.process (x); }, f, 0.02)); if (m < best) { best = m; bf = f; } if (m > top) { top = m; tf = f; } } printf ("   deepest %.0f dB at %.0f Hz, loudest %.1f dB at %.0f Hz\n", 20 * std::log10 (best), bf, 20 * std::log10 (top), tf); };
        const double fc = (1 / cell + 1 / 110e3) / (2 * M_PI * 10e-9); low (fc * 0.15, fc); low (fc, std::min (fc * 7, 20000.0));
    }
    printf ("furthest apart: %.2f %% of the input\n", 100 * worst);
    for (double s : { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 }) for (double d : { 0.0, 0.5, 1.0 }) for (double t : { 0.0, 0.5, 1.0 }) if ((d == 1.0 && t == 0.5) || (s == 0.4 && (t == 0.5 || d == 1.0)))
    {
        auto a = at ({ d, s, t }); double lo = 1e9, hi = 0, s0 = 1, s1 = 0; int ups = 0, first = 0, last = 0; const int n = (int) (40 * fs); double mean = 0; std::vector<float> r ((size_t) n);
        for (int i = 0; i < n; ++i) { a.process (0); r[(size_t) i] = (float) a.opened(); if (i > 8 * fs) { lo = std::min (lo, a.ohms()); hi = std::max (hi, a.ohms()); s0 = std::min (s0, a.opened()); s1 = std::max (s1, a.opened()); } } mean = 0.5 * (s0 + s1);
        for (int i = (int) (8 * fs) + 1; i < n; ++i) if (r[(size_t) i - 1] < mean && r[(size_t) i] >= mean) { if (! ups++) first = i; last = i; }
        const auto hz = [] (double o) { return 1 / (2 * M_PI * o * 10e-9); }; printf ("intensity %.1f speed %.1f trim %.1f: %.2f Hz, cells %.1fk to %.1fk, centre %.0f to %.0f Hz, light %.2f to %.2f\n", d, s, t, ups > 1 ? (ups - 1) * fs / (last - first) : 0, lo / 1e3, hi / 1e3, hz (hi), hz (lo), s0, s1);
    }
    for (double x : { 0.05, 0.2, 0.5, 1.0, 2.0, 4.0 }) { double t; auto a = at ({ 0.0, 0.0, 0.5 }); const auto p = tone ([&] (double s) { return a.process (s); }, 330, x, &t); printf ("%.2f V in: gain %.2f thd %.2f\n", x, std::abs (p), t); }
    {   double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 5000.0), 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0) }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    {   double pk = 0; auto q = at ({ 1, 1, 0.5 }); unsigned r = 1; for (int i = 0; i < 10 * (int) fs; ++i) { r = r * 1664525u + 1013904223u; pk = std::max (pk, std::abs (q.process (i < 5 * fs ? (double) r / 2147483648.0 * 6 - 6 : 0))); if (i == (int) (5.2 * fs)) pk = 0; } printf ("after 6 V of noise it rests at %.6f V\n", pk); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.7, 0.5 + 0.4 * std::sin (i / 9000.0), 0.5 }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
