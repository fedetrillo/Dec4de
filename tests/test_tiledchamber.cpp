// test_tiledchamber.cpp - TiledChamber.h: how long each room lasts in each band, against Sabine; levels, dirt, the knobs, and what it costs.
// With <in, raw f32 mono at 96 kHz> <out dir>: renders the scenes to raw stereo f32 at 96 kHz
#include "../Source/dsp/TiledChamber.h"
#include <chrono>
#include <cstdio>
#include <string>
using decade::TiledChamber; using P = TiledChamber::Params;
static int failures = 0;
static double db (double v) { return 10 * std::log10 (v + 1e-20); }
static void expect (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; }
struct Noise { unsigned r = 1; float operator()() { r = r * 1664525u + 1013904223u; return (float) ((double) r / 2147483648.0 - 1.0); } };
static void run (TiledChamber& t, std::vector<float>& l, std::vector<float>& r) { for (size_t i = 0; i < l.size(); i += 64) t.process (l.data() + i, r.data() + i, (int) std::min ((size_t) 64, l.size() - i)); }
int main (int argc, char** argv)
{
    const double fs = 96000; char text[300]; const char* names[] { "BATHROOM", "CHAMBER", "POOL" };
    if (argc > 2)
    {
        std::vector<float> in; if (auto* f = std::fopen (argv[1], "rb")) { float v; while (std::fread (&v, 4, 1, f) == 1) in.push_back (v); std::fclose (f); }
        struct Scene { const char* name; P p; double dry, wet; }; std::vector<Scene> s;
        auto add = [&] (const char* n, double dry, double wet, auto change) { P p; change (p); s.push_back ({ n, p, dry, wet }); };
        add ("1_bathroom", 1, 0.8, [] (P& p) { p.room = 0; }); add ("2_chamber", 1, 0.6, [] (P&) {}); add ("3_pool", 1, 0.7, [] (P& p) { p.room = 2; p.ripple = 0.3; });
        add ("4_only_the_chamber", 0, 1, [] (P&) {}); add ("5_dry_air", 1, 0.8, [] (P& p) { p.steam = 0; p.decay = 0.35; }); add ("6_loud_in_the_bathroom", 1, 0.8, [] (P& p) { p.room = 0; p.send = 0.85; p.bass = 0.65; });
        for (auto& q : s)
        {
            TiledChamber t; t.set (q.p); t.prepare (fs); std::vector<float> l = in, r; l.resize (in.size() + 96000 * 3, 0.0f); r = l; const auto x = l; run (t, l, r);
            auto* f = std::fopen ((std::string (argv[2]) + "/" + q.name + ".f32").c_str(), "wb");
            for (size_t i = 0; i < l.size(); ++i) { const float o[2] { (float) (q.dry * x[i] + q.wet * l[i]), (float) (q.dry * x[i] + q.wet * r[i]) }; std::fwrite (o, 4, 2, f); }
            std::fclose (f);
        }
        return 0;
    }
    for (int room = 0; room < 3; ++room)
    {
        P p; p.room = room; p.bass = 0; p.send = 0.2; TiledChamber t; t.set (p); t.prepare (fs); std::vector<float> l ((size_t) (fs * 5), 0.0f), r; l[0] = 1.0f; r = l; run (t, l, r);
        for (int b = 0; b < TiledChamber::kBands; ++b)
        {
            decade::Biquad f, g; const double hz = TiledChamber::kHz[b]; f.setHighPass (fs, hz, 6.0); g.setLowPass (fs, hz, 6.0); std::vector<double> e; double sum = 0; int i = 0; std::vector<double> y;
            for (float v : l) { const double w = g.process (f.process (v)); y.push_back (w * w); }
            for (i = (int) y.size() - 2; i >= 0; --i) y[(size_t) i] += y[(size_t) i + 1];
            const double T = TiledChamber::seconds (p, b); size_t a = 0, z = 0; while (a < y.size() - 1 && db (y[a]) > db (y[0]) - 5) ++a; z = a; while (z < y.size() - 1 && db (y[z]) > db (y[0]) - 25) ++z; sum = 3.0 * (double) (z - a) / fs;
            std::snprintf (text, 300, "%-8s %5.0f Hz: %.2f s, Sabine %.2f", names[room], hz, sum, T); expect (sum > 0.75 * T && sum < 1.3 * T, text);
        }
        decade::Biquad one, two; one.setHighPass (fs, 700, 0.7); two.setLowPass (fs, 1400, 0.7); for (float& v : l) v = (float) two.process (one.process (v));
        std::printf ("  around 1 kHz, energy every 10 ms:"); for (int k = 0; k < 24; ++k) { double e = 0; for (int i = 0; i < 960; ++i) e += l[(size_t) (k * 960 + i)] * l[(size_t) (k * 960 + i)]; std::printf (" %.0f", db (e)); } std::printf ("\n");
        TiledChamber u; p = {}; p.room = room; u.set (p); u.prepare (fs); Noise n; for (auto& v : l) v = 0.2f * n(); for (auto& v : r) v = 0.2f * n(); std::vector<float> x = l; run (u, l, r); double e = 0, d = 0, c = 0, q = 0; for (size_t i = l.size() / 2; i < l.size(); ++i) { e += l[i] * l[i]; q += r[i] * r[i]; c += l[i] * r[i]; d += x[i] * x[i]; }
        std::snprintf (text, 300, "%s: %.1f dB against what went in, sides alike %.2f", names[room], db (e / d), c / std::sqrt (e * q)); expect (std::abs (db (e / d)) < 12 && std::abs (c / std::sqrt (e * q)) < 0.6, text);
    }
    for (double send : { 0.0, 0.5, 1.0 })
    {   // dirt: a steady 1 kHz at -12 dBFS, what is not 1 kHz
        P p; p.send = send; TiledChamber t; t.set (p); t.prepare (fs); std::vector<float> l ((size_t) fs * 8), r; for (size_t i = 0; i < l.size(); ++i) l[i] = (float) (0.25 * std::sin (2 * decade::kPi * 1000 * (double) i / fs)); r = l; run (t, l, r); double s = 0, c = 0, e = 0; const size_t a = (size_t) fs * 7;
        for (size_t i = a; i < l.size(); ++i) { s += l[i] * std::sin (2 * decade::kPi * 1000 * (double) i / fs); c += l[i] * std::cos (2 * decade::kPi * 1000 * (double) i / fs); e += l[i] * l[i]; } const double one = 2 * (s * s + c * c) / fs / fs; e /= fs; std::printf ("SEND %2.0f: %.2f %% dirt, %.1f dB\n", send * 10, 100 * std::sqrt (std::max (0.0, e - one) / e), db (e));
    }
    {   // every knob in motion with noise: nothing breaks out; then silence
        TiledChamber t; P p; t.set (p); t.prepare (fs); Noise n, k; float top = 0; std::vector<float> l (64), r (64); double e = 0;
        for (int b = 0; b < 1500 * 20; ++b) { if (b < 1500 * 10) { if (b % 40 == 0) { auto u = [&] { return 0.5 + 0.5 * k(); }; p.room = (int) (2.99 * u()); p.send = u(); p.bass = u(); p.top = u(); p.mics = u(); p.tiles = u(); p.steam = u(); p.ripple = u(); p.decay = u(); p.wait = 0.2 * u(); t.set (p); } }
            else if (b == 1500 * 10) { p.decay = 0.5; t.set (p); }
            for (int i = 0; i < 64; ++i) { l[(size_t) i] = b < 15000 ? 0.5f * n() : 0.0f; r[(size_t) i] = b < 15000 ? 0.5f * n() : 0.0f; } t.process (l.data(), r.data(), 64); for (float v : l) { top = std::max (top, std::abs (v)); if (b > 28500) e += v * v / 96000; } }
        std::snprintf (text, 300, "all knobs moving: peak %.2f; 9 s after, %.0f dB", top, db (e)); expect (std::isfinite (top) && top < 6 && db (e) < -60, text);
    }
    {   TiledChamber t; P p; p.ripple = 0.5; t.set (p); t.prepare (fs); std::vector<float> l ((size_t) fs * 4), r; Noise n; for (auto& v : l) v = 0.1f * n(); r = l; const auto t0 = std::chrono::steady_clock::now(); run (t, l, r); std::printf ("cost at 96000: %.1f %% (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), l[99]); }
    std::printf ("%d failures\n", failures); return failures != 0;
}
