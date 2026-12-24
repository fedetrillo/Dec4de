// S4NT4 B4RB4R4 (solid state bass head of 1985): gains, bands, contours, power, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_barbara.cpp && ./t
#include "../Source/dsp/BarbaraAmp.h"
#include <chrono>
#include <cstdio>
using decade::BarbaraAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;

struct Tone { double rms, thd; };
template <class Probe> static Tone sine (BarbaraAmp& a, double fs, double f, double v, Probe probe)
{
    const int per = (int) std::lround (fs / f), n = per * std::max (4, (int) (0.1 * f)); f = fs / per;
    for (int i = 0; i < std::max (n, (int) (0.3 * fs)) / per * per; ++i) a.process (v * std::sin (pi2 * f * i / fs));
    double c[10] {}, d[10] {}, sum = 0, sq = 0;
    for (int i = 0; i < n; ++i)
    {
        const double y = probe (a.process (v * std::sin (pi2 * f * i / fs))); sum += y; sq += y * y;
        for (int k = 1; k < 10; ++k) { c[k] += y * std::cos (pi2 * k * f * i / fs); d[k] += y * std::sin (pi2 * k * f * i / fs); }
    }
    double hh = 0; for (int k = 2; k < 10; ++k) hh += c[k] * c[k] + d[k] * d[k];
    return { std::sqrt (std::max (0.0, sq / n - sum * sum / n / n)), std::sqrt (hh / (c[1] * c[1] + d[1] * d[1])) };
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }

int main()
{
    const double fs = 96000; auto out = [] (double y) { return y; };
    static constexpr double f0[7] { 50, 100, 250, 500, 1000, 2000, 5000 };
    BarbaraAmp a; BarbaraAmp::Params flat; a.setParams (flat); a.prepare (fs);
    std::printf ("rails +%.1f -%.1f\n", a.report().vp, a.report().vn); check (std::abs (a.rails() - 75) < 2, "+/- 75 V at rest");
    auto eq = [&] (const BarbaraAmp::Params& p, double f) { a.setParams (p); return db (sine (a, fs, f, 0.001, [&] (double) { return a.report().eq; }).rms / (0.001 / std::sqrt (2.0))); };
    const double mid = eq (flat, 700);
    std::printf ("preamp gain %.1f dB\n", mid);
    for (double f : { 20.0, 60.0, 300.0, 4000.0, 12000.0 }) check (std::abs (eq (flat, f) - mid) < 0.1, "flat with every knob at noon");
    for (int k = 0; k < 7; ++k)
    {
        auto p = flat; p.band[k] = 1; const double up = eq (p, f0[k]) - mid; p.band[k] = 0; const double dn = eq (p, f0[k]) - mid;
        std::printf ("%5.0f Hz: %+.1f / %+.1f dB\n", f0[k], up, dn); check (std::abs (up - 15) < 0.6 && std::abs (dn + 15) < 0.6, "15 dB either way");
    }
    { auto p = flat; p.lo = 1; const double l = eq (p, 40) - mid; p.lo = 0; p.hi = 1; const double g = eq (p, 4000) - mid; p = flat; p.lo = p.band[0] = 1; const double b = eq (p, 45) - mid;
      std::printf ("contours: 40 Hz %+.1f, 4 kHz %+.1f; LO and the 50 Hz band together %+.1f\n", l, g, b); check (std::abs (l - 15) < 0.6 && std::abs (g - 15) < 0.6 && std::abs (b - 30) < 1.5, "contours as in the manual"); }
    std::printf ("curves, dB:\n       f  50+  100+  250+  500+   1k+   2k+   5k+   all+   all-    LO    HI\n");
    for (double f : { 20., 30., 40., 50., 70., 100., 150., 250., 350., 500., 700., 1000., 1500., 2000., 3000., 5000., 8000., 12000. })
    {
        std::printf ("%8.0f", f);
        for (int k = 0; k < 11; ++k) { auto p = flat; if (k < 7) p.band[k] = 1; else if (k < 9) for (auto& b : p.band) b = k == 7; else (k == 9 ? p.lo : p.hi) = 1; std::printf (" %5.1f", eq (p, f) - mid); }
        std::printf ("\n");
    }
    { auto p = flat; p.volume = 1; a.setParams (p); double w = 0, th = 0;
      for (double x = 0.05; x < 1; x *= 1.02) { auto t = sine (a, fs, 400, x, out); if (t.thd > 0.01) break; w = t.rms * t.rms / 4; th = x; }
      std::printf ("%.0f W into 4 ohm at 1%%, with %.2f V peak in at full volume; rails %.1f V\n", w, th, a.rails()); check (w > 360 && w < 440, "400 W"); }
    std::printf ("  in V    W (100 Hz, volume 5)   THD   rails   op-amps\n");
    for (double x : { 0.05, 0.1, 0.3, 0.6, 1.0, 1.5, 3.0 }) { a.setParams (flat); auto t = sine (a, fs, 100, x, out); auto r = a.report(); std::printf ("  %5.2f %7.1f %8.2f%% %6.1f  %.1f %.1f\n", x, t.rms * t.rms / 4, 100 * t.thd, a.rails(), r.first, r.eq); }
    for (double rate : { 44100.0, 96000.0, 192000.0 })       // everything on ten, hammered, then left alone
    {
        BarbaraAmp b; BarbaraAmp::Params m; m.volume = m.lo = m.hi = 1; for (auto& x : m.band) x = 1; b.setParams (m); b.prepare (rate);
        double pk = 0, tail = 0; bool fin = true; const int half = (int) (rate / 240);
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / half % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (3 * rate); ++i) { const double y = b.process (0); if (i > 2.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V\n", rate, pk, tail); check (fin && pk < 78 && tail < 0.05, "stable");
    }
    { auto p = flat; p.lo = p.hi = 1; p.volume = 0.8; a.setParams (p); const auto t0 = std::chrono::steady_clock::now(); double acc = 0;
      for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (0.5 * std::sin (pi2 * 110 * i / fs));
      std::printf ("cpu %.1f%% of a core at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc * 0); }
    return bad;
}
