// ZipFilter measured: rest and top of the sweep along the trimmer, resonance against Q, both outputs, a note opening it in every mode, the valves, moves, cost
#include "../Source/dsp/ZipFilter.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
using P = ZipFilter::Params;
static ZipFilter at (P p) { ZipFilter a; a.set (p); a.prepare (fs); return a; }
static P base() { P p; p.master = 0.57735; p.range = 0; return p; }      // the level at 1
static double gain (ZipFilter a, double f, double pk)
{
    const int cyc = std::max (8, (int) (f * 0.12)), N = (int) std::round (cyc * fs / f), pre = (int) (0.25 * fs); double s = 0, c = 0;
    for (int i = 0; i < pre + N; ++i) { const double w = 2 * M_PI * cyc * i / N, y = a.process (pk * std::sin (w)); if (i >= pre) { s += y * std::sin (w) * 2 / N; c += y * std::cos (w) * 2 / N; } }
    return std::hypot (s, c) / pk;
}
int main()
{
    // still filter: so softly that the envelope never moves (its two diodes)
    for (bool top : { false, true }) for (double f : { 0.0, 0.5, 1.0 }) for (double q : { 0.0, 0.5, 1.0 })
    {
        P p = base(); p.down = top; p.frequency = f; p.resonance = q; const auto a = at (p); const double f0 = a.frequency(), x = 0.0004; double best = 0, bf = f0;
        for (double k = 0.7; k < 1.4; k *= 1.02) { const double g = gain (a, f0 * k, x); if (g > best) { best = g; bf = f0 * k; } }
        double lo = bf, hi = bf; while (lo > 5 && gain (a, lo, x) > best * 0.7071) lo *= 0.98; while (hi < 15000 && gain (a, hi, x) > best * 0.7071) hi *= 1.02;
        P l = p; l.low = true; const auto b = at (l); printf ("%s trimmer %.1f, Q %.1f: at rest %4.0f Hz, peaks at %4.0f, Q %4.1f, %5.1f dB | LOW:", top ? "top " : "rest", f, q, f0, bf, bf / (hi - lo), 20 * std::log10 (best));
        for (double k : { 0.25, 0.5, 1.0, 2.0, 4.0 }) printf (" %5.1f", 20 * std::log10 (gain (b, f0 * k, x)));
        printf ("\n");
    }
    for (int m = 0; m < 6; ++m) for (double r : { 0.0, 0.5, 1.0 }) for (double pk : { 0.05, 0.3 })
    {
        P p = base(); p.range = r; p.quick = m == 1 || m == 5; p.down = m == 2; p.trill = m == 3; p.frequency = m == 4 ? 0.0 : m == 5 ? 1.0 : 0.4; auto a = at (p); double top = 0;
        printf ("%-22s range %.1f, %3.0f mV note, Hz:", m == 0 ? "attack 1" : m == 1 ? "attack 2" : m == 2 ? "down" : m == 3 ? "trill" : m == 4 ? "attack 1, trimmer 0" : "attack 2, trimmer 10", r, 1000 * pk);
        for (int i = 0; i < (int) (1.5 * fs); ++i)
        {
            const double t = i / fs; double x = 0; for (int h = 1; h < 14; ++h) x += std::sin (2 * M_PI * 147 * h * t) / h * std::exp (-(1.5 + 1.5 * h) * t); top = std::max (top, std::abs (a.process (0.6 * pk * x)));
            for (double ms : { 5, 20, 50, 100, 200, 400, 600, 800, 1000, 1400 }) if (i == (int) (ms * fs / 1000)) printf (" %5.0f", a.frequency());
        }
        printf ("  out %.2f V\n", top);
    }
    for (double k : { 0.1, 0.5, 1.0 }) for (int w = 0; w < 2; ++w) { P p = base(); p.low = true; p.frequency = 1; (w == 0 ? p.gain : p.drive) = k; const auto a = at (p); printf ("%s %.1f: at 40 Hz", w == 0 ? "INPUT GAIN" : "DRIVE", k); for (double x : { 0.0005, 0.03, 0.3 }) printf (" %.1f mV %.1f dB", 1000 * x, 20 * std::log10 (gain (a, 40, x))); printf ("\n"); }
    {   auto a = at (base()); double pk = 0; for (int i = 0; i < 2 * (int) fs; ++i) { P p; if (i % 64 == 0) { const double s = i / 7000.0; p = { 0.5 + 0.5 * std::sin (s), 0.5 + 0.5 * std::sin (1.3 * s), 0.5, 0.5, 0.5 + 0.5 * std::sin (1.7 * s), 0.5 + 0.5 * std::cos (s), i / 9000 % 2 == 0, i / 7000 % 2 == 0, i / 5000 % 2 == 0, i / 3000 % 2 == 0 }; a.set (p); } pk = std::max (pk, std::abs (a.process (0))); }
        printf ("everything moved in silence: %.2f mV\n", 1000 * pk);
        for (double r : { 48000.0, 96000.0, 192000.0, 384000.0 }) for (double lv : { 0.0, 1.0 }) { ZipFilter b; b.set ({ 1, 1, 1, 0.57735, lv, lv, false, false, true, true }); b.prepare (r); double big = 0; for (int i = 0; i < (int) r; ++i) { const double y = b.process (std::sin (i * 2 * M_PI * 220 / r) > 0 ? 3.0 : -3.0); if (! (std::abs (y) < 1e3)) { printf ("BLOWN UP\n"); return 1; } big = std::max (big, std::abs (y)); } double tail = 0; for (int i = 0; i < (int) (5 * r); ++i) { const double y = b.process (0); if (i > 4.8 * r) tail = std::max (tail, std::abs (y)); } printf ("3 V square at %.0f kHz, valves %.0f: %.1f V at most, five seconds later %.3f mV\n", r / 1000, lv, big, 1000 * tail); } }
    for (double v : { 0.0, 0.5 }) { P p; p.gain = p.drive = v; auto a = at (p); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("%s: %.1f %% at 96 kHz (%g)\n", v > 0 ? "with valves" : "without", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
