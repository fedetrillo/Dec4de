// test_chipreverb.cpp - ChipReverb.h: level, tail, bandwidth, noise, stereo, jumps and cost of every program
#include "../Source/dsp/ChipReverb.h"
#include <chrono>
#include <cstdio>
#include <functional>
using decade::ChipReverb;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
struct Out { std::vector<double> l, r; double rms (double a, double b, double fs) const { double s = 0; const int i0 = (int) (a * fs), i1 = (int) (b * fs); for (int i = i0; i < i1; ++i) s += 0.5 * (l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i]); return db (std::sqrt (s / (i1 - i0))); } };
static Out play (ChipReverb::Params p, double fs, double seconds, std::function<double (int)> left, std::function<double (int)> right = {}, std::function<void (ChipReverb::Params&, int)> move = {})
{
    ChipReverb c; c.set (p); c.prepare (fs); Out o; for (int i = 0; i < (int) (seconds * fs); ++i) { if (move) { move (p, i); c.set (p); } double l = left (i), r = right ? right (i) : l; c.process (l, r); o.l.push_back (l); o.r.push_back (r); } return o;
}
int main()
{
    static const char* names[] { "REVERB 1", "REVERB 2", "CHORUS", "FLANGE", "TREMOLO", "PITCH ECHO", "SHIMMER", "REVERSE" };
    const double fs = 48000; unsigned seed = 1; auto noise = [&] (double a) { seed = seed * 1664525u + 1013904223u; return a * ((double) seed / 2147483648.0 - 1.0); }; int bad = 0; auto check = [&] (bool ok, const char* what) { if (! ok) { ++bad; std::printf ("   FAIL %s\n", what); } };
    for (int g = 0; g < ChipReverb::kPrograms; ++g)
    {
        ChipReverb::Params p; p.program = g; std::printf ("%-10s", names[g]);
        seed = 1; auto o = play (p, fs, 6, [&] (int i) { return i < fs ? noise (0.35) : 0.0; }); std::printf (" in %.1f out %.1f, then", db (0.35 / std::sqrt (3.0)), o.rms (0.5, 1, fs)); for (double t : { 1.1, 1.5, 2.0, 3.0, 5.0 }) std::printf (" %.1f", o.rms (t, t + 0.2, fs));
        double side = 0, mid = 0; for (size_t i = 24000; i < 96000; ++i) { side += std::pow (o.l[i] - o.r[i], 2); mid += std::pow (o.l[i] + o.r[i], 2); } std::printf (" | side %.1f", 10 * std::log10 ((side + 1e-12) / mid));
        seed = 1; auto one = play (p, fs, 1.5, [&] (int) { return noise (0.35); }, [] (int) { return 0.0; }); double a = 0, b = 0; for (size_t i = 30000; i < one.l.size(); ++i) { a += one.l[i] * one.l[i]; b += one.r[i] * one.r[i]; } std::printf (" | left only: L/R %.1f dB", 10 * std::log10 (a / b));
        std::printf ("\n   knob A 0 / 5 / 10, 0.6 s after:"); for (double k : { 0.0, 0.5, 1.0 }) { auto q = p; q.a = k; seed = 1; auto y = play (q, fs, 2, [&] (int i) { return i < fs ? noise (0.35) : 0.0; }); std::printf (" %.1f", y.rms (1.5, 1.7, fs)); check (y.rms (0.5, 1, fs) < 3, "level"); }
        std::printf (" | level per tone:"); for (double hz : { 60., 150., 400., 1000., 3000., 8000., 14000., 17000. }) { auto q = p; q.swirl = 0; auto y = play (q, fs, 1.2, [&] (int i) { return 0.2 * std::sin (6.2831853 * hz * i / fs); }); std::printf (" %.0f", y.rms (0.6, 1.2, fs) - db (0.2 / std::sqrt (2.0))); }
        // everything moving, and the worst knobs with loud noise for a long time: it has to stay whole
        auto w = play (p, fs, 6, [&] (int i) { return 0.25 * std::sin (6.2831853 * 110 * i / fs); }, {}, [&] (ChipReverb::Params& q, int i) { const double s = 0.5 + 0.5 * std::sin (i / 9000.0); q.a = s; q.b = 1 - s; q.c = s; q.clock = 0.5 + 0.4 * std::sin (i / 15000.0); q.swirl = s; q.wait = 0.05 * s; }); double jump = 0; for (size_t i = 5000; i < w.l.size(); ++i) jump = std::max (jump, std::abs (w.l[i] - w.l[i - 1]));
        auto h = p; h.a = h.b = h.c = 1; h.program = g; seed = 3; auto z = play (h, fs, 25, [&] (int i) { return i < 10 * fs ? noise (0.9) : 0.0; }); std::printf ("\n   knobs moving: step %.3f | all at 10, loud: %.1f, 5 s later %.1f, 14 s later %.1f", jump, z.rms (8, 10, fs), z.rms (15, 16, fs), z.rms (24, 25, fs)); check (jump < 0.12, "jump"); check (z.rms (24, 25, fs) < z.rms (8, 10, fs), "runs away");
        auto f = p; seed = 1; auto hold = play (f, fs, 12, [&] (int i) { return i < 2 * fs ? noise (0.3) : 0.0; }, {}, [&] (ChipReverb::Params& q, int i) { q.hold = i > (int) (1.8 * fs); }); std::printf (" | hold: %.1f, 9 s later %.1f", hold.rms (2.2, 2.7, fs), hold.rms (11, 12, fs));
        std::printf (" | silence %.0f\n", play (p, fs, 1, [] (int) { return 0.0; }).rms (0.5, 1, fs));
    }
    {   // changing programs while it plays
        ChipReverb::Params p; auto y = play (p, fs, 12, [&] (int i) { return 0.25 * std::sin (6.2831853 * 110 * i / fs); }, {}, [&] (ChipReverb::Params& q, int i) { q.program = (int) (i / (0.7 * fs)) % 8; }); double jump = 0; for (size_t i = 5000; i < y.l.size(); ++i) jump = std::max (jump, std::abs (y.l[i] - y.l[i - 1])); std::printf ("programs changing: step %.3f\n", jump); check (jump < 0.12, "program change");
    }
    for (double clock : { 0.0, 0.5, 1.0 }) for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) { ChipReverb::Params p; p.program = ChipReverb::tremolo; p.a = p.c = 0; p.clock = clock; std::printf ("clock %5.0f at %6.0f:", ChipReverb::clockAt (clock), rate); for (double hz : { 1000., 5000., 7000., 9000., 13000., 14500., 15500., 17000., 20000. }) std::printf (" %.1f", play (p, rate, 0.4, [&] (int i) { return 0.2 * std::sin (6.2831853 * hz * i / rate); }).rms (0.2, 0.4, rate) - db (0.2 / std::sqrt (2.0)) + 3.1); 
        const auto t0 = std::chrono::steady_clock::now(); p.program = 0; play (p, rate, 2, [] (int i) { return 0.1 * std::sin (i * 0.05); }); std::printf ("  | CPU %.1f %%\n", 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); }
    // one note in, one note out: a converter that looks at the wrong moment adds others that have nothing to do with it (TREMOLO at rest is the converters alone)
    for (double clock : { 0.0, 0.25, 0.5, 0.75, 1.0 }) for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0 }) for (double hz : { 500.0, 1500.0, 3000.0 })
    {
        ChipReverb::Params p; p.program = ChipReverb::tremolo; p.a = p.c = 0; p.clock = clock; const auto y = play (p, rate, 1.0, [&] (int i) { return 0.25 * std::sin (6.283185307179586 * hz * i / rate); });
        const int from = (int) (0.5 * rate), n = (int) (0.5 * rate); double re = 0, im = 0, all = 0; for (int i = 0; i < n; ++i) { const double v = y.l[(size_t) (from + i)], w = 6.283185307179586 * hz * i / rate; re += v * std::cos (w); im += v * std::sin (w); all += v * v; }      // whole turns: the note comes out exactly
        const double note = 2.0 * (re * re + im * im) / n, rest = 10 * std::log10 (std::max (1e-30, all - note) / note); if (rest > -60) std::printf ("clock %5.0f at %6.0f, %4.0f Hz: what is not the note %.1f dB\n", ChipReverb::clockAt (clock), rate, hz, rest); check (rest < -60, "notes that nobody played");
    }
    std::printf ("%d failures\n", bad); return bad;
}
