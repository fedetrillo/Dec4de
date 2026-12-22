// MV4LV3 circuit checks: bias, gains, tone controls, power, output impedance, reverb, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_mvalve.cpp -o test_mvalve
#include "../Source/dsp/MvalveAmp.h"
#include <chrono>
#include <cstdio>
using decade::MvalveAmp;
static const double w0 = 6.283185307179586;
static MvalveAmp::Params knobs (int ch, double g, double m, double h, double mid, double l)
{
    MvalveAmp::Params p; p.tube = ch & 1; p.clean = ch & 2; p.drive = p.vol = g; p.master = m; p.hi1 = p.hi2 = h; p.mid1 = p.mid2 = mid; p.lo1 = p.lo2 = l; return p;
}
static void set (MvalveAmp& a, const MvalveAmp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (MvalveAmp& a, double fs, double f, double in, double secs = 0.1)
{
    a.reset(); const int per = std::max (2, (int) std::lround (secs * f)), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    MvalveAmp a; a.setParams (knobs (3, 0.5, 0.5, 0.5, 0.5, 0.5));
    const auto tp = std::chrono::steady_clock::now(); a.prepare (96000); printf ("  prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report(); printf ("  valve supply %.1f V, plates %.1f / %.1f, grids %.3f / %.3f; rails %.1f; idle %.0f mA; idle output %.5f V\n", r.B, r.p1, r.p2, r.g1, r.g2, r.up, 1e3 * r.ib, drift);
    check (drift < 0.02 && r.p1 > 10 && r.p1 < 40, "bias");
    for (int ch : { 1, 2 })
    {
        printf ("  %s, gain at 1 kHz by %s:", ch == 1 ? "TUBE" : "CLEAN", ch == 1 ? "DRIVE" : "VOL"); for (double v : { 0., 0.1, 0.3, 0.5, 0.7, 0.9, 1. }) { set (a, knobs (ch, v, 0.5, 0.5, 0.5, 0.5)); printf (" %.1f:%.1f", v, sine (a, 96000, 1000, 1e-4).dB); } printf (" dB\n");
        auto curve = [&] (const char* n, double h, double m, double l) { set (a, knobs (ch, 0.4, 0.4, h, m, l)); printf ("  %-10s", n); for (double f : { 40., 80., 150., 300., 600., 1200., 2500., 5000., 10000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 1e-4).dB); printf ("\n"); };
        curve ("noon", .5, .5, .5); curve ("hi 10", 1, .5, .5); curve ("hi 0", 0, .5, .5); curve ("mid 10", .5, 1, .5); curve ("mid 0", .5, 0, .5); curve ("lo 10", .5, .5, 1); curve ("lo 0", .5, .5, 0);
    }
    for (int ch : { 1, 2 }) { set (a, knobs (ch, 0.5, 1, 0.5, 0.5, 0.5)); printf ("  %s at noon, MASTER 10, 700 Hz:", ch == 1 ? "TUBE" : "CLEAN"); for (double x : { 0.003, 0.01, 0.03, 0.1, 0.3, 1. }) { const auto l = sine (a, 96000, 700, x); printf ("  %.3f V: %.1f W %.1f %%", x, l.rms * l.rms / 8, l.thd); } printf ("\n"); }
    // power into 8 ohm, and what the output looks like from the speaker
    MvalveAmp p8; p8.load = 8; p8.prepare (96000); set (p8, knobs (2, 0.6, 1, 1, 1, 1));
    double best = 0; for (double x : { 0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.6 }) { const auto l = sine (p8, 96000, 3000, x, 0.4); if (l.thd < 5) best = l.rms * l.rms / 8; printf ("  %.3f V in: %5.1f W, THD %5.2f %%, rails %.1f V\n", x, l.rms * l.rms / 8, l.thd, p8.supply()); }
    printf ("  about %.0f W under 5 %%\n", best); check (best > 70 && best < 130, "power");
    { const double v8 = sine (p8, 96000, 1000, 0.002).rms; p8.load = 16; const double v16 = sine (p8, 96000, 1000, 0.002).rms; printf ("  output impedance %.2f ohm\n", 1.0 / (2.0 * v8 / v16 - 1.0) * 0 + (v16 - v8) / (v8 / 8 - v16 / 16)); }
    for (double rv : { 0.3, 0.5, 1. }) { auto p = knobs (2, 0.4, 0.5, 0.5, 0.5, 0.5); p.reverb = rv; set (a, p); unsigned q = 1; double d = 0, w = 0, l = 0, z = 0; for (int i = 0; i < 192000; ++i) { q = q * 1664525u + 1013904223u; z += 0.15 * ((q >> 12) / 1048576. * 2 - 1 - z); const double y = a.process (i < 24000 ? 0.05 * z : 0); (i < 24000 ? d : i < 43200 ? w : l) += y * y * (i >= 24000 && i < 28800 ? 0 : 1); } printf ("  reverb %.1f: tail %.1f dB under the note\n", rv, 10 * std::log10 (d / 24000 / (w / 14400 + 1e-15))); }
    MvalveAmp hq; hq.prepare (192000); for (auto* x : { &a, &hq }) set (*x, knobs (3, 0.4, 0.5, 0.6, 0.5, 0.6)); printf ("  96 / 192 kHz:");
    for (double f : { 80., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, 96000, f, 1e-4).dB, y = sine (hq, 192000, f, 1e-4).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1, "sample rate"); } printf ("\n");
    double mx = 0; unsigned q = 7; bool fin = true; auto p = knobs (3, 1, 1, 1, 1, 1); p.reverb = 1; set (a, p);
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.drive = p.vol = (q >> 8 & 255) / 255.; p.master = (q >> 16 & 255) / 255.; p.hi1 = p.lo2 = (q >> 24) / 255.; p.mid1 = p.hi2 = 1 - p.hi1; p.lo1 = p.master; p.tube = (i / 9000) % 3; p.clean = (i / 9000 + 1) % 3; a.setParams (p); }
        q = q * 1664525u + 1013904223u; const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
    }
    printf ("  abuse: max %.1f V, rails %.1f\n", mx, a.supply()); check (fin && mx < 60, "abuse");
    for (int ch : { 1, 2, 3 }) { p = knobs (ch, 0.6, 0.6, 0.5, 0.5, 0.5); p.reverb = 0.4; set (a, p); const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001)); printf ("  CPU at 96 kHz, channels %d: %.1f %%  (%g)\n", ch, 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0); }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
