// OilCan measured: rest point, gain and clipping of the valve, when the echoes come and how they die for every setting, when REVERB runs away, cost
#include "../Source/dsp/OilCan.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
static OilCan at (OilCan::Params p) { OilCan a; a.set (p); a.prepare (fs); return a; }
static double level (OilCan a, double f, double pk, bool wet) { double c = 0, s = 0; const int n = (int) (0.5 * fs), pre = (int) (1.0 * fs); for (int i = 0; i < pre + n; ++i) { const double w = 2 * M_PI * f * i / fs; double y = a.process (pk * std::sin (w)); if (wet) y = a.echo(); if (i >= pre) { c += y * std::cos (w); s += y * std::sin (w); } } return 2 * std::hypot (c, s) / n; }
int main()
{
    auto a = at ({}); a.process (0); printf ("rest: plate %.1f V, cathode %.3f V", a.plate(), a.cathode()); double pk = 0; for (int i = 0; i < 96000; ++i) pk = std::max (pk, std::abs (a.process (0))); printf (", silence %.1g V\n", pk);
    printf ("direct only, 1 kHz, mV in -> mV out:"); for (double x : { 0.01, 0.03, 0.1, 0.3, 1.0 }) printf ("  %.0f -> %.0f", 1000 * x, 1000 * level (at ({ 0, 0, 0.6, 0.5, 0, { true, false } }), 1000, x, false)); printf ("\n");
    printf ("direct, 30 mV, dB against 1 kHz, REVERB 0:"); { const double r = level (at ({ 0, 0, 0.6, 0.5, 0, { true, false } }), 1000, 0.03, false); for (double f : { 50, 100, 200, 500, 2000, 5000, 10000 }) printf ("  %.0f: %+.1f", f, 20 * std::log10 (level (at ({ 0, 0, 0.6, 0.5, 0, { true, false } }), f, 0.03, false) / r)); } printf ("\n");
    printf ("echo at the follower, 30 mV, mV:"); for (double f : { 100, 200, 500, 1000, 2000, 4000 }) printf ("  %.0f: %.0f", f, 1000 * level (at ({ 1, 0, 0, 0.5, 0, { true, false } }), f, 0.03, true)); printf ("\n");
    const char* names[] { "slow", "fast", "both" };
    for (int h = 0; h < 3; ++h) for (double rv : { 0.0, 0.5, 0.8, 1.0 })
    {   // a click of 5 ms at 800 Hz: the level of the echoes in windows of 25 ms
        auto b = at ({ 1, rv, 0, 0.5, 0, { h != 1, h != 0 } }); std::vector<double> w (120); for (int i = 0; i < (int) (3.0 * fs); ++i) { const double t = i / fs, x = t < 0.005 ? 0.1 * std::sin (2 * M_PI * 800 * t) : 0; const double y = b.process (x); w[(size_t) (t / 0.025)] += y * y / (0.025 * fs); }
        printf ("%s, REVERB %3.0f:", names[h], 10 * rv); for (int k = 0; k < 24; ++k) printf (" %4.0f", 10 * std::log10 (w[(size_t) k] + 1e-12)); printf (" ... at 1.5 s %.0f, at 2.9 s %.0f dBV\n", 10 * std::log10 (w[60] + 1e-12), 10 * std::log10 (w[116] + 1e-12));
    }
    for (double o : { 0.0, 0.5, 1.0 })
    {   // the pitch of the echo of a steady 1 kHz, from its zero crossings
        auto b = at ({ 1, 0, 0, 0.5, o, { true, false } }); double lastT = 0, last = 0, lo = 1e9, hi = 0, y1 = 0; int n = 0; for (int i = 0; i < (int) (4 * fs); ++i) { b.process (0.05 * std::sin (2 * M_PI * 1000 * i / fs)); last = b.echo(); if (i > fs && y1 < 0 && last >= 0) { const double t = i - last / (last - y1); if (++n % 10 == 0) { if (lastT > 0) { const double f = 10 * fs / (t - lastT); lo = std::min (lo, f); hi = std::max (hi, f); } lastT = t; } } y1 = last; }
        printf ("OIL %2.0f: 1 kHz comes back between %+.0f and %+.0f cents\n", 10 * o, 1200 * std::log2 (lo / 1000), 1200 * std::log2 (hi / 1000));
    }
    auto b = at ({ 0.6, 0.6, 0.6, 0.5, 0.5, { true, true } }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) (2 * fs); ++i) acc += b.process (0.2 * std::sin (0.0144 * i)); printf ("cost %.1f %% per channel at 96 kHz (%g)\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
