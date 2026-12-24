// BbdChorus.h - the Rockman X100 chorus (factory sheet 1, "STEREO CHORUS": one MN3007 bucket-brigade line):
// IC106A multiple-feedback low-pass in (R145 150k, R146 / R147 82k, C123 1n5, C122 62p: 6.4 kHz, peaked),
// ICM7555 clock (R165 2k7, R166 560k, C131 15p: ~85 kHz) halved by the CD4013 -> 1024 stages at ~43 kHz
// = 12 ms, swept by the IC107 triangle through R164; IC106B Sallen-Key out (R155 47k, R157 22k, C127 3n3,
// C128 1n: 2.7 kHz), so the wet side is dark.
// one delay line swept by a triangle,
// the dry signal on the left and the chorused one on the right (the Rockman way of getting width
// without a second delay), with the BBD's anti-alias / reconstruction filters and a little grit.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include "Filters.h"

namespace decade
{
class BbdChorus
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        buf.assign ((size_t) std::ceil (fs * 0.030) + 4, 0.0);
        w = 0; phase = 0.0;
        pre.setLowPass (fs, 6400.0, 1.2); post.setLowPass (fs, 2700.0, 0.6);
        hp.setHighPass (fs, 90.0, 0.707);
        pre.reset(); post.reset(); hp.reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0); pre.reset(); post.reset(); hp.reset(); }

    // rate in Hz, depth 0..1 (sweep), returns the wet (delayed) signal
    inline double process (double x, double rate, double depth)
    {
        phase += rate / fs; if (phase >= 1.0) phase -= 1.0;
        const double tri = 4.0 * std::abs (phase - 0.5) - 1.0;           // -1..1
        const double ms = 12.0 + 6.0 * std::clamp (depth, 0.0, 1.0) * tri;  // 6..18 ms around the X100's 12 ms
        const double d = ms * 0.001 * fs;

        const double in = pre.process (x);
        buf[(size_t) w] = std::tanh (1.2 * in) / 1.2;                     // the BBD's soft ceiling
        double rp = (double) w - d; const int n = (int) buf.size();
        while (rp < 0.0) rp += n;
        const int i0 = (int) rp; const double fr = rp - i0;
        const double a = buf[(size_t) i0], b = buf[(size_t) ((i0 + 1) % n)];
        w = (w + 1) % n;
        return hp.process (post.process (a + fr * (b - a)));
    }

private:
    std::vector<double> buf;
    int w = 0;
    double fs = 48000.0, phase = 0.0;
    Biquad pre, post, hp;
};
}
