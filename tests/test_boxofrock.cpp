// BoxOfRock measured: bias, gain and clipping along the pots and switches, response, thumps, silence, cost
#include "../Source/dsp/BoxOfRock.h"
#include <chrono>
#include <cstdio>
#include <functional>
using namespace decade;
using P = BoxOfRock::Params;
static const double fs = 96000;
struct R { double amp, rms, thd; };
static R tone (BoxOfRock a, double f, double pk)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.3 * fs); double c[6][2] {}, sq = 0, dc = 0;
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N));
        if (i >= pre) { dc += y / N; sq += y * y / N; for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    }
    double m[6], d = 0; for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; }
    return { m[1], std::sqrt (std::max (0.0, sq - dc * dc)), 100 * std::sqrt (d) / m[1] };
}
static BoxOfRock at (P p) { BoxOfRock a; a.set (p); a.prepare (fs); return a; }
static void line (const char* n, P p) { auto a = at (p); printf ("%-26s", n); for (double x : { 0.001, 0.01, 0.05, 0.3 }) { auto r = tone (a, 220, x); printf ("  %3.0f mV -> %4.0f mVrms thd %4.1f", 1000 * x, 1000 * r.rms, r.thd); } printf ("\n"); }
int main()
{
    const auto t1 = std::chrono::steady_clock::now(); { at ({}); } printf ("prepare: %.0f ms\n", 1000 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count());
    for (double g : { 0.0, 0.5, 1.0 }) { P p; p.level = 1; p.gain = p.boost = g; p.boostOn = true; auto a = at (p); a.process (0); printf ("gain %.0f: Q1 g %.2f d %.2f s %.3f | Q2 d %.2f s %.3f | Q3 d %.2f | Q4 d %.2f\n", 10 * g, a.volts ("g1"), a.volts ("d1"), a.volts ("s1"), a.volts ("d2"), a.volts ("s2"), a.volts ("d3"), a.volts ("d1", true)); double pk = 0; for (int i = 0; i < 48000; ++i) pk = std::max (pk, std::abs (a.process (0))); printf ("   silence %.2g V\n", pk); }
    P p; p.level = 1; for (double g : { 0.0, 0.5, 1.0 }) { p.gain = g; char n[40]; snprintf (n, 40, "gain %.0f mid", 10 * g); line (n, p); } p.gain = 0.5; p.hiGain = 0; line ("gain 5 low", p); p.hiGain = 2; line ("gain 5 high", p);
    P q; q.driveOn = false; q.boostOn = true; for (double g : { 0.0, 0.5, 1.0 }) { q.boost = g; char n[40]; snprintf (n, 40, "boost %.0f alone", 10 * g); line (n, q); }
    P o; o.gain = 0.2; o.boostOn = true; o.boost = 0.6; o.level = 0.3; line ("drive into boost", o); o.boostFirst = true; line ("boost into drive", o);
    printf ("response at 0.1 mV, gain 5, dB re 1 kHz: tone 0 / 5 / 10, then SUB full, deep at 5\n"); P s[5]; for (auto& v : s) v.level = 1; s[0].tone = 0; s[2].tone = 1; s[3].sub = 1; s[4].sub = 2; std::vector<BoxOfRock> as; for (auto& v : s) as.push_back (at (v)); const double ref = tone (as[1], 1000, 1e-4).amp;
    for (double f : { 40., 80., 160., 400., 1000., 2500., 6000., 12000. }) { printf ("%6.0f", f); for (auto& a : as) printf ("%7.1f", 20 * std::log10 (tone (a, f, 1e-4).amp / ref)); printf ("\n"); }
    auto pop = [] (const char* n, std::function<void (P&)> change) { P v; auto a = at (v); double pk = 0; for (int i = 0; i < 48000; ++i) { if (i % 32 == 0) { if (i == 9600) change (v); a.set (v); } pk = std::max (pk, std::abs (a.process (0))); } printf ("%s: peak %.0f mV\n", n, 1000 * pk); };
    pop ("SUB to deep in silence", [] (P& v) { v.sub = 2; }); pop ("HI GAIN to high", [] (P& v) { v.hiGain = 2; }); pop ("GAIN 5 to 9", [] (P& v) { v.gain = 0.9; }); pop ("BOOST on", [] (P& v) { v.boostOn = true; }); pop ("DRIVE off", [] (P& v) { v.driveOn = false; });
    P c; c.boostOn = true; auto a = at (c); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost, both on: %.1f %% per channel at 96 kHz (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
