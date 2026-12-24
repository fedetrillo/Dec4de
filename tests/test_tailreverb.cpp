// test_tailreverb.cpp - TailReverb.h: the chip against what was measured on real ones, the loop, the tail, the footswitch, noise and cost
#include "../Source/dsp/TailReverb.h"
#include <chrono>
#include <complex>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
static constexpr double kTwoPi = 6.283185307179586;
int main()
{
    const double fs = 96000;
    for (double secs : { 0.0305, 0.0836, 0.2268, 0.43 }) for (double amp : { 0.0, 0.1, 0.5, 1.5 }) for (double hz : { 300.0, 1000.0, 2500.0 })
    {   // the chip alone. Distortion and noise: what is left without the tone, below 20 kHz or so
        if (amp == 0.0 && hz != 1000.0) continue;
        EchoChip c; c.prepare (fs, 7u); c.clock (secs); const int skip = (int) (fs * (secs + 0.05)), n = 96000; double re = 0, im = 0, lp = 0, lp2 = 0, k = 1 - std::exp (-kTwoPi * 15000 / fs), d = 1 - std::exp (-kTwoPi * 3000 / fs); std::vector<double> y; double q = 0;
        for (int i = 0; i < skip + n; ++i) { const double v = c.process (amp * std::sin (kTwoPi * hz * i / fs)); lp += k * (v - lp); lp2 += d * (v - lp2); if (i >= skip) { y.push_back (lp); q += lp2 * lp2; re += lp * std::cos (kTwoPi * hz * i / fs); im += lp * std::sin (kTwoPi * hz * i / fs); } }
        re *= 2.0 / n; im *= 2.0 / n; double e = 0, dc = 0; for (double v : y) dc += v / n; for (int i = 0; i < n; ++i) { const double r = y[(size_t) i] - dc - re * std::cos (kTwoPi * hz * (i + skip) / fs) - im * std::sin (kTwoPi * hz * (i + skip) / fs); e += r * r; }
        std::printf ("chip %5.1f ms, %4.0f Hz %3.1f V: comes out %6.2f dB, THD+N %5.2f %%, rest %6.1f dBV%s\n", secs * 1000, hz, amp, amp > 0 ? db (std::hypot (re, im) / amp) : 0.0, amp > 0 ? 100 * std::sqrt (2 * e / n) / std::hypot (re, im) : 0.0, db (std::sqrt (e / n)), amp == 0 ? " (idle)" : "");
    }
    for (double dec : { 0.0, 0.5, 1.0 }) for (double tone : { 0.0, 0.5, 1.0 }) for (double size : { 0.0, 0.5, 1.0 })
    {   // half a second of noise, then the footswitch: how long until it is 60 dB down (from the slope), and the noise that stays
        TailReverb t; TailReverb::Params p; p.dry = 0; p.mix = 1; p.decay = dec; p.tone = tone; p.size = size; t.set (p); t.prepare (fs); unsigned r = 1; double e[24] {};
        for (int i = 0; i < (int) (12 * fs); ++i) { r = r * 1664525u + 1013904223u; if (i == (int) fs) { p.on = false; t.set (p); } const double y = t.process (0.4 * ((double) r / 2147483648.0 - 1.0)); e[(int) (i / (0.5 * fs))] += y * y; }
        std::printf ("DECAY %2.0f TONE %2.0f SIZE %2.0f (%3.0f, %3.0f ms):", dec * 10, tone * 10, size * 10, t.seconds (0) * 1000, t.seconds (1) * 1000); for (int k : { 1, 2, 3, 4, 5, 6, 8, 10, 14, 20, 23 }) std::printf (" %6.1f", 10 * std::log10 (e[k] / (0.5 * fs) + 1e-15)); std::printf (" dBV at 0.5 1 1.5 2 2.5 3 4 5 7 10 11.5 s\n");
    }
    for (double mix : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { TailReverb t; TailReverb::Params p; p.mix = mix; t.set (p); t.prepare (fs); std::printf ("MIX %4.1f:", mix * 10);
        for (double hz : { 60., 120., 250., 500., 1000., 2000., 4000., 8000. }) { double y = 0, w = 0; t.reset(); p.dry = 0; t.set (p); t.reset(); for (int i = 0; i < 96000; ++i) { const double v = t.process (0.05 * std::sin (kTwoPi * hz * i / fs)); if (i > 8000 && i < 20000) w = std::max (w, std::abs (v)); (void) y; } std::printf (" %6.1f", db (w / 0.05)); } std::printf ("  first echo, dB (60 Hz to 8 kHz)\n"); }
    for (double rate : { 96000.0, 192000.0 }) { TailReverb t; TailReverb::Params p; t.set (p); t.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < (int) rate * 4; ++i) s += t.process (0.1 * std::sin (i * 0.05)); std::printf ("cost at %.0f: %.2f %% (%g)\n", rate, 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), s); }
}
