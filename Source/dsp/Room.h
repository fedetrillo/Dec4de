// Room.h - small-room reverb: 8-line feedback delay network (Householder matrix),
// damped feedback, mono in -> stereo out.
#pragma once
#include "Filters.h"
#include <vector>
#include <array>

namespace decade
{

class Room
{
public:
    static constexpr int L = 8;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int maxLen = (int) std::ceil (fs * 0.001 * baseMs[L - 1] * 2.2) + 4;
        for (auto& b : buf) b.assign ((size_t) maxLen, 0.0);
        pre.assign ((size_t) (fs * 0.02) + 4, 0.0);
        preDelay = (int) (fs * 0.006);
        size = -1.0;
        setSize (0.4);
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0);
        std::fill (pre.begin(), pre.end(), 0.0);
        for (auto& d : damp) d.reset();
        idx = 0; preIdx = 0;
    }

    // 0..1 : small booth -> live room
    void setSize (double s)
    {
        if (std::abs (s - size) < 1e-4) return;
        size = s;
        double scale = 0.5 + 1.6 * s;
        double rt60 = 0.18 + 1.1 * s * s + 0.25 * s;
        double dampHz = 7500.0 - 4500.0 * s;
        for (int i = 0; i < L; ++i)
        {
            len[i] = std::max (8, (int) (fs * 0.001 * baseMs[i] * scale));
            len[i] = std::min (len[i], (int) buf[i].size() - 1);
            g[i] = std::pow (10.0, -3.0 * len[i] / (rt60 * fs));
            damp[i].setLowPass (fs, dampHz);
        }
    }

    inline void process (double x, double& outL, double& outR)
    {
        // pre-delay
        pre[(size_t) preIdx] = x;
        int rp = preIdx - preDelay; if (rp < 0) rp += (int) pre.size();
        double in = pre[(size_t) rp];
        if (++preIdx >= (int) pre.size()) preIdx = 0;

        std::array<double, L> o;
        double sum = 0.0;
        for (int i = 0; i < L; ++i)
        {
            int n = (int) buf[i].size();
            int r = idx - len[i]; if (r < 0) r += n;
            o[i] = damp[i].lowPass (buf[i][(size_t) r]) * g[i];
            sum += o[i];
        }
        double hh = 2.0 / L * sum; // Householder reflection: o - 2/N * sum
        outL = outR = 0.0;
        for (int i = 0; i < L; ++i)
        {
            double fb = o[i] - hh;
            double sgn = (i & 1) ? -1.0 : 1.0;
            int n = (int) buf[i].size();
            (void) n;
            buf[i][(size_t) idx] = fb + sgn * 0.35 * in;
            if (i < 4) outL += o[i] * ((i & 2) ? -1.0 : 1.0); else outR += o[i] * ((i & 2) ? -1.0 : 1.0);
        }
        outL *= 0.5; outR *= 0.5;
        if (++idx >= (int) buf[0].size()) idx = 0;   // all lines share one length
    }

private:
    double fs = 48000, size = -1;
    static constexpr double baseMs[L] = { 7.3, 9.1, 11.7, 13.9, 16.3, 19.1, 22.7, 26.9 };
    std::array<std::vector<double>, L> buf;
    std::array<int, L> len {};
    std::array<double, L> g {};
    std::array<OnePole, L> damp;
    std::vector<double> pre;
    int preDelay = 0, preIdx = 0, idx = 0;
};

} // namespace decade
