// TwinChorus measured: its filters against the whole circuit, the times and speeds of A and B, notches, FLANGE, the change of turn, moves, cost
#include "../Source/dsp/TwinChorus.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static const double fs = 96000; using P = TwinChorus::Params;
static TwinChorus at (P p) { TwinChorus a; a.set (p); a.prepare (fs); return a; }
template <typename F> static std::complex<double> tone (F f, double hz, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (0.4 * fs); std::complex<double> h[6];
    for (int i = 0; i < pre + N; ++i) { const double y = f (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 6; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 6; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1] / (std::complex<double> (0, -1) * pk);
}
struct Whole      // guitar to output with the clock standing still: a line of whole samples between two circuits
{
    CircuitStage a, b, c; int oa, pa, ob; std::vector<double> line; size_t n = 0; int outc;
    explicit Whole (int samples) : line ((size_t) samples, 0.0)
    {
        a.setInput ("in", 1000); a.addResistor ("in", "0", 510e3); a.addLinearAmp ("in", "0", "f", 1.0, 1.0); a.addCapacitor ("f", "g", 1e-6); a.addResistor ("g", "m", 47e3); a.addCapacitor ("g", "h", 6.8e-9); a.addResistor ("h", "m", 10e3);
        a.addResistor ("m", "d", 47e3); a.addCapacitor ("m", "d", 100e-12); a.addLinearAmp ("0", "m", "d", 1e5, 50); a.addCapacitor ("d", "i", 1e-6); a.addResistor ("i", "j", 100e3); a.addResistor ("j", "k", 100e3); a.addLinearAmp ("0", "j", "k", 1e5, 50);
        a.addResistor ("k", "n", 4.7e3); a.addDiodePair ("n", "0", 2.5e-9, 1.752); a.addResistor ("n", "q", 10e3); a.addResistor ("q", "r", 10e3); a.addCapacitor ("r", "0", 470e-12); a.addCapacitor ("q", "s", 10e-9); a.addLinearAmp ("r", "s", "s", 1e5, 50);
        a.addCapacitor ("s", "t", 33e-9); a.addResistor ("t", "0", 100e3); a.finalise (fs); oa = a.node ("d"); pa = a.node ("t"); TwinChorus::build (b); b.finalise (fs); ob = b.node ("w");
        c.setInput ("m", 47e3); c.addResistor ("m", "o", 47e3); c.addCapacitor ("m", "o", 100e-12); c.addResistor ("m", "u", 10e3); c.addCapacitor ("u", "o", 6.8e-9); c.addLinearAmp ("0", "m", "o", 1e5, 50); c.finalise (fs); outc = c.node ("o");
    }
    double process (double x) { a.process (x, pa); const double d = a.nodeVoltage (oa), chip = a.nodeVoltage (pa), old = line[n]; line[n] = chip; n = (n + 1) % line.size(); return c.process (d + b.process (old, ob), outc); }
};
static void stats (const char* what, P p, double secs)
{
    auto a = at (p); double lo = 1e9, hi = 0, was = a.sweep(), slope = 0, prev = a.milliseconds(); int ups = 0, first = 0, last = 0;
    for (int i = 0; i < (int) (secs * fs); ++i) { a.process (0.01 * std::sin (0.03 * i)); const double s = a.sweep(), m = a.milliseconds(); if (i > fs) { lo = std::min (lo, m); hi = std::max (hi, m); if (was < 0.5 && s >= 0.5) { if (! ups++) first = i; last = i; } if (i % 960 == 0) { slope = std::max (slope, std::abs (m - prev) / 10); prev = m; } } else prev = m; was = s; }
    printf ("%-26s %.2f to %.2f ms (clock %.0f to %.0f kHz), %.2f Hz, at most %.0f cents\n", what, lo, hi, 512 / hi, 512 / lo, ups > 1 ? (ups - 1) * fs / (last - first) : 0, 1200 * std::log2 (1 + slope));
}
int main()
{
    {   // both choruses standing still
        auto a = at ({ 0, 0, 0, 0, 0, 0.5, TwinChorus::onlyA }); const double ms = a.milliseconds(); const int n = (int) std::round (ms * 0.001 * fs); Whole w (n); printf ("still at %.3f ms; the whole circuit at %.3f. dB:", ms, 1000 * n / fs);
        for (double f : { 40., 80., 150., 300., 600., 1000., 2000., 4000., 8000., 12000. }) { const auto p = tone ([&] (double x) { return a.process (x); }, f, 0.02), q = tone ([&] (double x) { return w.process (x); }, f, 0.02); printf ("  %.0f: %.1f(%.1f)", f, 20 * std::log10 (std::abs (p)), 20 * std::log10 (std::abs (q))); } printf ("\n");
    }
    for (double s : { 0.0, 0.5, 1.0 }) stats (("A speed " + std::to_string (s).substr (0, 3) + " width 1").c_str(), { s, 1 }, 12);
    stats ("A speed 0.4 width 0.5", { 0.4, 0.5 }, 12); stats ("A width 0", { 0.5, 0 }, 3);
    for (double t : { 0.0, 0.25, 0.5, 0.75, 1.0 }) stats (("B time " + std::to_string (t).substr (0, 4) + " width 0").c_str(), { 0, 0, 0.5, 0, 0, t, TwinChorus::onlyB }, 3);
    for (double s : { 0.0, 0.5, 1.0 }) stats (("B speed " + std::to_string (s).substr (0, 3) + " width 1").c_str(), { 0, 0, s, 1, 0, 0.5, TwinChorus::onlyB }, 75);
    stats ("B time 0.5 width 0.5", { 0, 0, 0.7, 0.5, 0, 0.5, TwinChorus::onlyB }, 30);
    for (double fl : { 0.0, 0.5, 0.8, 1.0 })      // peaks and valleys, and what is left after a click
    {
        double worst = 0; for (double t : { 0.0, 0.3, 0.6, 1.0 }) { auto a = at ({ 0, 0, 0, 0, fl, t, TwinChorus::onlyB }); double e1 = 0, e2 = 0; for (int i = 0; i < 3 * (int) fs; ++i) { const double y = a.process (i < 48 ? 0.3 : 0.002 * std::sin (0.02 * i)); if (i > 0.2 * fs && i < 0.4 * fs) e1 = std::max (e1, std::abs (y)); if (i > 2.5 * fs) e2 = std::max (e2, std::abs (y)); } worst = std::max (worst, e2 / 0.002); (void) e1; }
        auto a = at ({ 0, 0, 0, 0, fl, 0.2, TwinChorus::onlyB }); double lo = 1e9, hi = 0; for (double f = 200; f < 6000; f *= 1.02) { const double g = std::abs (tone ([&] (double x) { return a.process (x); }, f, 0.005)); lo = std::min (lo, g); hi = std::max (hi, g); }
        printf ("flange %.1f: from %.1f to %.1f dB; a 300 Hz tone after a click comes out x%.2f\n", fl, 20 * std::log10 (lo), 20 * std::log10 (hi), worst);
    }
    for (double x : { 0.05, 0.2, 0.5, 1.0 }) { double t; auto a = at ({ 0, 0 }); const auto p = tone ([&] (double s) { return a.process (s); }, 330, x, &t); printf ("%.2f V in: gain %.2f thd %.2f\n", x, std::abs (p), t); }
    {   // turns: A, B at 1 s, A again at 3 s
        P p { 0.4, 0, 0.4, 0, 0, 1.0, TwinChorus::turns, false }; auto a = at (p); printf ("the change of turn, ms:"); for (int i = 0; i < 5 * (int) fs; ++i) { if (i == (int) fs) { p.second = true; a.set (p); } if (i == 3 * (int) fs) { p.second = false; a.set (p); } a.process (0.1 * std::sin (0.02 * i)); if (i % (int) (fs / 10) == 0 && ((i > 0.9 * fs && i < 1.9 * fs) || (i > 2.9 * fs && i < 3.9 * fs))) printf (" %.1f", a.milliseconds()); } printf ("\n");
    }
    {   double pk = 0; P p; auto q = at (p); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) { p = { 0.5 + 0.5 * std::sin (i / 7e3), 0.5 + 0.5 * std::sin (i / 9e3), 0.5 + 0.5 * std::sin (i / 5e3), 0.5 + 0.5 * std::sin (i / 11e3), 0.5 + 0.5 * std::sin (i / 13e3), 0.5 + 0.5 * std::sin (i / 6e3), (TwinChorus::Mode) (i / 60000 % 3), i / 90000 % 2 == 1 }; q.set (p); } pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    auto q = at ({ 0, 0, 1, 1, 1, 0.5, TwinChorus::onlyB }); double acc = 0, pk = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { const double y = q.process (0.4 * std::sin (0.0144 * i)); acc += y; pk = std::max (pk, std::abs (y)); }
    printf ("%.2f %% at 96 kHz, loudest %.2f V (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), pk, acc);
}
