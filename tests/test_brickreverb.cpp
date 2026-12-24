// test_brickreverb.cpp - BrickReverb.h: the decay of the module alone and with its loop, level, what the loop does at the top, the switch, the fall, cost
#include "../Source/dsp/BrickReverb.h"
#include <chrono>
#include <cstdio>
using namespace decade; using P = BrickReverb::Params;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
static constexpr double fs = 96000;
// half a second of noise and then nothing: the level every half second after it
static std::vector<double> ring (P p, double seconds, double lp = 1.0)
{
    BrickReverb t; p.dry = 0; p.mix = 1; t.set (p); t.prepare (fs); unsigned r = 1; std::vector<double> e ((size_t) (seconds * 2), 0.0); double k = 0;
    for (int i = 0; i < (int) (seconds * fs); ++i) { r = r * 1664525u + 1013904223u; const double x = i < fs / 2 ? 0.17 * ((double) r / 2147483648.0 - 1.0) : 0.0; k += lp * (x - k); const double y = t.process (k); e[(size_t) (i / (0.5 * fs))] += y * y; }
    for (auto& v : e) v = 10 * std::log10 (v / (0.5 * fs) + 1e-15);
    return e;
}
int main()
{
    std::printf ("noise in: %.1f dBV\n", db (0.17 / std::sqrt (3.0)));
    for (int endless : { 0, 1 }) for (double dec : { 0.0, 0.25, 0.5, 0.7, 0.8, 0.9, 1.0 }) for (double damp : { 0.2, 0.5, 1.0 })
    {
        P p; p.endless = endless; p.decay = dec; p.damp = damp; const auto e = ring (p, 14); std::printf ("%s DECAY %4.1f DAMP %2.0f:", endless ? "ENDLESS" : "DEEP   ", dec * 10, damp * 10);
        for (int k : { 0, 1, 2, 3, 4, 6, 8, 12, 18, 27 }) std::printf (" %6.1f", e[(size_t) k]);
        std::printf ("   T60 %.1f s\n", 60.0 * 1.5 / std::max (0.01, e[1] - e[4]));
    }
    for (double size : { 0.0, 0.5, 1.0 }) { P p; p.size = size; const auto e = ring (p, 8); std::printf ("SIZE %2.0f T60 %.1f s, floor %.1f dBV\n", size * 10, 90.0 / std::max (0.01, e[1] - e[4]), e[15]); }
    {   // the fall: a tone inside, and what is there 4 s later
        BrickReverb t; P p; p.dry = 0; p.mix = 1; p.damp = 1; t.set (p); t.prepare (fs); double last = 0; int cross = 0;
        for (int i = 0; i < (int) (9 * fs); ++i) { if (i == (int) fs) { p.fall = true; t.set (p); } if (i == (int) (6 * fs)) { p.fall = false; t.set (p); } const double y = t.process (i < fs ? 0.15 * std::sin (i * 6.283185307 * 440 / fs) : 0.0); cross += (y > 0) != (last > 0); last = y;
            if ((i + 1) % (int) (fs / 2) == 0) { std::printf ("%4.1f s: %4d Hz, %5.2f V, down %.2f\n", (i + 1) / fs, cross, t.tail(), t.depth()); cross = 0; } }
    }
    {   BrickReverb t; P p; p.on = false; t.set (p); t.prepare (fs); double e = 0; for (int i = 0; i < 48000; ++i) { const double x = 0.2 * std::sin (i * 0.02); e = std::max (e, std::abs (t.process (x) - x)); } std::printf ("off: differs from what comes in by %.4f V\n", e); }
    { BrickReverb t; t.set (P()); t.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < (int) fs * 4; ++i) s += t.process (0.1 * std::sin (i * 0.05)); std::printf ("cost: %.2f %% (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), s); }
}
