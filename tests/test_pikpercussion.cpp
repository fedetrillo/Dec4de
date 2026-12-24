// PikPercussion measured: gains and treble of each mode, the clip, the swell and the repeats along the treadle, the pick on struck notes, moves, cost
#include "../Source/dsp/PikPercussion.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static const double fs = 96000;
using P = PikPercussion::Params;
static PikPercussion with (P p) { PikPercussion a; a.set (p); a.prepare (fs); return a; }
static P mode (int m, double pedal, double sense = 0.5, double decay = 0.5) { return { pedal, sense, decay, m == 1, m == 2, m == 3, m == 4 }; }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }
struct R { double amp, thd; };
static R tone (PikPercussion a, double f, double pk, double wait)
{
    const int cyc = std::max (4, (int) (f * 0.05)), N = (int) std::round (cyc * fs / f), pre = (int) (wait * fs); double c[6][2] {};
    for (int i = 0; i < pre + N; ++i) { const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    double d = 0; for (int h = 2; h < 6; ++h) d += c[h][0] * c[h][0] + c[h][1] * c[h][1]; const double m = std::hypot (c[1][0], c[1][1]); return { m, 100 * std::sqrt (d) / m };
}
// plucked notes every 0.6 s, each with its decay
static double pluck (int i) { const double t = std::fmod (i / fs, 0.6), f = 110.0 * std::pow (2.0, ((int) (i / fs / 0.6) * 5 % 12) / 12.0); return 0.25 * std::exp (-3.0 * t) * std::min (1.0, t / 0.001) * (std::sin (2 * M_PI * f * t) + 0.4 * std::sin (4 * M_PI * f * t) + 0.3 * std::exp (-20 * t) * std::sin (12 * M_PI * f * t)); }
int main()
{
    printf ("volume, 440 Hz:"); for (double p : { 0.0, 0.05, 0.25, 0.5, 0.75, 1.0 }) printf ("  %.2f: %.1f dB", p, dB (tone (with (mode (1, p)), 440, 0.05, 0.2).amp / 0.05)); printf ("\n");
    for (double p : { 0.0, 0.5, 1.0 }) { printf ("attack, swell over, pedal %.1f:", p); for (double f : { 82.0, 220.0, 700.0, 2000.0, 6000.0 }) printf ("  %.0f Hz %.1f", f, dB (tone (with (mode (2, p, 0)), f, 0.005, 6).amp / 0.005)); for (double x : { 0.05, 0.2, 0.5 }) printf ("  | %.2f V -> %.2f thd %.0f", x, tone (with (mode (2, p, 0)), 220, x, 6).amp, tone (with (mode (2, p, 0)), 220, x, 6).thd); printf ("\n"); }
    for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        auto a = with (mode (2, p, 0)); double end = 0; { auto b = a; for (int i = 0; i < 12 * (int) fs; ++i) b.process (0); end = b.control(); } int i = 0; while (a.control() < 0.632 * end) { a.process (0); ++i; }
        auto r = with (mode (4, p)); int turns = 0, first = 0, last = 0; double was = 0, hi = 0, lo = 1, before = 0; bool rising = false;
        for (int k = 0; k < 8 * (int) fs; ++k) { r.process (0); const double c = r.control(); if (k > fs) { hi = std::max (hi, c); lo = std::min (lo, c); const bool up = c > was + 1e-9; if (up && ! rising && c < 0.9 * hi) { if (turns++ == 0) first = k; last = k; } rising = up; } before = was; was = c; } (void) before;
        printf ("pedal %.2f: swell %.0f ms to 63 %% of %.0f uA | repeat %.2f Hz, %.0f uA down to %.1f\n", p, 1000 * i / fs, 1e6 * end, turns > 1 ? (turns - 1) * fs / (last - first) : 0.0, 1e6 * hi, 1e6 * lo);
    }
    for (double p : { 0.0, 0.5, 1.0 }) for (double d : { 0.0, 0.5, 1.0 })
    {
        auto a = with (mode (3, p, 0.5, d)); double top = 0; int t = 0, end = 0; for (int i = 0; i < (int) (0.6 * fs); ++i) { a.process (pluck (i)); if (a.control() > top) { top = a.control(); t = i; } if (a.control() > 0.1 * top) end = i; }
        printf ("pik, pedal %.1f decay %.1f: top %.0f uA at %.1f ms, a tenth of it at %.0f ms\n", p, d, 1e6 * top, 1000 * t / fs, 1000 * end / fs);
    }
    for (int m : { 2, 3 }) for (double s : { 0.1, 0.3, 0.5, 0.7, 1.0 }) for (double v : { 0.1, 1.0 })
    {
        auto a = with (mode (m, 0.5, s)); int hits = 0; double was = 0; bool up = true; for (int i = 0; i < 6 * (int) fs; ++i) { a.process (v * pluck (i)); const double c = a.control(); if (m == 2 ? (was > 2e-5 && c < 2e-5) : (c > 6e-5 && was <= 6e-5)) ++hits; was = c; } (void) up;
        printf ("%s sense %.1f, notes at %.2f: %d of 10 heard%s", m == 2 ? "attack" : "pik", s, v * 0.25, hits, v < 1 ? "   " : "\n");
    }
    {   auto a = with (mode (2, 0.4)); double lead = 0, on = 0; for (int i = 0; i < 6 * (int) fs; ++i) { const double y = std::abs (a.process (pluck (i))), t = std::fmod (i / fs, 0.6); if (i > fs) { if (t > 0.003 && t < 0.013) lead = std::max (lead, y); if (t > 0.1) on = std::max (on, y); } } printf ("what is left of the pick in a swell: %.1f dB under it\n", dB (on / lead)); }
    {   double pk = 0; auto q = with (mode (1, 0.5)); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set (mode (i / 20000 % 5, 0.5 + 0.5 * std::sin (i / 9000.0))); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.3f mV\n", 1000 * pk);
        double step = 0, was = 0; auto z = with (mode (1, 0.5)); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) z.set (mode (i / 20000 % 5, 0.7)); const double y = z.process (0.1 * std::sin (0.0144 * i)); step = std::max (step, std::abs (y - was)); was = y; } printf ("changing modes over a note: biggest step %.4f V (a note of 0.1 V moves %.4f)\n", step, 0.1 * 0.0144); }
    for (int m = 0; m < 5; ++m) { auto q = with (mode (m, 0.5)); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) { if (i % 64 == 0) q.set (mode (m, 0.5)); acc += q.process (pluck (i)); } printf ("mode %d: %.1f %% at 96 kHz (%g)\n", m, 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
