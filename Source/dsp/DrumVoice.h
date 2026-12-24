#pragma once
// DrumVoice.h - one hit of TR31NT4: up to two waves at once, or a synth (DrumSynth) in the place of any of them, each with its own level, pitch, place, decay and filter with an envelope,
// and a pitch envelope for both. How hard it was hit reaches all of it, and so does the wheel, while it sounds.
#include "DrumSynth.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace decade
{
struct DrumWave { const float* data[2] {}; int channels = 0, length = 0; double rate = 48000.0; bool loops = false; const DrumRecipe* synth = nullptr; };

class DrumVoice
{
public:
    enum Filter { thru = 0, lp12, lp24, hp12, hp24 };
    struct Part { double level = 0.8, pan = 0, tune = 0, decay = 1, cutoff = 1, reso = 0, env = 0, envRate = 0.5; int filter = thru; bool reverse = false; };      // 0..1, but pan and env -1..1 and tune in semitones
    struct Params { std::array<Part, 2> part; double level = 1, pitchEnv = 0, pitchRate = 0.5; double toLevel = 0.6, toPitch = 0, toDecay = 0, toCutoff = 0; };      // pitchEnv and what the strength does, -1..1
    struct Bend { double pitch = 0, decay = 0, pan = 0, filter = 0, balance = 0; };                                                                                // -1..1 each

    void start (const DrumWave& a, const DrumWave& b, double velocity, double hostRate)
    {
        fs = hostRate; vel = velocity; choke = 1; choking = false; live = false; age = 0; const DrumWave* w[] { &a, &b };
        for (int k = 0; k < 2; ++k) { auto& p = play[(size_t) k]; p = {}; p.wave = *w[k]; p.on = p.wave.length > 1 || p.wave.synth != nullptr; if (p.wave.synth != nullptr) p.synth.start (*p.wave.synth, fs, vel, ++hits); live = live || p.on; }
        count = 0;
    }
    bool isLive() const { return live; } void stop() { choking = true; } bool isStopping() const { return choking; } long long age = 0;
    bool usesPart (int k) const { return play[(size_t) k].on; }

    // adds to left and right
    void process (const Params& q, const Bend& b, float* left, float* right, int n)
    {
        if (! live) return; age += n; const double down = 1.0 / (0.004 * fs), h = vel - 0.79;      // a hit of 100 is what the knobs say
        const double strength = gainOf (q.toLevel);
        for (int i = 0; i < n;)
        {
            const int m = std::min (n - i, kEvery - count % kEvery); const double t = (double) count / fs; bool any = false; float l[kEvery] {}, r[kEvery] {};
            for (int k = 0; k < 2; ++k) if (play[(size_t) k].on) { run (play[(size_t) k], q, q.part[(size_t) k], b, k, t, h, strength, l, r, m); any = any || play[(size_t) k].on; }
            for (int j = 0; j < m; ++j) { if (choking) choke = std::max (0.0, choke - down); left[i + j] += (float) (choke * l[j]); right[i + j] += (float) (choke * r[j]); }
            count += m; i += m; if (! any || choke <= 0.0) { live = false; return; }
        }
    }
    static double cutoffHz (double k) { return 30.0 * std::pow (2.0, 9.4 * k); }                     // 0..1: 30 Hz to 20 kHz
    static double envSeconds (double rate) { return 2.5 * std::pow (0.0016, rate); }                   // 1: gone in 4 ms
    static double decaySeconds (double d) { return 0.012 * std::pow (260.0, d); }                       // 0..1: 12 ms to 3 s
private:
    static constexpr int kEvery = 16;
    struct Play { DrumWave wave; double pos = 0, amp = 1, gl = -1, gr = -1, last = -1; bool on = false; DrumSynth synth; double s1[2][2] {}, s2[2][2] {}; };
    double gainOf (double to) const { const double v = std::max (0.02, vel); return to >= 0 ? std::pow (v / 0.79, 2.4 * to) : std::pow ((1.03 - v) / 0.24, -1.2 * to); }

    void run (Play& p, const Params& q, const Part& a, const Bend& b, int k, double t, double h, double strength, float* l, float* r, int n)
    {
        const auto& w = p.wave; const double semis = a.tune + 24.0 * b.pitch + 24.0 * q.toPitch * h + (q.pitchEnv != 0 ? 36.0 * q.pitchEnv * std::exp (-t / envSeconds (q.pitchRate)) : 0.0);
        const double inc = w.rate / fs * std::exp2 (std::clamp (semis, -72.0, 72.0) / 12.0);
        // ---- how loud, and how long: at the top a file lasts what it lasts; a synth wave always ends
        double d = a.decay + 0.8 * b.decay + 1.2 * q.toDecay * h; const bool whole = d >= 0.995 && ! w.loops; d = std::clamp (d, 0.0, 1.0);
        const double fall = whole ? 1.0 : std::exp (-1.0 / (decaySeconds (d) / 2.3 * fs)), bal = k == 0 ? std::min (1.0, 1.0 - b.balance) : std::min (1.0, 1.0 + b.balance);
        const double g = a.level * a.level * 1.5625 * q.level * strength * bal, place = std::clamp (a.pan + b.pan, -1.0, 1.0), ang = 0.7853981634 * (1.0 + place);
        const double wantL = g * std::cos (ang) * 1.41421356, wantR = g * std::sin (ang) * 1.41421356; if (p.gl < 0) { p.gl = wantL; p.gr = wantR; } const double dl = (wantL - p.gl) / n, dr = (wantR - p.gr) / n;
        // ---- the filter
        double f1 = 0, k1 = 0, a1 = 0; const bool cuts = a.filter != thru, twice = a.filter == lp24 || a.filter == hp24, high = a.filter >= hp12;
        if (cuts)
        {
            const double c = a.cutoff + 0.55 * b.filter + 1.3 * q.toCutoff * h + (a.env != 0 ? 0.8 * a.env * (a.envRate <= 0.0 ? 1.0 : std::exp (-t / envSeconds (a.envRate))) : 0.0);
            const double hz = std::min (0.45 * fs, cutoffHz (std::clamp (c, 0.0, 1.0))); p.last = p.last < 0 ? hz : p.last + 0.5 * (hz - p.last);
            f1 = std::tan (3.14159265359 * p.last / fs); k1 = (twice ? 1.35 : 1.41421356) * std::pow (0.045, a.reso); a1 = 1.0 / (1.0 + f1 * (f1 + k1));
        }
        double made[kEvery]; if (w.synth != nullptr) { if (! p.synth.isLive()) { p.on = false; return; } p.synth.process (made, n, std::clamp (semis, -72.0, 72.0)); }
        const int two = w.channels > 1 && w.synth == nullptr ? 2 : 1; const double tame = cuts ? 1.0 / (1.0 + 0.9 * a.reso) : 1.0;
        for (int i = 0; i < n; ++i)
        {
            if (w.synth == nullptr && ! w.loops && p.pos >= w.length) { p.on = false; return; }
            double x[2]; for (int c = 0; c < two; ++c) x[c] = (w.synth != nullptr ? made[i] : read (w, c, p.pos, a.reverse)) * p.amp * tame;
            if (cuts) for (int c = 0; c < two; ++c)
            {
                for (int s = 0; s <= (twice ? 1 : 0); ++s)
                {
                    const double kk = s == 0 ? k1 : 1.41421356, aa = s == 0 ? a1 : 1.0 / (1.0 + f1 * (f1 + kk)); auto& z1 = p.s1[c][s]; auto& z2 = p.s2[c][s];
                    const double v3 = x[c] - z2, v1 = aa * (z1 + f1 * v3), v2 = z2 + f1 * v1; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; x[c] = high ? x[c] - kk * v1 - v2 : v2;
                }
                if (a.reso > 0.0) x[c] = x[c] / (1.0 + 0.12 * std::abs (x[c]));      // it never rings out of hand
            }
            l[i] += (float) (p.gl * x[0]); r[i] += (float) (p.gr * x[two - 1]); p.gl += dl; p.gr += dr; p.amp *= fall; p.pos += inc; if (w.loops) while (p.pos >= w.length) p.pos -= w.length;
        }
        if (p.amp < 1.0e-5) p.on = false;
    }
    static double read (const DrumWave& w, int c, double pos, bool reverse)
    {
        const int i = (int) pos; const double f = pos - i; const float* d = w.data[c]; const int n = w.length;
        auto at = [&] (int k) -> double { if (w.loops) k = (k + n) % n; else if (k < 0 || k >= n) return 0.0; return d[reverse ? n - 1 - k : k]; };
        const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2), c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2); return ((c3 * f + c2) * f + c1) * f + y1;
    }
    std::array<Play, 2> play; double fs = 48000.0, vel = 0.79, choke = 1; int count = 0; unsigned hits = 0; bool live = false, choking = false;
};

// what the mix goes through at the end: fewer times a second, and fewer steps
class OldConverter
{
public:
    void prepare (double r) { fs = r; at = 1; held[0] = held[1] = 0; }
    void process (float& l, float& r, double rate, double bits) { at += rate / fs; if (at >= 1) { at -= std::floor (at); const double q = std::exp2 (bits - 1); held[0] = (float) (std::round (l * q) / q); held[1] = (float) (std::round (r * q) / q); } l = held[0]; r = held[1]; }
private:
    double fs = 48000, at = 1; float held[2] {};
};
}
