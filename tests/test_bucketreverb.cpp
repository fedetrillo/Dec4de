// test_bucketreverb.cpp - BucketReverb.h: the chip and its clock against their data sheets, the filters, the six echoes, the tail, the drift, noise and cost
#include "../Source/dsp/BucketReverb.h"
#include <chrono>
#include <cstdio>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
static constexpr double kTwoPi = 6.283185307179586, fs = 96000;
static int failures = 0;
static void expect (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); failures += ! ok; }
int main()
{
    std::printf ("clock:"); for (double d : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { const double hz = BucketReverb::clockAt (d, 0.5); std::printf ("  DELAY %.1f %.1f kHz, %.1f to %.1f ms", d * 10, hz / 1000, 1000 * BucketReverb::secondsAt (0, hz), 1000 * BucketReverb::secondsAt (5, hz)); } std::printf ("\n");
    double thd[2] {}, treble = 0;
    for (double hz : { 1000.0, 10000.0 }) for (double amp : { 0.1, 0.78 * 0.6, 0.6 })      // rms; 0.6 = 9 V of 15
    {   // the last output with a clock of 40 kHz, as the data sheet measures it
        BucketRow c; c.prepare (fs, 7u); c.clock (40000); c.hiss (0); const int skip = 9600, n = 96000; double s[8][2] {};
        for (int i = 0; i < skip + n; ++i) { const double v = c.process (amp * std::sqrt (2.0) * std::sin (kTwoPi * hz * i / fs))[5]; if (i >= skip) for (int h = 1; h < 8; ++h) { s[h][0] += v * std::cos (kTwoPi * h * hz * i / fs); s[h][1] += v * std::sin (kTwoPi * h * hz * i / fs); } }
        auto mag = [&] (int h) { return std::hypot (s[h][0], s[h][1]) * 2 / n; }; double e = 0; for (int h = 2; h < 8; ++h) e += mag (h) * mag (h);
        const double level = db (mag (1) / (amp * std::sqrt (2.0))), t = 100 * std::sqrt (e) / mag (1); std::printf ("chip, %5.0f Hz %.2f Vrms: %6.2f dB, THD %.2f %%\n", hz, amp, level, t);
        if (hz == 1000 && amp > 0.4) thd[amp > 0.5] = t;
        if (hz == 10000 && amp == 0.1) treble = level;
    }
    expect (thd[0] > 0.2 && thd[0] < 0.8 && thd[1] > 1.6 && thd[1] < 3.4, "distortion about 0.4 and 2.5 %"); expect (std::abs (treble + 3) < 0.7, "-3 dB at 10 kHz with a clock of 40 kHz");
    {   // a click: when the six come and how loud, with DELAY at the end
        BucketReverb t; BucketReverb::Params p; p.reverb = 1; p.decay = 0; p.delay = 1; p.hiss = 0; p.drift = 0; t.set (p); t.prepare (fs); std::vector<double> y; for (int i = 0; i < 19200; ++i) y.push_back (std::abs (t.process (i < 20 ? 0.3 : 0.0)));
        std::printf ("click:"); bool ok = true; double was = 1; for (int k = 0; k < 6; ++k) { const int at = (int) (fs * BucketReverb::secondsAt (k, t.clockNow())); int top = at - 100; for (int i = at - 100; i < at + 200; ++i) if (y[(size_t) i] > y[(size_t) top]) top = i; std::printf ("  %.1f ms %.1f dB", 1000 * top / fs, db (y[(size_t) top] / 0.3)); ok = ok && top - at > 0 && top - at < 90 && y[(size_t) top] < was; was = y[(size_t) top]; }
        std::printf ("\n"); expect (ok, "six echoes, each softer than the one before");
    }
    double seconds[3] {}; int q = 0;
    for (double dec : { 0.0, 0.5, 1.0 }) for (double size : { 0.5, 1.0 })
    {
        BucketReverb t; BucketReverb::Params p; p.dry = 0; p.reverb = 1; p.decay = dec; p.size = size; p.delay = 1; p.hiss = 0; t.set (p); t.prepare (fs); unsigned r = 1; double e[60] {};
        for (int i = 0; i < 576000; ++i) { r = r * 1664525u + 1013904223u; const double y = t.process (i < 48000 ? 0.3 * ((double) r / 2147483648.0 - 1.0) : 0.0); e[i / 9600] += y * y; }
        int k = 6; while (k < 59 && e[k] > 1e-6 * e[3]) ++k; std::printf ("DECAY %2.0f SIZE %2.0f: ringing 60 dB down after %.1f s;", dec * 10, size * 10, 0.1 * k - 0.5); for (int i : { 3, 6, 8, 10, 15, 20, 30, 50 }) std::printf (" %.0f", 10 * std::log10 (e[i] / 9600 + 1e-15)); std::printf (" dBV\n"); if (size == 0.5) seconds[q++] = k;
        expect (e[59] < 1e-3 * e[3], "it dies away");
    }
    expect (seconds[0] < seconds[1] && seconds[1] < seconds[2], "DECAY makes it longer");
    for (double tone : { 0.0, 0.5, 1.0 }) { std::printf ("TONE %2.0f, first echo:", tone * 10); for (double hz : { 60., 125., 250., 500., 1000., 2000., 3000., 4000., 6000. }) { BucketReverb t; BucketReverb::Params p; p.dry = 0; p.reverb = 1; p.decay = 0; p.delay = 1; p.size = 1; p.tone = tone; p.hiss = 0; p.drift = 0; t.set (p); t.prepare (fs); double w = 0; for (int i = 0; i < 4100; ++i) { const double v = t.process (0.05 * std::sin (kTwoPi * hz * i / fs)); if (i > 3200) w = std::max (w, std::abs (v)); } std::printf (" %.0f: %.1f", hz, db (w / 0.05)); } std::printf (" dB\n"); }
    for (double del : { 0.5, 1.0 }) for (double dec : { 0.5, 1.0 }) { BucketReverb t; BucketReverb::Params p; p.reverb = 1; p.delay = del; p.decay = dec; t.set (p); t.prepare (fs); double e = 0; for (int i = 0; i < 192000; ++i) { const double y = t.process (0); if (i >= 96000) e += y * y; } std::printf ("idle, DELAY %.0f DECAY %.0f, REVERB 10: %.1f dBV\n", del * 10, dec * 10, 10 * std::log10 (e / 96000)); }
    {   BucketReverb t; BucketReverb::Params p; t.set (p); t.prepare (fs); const double was = t.clockNow(); for (int i = 0; i < 96000; ++i) t.process (0.3 * std::sin (i * 0.05)); const double loud = t.clockNow(); for (int i = 0; i < 480000; ++i) t.process (0); const double later = t.clockNow();
        std::printf ("drift: %.0f Hz, playing %.0f (%.1f %%), 5 s later %.0f\n", was, loud, 100 * (loud / was - 1), later); expect (loud < 0.99 * was && loud > 0.95 * was && std::abs (later / was - 1) < 0.002, "it stretches a few percent and comes back"); }
    for (double rate : { 96000.0, 192000.0 }) { BucketReverb t; BucketReverb::Params p; t.set (p); t.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); double s = 0; for (int i = 0; i < (int) rate * 4; ++i) s += t.process (0.1 * std::sin (i * 0.05)); std::printf ("cost at %.0f: %.2f %% (%g)\n", rate, 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), s); }
    std::printf ("%d failures\n", failures); return failures != 0;
}
