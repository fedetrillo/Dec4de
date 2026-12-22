// FUTUR4M4 (small British class A head for bass): idle voltages, gains, knobs, power, response, recovery, stability, speed.
//   g++ -std=c++17 -O3 -fno-math-errno -ffp-contract=fast -o t tests/test_futurama.cpp && ./t
#include "../Source/dsp/FuturamaAmp.h"
#include <chrono>
#include <cstdio>
using decade::FuturamaAmp;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static constexpr double pi2 = 6.283185307179586;
struct Tone { double rms, thd, h2, h3; };
static Tone sine (FuturamaAmp& a, double fs, double f, double v, double wait = 0.4)
{
    const int per = (int) std::lround (fs / f), n = per * std::max (4, (int) (0.1 * f)); f = fs / per;
    for (int i = 0; i < std::max (n, (int) (wait * fs)) / per * per; ++i) a.process (v * std::sin (pi2 * f * i / fs));
    double c[10] {}, d[10] {}, sum = 0, sq = 0;
    for (int i = 0; i < n; ++i)
    {
        const double y = a.process (v * std::sin (pi2 * f * i / fs)); sum += y; sq += y * y;
        for (int k = 1; k < 10; ++k) { c[k] += y * std::cos (pi2 * k * f * i / fs); d[k] += y * std::sin (pi2 * k * f * i / fs); }
    }
    double hh = 0; for (int k = 2; k < 10; ++k) hh += c[k] * c[k] + d[k] * d[k];
    const double one = std::hypot (c[1], d[1]);
    return { std::sqrt (std::max (0.0, sq / n - sum * sum / n / n)), std::sqrt (hh) / one, std::hypot (c[2], d[2]) / one, std::hypot (c[3], d[3]) / one };
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }

int main()
{
    const double fs = 96000;
    FuturamaAmp a; FuturamaAmp::Params p;
    auto t0 = std::chrono::steady_clock::now(); a.prepare (fs);
    std::printf ("prepare %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1e3);
    const auto r = a.report();
    std::printf ("idle: supply %.0f / %.0f / %.0f V; V1a plate %.0f cathode %.2f; V1b plate %.0f cathode %.2f; EL84 plate %.0f, cathode %.2f, %.1f + %.1f mA\n",
                 r.D, r.S, r.P, r.v1p, r.v1k, r.v2p, r.v2k, r.plate, r.k, r.ip * 1e3, r.is * 1e3);
    check (r.ip > 0.040 && r.ip < 0.055 && r.k > 6.3 && r.k < 8.3 && r.S > 240 && r.S < 275, "the EL84 sits near the data sheet's class A point");
    check (r.plate * r.ip < 12.5, "the EL84 is inside its 12 W");
    { double m = 0; for (int i = 0; i < 48000; ++i) m = std::max (m, std::abs (a.process (0))); std::printf ("drift at rest %.2g V\n", m); check (m < 2e-3, "quiet at rest"); }

    std::printf ("VOLUME 5, TONE 5, 200 Hz\n   in V      W     THD    2nd    3rd   supply\n");
    for (double x : { 0.01, 0.03, 0.05, 0.1, 0.2, 0.5, 1.0, 3.0 })
    { auto t = sine (a, fs, 200, x); std::printf ("  %5.2f  %6.2f  %5.1f%%  %5.1f  %5.1f  %6.0f\n", x, t.rms * t.rms / 15, 100 * t.thd, 100 * t.h2, 100 * t.h3, a.supply()); }
    {
        double best = 0; p = {}; p.tone = 1; a.setParams (p); a.reset();
        for (double x = 0.01; x < 1; x *= 1.08) { auto t = sine (a, fs, 400, x); if (t.thd > 0.10) break; best = t.rms * t.rms / 15; }
        std::printf ("power at 10%% distortion: %.1f W (into a speaker that dips to 13.6 ohm there; sold as 6 W)\n", best); check (best > 3.0 && best < 7.5, "power");
    }
    std::printf ("response, dB against 400 Hz at noon\n      f    noon     T0    T10    V10     V2   both\n");
    FuturamaAmp::Params q[6]; q[1].tone = 0; q[2].tone = 1; q[3].volume1 = 1; q[4].volume1 = 0.2; q[5].input = FuturamaAmp::both;
    double ref = 0;
    for (double f : { 400.0, 30.0, 41.0, 60.0, 80.0, 120.0, 200.0, 400.0001, 800.0, 1500.0, 3000.0, 6000.0, 10000.0 })
    {
        if (ref != 0) std::printf ("%7.0f", f);
        for (auto& x : q) { a.setParams (x); a.reset(); const double m = sine (a, fs, f, 0.0005, 0.2).rms; if (ref == 0) { ref = m; break; } std::printf (" %6.1f", db (m / ref)); }
        if (ref != 0) std::printf ("\n");
    }
    {   // the empty input's knob loads the one in use, and the two inputs are the same
        auto lev = [&] (FuturamaAmp::Params x) { a.setParams (x); a.reset(); return sine (a, fs, 400, 0.0005, 0.2).rms; };
        FuturamaAmp::Params x; x.volume2 = 0; const double z = lev (x); x.volume2 = 0.8; const double o = lev (x);
        x = {}; x.input = FuturamaAmp::input2; const double two = lev (x);
        std::printf ("VOLUME 2 from 0 to 8 with nothing in input 2: %+.1f dB\n", db (o / z)); check (db (o / z) > 1, "the empty input loads the other");
        check (std::abs (db (two / ref)) < 0.01, "inputs 1 and 2 alike");
        x = {}; x.volume1 = x.volume2 = 0; check (lev (x) < ref * 0.003, "silent with the volume down");
    }
    for (double f : { 41.0, 82.0, 200.0 }) { p = {}; p.volume1 = 0.7; a.setParams (p); a.reset(); auto t = sine (a, fs, f, 0.1); std::printf ("%4.0f Hz hard: %.1f W, 2nd %.0f%%, 3rd %.0f%%\n", f, t.rms * t.rms / 15, t.h2 * 100, t.h3 * 100); }
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })     // all on ten, hammered, then left alone
    {
        FuturamaAmp b; FuturamaAmp::Params m; m.volume1 = m.volume2 = m.tone = 1; m.input = FuturamaAmp::both; b.prepare (rate); b.setParams (m);
        double pk = 0, tail = 0; bool fin = true; const int half = (int) (rate / 120);
        for (int i = 0; i < (int) rate; ++i) { const double y = b.process ((i / half % 2 ? 1 : -1) * 5.0); pk = std::max (pk, std::abs (y)); fin = fin && std::isfinite (y); }
        for (int i = 0; i < (int) (3 * rate); ++i) { const double y = b.process (0); if (i > 2.5 * rate) tail = std::max (tail, std::abs (y)); }
        std::printf ("%6.0f Hz: peak %.1f V, after silence %.2g V\n", rate, pk, tail); check (fin && pk < 90 && tail < 0.05, "stable");
    }
    {
        double lv[2]; int k = 0; for (double rate : { 96000.0, 192000.0 }) { FuturamaAmp b; b.prepare (rate); lv[k++] = sine (b, rate, 1000, 0.1).rms; }
        std::printf ("96 against 192 kHz, driven: %.2f dB\n", db (lv[0] / lv[1])); check (std::abs (db (lv[0] / lv[1])) < 0.2, "the same at any rate");
    }
    {
        p = {}; p.volume1 = 0.8; a.setParams (p); a.reset(); t0 = std::chrono::steady_clock::now(); double acc = 0;
        for (int i = 0; i < (int) (2 * fs); ++i) acc += a.process (0.3 * std::sin (pi2 * 110 * i / fs));
        std::printf ("cpu %.1f%% of a core at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc * 0);
    }
    return bad;
}
