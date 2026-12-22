// THUND3R circuit checks: idle voltages against the chart on the schematic, levels, tone, sag, sample rate.
//   g++ -O2 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_thunder.cpp -o test_thunder
#include "../Source/dsp/ThunderAmp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using decade::ThunderAmp;
static const double pi = 3.14159265358979;

struct Meas { double fund, h2, h3, h4, h5, peak, D, vk; };
static Meas sine (double fs, double f, double amp, double vol, double tone, double secs = 0.5)
{
    ThunderAmp a; a.setParams ({ vol, tone }); a.prepare (fs);
    const int n = (int) (secs * fs), m = (int) (std::round (0.1 * f) / f * fs), n0 = n - m;
    double re[6] {}, im[6] {}; Meas r {};
    for (int i = 0; i < n; ++i)
    {
        const double y = a.process (amp * std::sin (2 * pi * f * i / fs));
        if (i < n0) continue;
        r.peak = std::max (r.peak, std::abs (y)); r.D += a.supply() / m; r.vk += a.report().vkP / m;
        for (int k = 1; k < 6; ++k) { re[k] += y * std::cos (2 * pi * f * k * i / fs); im[k] += y * std::sin (2 * pi * f * k * i / fs); }
    }
    auto mag = [&] (int k) { return 2.0 / m * std::hypot (re[k], im[k]); };
    r.fund = mag (1); r.h2 = mag (2); r.h3 = mag (3); r.h4 = mag (4); r.h5 = mag (5); return r;
}
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }

int main()
{
    int bad = 0;
    {
        ThunderAmp a; a.prepare (96000);
        double mx = 0; for (int i = 0; i < 96000; ++i) mx = std::max (mx, std::abs (a.process (0)));
        auto r = a.report();
        struct { const char* n; double got, chart; } t[] { { "V1 plate", r.v1p, 247 }, { "V1 cathode", r.v1k, 2.2 }, { "V2a plate", r.v2ap, 172 }, { "V2a cathode", r.v2ak, 1.5 },
            { "V2b plate", r.v2bp, 210 }, { "V2b cathode", r.v2bk, 2.0 }, { "6L6 cathodes", r.vkP, 31.5 }, { "screens (C)", r.C, 412 }, { "plates (D)", r.D, 420 } };
        for (auto& x : t) { const double e = 100 * (x.got / x.chart - 1); printf ("%-14s %7.2f  chart %6.1f  %+5.1f %%\n", x.n, x.got, x.chart, e); bad += std::abs (e) > 12; }
        printf ("node B %.1f  node A %.1f   plate currents %.1f / %.1f mA   screens %.1f mA   idle offset/drift %.4f V\n", r.B, r.A, 1e3 * r.i1, 1e3 * r.i2, 1e3 * r.is, mx);
    }
    printf ("\nlevel, 220 Hz (volume, input V -> speaker V peak, harmonics dB, plates V)\n");
    for (double vol : { 0.3, 0.5, 0.7, 1.0 }) for (double in : { 0.05, 0.2, 0.5 })
    {
        auto m = sine (96000, 220, in, vol, 0.5);
        printf ("  vol %4.1f in %.2f  pk %5.1f  (%4.1f W) h2 %5.1f h3 %5.1f h4 %5.1f h5 %5.1f  D %.0f vk %.1f\n", vol * 10, in, m.peak, m.fund * m.fund / 16, dB (m.h2 / m.fund), dB (m.h3 / m.fund), dB (m.h4 / m.fund), dB (m.h5 / m.fund), m.D, m.vk);
    }
    printf ("\nsmall-signal response at volume 5 (dB), TONE 0 / 5 / 10, and TONE 5 at 384 kHz\n");
    for (double f : { 40., 60., 80., 100., 150., 220., 400., 700., 1000., 2000., 3000., 5000., 8000., 12000. })
    {
        const double a = 0.001;
        const double t0 = dB (sine (96000, f, a, .5, 0, .4).fund / a), t5 = dB (sine (96000, f, a, .5, .5, .4).fund / a), t1 = dB (sine (96000, f, a, .5, 1, .4).fund / a), hi = dB (sine (384000, f, a, .5, .5, .4).fund / a);
        printf ("  %6.0f  %6.1f %6.1f %6.1f   %6.1f\n", f, t0, t5, t1, hi);
        bad += f <= 5000 && std::abs (t5 - hi) > 1.0;
    }
    {   // abuse: huge input, knob jumps
        ThunderAmp a; a.prepare (96000); double mx = 0; unsigned r = 1;
        for (int i = 0; i < 960000; ++i) { if (i % 64 == 0) { r = r * 1664525u + 1013904223u; a.setParams ({ (r >> 8 & 255) / 255., (r >> 16 & 255) / 255. }); }
            r = r * 1664525u + 1013904223u; const double y = a.process ((i / 9600) % 2 ? 16.0 * ((r >> 12) / 1048576. * 2 - 1) : 10 * std::sin (i * 0.005)); if (! std::isfinite (y)) ++bad; mx = std::max (mx, std::abs (y)); }
        printf ("\nabuse: max %.1f V, D %.0f\n", mx, a.supply()); bad += mx > 80;
    }
    {   // STANDBY: the note must die away without jumps, and come back to the same level and voltages
        ThunderAmp a; ThunderAmp::Params p { .5, .7 }; a.setParams (p); a.prepare (96000);
        printf ("standby (peak V per 250 ms):");
        double before = 0, after = 0;
        for (int b = 0; b < 32; ++b)
        {
            p.standby = b >= 4 && b < 12; a.setParams (p); double mx = 0;
            for (int i = 0; i < 24000; ++i) mx = std::max (mx, std::abs (a.process (0.1 * std::sin ((b * 24000 + i) * 0.0144))));
            printf (" %.1f", mx); if (b == 3) before = mx; if (b == 31) after = mx; if (b == 11) bad += mx > 0.2 * before; bad += b > 3 && mx > 1.5 * before;
        }
        printf ("  D %.0f\n", a.supply()); bad += std::abs (after / before - 1) > 0.05;
    }
    {
        ThunderAmp a; a.setParams ({ 1, .5 }); a.prepare (96000); auto t = std::chrono::steady_clock::now(); double z = 0;
        for (int i = 0; i < 960000; ++i) z += a.process (0.4 * std::sin (i * 0.0144));
        printf ("cpu at 96 kHz, cranked: %.1f %%  (%g)\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), z * 0);
    }
    printf (bad ? "FAILED (%d)\n" : "OK\n", bad);
    return bad != 0;
}
