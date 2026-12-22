// SpringTank.h - a long two-spring reverb tank (the "4-F" of the S6698 drawing), as a dispersive delay network.
//
// Each spring: a chain of stretched all-passes (low frequencies arrive first, those near the ~4 kHz limit
// last: the "boing"), the travel time, and a loop for the echoes that keep bouncing between the ends, each
// trip darker and more smeared. The two springs have different travel times (33 and 41 ms) and a slow random
// wobble, so the tail does not ring on fixed notes. It runs at about 24 kHz: a real tank has nothing above.
// Not measured on a real unit: travel times, decay (about 2.4 s) and bandwidth are those usual for the type.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Filters.h"

namespace decade
{
class SpringTank
{
public:
    // hold, size: a shorter tank keeps less on each trip and has less spring to travel
    void prepare (double sampleRate, double hold = 1.0, double size1 = 1.0)
    {
        ratio = std::max (1, (int) std::lround (sampleRate / 24000.0));
        fs = sampleRate / ratio;
        for (int i = 0; i < 2; ++i)
        {
            down[i].setLowPass (sampleRate, 5200.0, i ? 1.31 : 0.54);
            up[i].setLowPass (sampleRate, 5200.0, i ? 1.31 : 0.54);
        }
        size = 1; while (size < (int) (0.12 * fs)) size *= 2;
        for (int s = 0; s < 2; ++s)
        {
            loopLp[s].setLowPass (fs, s ? 3000.0 : 3300.0, 0.6);
            loopHp[s].setHighPass (fs, 45.0, 0.6);
            line[s].assign ((size_t) size, 0.0);
            // one trip takes about T; the chains already hold part of it
            const double lag = kStretch * (1.0 - kA) / (1.0 + kA);
            pre[s] = std::max (1.0, travel[s] * size1 * fs - kIn * lag);
            loop[s] = 2.0 * travel[s] * size1 * fs - kLoop * lag;
            keep[s] = (s ? 0.80 : 0.83) * hold;
        }
        outHp.setHighPass (fs, 90.0, 0.7);
        reset();
    }

    void reset()
    {
        for (int i = 0; i < 2; ++i) { down[i].reset(); up[i].reset(); loopLp[i].reset(); loopHp[i].reset(); std::fill (line[i].begin(), line[i].end(), 0.0); std::fill (inLine[i], inLine[i] + kInLine, 0.0); }
        for (auto& a : in) a = {};
        for (auto& a : back) a = {};
        outHp.reset(); count = 0; w = 0; last = next = 0.0; wob[0] = wob[1] = goal[0] = goal[1] = 0.0; wobCount = 0;
    }

    inline double process (double x)
    {
        x = down[1].process (down[0].process (x));
        if (count == 0) { last = next; next = tick (x); }
        const double y = last + (next - last) * (double) count / (double) ratio;
        if (++count >= ratio) count = 0;
        return up[1].process (up[0].process (y));
    }

private:
    static constexpr int kStretch = 3, kIn = 50, kLoop = 70, kInLine = 2048;
    static constexpr double kA = 0.64;
    static constexpr double travel[2] { 0.0331, 0.0412 };

    // y = a x + x[-3] - a y[-3], both springs at once
    struct Ap
    {
        double z[kStretch][2] {};
        inline void process (double* v, int p)
        {
            for (int s = 0; s < 2; ++s) { const double y = kA * v[s] + z[p][s]; z[p][s] = v[s] - kA * y; v[s] = y; }
        }
    };

    double read (const double* d, int mask, double delay) const
    {
        const int i = (int) delay; const double f = delay - i;
        return d[(w - i) & mask] * (1.0 - f) + d[(w - i - 1) & mask] * f;
    }

    double tick (double x)
    {
        if (--wobCount <= 0)
        {
            wobCount = (int) (0.11 * fs);
            for (auto& g : goal) { seed = seed * 1664525u + 1013904223u; g = 3.0 * ((double) (seed >> 8) / 8388608.0 - 1.0); }
        }
        double v[2] { x, x }, r[2];
        for (auto& a : in) a.process (v, phase);
        for (int s = 0; s < 2; ++s)
        {
            wob[s] += (goal[s] - wob[s]) * 6.0 / fs;
            inLine[s][w & (kInLine - 1)] = v[s];
            v[s] = read (inLine[s], kInLine - 1, pre[s]);
            r[s] = read (line[s].data(), size - 1, loop[s] + wob[s]);
        }
        for (auto& a : back) a.process (r, phase);
        double y[2];
        for (int s = 0; s < 2; ++s)
        {
            r[s] = loopHp[s].process (loopLp[s].process (r[s]));
            y[s] = v[s] - keep[s] * r[s];           // the ends reflect with the sign turned over
        }
        line[0][(size_t) (w & (size - 1))] = y[0] + 0.06 * y[1];   // a little crosstalk through the frame
        line[1][(size_t) (w & (size - 1))] = y[1] + 0.06 * y[0];
        ++w; if (++phase >= kStretch) phase = 0;
        return outHp.process (y[0] - 0.85 * y[1]);            // magnets wired out of phase: cancels the direct hum
    }

    double fs = 24000.0; int ratio = 4, count = 0, size = 4096, w = 0, phase = 0, wobCount = 0;
    unsigned seed = 7;
    Biquad down[2], up[2], loopLp[2], loopHp[2], outHp;
    Ap in[kIn], back[kLoop];
    std::vector<double> line[2];
    double inLine[2][kInLine] {};
    double pre[2] {}, loop[2] {}, keep[2] { 0.83, 0.80 }, wob[2] {}, goal[2] {}, last = 0.0, next = 0.0;
};
} // namespace decade
