// test_rackverb.cpp - RackVerb.h: the 64 steps and 64k words of the machine, decay against EDIT A, tone, level, width, density, knobs, clicks, cost
#include "../Source/dsp/RackVerb.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 10 * std::log10 (v + 1e-30); }
static RackVerb::Params of (int n) { RackVerb::Params p; p.program = n; p.editA = RackVerb::decayKnob (n, RackVerb::program (n).decay); p.editB = RackVerb::cutKnob (RackVerb::program (n).highCut); return p; }
struct Take { std::vector<double> l, r; };
static Take hit (const RackVerb::Params& p, double fs, double secs)
{   // 20 ms of noise, only the reverb, no grain, so that the slope is seen far down
    RackVerb v; auto q = p; q.dry = 0; q.mix = 1; q.grain = false; v.set (q); v.prepare (fs); Take t; unsigned r = 1;
    for (int i = 0; i < (int) (secs * fs); ++i) { r = r * 1664525u + 1013904223u; double a = i < 0.02 * fs ? 0.2 * ((double) r / 2147483648.0 - 1.0) : 0.0, b = a; v.process (a, b); t.l.push_back (a); t.r.push_back (b); }
    return t;
}
static double rt (std::vector<double> x, double fs, double f)
{   // around f: from -5 to -30 dB of the energy that is still to come
    Biquad h, l; h.setHighPass (fs, f * 0.7, 0.7); l.setLowPass (fs, f * 1.4, 0.7); std::vector<double> e (x.size()); double s = 0; for (size_t i = 0; i < x.size(); ++i) x[i] = l.process (h.process (x[i]));
    for (size_t i = x.size(); i-- > 0;) { s += x[i] * x[i]; e[i] = s; }
    size_t a = 0, b = 0; while (a < e.size() && db (e[a] / s) > -5) ++a; while (b < e.size() && db (e[b] / s) > -30) ++b; return (b - a) / fs * 60.0 / 25.0;
}
int main (int argc, char**)
{
    int bad = 0; const double fs = 48000; const bool table = argc > 1;
    std::printf (" n name           words steps  set   RT 1k   100   6k   level  L/R corr  late/early\n");
    for (int n = 0; n < RackVerb::kPrograms; ++n)
    {
        const auto& pr = RackVerb::program (n); const auto p = of (n); RackVerb v; v.set (p); v.prepare (fs);
        const Take t = hit (p, fs, std::max (1.0, 1.6 * pr.decay)); double ll = 0, rr = 0, lr = 0, e80 = 0; for (size_t i = 0; i < t.l.size(); ++i) { const double e = t.l[i] * t.l[i] + t.r[i] * t.r[i]; ll += t.l[i] * t.l[i]; rr += t.r[i] * t.r[i]; lr += t.l[i] * t.r[i]; if (i < 0.1 * fs) e80 += e; }
        const double in = 0.02 * fs * 0.04 / 3 * 1.5 * 1.5 * 1.6 * 1.6 * std::pow (2000.0 / 2001.0, 2);           // what would come out if the effect had a gain of one
        const double level = db ((ll + rr) / 2 / in), r1 = rt (t.l, fs, 1000);
        std::printf ("%2d %-14s %5d %4d  %5.2f  %5.2f %5.2f %5.2f  %6.1f  %5.2f  %5.1f\n", n, pr.name, v.words(), v.steps(), pr.decay, r1, rt (t.l, fs, 100), rt (t.l, fs, 6000), level, lr / std::sqrt (ll * rr), db (e80 / (ll + rr - e80 + 1e-20)));
        if (table) std::printf ("trim %d %.3f\n", n, pr.trim * std::pow (10.0, (-1.0 - level) / 20));
        if (v.words() > 65536 || v.steps() > 64) { std::printf ("   does not fit in the machine\n"); ++bad; }
        if (! RackVerb::isBurst (n) && std::abs (r1 / pr.decay - 1) > 0.2) { std::printf ("   decay is off\n"); ++bad; }
        if (! table && std::abs (level + 1) > 1.0) { std::printf ("   level is off\n"); ++bad; }
    }
    std::printf ("EDIT A on the grand hall:"); for (double a : { 0.1, 0.3, 0.5, 0.7, 0.85 }) { auto p = of (0); p.editA = a; const double s = RackVerb::decayOf (0, a); std::printf ("  %.2f s -> %.2f", s, rt (hit (p, fs, 1.6 * s + 0.5).l, fs, 1000)); } std::printf ("\n");
    std::printf ("same decay at other rates:"); for (double q : { 44100.0, 88200.0, 96000.0, 192000.0 }) { const auto t = hit (of (0), q, 4); double e = 0; for (double x : t.l) e += x * x; std::printf ("  %.0f: %.2f s, %.1f dB", q, rt (t.l, q, 1000), db (e / q)); } { const auto t = hit (of (0), fs, 4); double e = 0; for (double x : t.l) e += x * x; std::printf ("  (48000: %.1f dB)\n", db (e / fs)); }
    {   // silence after the tail, straight path, full decay does not run away
        RackVerb v; auto p = of (0); v.set (p); v.prepare (fs); double l, r; for (int i = 0; i < 48000; ++i) { l = r = 0.3 * std::sin (i * 0.05); v.process (l, r); } double top = 0; for (int i = 0; i < 48000 * 8; ++i) { l = r = 0; v.process (l, r); if (i > 48000 * 7) top = std::max (top, std::abs (l)); } std::printf ("7 s after the end: %.1e V\n", top); bad += top > 1e-6;
        p = of (6); p.editA = 1; v.set (p); v.reset(); double e1 = 0, e2 = 0; unsigned q = 1; for (int i = 0; i < 48000 * 30; ++i) { q = q * 1664525u + 1013904223u; l = r = i < 48000 * 4 ? 3.0 * ((double) q / 2147483648.0 - 1.0) : 0.0; v.process (l, r); if (i > 48000 * 6 && i < 48000 * 8) e1 += l * l; if (i > 48000 * 26 && i < 48000 * 28) e2 += l * l; } std::printf ("20 s decay, hit hard: %.1f dB in 20 s\n", db (e2 / e1)); bad += e2 > e1;
        p = of (0); p.mix = 0; v.set (p); v.reset(); double a = 0; for (int i = 0; i < 48000; ++i) { l = r = 0.1 * std::sin (2 * kPi * 1000 * i / fs); v.process (l, r); if (i > 24000) a = std::max (a, l); } std::printf ("MIX 0: straight sound %.2f times\n", a / 0.1);
    }
    for (int n : { 0, 3, 23 }) for (double volts : { 0.03, 0.3 })
    {   // what the 16 bit words do to a tail: energy per second with and without them, after a plucked-like burst
        std::printf ("%-12s %.0f mV, 16 bits / fine:", RackVerb::program (n).name, volts * 1000); double e[2][5] {};
        for (int g = 0; g < 2; ++g) { RackVerb v; auto p = of (n); p.dry = 0; p.mix = 1; p.grain = g == 0; v.set (p); v.prepare (fs); for (int i = 0; i < 48000 * 5; ++i) { const double t = i / fs; double l = volts * std::exp (-t * 8) * (std::sin (t * 1382) + 0.5 * std::sin (t * 2764) + 0.3 * std::sin (t * 4146)), r = l; v.process (l, r); e[g][i / 48000] += l * l; } }
        for (int k = 0; k < 5; ++k) std::printf ("  %.0f / %.0f", db (e[0][k] / fs), db (e[1][k] / fs)); std::printf (" dBV\n");
    }
    {   // turning everything while a low note sounds: the biggest step between two samples, against the note alone
        for (int what = 0; what < 4; ++what) { RackVerb v; auto p = of (what == 3 ? 14 : 0); p.dry = 0; p.mix = 1; v.set (p); v.prepare (fs); double last = 0, before = 0, during = 0; for (int i = 0; i < 48000 * 4; ++i) { if (i >= 96000 && i % 256 == 0) { const double u = 0.5 + 0.5 * std::sin (i * 0.0001); if (what == 0) p.editA = u; if (what == 1) p.editB = 0.5 + 0.5 * u; if (what == 2) p.program = (i / 12000) % 30; if (what == 3) p.editA = u; v.set (p); } double l = 0.3 * std::sin (i * 0.02), r = l; v.process (l, r); if (i > 48000) { double& m = i < 96000 ? before : during; m = std::max (m, std::abs (l - last)); } last = l; } static const char* names[] { "EDIT A", "EDIT B", "programs", "EDIT A, gated" }; std::printf ("moving %s: steps of %.3f V, %.3f before\n", names[what], during, before); }
    }
    for (double q : { 44100.0, 96000.0, 192000.0 }) { RackVerb v; v.set (of (0)); v.prepare (q); const auto t0 = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < (int) q * 4; ++i) { double l = 0.2 * std::sin (i * 0.03), r = l; v.process (l, r); s += l; } std::printf ("cost at %.0f: %.2f %% (%g)\n", q, 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), s); }
    std::printf (bad ? "%d WRONG\n" : "all right\n", bad); return bad != 0;
}
