// FrenchToast against ngspice (frenchtoast.sh first, its folder as the argument) and on its own: rest, the octave along the playing and DIST, EQ, a dying note, silence, moving controls, cost
#include "../Source/dsp/FrenchToast.h"
#include <chrono>
#include <cstdio>
#include <fstream>
using namespace decade;
static const double fs = 96000;
struct R { double rms, h[6]; };
static R tone (FrenchToast a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (1.0 * fs); double c[6][2] {}, sq = 0, dc = 0; R r {};
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i < pre) continue;
        dc += y / N; sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; }
    }
    for (int h = 1; h < 6; ++h) r.h[h] = std::hypot (c[h][0], c[h][1]);
    r.rms = std::sqrt (std::max (0.0, sq - dc * dc)); return r;
}
static FrenchToast at (FrenchToast::Params p) { static const FrenchToast one = [] { FrenchToast b; b.prepare (fs); return b; }(); auto a = one; a.set (p); a.reset(); return a; }      // settled once
static double db (double v) { return 20 * std::log10 (std::max (v, 1e-9)); }
int main (int argc, char** argv)
{
    setvbuf (stdout, nullptr, _IOLBF, 0);
    for (bool o : { true, false }) { auto q = at ({ 1, .7, .5, o }); q.process (0); printf ("rest, octave %s:", o ? "on " : "off"); for (auto* n : { "b1", "c1", "e2", "c2", "o", "b3", "e3", "c3", "b4", "e4", "c4" }) printf ("  %s %.2f", n, q.volts (n)); printf ("\n"); }
    if (argc > 1) for (int o : { 0, 1 }) for (int mv : { 2, 20, 200 })
    {
        std::ifstream f (std::string (argv[1]) + "/toast_" + std::to_string (o) + "_" + std::to_string (mv) + ".txt"); std::vector<double> t, v; for (double a, b; f >> a >> b;) { t.push_back (a); v.push_back (b); }
        if (t.empty()) { printf ("no ngspice file for %d %d\n", o, mv); continue; }
        const double run = 4 * fs; FrenchToast fine; fine.set ({ 1, .7, .5, o == 1 }); fine.prepare (run); double err = 0, all = 0, dc = 0; int n = 0; size_t j = 0;
        for (int i = 0; i < (int) (3.045 * run); ++i)
        {
            const double x = i / run, y = fine.process (0.001 * mv * std::sin (2 * M_PI * 220 * x)); if (x < 3.0) continue;
            while (j + 2 < t.size() && t[j + 1] < x) ++j; const double s = v[j] + (v[j + 1] - v[j]) * (x - t[j]) / (t[j + 1] - t[j]); err += (y - s) * (y - s); all += s * s; dc += s; ++n;
        }
        printf ("against ngspice, octave %d, %3d mV: %.0f mVrms, difference %.1f dB below it\n", o, mv, 1000 * std::sqrt (all / n - dc * dc / n / n), -10 * std::log10 (err / all));
    }
    for (bool o : { true, false }) for (double d : { 0., .5, 1. }) { printf ("octave %s DIST %2.0f, 330 Hz:", o ? "on " : "off", 10 * d); for (double x : { 0.003, 0.01, 0.03, 0.1, 0.3, 1.0 }) { auto r = tone (at ({ 1, d, .5, o }), 330, x); printf ("  %4.0f mV -> %4.0f mVrms h2/h1 %5.1f", 1000 * x, 1000 * r.rms, db (r.h[2] / r.h[1])); } printf ("\n"); }
    for (double e : { 0., .5, 1. }) { printf ("EQ %2.0f, small signal, octave off:", 10 * e); for (double f : { 41., 82., 165., 330., 660., 1320., 2640., 5280., 9000. }) printf ("  %5.0f Hz %5.1f", f, db (tone (at ({ 1, 0, e, false }), f, 2e-4).h[1] / 2e-4)); printf (" dB\n"); }
    { auto a = at ({ 1, 1, .5, true }); double sq = 0; int n = 0; printf ("a 220 Hz note dying from 0.3 V, 6 dB every 0.25 s, mVrms:"); for (int i = 0; i < 4 * (int) fs; ++i) { const double t = i / fs, y = a.process (0.3 * std::pow (2.0, -4 * t) * std::sin (2 * M_PI * 220 * t)); sq += y * y; if (++n == (int) fs / 4) { printf (" %.0f", 1000 * std::sqrt (sq / n)); sq = 0; n = 0; } } printf ("\n"); }
    for (bool o : { true, false }) { auto a = at ({ 1, 1, 1, o }); double m = 0; for (int i = 0; i < (int) fs; ++i) m = std::max (m, std::abs (a.process (0))); printf ("silence, everything up: %.2g V\n", m); }
    { auto a = at ({ 1, .7, .5, true }); double m = 0, last = 0, j = 0; for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 32 == 0) a.set ({ 1, .7, .5, i / (int) (0.5 * fs) % 2 == 0 }); const double y = a.process (0); m = std::max (m, std::abs (y)); j = std::max (j, std::abs (y - last)); last = y; } printf ("OCTAVE switched in silence: peak %.3f V, biggest step %.4f V\n", m, j); }
    {   // every knob swept four times a second while a note sounds, and hard noise
        auto a = at ({ .5, .5, .5, true }); double last = 0, jump = 0, still = 0; int it = 0; unsigned r = 1;
        for (int i = 0; i < 4 * (int) fs; ++i)
        {
            const double k = i < 2 * fs ? .5 : .5 + .5 * std::sin (2 * M_PI * 4 * i / fs); if (i % 32 == 0) a.set ({ .5, k, k, true });
            const double y = a.process (0.1 * std::sin (2 * M_PI * 220 * i / fs)); (i < 2 * fs ? still : jump) = std::max (i < 2 * fs ? still : jump, std::abs (y - last)); last = y;
        }
        for (int i = 0; i < (int) fs; ++i) { r = r * 1664525u + 1013904223u; const double y = a.process (2.0 * ((double) r / 2147483648.0 - 1.0)); it = std::max (it, a.iterations()); if (! std::isfinite (y) || std::abs (y) > 9) printf ("BLOWS UP\n"); }
        printf ("biggest step %.3f V still, %.3f V sweeping; most steps to solve %d\n", still, jump, it);
    }
    for (bool o : { true, false }) { auto a = at ({ 1, .7, .5, o }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
