// FetSqueeze measured: how loud it holds, against ngspice (fetsqueeze.cir), attack, way back, treble, distortion, switches, moves, cost
#include "../Source/dsp/FetSqueeze.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
static FetSqueeze at (FetSqueeze::Params p) { FetSqueeze a; a.set (p); a.prepare (fs); a.set (p); for (int i = 0; i < 200; ++i) a.set (p); return a; }
static std::complex<double> tone (FetSqueeze& a, double hz, double pk, double secs, double* thd = nullptr)
{
    const int cyc = std::max (4, (int) (hz * 0.05)), N = (int) std::round (cyc * fs / hz), pre = (int) (secs * fs); std::complex<double> h[8];
    for (int i = 0; i < pre + N; ++i) { const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i >= pre) for (int k = 1; k < 8; ++k) h[k] += y * std::polar (2.0 / N, -2 * M_PI * cyc * k * i / N); }
    if (thd) { double d = 0; for (int k = 2; k < 8; ++k) d += std::norm (h[k]); *thd = 100 * std::sqrt (d) / std::abs (h[1]); }
    return h[1];
}
int main()
{
    printf ("330 Hz, settled, top of the wave in volts (ngspice; 0 where it gave up): \n");
    const double spice[2][6] { { 0.018, 0.060, 0.298, 0.682, 0.721, 0 }, { 0.171, 0.571, 0.647, 0.634, 0, 0 } }, ins[] { 0.003, 0.01, 0.05, 0.2, 0.5, 1.0 };
    for (int s = 0; s < 2; ++s) { for (int k = 0; k < 6; ++k) { auto a = at ({ (double) s, 1.0 }); double t, y = 0; tone (a, 330, ins[k], 1.2, &t); for (int i = 0; i < 2910; ++i) y = std::max (y, a.process (ins[k] * std::sin (2 * M_PI * 330 * i / fs))); printf ("  in %.3f: %.3f (%.3f) held %.2f thd %.1f%%", ins[k], y, spice[s][k], a.held(), t); } printf ("\n"); }
    const char* names[] { "FAST", "MED", "SLOW" };
    for (int k = 0; k < 3; ++k) for (double v : { 0.1, 0.5 })
    {
        auto a = at ({ 0.5, 1.0, k }); double worst = 0, end = 0; int hit = 0; const int n = (int) (1.5 * fs), p = (int) (fs / 330); std::vector<double> env;
        for (int c = 0; c < n / p; ++c) { double m = 0; for (int i = 0; i < p; ++i) m = std::max (m, std::abs (a.process (v * std::sin (2 * M_PI * i / p)))); env.push_back (m); worst = std::max (worst, m); }
        end = env.back(); for (size_t c = 0; c < env.size(); ++c) if (env[c] > 1.26 * end) hit = (int) c + 1;
        const double sq = a.squeeze(); double back[2] {}; for (int i = 0; i < 20 * (int) fs; ++i) { a.process (0); for (int b = 0; b < 2; ++b) if (back[b] == 0 && a.squeeze() < sq - (b ? 12 : 6)) back[b] = i / fs; }
        double t; auto b = at ({ 0.5, 1.0, k }); tone (b, 82.4, v, 2.0, &t);
        printf ("%-4s %.1f V: starts %.1f dB above, within 2 dB in %.0f ms, takes %.0f dB off, gives 6 dB back in %.2f s, 12 in %.2f; low E thd %.1f%%\n", names[k], v, 20 * std::log10 (worst / end), 1000.0 * hit * p / fs, sq, back[0], back[1], t);
    }
    for (int s = 0; s < 3; ++s) { printf ("SUSTAIN %d, dB full / tight:", 5 * s); for (double f : { 41., 82., 200., 500., 1000., 2000., 4000., 8000. }) { auto a = at ({ s / 2.0, 1.0 }), b = at ({ s / 2.0, 1.0, 1, true }); printf (" %.0f:%.1f/%.1f", f, 20 * std::log10 (std::abs (tone (a, f, 0.001, 0.5)) / 0.001), 20 * std::log10 (std::abs (tone (b, f, 0.001, 0.5)) / 0.001)); } printf ("\n"); }
    {   double pk = 0; auto q = at ({}); for (int i = 0; i < 3 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.5 * std::sin (i / 7000.0), 0.5 + 0.5 * std::sin (i / 9000.0), (i / 20000) % 3, (i / 30000) % 2 == 1 }); pk = std::max (pk, std::abs (q.process (0))); } printf ("everything moved in silence: %.4f mV\n", 1000 * pk); }
    {   auto q = at ({ 1.0, 1.0 }); double pk = 0; for (int i = 0; i < (int) fs; ++i) pk = std::max (pk, std::abs (q.process (i % 9000 < 4500 ? 8.0 : -8.0))); for (int i = 0; i < 30 * (int) fs; ++i) q.process (0); const double r = std::abs (q.process (0)); printf ("hit with 8 V: %.2f V at most, %.6f V after\n", pk, r); }
    auto q = at ({}); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) { if (i % 64 == 0) q.set ({ 0.5 + 0.4 * std::sin (i / 9000.0), 0.5 }); acc += q.process (0.2 * std::sin (0.0144 * i)); }
    printf ("%.2f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
