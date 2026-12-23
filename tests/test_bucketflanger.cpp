// BucketFlanger measured: its audio path against the whole circuit solved at once, the sweep, notches and peaks, the edge of the howl, moves, cost
#include "../Source/dsp/BucketFlanger.h"
#include "../Source/dsp/CircuitStage.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
using P = BucketFlanger::Params;
static BucketFlanger at (P p, double ms = 0) { BucketFlanger a; a.hold (ms); a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double settle = 0.3, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (settle * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
static double dB (double x) { return 20 * std::log10 (x + 1e-9); }
struct Whole      // as drawn, the chip silent; the bias of each op-amp is its zero
{
    CircuitStage k; int out;
    Whole (double color, double trim)
    {
        const double a = 1e6, rail = 5.0, r = 50.0; k.setInput ("in", 1.0); k.addCapacitor ("in", "a", 27e-9); k.addResistor ("a", "m1", 390e3); k.addResistor ("m1", "o1", 390e3); k.addOpAmp ("w", "m1", "o1", a, rail, r);
        k.addCapacitor ("o1", "b", 33e-9); k.addResistor ("b", "m2", 100e3); k.addResistor ("m2", "o2", 100e3); k.addCapacitor ("m2", "o2", 56e-12); k.addResistor ("p2", "0", 100e3); k.addResistor ("p2", "c", 240e3); k.addCapacitor ("c", "o2", 300e-12); k.addOpAmp ("p2", "m2", "o2", a, rail, r);
        k.addCapacitor ("o2", "d", 0.1e-6); k.addResistor ("d", "m3", 160e3); k.addResistor ("0", "m3", 160e3); k.addResistor ("m3", "out", 100e3); k.addResistor ("m3", "e", 68e3); k.addCapacitor ("e", "out", 1e-9); k.addCapacitor ("m3", "out", 180e-12); k.addOpAmp ("0", "m3", "out", a, rail, r);
        k.addResistor ("out", "f", 68e3); k.addCapacitor ("out", "f", 33e-9); k.addResistor ("f", "g", trim); k.addResistor ("g", "w", 10e3 * (1 - color) + 1); k.addResistor ("w", "h", 10e3 * color + 1); k.addCapacitor ("h", "0", 33e-6);
        k.finalise (fs); out = k.node ("out");
    }
};
int main()
{
    double worst = 0;
    for (double c : { 0.0, 0.5, 1.0 })
    {
        printf ("chip silent, COLOR %.1f, dB (whole):", c);
        for (double f : { 50., 120., 400., 1500., 4000., 9000., 15000. })
        {
            auto a = at ({ 0.4, 0.7, c }, 2); a.setDepth (0); Whole w (c, BucketFlanger::kTrim); const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.05), q = tone ([&] (double x) { return w.k.process (x, w.out); }, f, 0.05);
            printf (" %.2f(%.2f)", dB (std::abs (p)), dB (std::abs (q))); worst = std::max (worst, std::abs (p - q));
        }
        printf ("\n");
    }
    printf ("furthest apart: %.2f %% of the input\n", 100 * worst);
    for (double ms : { 0.5, 2.0, 7.3 })      // the comb, standing still: its peaks at k / delay, its notches between
        for (double c : { 0.0, 0.5, 1.0 })
        {
            printf ("%.1f ms COLOR %.1f:", ms, c); const double top = 12000;
            for (int k : { 0, 1, 2, 5 })
            {
                double hi = 0, lo = 1e9, fh = 0, fl = 0; const double f0 = 1000 / ms; if ((k + 0.5) * f0 > top) continue;
                for (int j = -10; j <= 10; ++j) { auto a = at ({ 0.4, 0.7, c }, ms); const double f = (k + 0.5 + 0.02 * j) * f0, g = std::abs (tone ([&] (double x) { return a.process (x); }, f, 0.005, 0.15)); if (g < lo) { lo = g; fl = f; }
                    if (k == 0) continue;
                    auto b = at ({ 0.4, 0.7, c }, ms); const double e = (k + 0.01 * j) * f0, h = std::abs (tone ([&] (double x) { return b.process (x); }, e, 0.005, 0.25)); if (h > hi) { hi = h; fh = e; } }
                if (k) printf ("  peak %.0f Hz %.1f dB", fh, dB (hi));
                printf ("  notch %.0f Hz %.1f dB", fl, dB (lo));
            }
            printf ("\n");
        }
    for (P p : { P { 0, 1, 0 }, P { 0.4, 1, 0 }, P { 0.4, 0.5, 0 }, P { 0.4, 0, 0 }, P { 0.7, 1, 0 }, P { 1, 1, 0 }, P { 0.4, 0, 0, true }, P { 0.4, 0.5, 0, true }, P { 0.4, 1, 0, true } })
    {
        auto a = at (p); double lo = 1e9, hi = 0; int ups = 0, first = 0, last = 0; double was = a.ms(); const int n = (int) ((p.rate == 0 ? 60 : 16) * fs), skip = (int) (2 * fs); std::vector<double> d; d.reserve ((size_t) n);
        for (int i = 0; i < n; ++i) { a.process (0); if (i > skip) { lo = std::min (lo, a.ms()); hi = std::max (hi, a.ms()); } d.push_back (a.ms()); }
        for (int i = skip; i < n; ++i) { const double m = 0.5 * (lo + hi); if (was < m && d[(size_t) i] >= m) { if (! ups++) first = i; last = i; } was = d[(size_t) i]; }
        printf ("RATE %.1f RANGE %.1f%s: %.2f to %.2f ms, one sweep in %.2f s\n", p.rate, p.range, p.matrix ? " MATRIX" : "", lo, hi, ups > 1 ? (last - first) / fs / (ups - 1) : 0.0);
    }
    for (bool m : { false, true })      // a click, and what is left of it: it must die
    {
        double worstLeft = -200; for (double range : { 0.0, 0.3, 0.6, 1.0 }) { auto a = at ({ 0.5, range, 1.0, m }); double late = 0; for (int i = 0; i < 4 * (int) fs; ++i) { const double y = a.process (i < 20 ? 0.5 : 0); if (i > 3 * (int) fs) late = std::max (late, std::abs (y)); } worstLeft = std::max (worstLeft, dB (late)); }
        printf ("COLOR 10%s, three seconds after a click: %.0f dBV\n", m ? " MATRIX" : "", worstLeft);
    }
    for (double x : { 0.05, 0.2, 0.5, 1.0, 2.0 }) { double t; auto a = at ({ 0.4, 0.7, 0.5 }, 2); const auto p = tone ([&] (double s) { return a.process (s); }, 500, x, 0.3, &t); printf ("%.2f V in at a peak: gain %.2f thd %.2f\n", x, std::abs (p), t); }
    { auto a = at ({ 0.4, 1, 1 }); double pk = 0; for (int i = 0; i < 6 * (int) fs; ++i) pk = std::max (pk, std::abs (a.process ((i / 300) % 2 ? 1.0 : -1.0))); printf ("a 1 V square at COLOR 10: peak %.2f V\n", pk); }
    { double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0), 0.5 + 0.5 * std::sin (i / 5000.0), (i / 20000) % 2 == 1 }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.7, 0.5 }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
