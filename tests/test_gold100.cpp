// G0LD 100 circuit checks: idle point and signal levels against the drawing, tone, power, mixer, sample rate, abuse, speed.
//   g++ -O3 -std=c++17 -fno-math-errno -ffp-contract=fast tests/test_gold100.cpp -o test_gold100
#include "../Source/dsp/Gold100Amp.h"
#include <chrono>
#include <cstdio>
using decade::Gold100Amp;
static const double w0 = 6.283185307179586;
static int bad = 0;
static void check (bool ok, const char* w) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", w); bad += ! ok; }
static Gold100Amp::Params knobs (double v, double master, double tone = .5) { Gold100Amp::Params p; p.in[0] = { v, tone, true }; p.volume = master; return p; }
static void set (Gold100Amp& a, const Gold100Amp::Params& p) { a.setParams (p); a.reset(); }
struct Level { double rms, dB, thd; };
template <typename F> static Level sine (F f, double fs, double freq, double in, double secs = 0.12)
{
    const int per = std::max (5, (int) std::lround (secs * freq)), n = (int) std::lround (per / freq * fs); double re = 0, im = 0, e = 0, dc = 0;
    for (int i = 0; i < 2 * n; ++i) { const double p = w0 * freq * i / fs, y = f (in * std::sin (p)); if (i >= n) { re += y * std::cos (p); im += y * std::sin (p); e += y * y; dc += y; } }
    const double A = 2 * std::hypot (re, im) / n; e = e / n - dc * dc / n / n; return { std::sqrt (e), 20 * std::log10 (A / in + 1e-15), 100 * std::sqrt (std::max (0.0, e - A * A / 2) / e) };
}
int main()
{
    const double fs = 96000; Gold100Amp a;
    const auto tp = std::chrono::steady_clock::now(); a.prepare (fs); std::printf ("prepare %.0f ms\n", 1e3 * std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count());
    double drift = 0; for (int i = 0; i < 192000; ++i) drift = std::max (drift, std::abs (a.process (0)));
    const auto r = a.report();
    auto near = [] (double v, double print, double by) { return std::abs (v / print - 1.0) < by; };
    std::printf ("  printed: 145 / 1.1, 155 / 1.2, 130 / 1.1, 130 / 1.1 V; 60, 31, 32, 40.2, 39, 73 V\n  here:    %.0f / %.2f, %.0f / %.2f, %.0f / %.2f, %.0f / %.2f V; %.0f, %.1f, %.1f, %.1f, %.1f, %.0f V; %.1f mA at rest\n", r.p1, r.k1, r.p3, r.k3, r.p4, r.k4, r.p5, r.k5, r.V60, r.X, r.e1, r.d, r.out, r.V73, 1e3 * r.idle);
    check (near (r.p1, 145, .12) && near (r.p3, 155, .12) && near (r.p4, 130, .12) && near (r.out, 39, .1) && near (r.d, 40.2, .1) && near (r.e1, 32, .1) && drift < 1e-3, "idle point");
    {
        set (a, knobs (1, 1)); double m[6] {}; const int n = 24000;
        for (int i = 0; i < 2 * n; ++i) { a.process (1.4142e-3 * std::sin (w0 * 1000 * i / fs)); if (i >= n) { const auto q = a.report(); const double v[6] { q.p1 - r.p1, q.bus, q.g3, q.p4 - r.p4, q.g4, q.o }; for (int k = 0; k < 6; ++k) m[k] += v[k] * v[k] / n; } }
        std::printf ("  1 mV in, printed: 18, 1.7, 24, 1200, 60, 400 mV\n  here:            %.0f, %.1f, %.0f, %.0f, %.0f, %.0f mV\n", 1e3 * std::sqrt (m[0]), 1e3 * std::sqrt (m[1]), 1e3 * std::sqrt (m[2]), 1e3 * std::sqrt (m[3]), 1e3 * std::sqrt (m[4]), 1e3 * std::sqrt (m[5]));
        check (near (std::sqrt (m[3]), 1.2, .3) && near (std::sqrt (m[5]), 0.4, .45), "signal levels");
    }
    auto at = [&] (double f) { a.reset(); return sine ([&] (double x) { return a.process (x); }, fs, f, 1e-4).dB; };
    auto curve = [&] (const char* n, Gold100Amp::Params p) { set (a, p); std::printf ("  %-9s", n); for (double f : { 40., 100., 200., 400., 1000., 2000., 4000., 6000., 10000. }) std::printf (" %5.0f:%+5.1f", f, at (f)); std::printf ("\n"); return at (6000) - at (100); };
    auto p = knobs (.5, .5); curve ("noon", p); p.treble = 0; const double tl = curve ("treble -5", p); p.treble = 1; const double th = curve ("treble +5", p);
    p.treble = .5; p.bass = 0; const double bl = curve ("bass -5", p); p.bass = 1; const double bh = curve ("bass +5", p); curve ("tone 0", knobs (.5, .5, 0)); curve ("tone 10", knobs (.5, .5, 1));
    check (th - tl > 15 && bl - bh > 15, "tone controls");

    double best = 0, top = 0; int worst = 0;
    for (double x : { .05, .3, .5, .6, .7, .75, .8, 1., 2., 5. })
    {
        a.reset(); const auto l = sine ([&] (double v) { return a.powerOnly (v); }, fs, 400, x, .2); const double w = l.rms * l.rms / 8; top = std::max (top, w); if (l.thd < 2) best = std::max (best, w);
        std::printf ("  %.2f V: %5.1f W  THD %5.2f %%  supply %.0f V\n", x, w, l.thd, a.report().B); worst = a.report().worst;
    }
    std::printf ("  %.0f W under 2 %% (data sheet 50 and 70), %.0f W flat out; most Newton steps %d\n", best, top, worst); check (best > 50 && best < 80 && top < 115 && worst < 60, "power");

    {   // four times the same input is more than one, and an empty one costs nothing in level
        set (a, knobs (.3, .3)); const double one = at (500); auto q = knobs (.3, .3); for (auto& i : q.in) i = q.in[0]; set (a, q); const double four = at (500);
        std::printf ("  one input %.1f dB, all four %.1f dB\n", one, four); check (four - one > 11 && four - one < 12.5, "mixer");
    }
    for (double rate : { 44100., 88200., 192000. }) { Gold100Amp b; b.prepare (rate); b.setParams (knobs (.5, .5)); b.reset(); set (a, knobs (.5, .5)); const double d = sine ([&] (double x) { return b.process (x); }, rate, 1000, 1e-4).dB - at (1000); std::printf ("  %.0f Hz: %+.2f dB\n", rate, d); check (std::abs (d) < 0.4, "sample rate"); }
    {
        double top2 = 0; bool fine = true; unsigned s = 1; auto rnd = [&s] { s = s * 1664525u + 1013904223u; return s / 4294967296.0; };
        for (double rate : { 48000., 96000. })
        {
            Gold100Amp b; b.prepare (rate); auto q = knobs (1, 1);
            for (int i = 0; i < (int) (8 * rate); ++i)
            {
                if (i % 512 == 0) { for (auto& in : q.in) in = { rnd(), rnd(), rnd() > .4 }; q.treble = rnd(); q.bass = rnd(); q.volume = rnd(); b.setParams (q); }
                const double y = b.process ((i / 20000 % 2 ? 4.0 : 0.4) * (2 * rnd() - 1)); fine = fine && std::isfinite (y); top2 = std::max (top2, std::abs (y));
            }
            b.setParams (knobs (.3, .3)); double rest = 0; for (int i = 0; i < (int) (3 * rate); ++i) { const double y = b.process (0); if (i > 2 * rate) rest = std::max (rest, std::abs (y)); }
            std::printf ("  noise and random knobs: %.0f V at most, %d of %d samples not solved to the end, then %.4f V\n", top2, b.report().missed, (int) (11 * rate), rest); fine = fine && rest < 0.05 && b.report().missed < 20;
        }
        check (fine && top2 < 115 /* rail to rail */, "abuse");
    }
    for (int all : { 0, 1 })
    {
        auto q = knobs (.5, .5); if (all) for (auto& i : q.in) i = q.in[0]; set (a, q); const auto t = std::chrono::steady_clock::now(); double y = 0;
        for (int i = 0; i < 288000; ++i) y += a.process (0.2 * std::sin (i * .02) * std::sin (i * .0003));
        std::printf ("  %s: %.1f %% of a core at 96 kHz%s\n", all ? "four inputs" : "one input", 100 / 3.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(), y > 1e9 ? "!" : "");
    }
    return bad;
}
