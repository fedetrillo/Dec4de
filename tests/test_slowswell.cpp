// The attack-delay pedal: its calibration, how long each note takes to come up and to be ready for the next, SENS, dirt, cost.
// g++ -O2 -std=c++17 -o t tests/test_slowswell.cpp && ./t
#include "../Source/dsp/SlowSwell.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static constexpr double fs = 96000; using P = SlowSwell::Params;
static double db (double r) { return 20 * std::log10 (std::max (r, 1e-9)); }
struct Seen { double loss, third; };
static Seen steady (P p, double f, double pk)      // after two seconds: level of the note and its harmonics, in dB
{
    SlowSwell c; c.set (p); c.prepare (fs); double s[6] {}, k[6] {}; const int n = (int) (fs / 2);
    for (int i = 0; i < 5 * n; ++i) { const double t = 2 * kPi * f * i / fs, y = c.process (pk * std::sin (t)); if (i >= 4 * n) for (int h = 1; h < 6; ++h) { s[h] += y * std::sin (h * t); k[h] += y * std::cos (h * t); } }
    double d = 0; for (int h = 2; h < 6; ++h) d += s[h] * s[h] + k[h] * k[h]; const double a = std::hypot (s[1], k[1]); return { db (a * 2 / n / pk), db (std::sqrt (d) / a) };
}
int main()
{
    std::printf ("calibration, 1 kHz -20 dBm (110 mV peak): %.2f dB (Aion: -5)\n", steady ({ 0.6, 0.5, 0.5 }, 1000, 0.1096).loss);
    for (double t : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { std::printf ("TRIM %4.1f:", t * 10); for (double pk : { 0.02, 0.1, 0.3, 0.6 }) { const auto r = steady ({ 0.6, 0.5, t }, 220, pk); std::printf ("  %.0f mV %.1f dB, dirt %.0f", pk * 1000, r.loss, r.third); } std::printf ("\n"); }
    for (double t : { 0.0, 0.5, 1.0 }) for (double a : { 0.0, 0.25, 0.5, 0.75, 1.0 })      // a note of 3 s, 1 s of nothing with a trickle under it
    {
        SlowSwell c; c.set ({ 0.6, a, t }); c.prepare (fs); double e = 0, lv[400] {}, gate[400] {}; int n = 0;
        for (int i = 0; i < (int) (4 * fs); ++i) { const double x = (i < 3 * fs ? 0.1 : 1e-5) * std::sin (2 * kPi * 440 * i / fs), y = c.process (x); e = std::max (e, std::abs (y / (i < 3 * fs ? 0.1 : 1e-5))); if (i % 960 == 959) { gate[n] = c.gateVolts(); lv[n++] = e; e = 0; } }
        const double top = lv[298]; auto until = [&] (double r) { int k = 0; while (k < 299 && lv[k] < r * top) ++k; return 10 * k; }; int shut = 301; while (shut < 399 && gate[shut] < -1.65) ++shut;      // there the FET is down to 2k4
        std::printf ("TRIM %2.0f ATTACK %4.1f: first 10 ms %.1f dB, half at %d ms, 90 %% at %d ms; shut (-20 dB) %d ms after\n", t * 10, a * 10, db (lv[0]), until (0.5), until (0.9), 10 * (shut - 300));
    }
    for (double s : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { double lo = 1e-5, hi = 2; for (int k = 0; k < 12; ++k) { const double m = std::sqrt (lo * hi); (steady ({ s, 0.5, 0.5 }, 220, m).loss > -15 ? hi : lo) = m; } std::printf ("SENS %4.1f opens from %.2f mV\n", s * 10, hi * 1000); }
    SlowSwell c; c.set ({}); c.prepare (fs); double sum = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs * 4; ++i) sum += c.process (0.1 * std::sin (i * 0.02));
    std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum);
}
