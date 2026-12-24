// The Duette II of OilCan.h measured: rest points, gain, what ECHO VOLUME does to echo and direct, the echoes at each place of the selector, REVERBERATION, cost
#include "../Source/dsp/OilCan.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
static OilCan at (OilCan::Params p) { OilCan a (OilCan::duetteII()); a.set (p); a.prepare (fs); return a; }
static double level (OilCan a, double f, double pk, int what) { double c = 0, s = 0; const int n = (int) (0.5 * fs), pre = (int) fs; for (int i = 0; i < pre + n; ++i) { const double w = 2 * M_PI * f * i / fs; double y = a.process (pk * std::sin (w)); if (what == 1) y = a.echo(); if (what == 2) y = a.head(); if (i >= pre) { c += y * std::cos (w); s += y * std::sin (w); } } return 2 * std::hypot (c, s) / n; }
int main()
{
    auto a = at ({}); a.process (0); printf ("rest: plate %.1f V, cathode %.3f V, follower's cathode %.2f V", a.plate(), a.cathode(), a.followerRest()); double pk = 0; for (int i = 0; i < 96000; ++i) pk = std::max (pk, std::abs (a.process (0))); printf (", silence %.1g V\n", pk);
    printf ("at the zeners, 1 kHz, mV in -> V:"); for (double x : { 0.01, 0.03, 0.1, 0.3, 1.0 }) printf ("  %.0f -> %.1f", 1000 * x, level (at ({}), 1000, x, 2)); printf ("\n");
    printf ("follower, 1 kHz, mV in -> V:"); for (double x : { 0.01, 0.03, 0.1, 0.3, 1.0 }) printf ("  %.0f -> %.2f", 1000 * x, level (at ({ 0.5, 0, 0.6, 0.5, 0, { true, false } }), 1000, x, 1)); printf ("\n");
    printf ("follower, 30 mV, dB against 1 kHz:"); { const double r = level (at ({ 1, 0, 0, 0.5, 0, { true, false } }), 1000, 0.03, 1); for (double f : { 50, 100, 200, 500, 2000, 4000 }) printf ("  %.0f: %+.1f", f, 20 * std::log10 (level (at ({ 1, 0, 0, 0.5, 0, { true, false } }), f, 0.03, 1) / r)); } printf ("\n");
    printf ("ECHO VOLUME -> direct / echo at the jack, mV of 30 at 500 Hz:"); for (double e : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { const double d = 1000 * level (at ({ e, 0, 0.6, 0.5, 0, { false, false } }), 500, 0.03, 0), w = 1000 * level (at ({ e, 0, 0, 0.5, 0, { true, false } }), 500, 0.03, 0); printf ("  %.1f: %.1f / %.1f", 10 * e, d, w); } printf ("\n");
    for (int h = 0; h < 3; ++h) for (double rv : { 0.0, 0.5, 0.7, 0.8, 0.9, 1.0 })
    {   // a click of 5 ms at 800 Hz: the level of the echoes in windows of 25 ms
        auto b = at ({ 1, rv, 0, 0.5, 0, { h != 0, h != 1 } }); std::vector<double> w (120); for (int i = 0; i < (int) (3.0 * fs); ++i) { const double t = i / fs, y = b.process (t < 0.005 ? 0.1 * std::sin (2 * M_PI * 800 * t) : 0); w[(size_t) (t / 0.025)] += y * y / (0.025 * fs); }
        printf ("ECHO DELAY %d, REVERB %3.0f:", h + 1, 10 * rv); for (int k = 0; k < 20; ++k) printf (" %4.0f", 10 * std::log10 (w[(size_t) k] + 1e-12)); printf (" ... at 1.5 s %.0f, at 2.9 s %.0f dBV\n", 10 * std::log10 (w[60] + 1e-12), 10 * std::log10 (w[116] + 1e-12));
    }
    auto b = at ({ 0.6, 0.6, 0.6, 0.5, 0.5, { true, true } }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) (2 * fs); ++i) acc += b.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
