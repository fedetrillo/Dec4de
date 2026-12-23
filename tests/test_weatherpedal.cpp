// WeatherPedal measured: rest voltages, volume, the sweep of the wah, the noises, the siren going up and down, moves, cost
#include "../Source/dsp/WeatherPedal.h"
#include <chrono>
#include <cstdio>
using namespace decade;
using P = WeatherPedal;
static double fs = 96000;
static P at (P::Params p) { P a; a.set (p); a.prepare (fs); return a; }
static double gain (P a, double f, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.25 * fs); double c[6][2] {}, m[6], d = 0;
    for (int i = 0; i < pre + N; ++i) { const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; } if (thd) *thd = 100 * std::sqrt (d) / m[1]; return m[1] / pk;
}
int main()
{
    {   auto a = at ({ 0.5, 0.5, 0.5, P::surf }); a.process (0); printf ("noise: b1 %.2f c1 %.2f e2 %.2f c2 %.2f o %.2f | pedal: b %.3f c %.2f follower e %.2f\n", a.volts (0, "b1"), a.volts (0, "c1"), a.volts (0, "e2"), a.volts (0, "c2"), a.volts (0, "o"), a.volts (2, "b"), a.volts (2, "c"), a.volts (2, "e2")); }
    for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { double t; const double g = gain (at ({ p, 0.5, 0.5, P::volume }), 220, 0.1, &t); printf ("volume, pedal %.2f: %.1f dB thd %.1f %% (2 kHz %.1f dB; 0.5 V in: thd ", p, 20 * std::log10 (g), t, 20 * std::log10 (gain (at ({ p, 0.5, 0.5, P::volume }), 2000, 0.1))); gain (at ({ p, 0.5, 0.5, P::volume }), 220, 0.5, &t); printf ("%.0f %%)\n", t); }
    for (double p : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        const auto q = at ({ p }); printf ("wah, pedal %4.2f:", p); double best = 0, bf = 0; int n = 0;
        for (double f = 80; f < 8000; f *= std::pow (2.0, 1.0 / 6)) { const double g = gain (q, f, 0.002); if (g > best) { best = g; bf = f; } if (n++ % 3 == 0) printf (" %5.1f", 20 * std::log10 (g)); } printf ("  peak %.0f Hz %.1f dB\n", bf, 20 * std::log10 (best));
    }
    for (int m : { P::surf, P::tornado }) for (double p : { 0.0, 0.5, 1.0 }) for (double l : { 0.5, 1.0 })
    {
        auto a = at ({ p, l, 0.5, m }); double sq = 0, pk = 0, last = 0, d = 0; const int n = (int) (2 * fs); for (int i = 0; i < n; ++i) { const double y = a.process (0); sq += y * y; pk = std::max (pk, std::abs (y)); d += (y - last) * (y - last); last = y; }
        printf ("%s pedal %.1f level %.1f: %.0f mVrms, peak %.0f mV, centre about %.0f Hz\n", m == P::surf ? "surf" : "tornado", p, l, 1000 * std::sqrt (sq / n), 1000 * pk, std::sqrt (d / sq) * fs / 2 / M_PI);
    }
    printf ("siren in ngspice: about 220 at 0.25 s, 1149 at 1, 1205 at 2, 1190 at 3 when let go; 0.5 s later 1136, then 1000 at 1, 694 at 1.65, 366 at 2.4; -1.47 to 0.16 V\n");
    for (double r : { 48000.0, 96000.0, 192000.0 })
    {
        fs = r; auto a = at ({ 0.5, 0.5, 1.0, P::volume }); printf ("siren at %.0f, Hz every 0.5 s (held for 3):", r); int turns = 0; bool up = false; double pk = 0, sq = 0, dc = 0, last = 0; const int w = (int) (0.5 * fs);
        for (int i = 0; i < 30 * w; ++i) { if (i % 64 == 0) a.set ({ 0.5, 0.5, 1.0, P::volume, i < 6 * w }); const double y = a.process (0); pk = std::max (pk, std::abs (y)); if (i > 4 * w && i < 6 * w) sq += y * y / (2 * w); const double e = a.cap(); if (e > last && ! up) { ++turns; up = true; } if (e < last) up = false; last = e; if (i % w == w - 1) { printf (" %d", 2 * turns); turns = 0; } }
        printf ("  peak %.2f V rms %.2f V\n", pk, std::sqrt (sq));
    }
    fs = 96000;
    {   auto a = at ({}); double jump = 0, last = 0; for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5 + 0.5 * std::sin (i / 9000.0), 0.0, 0.5, i / 24000 % 4 }); const double y = a.process (0); jump = std::max (jump, std::abs (y - last)); last = y; } printf ("everything moved in silence: biggest step %.2f mV\n", 1000 * jump); }
    for (int m = 0; m < 5; ++m) { auto q = at ({ 0.3, 0.5, 0.5, m % 4 }); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.5, 0.5, m == 4 ? 2 : m, m == 4 }); acc += q.process (0.2 * std::sin (0.0144 * i)); } printf ("mode %d%s: %.1f %% at 96 kHz (%g)\n", m == 4 ? 2 : m, m == 4 ? " and siren" : "", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
