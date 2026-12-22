// SP0RTSM4N circuit checks: idle voltages against those on the schematic, levels, tremolo, reverb, sample rate, abuse.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_sportsman.cpp -o test_sportsman
#include "../Source/dsp/SportsmanAmp.h"
#include <chrono>
#include <cstdio>
using decade::SportsmanAmp;
using P = SportsmanAmp::Params;
static const double pi = 3.14159265358979;
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
static double gain (P p, double fs, double f, double in = 0.001)
{
    SportsmanAmp a; a.setParams (p); a.prepare (fs);
    const int n = (int) (0.35 * fs), m = (int) (std::round (0.1 * f) / f * fs);
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) { const double y = a.process (in * std::sin (2 * pi * f * i / fs)); if (i >= n - m) { re += y * std::cos (2 * pi * f * i / fs); im += y * std::sin (2 * pi * f * i / fs); } }
    return dB (2.0 / m * std::hypot (re, im) / in);
}

int main()
{
    int bad = 0;
    auto check = [&] (bool ok, const char* what) { if (! ok) { ++bad; printf ("  <-- %s\n", what); } };
    {
        SportsmanAmp a; a.setParams (P()); a.prepare (96000);
        double osc = 0; for (int i = 0; i < 192000; ++i) { a.process (0); osc += a.report().oscP / 192000; }
        auto r = a.report();
        // the drawing's preamp plate voltages look like readings of a meter that loads the 270k plates, so the limit is 30 % there
        struct { const char* n; double got, chart, tol; } t[] { { "plates (D)", r.D, 370, 5 }, { "screens (C)", r.C, 320, 5 }, { "node G", r.G, 280, 5 }, { "node F", r.F, 250, 10 },
            { "6L6 cathodes", r.vkP, 23, 10 }, { "V4b plate", r.v4bp, 170, 10 }, { "V5a plate", r.v5ap, 120, 15 }, { "V5b plate", r.v5bp, 150, 10 }, { "V5b cathode", r.v5bk, 1.5, 10 },
            { "V4a plate", r.v4ap, 170, 30 }, { "V4a cathode", r.v4ak, 2, 15 }, { "V1b plate", r.v1p, 90, 30 }, { "V2b plate", r.v2p, 90, 30 }, { "V2b cathode", r.v2k, 0.9, 10 }, { "V1a plate (mean)", osc, 150, 15 } };
        for (auto& x : t) { const double e = 100 * (x.got / x.chart - 1); printf ("%-17s %7.2f  drawing %6.1f  %+5.1f %%\n", x.n, x.got, x.chart, e); check (std::abs (e) <= x.tol, "voltage"); }
    }
    printf ("\nresponse, volume 5 (dB): STANDARD tone 0 / 5 / 10, TREM-REV 0 / 5 / 10, TREM-REV 5 at 192 kHz\n");
    for (double f : { 60., 100., 200., 400., 800., 1600., 3200., 6400. })
    {
        double v[7]; int k = 0;
        for (int ch = 0; ch < 2; ++ch) for (double t : { 0., .5, 1. }) { P p; p.stdIn = ! ch; p.fxIn = ch; p.stdTone = p.tone = t; v[k++] = gain (p, 96000, f); }
        v[6] = gain (P(), 192000, f);
        printf ("%6.0f ", f); for (double x : v) printf (" %6.1f", x); printf ("\n");
        check (f > 4000 || std::abs (v[6] - v[4]) < 1.0, "sample rate");
    }
    {
        P p; p.stdIn = true; const double both = gain (p, 96000, 1000); p.flip = true; const double flip = gain (p, 96000, 1000);
        printf ("\nboth channels at 1 kHz: as in the amp %.1f dB, STANDARD turned over %.1f dB\n", both, flip); check (flip > both, "phase");
    }
    for (double sp : { 0.0, 0.5, 1.0 })
    {
        P p; p.speed = sp; p.intensity = 1; SportsmanAmp a; a.setParams (p); a.prepare (96000);
        int n = 0, first = 0, last = 0; double prev = 0, lo = 1e9, hi = 0;
        for (int b = 0; b < 300; ++b)
        {
            double m = 0; for (int i = 0; i < 960; ++i) m = std::max (m, std::abs (a.process (0.02 * std::sin (2 * pi * 500 * (b * 960 + i) / 96000.))));
            const double l = a.tremolo(); if (b > 50) { lo = std::min (lo, m); hi = std::max (hi, m); if (prev < 0 && l >= 0) { if (n++ == 0) first = b; last = b; } } prev = l;
        }
        const double hz = (n - 1) * 100.0 / (last - first);
        printf ("tremolo speed %2.0f: %.1f Hz, depth %.1f dB\n", sp * 10, hz, dB (hi / lo)); check (hz > 3 && hz < 9 && hi / lo > 2, "tremolo");
    }
    {   // reverb: a click, tail level per half second; the foot switch must leave none
        for (bool on : { true, false })
        {
            P p; p.reverb = 0.8; p.reverbOn = on; SportsmanAmp a, b; a.setParams (p); a.prepare (96000); p.reverbOn = false; b.setParams (p); b.prepare (96000);
            printf ("reverb %s:", on ? "on " : "off"); double e[6] {};
            for (int i = 0; i < 288000; ++i) { const double x = i < 4800 ? 0.1 * std::sin (i * 0.05) : 0.0, d = a.process (x) - b.process (x); e[i / 48000] = std::max (e[i / 48000], std::abs (d)); }
            for (double x : e) printf (" %.4f", x);
            printf (" V\n");
            check (on ? e[0] > 0.02 && e[4] < 0.03 * e[0] : e[0] < 1e-9, "reverb");
        }
    }
    {   // standby
        P p; SportsmanAmp a; a.setParams (p); a.prepare (96000); double m[3] {};
        for (int i = 0; i < 288000; ++i) { if (i % 64 == 0) { p.standby = i >= 96000 && i < 192000; a.setParams (p); } const double y = std::abs (a.process (0.05 * std::sin (i * 0.0144))); if (i % 96000 > 48000) m[i / 96000] = std::max (m[i / 96000], y); }
        printf ("standby: %.3f -> %.5f -> %.3f V\n", m[0], m[1], m[2]); check (m[1] < 0.01 * m[0] && std::abs (m[2] / m[0] - 1) < 0.05, "standby");
    }
    {   // abuse: huge input, every control jumping
        SportsmanAmp a; a.setParams (P()); a.prepare (96000); double mx = 0; unsigned r = 1; auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 12) / 1048576.; };
        for (int i = 0; i < 480000; ++i)
        {
            if (i % 64 == 0) { P p { rnd(), rnd(), rnd(), rnd(), rnd(), rnd(), rnd(), rnd() > .5, rnd() > .5, rnd() > .5, rnd() > .5, rnd() > .5, rnd() > .5, rnd() > .5, rnd() > .8 }; a.setParams (p); }
            const double y = a.process ((i / 9600) % 2 ? 16.0 * (2 * rnd() - 1) : 10 * std::sin (i * 0.005)); if (! std::isfinite (y)) ++bad; mx = std::max (mx, std::abs (y));
        }
        printf ("abuse: max %.1f V, D %.0f\n", mx, a.supply()); check (mx < 80, "abuse");
    }
    {
        P p; p.stdIn = true; p.volume = p.stdVolume = 1; p.reverb = p.intensity = .5; SportsmanAmp a; a.setParams (p); a.prepare (96000); auto t = std::chrono::steady_clock::now(); double z = 0;
        for (int i = 0; i < 960000; ++i) z += a.process (0.4 * std::sin (i * 0.0144));
        printf ("cpu at 96 kHz, both channels cranked: %.1f %%  (%g)\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), z * 0);
    }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
