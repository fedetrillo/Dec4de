// AcousticBox measured: the four modes and what BODY and TOP do, against the whole circuit solved in one go; clipping, moves, cost
#include "../Source/dsp/AcousticBox.h"
#include <chrono>
#include <cstdio>
#include <complex>
#include <cstdlib>
using namespace decade;
using P = AcousticBox;
static double fs = 192000;
static P at (P::Params p) { P a; a.set (p); a.prepare (fs); return a; }
static double gain (P a, double f, double pk, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (f * 0.1)), N = (int) std::round (cyc * fs / f), pre = (int) (0.4 * fs); double c[6][2] {}, m[6], d = 0;
    for (int i = 0; i < pre + N; ++i) { const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * i / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; } }
    for (int h = 1; h < 6; ++h) { m[h] = std::hypot (c[h][0], c[h][1]); if (h > 1) d += m[h] * m[h]; } if (thd) *thd = 100 * std::sqrt (d) / m[1]; return m[1] / pk;
}
int main (int argc, char** argv)
{
    static const char* const names[] { "standard", "jumbo", "enhance", "piezo" }; const double f[] { 50, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000 };
    if (argc > 1) fs = std::atof (argv[1]);
    const double pots[][2] { { 0.5, 0.5 }, { 1, 0 }, { 0, 1 } };
    for (int m = 0; m < 4; ++m) for (auto& q : pots) { printf ("%d %.1f %.1f", m, q[0], q[1]); const auto a = at ({ 1.0, q[0], q[1], m }); for (double x : f) printf (" %.2f", 20 * std::log10 (gain (a, x, 0.001))); printf ("\n"); }
    if (argc > 2) return 0;
    fs = 96000;
    for (int m = 0; m < 4; ++m) for (double v : { 0.1, 0.5, 1.5 }) for (double x : { 110.0, 5000.0 }) { double t; const double g = gain (at ({ 0.5, 0.5, 0.5, m }), x, v, &t); printf ("%s, %.1f V at %.0f Hz: %.1f dB, thd %.2f %%\n", names[m], v, x, 20 * std::log10 (g), t); }
    {   auto a = at ({}); double jump = 0, last = 0, pk = 0; for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5 + 0.5 * std::sin (i / 5000.0), 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0), i / 12000 % 4 }); const double y = a.process (0.1 * std::sin (0.0144 * i)); jump = std::max (jump, std::abs (y - last)); pk = std::max (pk, std::abs (y)); last = y; }
        double still = 0; last = 0; for (int m = 0; m < 4; ++m) { auto b = at ({ 1, 1, 0.5, m }); for (int i = 0; i < 48000; ++i) { const double y = b.process (0.1 * std::sin (0.0144 * i)); still = std::max (still, std::abs (y - last)); last = y; } }
        printf ("everything moved over a note: peak %.2f V, biggest step %.1f mV (left alone and loudest %.1f mV)\n", pk, 1000 * jump, 1000 * still); }
    {   auto a = at ({}); double y = 0, acc = 0; for (int i = 0; i < 9600; ++i) y = a.process (0.5 * std::sin (0.0144 * i)); for (int i = 0; i < 10 * (int) fs; ++i) y = a.process (0); printf ("ten seconds after the last note: %g V\n", y);
        const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) a.set ({ 0.5, 0.5, 0.5 + 0.4 * std::sin (i / 9000.0), 0 }); acc += a.process (0.2 * std::sin (0.0144 * i)); } printf ("cost, TOP moving: %.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc); }
}
