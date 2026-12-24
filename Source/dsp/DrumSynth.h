#pragma once
// DrumSynth.h - a drum made while it sounds, for DrumVoice: a tone that falls to its pitch, bent by another one (FM), noise with its own colour and end,
// a click, and a drive over all of it. Nothing is recorded: no two hits have the same noise, and bending the pitch does not change how long it lasts.
#include "QuickMath.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace decade
{
struct DrumRecipe
{
    enum Knob { shape = 0, tone, drop, fall, body, drive, fm, ratio, noise, colour, tail, click, kKnobs };
    enum Shape { sine = 0, triangle, saw, square, twin, metal, kShapes };
    static constexpr int kRatios = 10;
    std::array<int, kKnobs> v { sine, 34, 24, 40, 50, 0, 0, 2, 0, 50, 35, 0 };
    static int least (int k) { return k == drop ? -36 : k == tone ? 12 : 0; }                                   // tone: a MIDI note; drop: semitones above it at the start
    static int most (int k) { return k == shape ? kShapes - 1 : k == tone ? 108 : k == drop ? 60 : k == ratio ? kRatios - 1 : 100; }
    static double ratioOf (int i) { static constexpr double r[kRatios] { 0.5, 1.0, 1.41, 2.0, 2.76, 3.0, 3.53, 5.4, 7.0, 11.3 }; return r[std::clamp (i, 0, kRatios - 1)]; }
    static double hertz (double note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }
    static double fallSeconds (int k) { return 0.002 * std::pow (200.0, 0.01 * k); }                            // 2 ms to 0.4 s, a time constant
    static double endSeconds (int k) { return 0.004 * std::pow (250.0, 0.01 * k); }                             // 4 ms to 1 s
    static double colourHertz (int k) { return k <= 50 ? 300.0 * std::pow (60.0, k / 50.0) : 120.0 * std::pow (90.0, (k - 50) / 50.0); }      // below the middle it is a low pass, above it a high pass
};

class DrumSynth
{
public:
    void start (const DrumRecipe& recipe, double hostRate, double velocity, unsigned seed)
    {
        r = recipe; fs = hostRate; dice = seed * 2654435761u + 77u; if (dice == 0) dice = 1; phase = {}; other = 0; z1 = z2 = 0; tone = tail = 1; bend = 1; clickAmp = 1; clickAt = 0; last = -1; on = true; const auto k = [this] (int i) { return 0.01 * r.v[(size_t) i]; };
        shape = r.v[DrumRecipe::shape]; base = DrumRecipe::hertz (r.v[DrumRecipe::tone]); drop = r.v[DrumRecipe::drop];
        bendBy = std::exp (-kEvery / (DrumRecipe::fallSeconds (r.v[DrumRecipe::fall]) * fs)); toneBy = std::exp (-1.0 / (DrumRecipe::endSeconds (r.v[DrumRecipe::body]) * fs)); tailBy = std::exp (-1.0 / (DrumRecipe::endSeconds (r.v[DrumRecipe::tail]) * fs)); clickBy = std::exp (-1.0 / (0.0011 * fs));
        // a hard hit bites more: the click and the FM go with it, a hit of 100 is what the knobs say
        const double bite = 0.45 + 0.7 * velocity; const double n = k (DrumRecipe::noise), f = k (DrumRecipe::fm); index = 9.0 * f * f * bite; ratio = DrumRecipe::ratioOf (r.v[DrumRecipe::ratio]);
        toneLevel = 0.85 * std::sqrt (std::max (0.0, 1.0 - n)); noiseLevel = 0.85 * std::sqrt (n); clickLevel = 0.8 * k (DrumRecipe::click) * bite;
        const int c = r.v[DrumRecipe::colour]; high = c > 50; const double hz = std::min (0.45 * fs, DrumRecipe::colourHertz (c)); g = std::tan (3.14159265359 * hz / fs); a1 = 1.0 / (1.0 + g * (g + kQ)); noiseLevel *= high ? 1.0 : std::min (3.5, std::sqrt (16000.0 / hz));
        const double d = k (DrumRecipe::drive); push = 1.0 + 14.0 * d * d; back = d > 0 ? (1.0 - 0.25 * d) / quick::tanh (push) : 1.0; drives = d > 0;
    }
    bool isLive() const { return on; }

    // adds nothing: writes n samples, semis over its own pitch
    void process (double* x, int n, double semis)
    {
        for (int i = 0; i < n;)
        {
            const int m = std::min (n - i, kEvery); const double want = base * quick::exp2 ((semis + drop * bend) / 12.0); if (last < 0) last = want;
            const double top = 0.42 * fs, step = (want - last) / m; double f = last; last = want; if (m == kEvery) bend *= bendBy; else bend *= std::pow (bendBy, (double) m / kEvery);
            for (int j = 0; j < m; ++j)
            {
                f += step; double s = 0; const double inc = std::min (f, top) / fs;
                if (toneLevel > 0) { s = toneLevel * tone * wave (inc); tone *= toneBy; }
                if (noiseLevel > 0 || clickLevel > 0)
                {
                    const double w = white(); if (noiseLevel > 0) { const double v3 = w - z2, v1 = a1 * (z1 + g * v3), v2 = z2 + g * v1; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; s += noiseLevel * tail * (high ? w - kQ * v1 - v2 : v2); tail *= tailBy; }
                    if (clickAmp > 1.0e-4) { s += clickLevel * clickAmp * (0.55 * w + 0.75 * sine (clickAt)); clickAmp *= clickBy; clickAt += 1900.0 / fs; if (clickAt >= 1) clickAt -= 1; }
                }
                x[i + j] = drives ? back * quick::tanh (push * s) : s;
            }
            i += m;
        }
        if (push * std::max ({ toneLevel * tone, noiseLevel * tail, clickLevel * clickAmp }) < 6.0e-5) on = false;
    }
private:
    static constexpr int kEvery = 16; static constexpr double kQ = 1.2;
    // p in turns; within 4e-9 of the real one
    static double sine (double p) { p -= std::floor (p + 0.5); const double q = 0.25 - std::abs (std::abs (p) - 0.25), x = 6.28318530717958648 * (p < 0 ? -q : q), y = x * x; return x * (1.0 + y * (-1.0 / 6 + y * (1.0 / 120 + y * (-1.0 / 5040 + y * (1.0 / 362880 - y / 39916800))))); }
    double white() { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (double) (int) dice * 4.6566128730774e-10; }
    static double blep (double p, double inc) { if (p < inc) { const double t = p / inc; return t + t - t * t - 1.0; } if (p > 1.0 - inc) { const double t = (p - 1.0) / inc; return t * t + t + t + 1.0; } return 0.0; }
    static double box (double p, double inc) { double q = p + 0.5; if (q >= 1) q -= 1; return (p < 0.5 ? 1.0 : -1.0) + blep (p, inc) - blep (q, inc); }
    static void turn (double& p, double by) { p += by; while (p >= 1.0) p -= 1.0; while (p < 0.0) p += 1.0; }
    double wave (double inc)
    {
        double m = 0; if (index > 0) { m = index * (0.25 + 0.75 * tone) * sine (other) * 0.15915494309; turn (other, std::min (0.45, inc * ratio)); }
        double y = 0; double p = phase[0] + m; p -= std::floor (p);
        switch (shape)
        {
            case DrumRecipe::triangle: { const double q = p < 0.75 ? p + 0.25 : p - 0.75; y = 1.0 - 4.0 * std::abs (q - 0.5); break; }
            case DrumRecipe::saw: { double q = p + 0.5; if (q >= 1) q -= 1; y = 0.8 * (2.0 * q - 1.0 - blep (q, inc)); break; }
            case DrumRecipe::square: y = 0.7 * box (p, inc); break;
            case DrumRecipe::twin: { y = 0.62 * sine (p) + 0.45 * sine (phase[1] + m); turn (phase[1], std::min (0.45, inc * 1.83)); break; }      // the two modes of a head
            case DrumRecipe::metal:      // six squares that agree on nothing, like the cymbals of the first machines
            {
                static constexpr double by[6] { 1.0, 1.4826, 1.8002, 2.5460, 2.6303, 3.8967 }; for (int i = 0; i < 6; ++i) { const double step = std::min (0.45, inc * by[i]); double q = phase[(size_t) i] + m; q -= std::floor (q); y += 0.24 * box (q, step); if (i > 0) turn (phase[(size_t) i], step); }
                break;
            }
            default: y = sine (p);
        }
        turn (phase[0], inc); return y;
    }
    DrumRecipe r; double fs = 48000, base = 60, drop = 0, bend = 1, bendBy = 0, tone = 1, toneBy = 0, tail = 1, tailBy = 0, clickAmp = 1, clickBy = 0, clickAt = 0, last = -1, index = 0, ratio = 1, toneLevel = 0, noiseLevel = 0, clickLevel = 0, g = 0, a1 = 0, z1 = 0, z2 = 0, push = 1, back = 1, other = 0;
    std::array<double, 6> phase {}; int shape = 0; unsigned dice = 1; bool high = false, drives = false, on = false;
};
}
