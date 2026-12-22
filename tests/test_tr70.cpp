// C4MER4N0 S3V3N7Y circuit checks: bias, gains, tone controls, power, reverb, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_tr70.cpp -o test_tr70
#include "../Source/dsp/Tr70Amp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::Tr70Amp;
static const double w0 = 6.283185307179586;
static Tr70Amp::Params knobs (int ch, double v, double b, double m, double t)
{
    Tr70Amp::Params p; for (int c = 0; c < 2; ++c) { p.in[c] = ch & (1 << c); p.vol[c] = v; p.bass[c] = b; p.medium[c] = m; p.treble[c] = t; } return p;
}
static void set (Tr70Amp& a, const Tr70Amp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
static Level sine (Tr70Amp& a, double fs, double f, double in, double secs = 0.2)
{
    a.reset(); const int per = (int) std::lround (secs * f), n = (int) std::lround (per / f * fs); double re = 0, im = 0, e = 0;
    for (int i = 0; i < 2 * n; ++i) { const double y = a.process (in * std::sin (w0 * f * i / fs)); if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); e += y * y; } }
    const double A = 2 * std::hypot (re, im) / n; e /= n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    Tr70Amp a; a.setParams (knobs (3, 0.5, 0.5, 0.5, 0.5));
    const auto tp = std::chrono::steady_clock::now(); a.prepare (96000); printf ("  prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report(); printf ("  Qa4 collector %.1f V, emitter %.2f; Qa3 collector %.1f, emitter %.2f; supply %.1f; idle output %.5f V\n", r.c2, r.e2, r.c3, r.e3, r.up, drift);
    check (drift < 0.01 && r.c2 > 5 && r.c2 < 13 && r.c3 > 5 && r.c3 < 16.5, "bias");
    for (int ch : { 1, 2 })
    {
        printf ("  channel %d, gain at 1 kHz by VOLUME:", ch); for (double v : { 0., 0.1, 0.3, 0.5, 0.7, 0.9, 1. }) { set (a, knobs (ch, v, 0.5, 1, 0.5)); printf (" %.1f:%.1f", v, sine (a, 96000, 1000, 1e-3).dB); } printf (" dB\n");
        auto curve = [&] (const char* n, double b, double m, double t) { set (a, knobs (ch, 0.5, b, m, t)); const double z = sine (a, 96000, 300, 1e-3).dB; printf ("  %-10s", n); for (double f : { 40., 80., 150., 300., 600., 1100., 2000., 4000., 8000., 15000. }) printf (" %5.0f:%+5.1f", f, sine (a, 96000, f, 1e-3, 0.1).dB); printf ("\n"); (void) z; };
        curve ("flat", 0.5, 1, 0); curve ("noon", 0.5, 0.5, 0.5); curve ("bass 10", 1, 0.5, 0.5); curve ("bass 0", 0, 0.5, 0.5); curve ("medium 0", 0.5, 0, 0.5); curve ("medium 10", 0.5, 1, 0.5); curve ("treble 0", 0.5, 0.5, 0); curve ("treble 10", 0.5, 0.5, 1);
    }
    set (a, knobs (2, 1, 0.5, 1, 0.3));
    for (double x : { 0.003, 0.01, 0.03, 0.05, 0.07, 0.08, 0.1, 0.2, 0.5 }) { const auto l = sine (a, 96000, 1000, x, 0.5); double pk = 0; a.reset(); for (int i = 0; i < 960; ++i) pk = std::max (pk, std::abs (a.process (x * std::sin (w0 * 1000 * i / 96000.)))); printf ("  %.3f V in: %5.1f W, THD %5.2f %%, first cycles %5.1f W, supply %.1f V\n", x, l.rms * l.rms / 4, l.thd, pk * pk / 8, a.supply()); }
    // reverb against dry, noise bursts
    for (int sd : { 0, 1, 2 }) { double e[2] {}; for (double rv : { 0., 0.5, 1. }) { auto p = knobs (sd == 0 ? 1 : 2, 0.5, 0.5, 0.5, 0.5); p.reverb = rv; p.send = sd; set (a, p); unsigned q = 1; double d = 0, w = 0, z = 0; for (int i = 0; i < 96000; ++i) { q = q * 1664525u + 1013904223u; z += 0.15 * ((q >> 12) / 1048576. * 2 - 1 - z); const double y = a.process (i < 24000 ? 0.05 * z : 0); (i < 24000 ? d : i > 28800 ? w : e[1]) += y * y; } printf ("  reverb %.1f, selector %d: tail %.1f dB under the note\n", rv, sd, 10 * std::log10 (d / 24000 / (w / 67200 + 1e-15))); } }
    Tr70Amp hq; hq.prepare (192000); for (auto* x : { &a, &hq }) set (*x, knobs (3, 0.5, 0.6, 0.5, 0.6)); printf ("  96 / 192 kHz:");
    for (double f : { 80., 200., 500., 1200., 3000., 6000., 10000. }) { const double x = sine (a, 96000, f, 5e-4).dB, y = sine (hq, 192000, f, 5e-4).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1, "sample rate"); } printf ("\n");
    double mx = 0; unsigned q = 7; bool fin = true; auto p = knobs (3, 1, 1, 1, 1); p.reverb = 1; set (a, p);
    for (int i = 0; i < 480000; ++i)
    {
        if (i % 256 == 0) { q = q * 1664525u + 1013904223u; for (int c = 0; c < 2; ++c) { p.vol[c] = (q >> 8 & 255) / 255.; p.treble[c] = (q >> 16 & 255) / 255.; p.bass[c] = 1 - p.treble[c]; p.in[c] = (i / 9000 + c) % 3; } p.sfera = q & 64; p.fast = q & 128; p.low = q & 32; p.send = i / 5000 % 3; a.setParams (p); }
        q = q * 1664525u + 1013904223u; const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); fin = fin && std::isfinite (y); mx = std::max (mx, std::abs (y));
    }
    printf ("  abuse: max %.1f V\n", mx); check (fin && mx < 31, "abuse");
    for (int ch : { 1, 2, 3 }) { p = knobs (ch, 0.6, 0.5, 0.5, 0.5); p.reverb = 0.4; p.sfera = true; set (a, p); const auto t0 = std::chrono::steady_clock::now(); double sink = 0; for (int i = 0; i < 480000; ++i) sink += a.process (0.2 * std::sin (i * 0.02) * std::sin (i * 0.0001)); printf ("  CPU at 96 kHz, inputs %d: %.1f %%  (%g)\n", ch, 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), sink * 0); }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad); return bad != 0;
}
