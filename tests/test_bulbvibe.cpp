// BulbVibe measured: rest voltages, its four phase stages against the ten transistors solved whole, the bulb and the cells, moves, cost
#define CIRCUITSTAGE_PORTS 24
#include "../Source/dsp/BulbVibe.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
static BulbVibe at (BulbVibe::Params p) { BulbVibe a; a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.4 * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
struct Whole      // all of the signal path, as drawn
{
    CircuitStage k; int out;
    Whole (double cell, bool vibrato)
    {
        const double Is = 1e-14, F = 250, R = 4; const char* v = "v"; const auto npn = [&] (std::string b, std::string c, std::string e) { k.addNPN (b, c, e, Is, F, R); };
        k.addRail (v, 15.0); k.setInput ("in", 32e3); k.addResistor ("in", "0", 47e3); k.addCapacitor ("in", "b1", 1e-6); k.addResistor ("b1", "n", 1.2e6); k.addCapacitor ("n", "0", 1e-6); k.addResistor ("n", "0", 6.8e3);
        k.addResistor (v, "vd", 100e3); k.addCapacitor ("vd", "0", 1e-6); k.addResistor ("vd", "c1", 1.2e6); npn ("b1", "c1", "j"); npn ("c1", "c2", "n"); k.addResistor (v, "c2", 47e3); k.addCapacitor ("c2", "0", 330e-12); npn ("c2", "C0", "E0");
        k.addResistor (v, "C0", 4.7e3); k.addResistor ("E0", "j", 3.3e3); k.addResistor ("j", "0", 1.2e3); k.addCapacitor ("E0", "dry", 1e-6); k.addResistor ("dry", "bus", 100e3);
        const double cap[4] { 15e-9, 220e-9, 470e-12, 4.7e-9 };
        for (int i = 0; i < 4; ++i)
        {
            const auto a = std::to_string (i), z = std::to_string (i + 1); const bool last = i == 3;
            k.addCapacitor ("C" + a, "B" + z, cap[i]); k.addCapacitor ("E" + a, "L" + a, 1e-6); k.addResistor ("L" + a, "B" + z, cell + 4.7e3);
            k.addResistor (v, "N" + z, last ? 68e3 : 100e3); k.addResistor ("N" + z, "0", 47e3); k.addResistor ("N" + z, "B" + z, 100e3); k.addCapacitor ("N" + z, "E" + z, 1e-6);
            if (last) { npn ("B" + z, v, "E" + z); k.addResistor ("E" + z, "0", 22e3); }
            else { npn ("B" + z, v, "M" + z); npn ("M" + z, "C" + z, "E" + z); k.addResistor (v, "C" + z, 4.7e3); k.addResistor ("E" + z, "0", 4.7e3); }
        }
        k.addCapacitor ("E4", "wet", 1e-6); k.addResistor ("wet", "bus", 100e3); k.addResistor ("wet", "vib", 47e3); k.addResistor ("vib", "0", 220e3); k.addResistor (vibrato ? "vib" : "bus", "0", 100e3);
        k.finalise (fs); k.settle (fs, 12.0); out = k.node (vibrato ? "vib" : "bus");
    }
};
int main (int argc, char**)
{
    const bool all = argc < 2;      // any argument: only the lamp and what follows
    if (all) {   auto a = at ({}); a.process (0); printf ("preamp: b1 %.2f c1 %.2f n %.2f c2 %.2f e3 %.2f c3 %.2f\n", a.volts (0, "b1"), a.volts (0, "c1"), a.volts (0, "n"), a.volts (0, "c2"), a.volts (0, "e3"), a.volts (0, "c3"));
        Whole w (50e3, false); w.k.process (0, w.out); printf ("whole: E1 %.2f C1 %.2f E4 %.2f\n", w.k.nodeVoltage ("E1"), w.k.nodeVoltage ("C1"), w.k.nodeVoltage ("E4")); }
    double worst = 0;
    if (all) for (bool vib : { false, true }) for (double cell : { 8e3, 50e3, 300e3 })
    {
        printf ("%s cells %3.0fk, dB (whole):", vib ? "vibrato" : "chorus ", cell / 1000);
        for (double f : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. })
        {
            auto a = at ({ 1, 0.7, 0.4, 0.5, vib }); a.hold (cell); Whole w (cell, vib); const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.02), q = tone ([&] (double x) { return w.k.process (x, w.out); }, f, 0.02);
            printf (" %5.1f(%5.1f)", 20 * std::log10 (std::abs (p)), 20 * std::log10 (std::abs (q))); worst = std::max (worst, std::abs (p - q) / 2.5);
        }
        printf ("\n");
    }
    printf ("furthest apart: %.1f %% of the preamp's level\n", 100 * worst);
    if (all) for (double x : { 0.1, 0.3, 0.6, 1.0, 1.6 }) { double t1, t2; auto a = at ({ 1, 0.7, 0.4, 0.5, true }); a.hold (50e3); Whole w (50e3, true); const auto p = tone ([&] (double s) { return a.process (s); }, 330, x, &t1), q = tone ([&] (double s) { return w.k.process (s, w.out); }, 330, x, &t2);
        printf ("%.1f V in: %.2f V thd %.1f (whole %.2f V thd %.1f)\n", x, x * std::abs (p), t1, x * std::abs (q), t2); }
    if (all) return 0;
    const auto cycle = [] (BulbVibe::Params p, bool curve)
    {
        auto a = at (p); const int n = (int) (8 * fs / 48); std::vector<double> r; double lo = 1e9, hi = 0, sum = 0, g0 = 1, g1 = 0, t0 = 9e3, t1 = 0; for (int i = 0; i < n * 48; ++i) { a.process (0); if (i % 48 == 0) { r.push_back (a.cell (1)); lo = std::min (lo, r.back()); hi = std::max (hi, r.back()); sum += r.back() / n; g0 = std::min (g0, a.glow()); g1 = std::max (g1, a.glow()); t0 = std::min (t0, a.kelvin()); t1 = std::max (t1, a.kelvin()); } }
        int ups = 0, first = 0, last = 0; const double mid = std::sqrt (lo * hi); for (int i = 1; i < n; ++i) if (r[i - 1] < mid && r[i] >= mid) { if (ups++ == 0) first = i; last = i; }
        const double hz = ups > 1 ? (ups - 1) * fs / 48 / (last - first) : 0; printf ("speed %.1f intensity %.1f lamp %.1f: %.2f Hz, cell %.1fk to %.0fk, mean %.0fk, bulb %.0f to %.0f K, glow %.2f to %.2f\n", p.speed, p.intensity, p.lamp, hz, lo / 1e3, hi / 1e3, sum / 1e3, t0, t1, g0, g1);
        if (curve && hz > 0) { printf ("   one turn, k:"); for (int q = 0; q < 16; ++q) printf (" %.0f", r[(size_t) (first + q * fs / 48 / hz / 16)] / 1e3); printf ("\n"); }
    };
    for (double s : { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 }) cycle ({ 1, 0.7, s }, s == 0.4 || s == 0.8);
    for (double i : { 0.0, 0.2, 0.4, 1.0 }) cycle ({ 1, i, 0.4 }, i == 1.0);
    for (double l : { 0.0, 0.25, 0.75, 1.0 }) cycle ({ 1, 0.7, 0.4, l }, false);
    {   double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0), 0.5 + 0.5 * std::sin (i / 11000.0), 0.5 + 0.5 * std::sin (i / 5000.0), i / 12000 % 2 == 1 }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.2f mV\n", 1000 * pk); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 2 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.7, 0.7, 0.5 + 0.4 * std::sin (i / 9000.0) }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.1f %% at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
    const auto t1 = std::chrono::steady_clock::now(); auto z = at ({}); printf ("prepare: %.0f ms\n", 1000 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count());
}
