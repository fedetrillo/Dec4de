// SUPR3M circuit checks, both models: idle voltages against the drawings, power, stability, sample rate, abuse, switching.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_suprem.cpp -o test_suprem
#include "../Source/dsp/SupremAmp.h"
#include <cstdio>
#include <vector>
using decade::SupremAmp;
static const double w0 = 6.283185307179586;

static SupremAmp::Params knobs (double v, double b, double t, double m) { SupremAmp::Params p; p.volume = v; p.bass = b; p.treble = t; p.master = m; return p; }
struct Level { double peak, dB; };
static Level sine (SupremAmp& a, double fs, double f, double in, double secs = 0.3)
{
    a.reset(); const int n = (int) (secs * fs); double re = 0, im = 0, pk = 0;
    for (int i = 0; i < 2 * n; ++i)
    {
        const double y = a.process (in * std::sin (w0 * f * i / fs));
        if (i >= n) { re += y * std::cos (w0 * f * i / fs); im += y * std::sin (w0 * f * i / fs); pk = std::max (pk, std::abs (y)); }
    }
    return { pk, 20 * std::log10 (2 * std::hypot (re, im) / n / in + 1e-15) };
}

int main()
{
    int bad = 0;
    auto check = [&bad] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  ** %s\n", what); } };
    for (int m = 0; m < 2; ++m)
    {
        printf ("\n%s\n", m == 0 ? "SUPER 80" : "LUXOR 30");
        SupremAmp a; a.setModel (m); a.prepare (96000);
        double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
        const auto r = a.report();
        struct V { const char* n; double got, chart; };
        const std::vector<V> v = m == 0
            ? std::vector<V> { { "V1a plate", r.v1ap, 110 }, { "V1b plate", r.a, 207 }, { "V2b plate", r.b, 202 }, { "V3b plate", r.d1, 212 }, { "V4b plate", r.d2, 207 }, { "A", r.D, 473 }, { "B", r.S, 463 }, { "C", r.C, 290 } }
            : std::vector<V> { { "V1a plate", r.v1ap, 108 }, { "V2a plate", r.a, 185 }, { "V1b plate", r.b, 202 }, { "V1b cathode", r.bk, 74 }, { "V2b plate", r.d1, 186 }, { "V3b plate", r.d2, 189 }, { "V2b cathode", r.d1k, 1.4 }, { "A", r.D, 357 }, { "B", r.S, 342 }, { "C", r.C, 308 } };
        for (auto& x : v) { const double e = 100 * (x.got / x.chart - 1); printf ("  %-12s %6.1f  drawing %6.1f  %+5.1f %%\n", x.n, x.got, x.chart, e); check (std::abs (e) < 18, x.n); }
        printf ("  EL34 %.1f / %.1f mA at %.1f V, idle output %.4f V\n", 1e3 * r.i1, 1e3 * r.i2, r.bias, drift);
        check (drift < 0.02 && std::abs (r.i1 - r.i2) < 1e-3, "idle");

        a.setParams (knobs (0.8, 0.5, 0.6, 0.8));
        double e2 = 0; a.reset(); for (int i = 0; i < 96000; ++i) { const double y = a.process (0.3 * std::sin (w0 * 400 * i / 96000.)); if (i >= 48000) e2 += y * y / 48000; }
        printf ("  flat out: %.0f W\n", e2 / 8); check (m == 0 ? e2 / 8 > 45 && e2 / 8 < 110 : e2 / 8 > 25 && e2 / 8 < 60, "power");

        // everything up, no signal but a click: it has to die away at every rate the plugin uses
        for (double fs : { 88200., 96000., 192000. })
        {
            SupremAmp b; b.setModel (m); b.prepare (fs); double tail = 0;
            for (auto p : { knobs (1, 1, 1, 1), knobs (1, 0, 1, 1), knobs (0.5, 0.5, 0.5, 0.5) })
            { b.setParams (p); b.reset(); double mx = 0; for (int i = 0; i < (int) fs; ++i) { const double y = b.process (i < 8 ? 1e-3 : 0); if (i > 0.8 * fs) mx = std::max (mx, std::abs (y)); } tail = std::max (tail, mx); }
            printf ("  click at %.0f Hz, last 0.2 s: %.4f V\n", fs, tail); check (tail < 0.05, "self-oscillation");
        }
        SupremAmp h; h.setModel (m); h.prepare (192000);
        printf ("  response (dB) 96 / 192 kHz:");
        for (auto* x : { &a, &h }) x->setParams (knobs (0.3, 0.5, 0.5, 0.2));
        for (double f : { 80., 200., 500., 1200., 3000., 6000. })
        { const double x = sine (a, 96000, f, 5e-4, 0.2).dB, y = sine (h, 192000, f, 5e-4, 0.2).dB; printf ("  %.0f: %.1f/%.1f", f, x, y); check (std::abs (x - y) < 1.0, "sample rate"); }
        printf ("\n");

        double mx = 0; unsigned q = 7; auto p = knobs (1, 1, 1, 1); p.vibOn = true; p.vibrato = 1; p.hall = 1; a.reset();
        for (int i = 0; i < 480000; ++i)
        {
            if (i % 256 == 0) { q = q * 1664525u + 1013904223u; p.volume = (q >> 8 & 255) / 255.; p.treble = (q >> 16 & 255) / 255.; p.master = (q >> 24) / 255.; p.standby = (i / 48000) % 4 == 3; a.setParams (p); }
            q = q * 1664525u + 1013904223u;
            const double y = a.process ((i / 9600) % 2 ? 16.0 * ((q >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005));
            check (std::isfinite (y), "not finite"); mx = std::max (mx, std::abs (y));
        }
        printf ("  abuse: max %.0f V, A %.0f V\n", mx, a.supply()); check (mx < 120 && a.supply() > 50 && a.supply() < 520, "abuse");
        a.setModel (1 - m); a.setModel (m); a.setParams (knobs (0.5, 0.5, 0.5, 0.5));
        const double back = sine (a, 96000, 400, 0.02).peak; SupremAmp c; c.setModel (m); c.setParams (knobs (0.5, 0.5, 0.5, 0.5)); c.prepare (96000);
        const double fresh = sine (c, 96000, 400, 0.02).peak; printf ("  after switching models and back: %.3f V, fresh %.3f V\n", back, fresh); check (std::abs (back / fresh - 1) < 0.02, "model switch");
    }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
