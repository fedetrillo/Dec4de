// SpringTank.h - a long two-spring reverb tank (the "4-F" of the S6698 drawing), as a dispersive delay network.
//
// Each spring: a chain of stretched all-passes (low frequencies arrive first, those near the ~4 kHz limit
// last: the "boing"), the travel time, and a loop for the echoes that keep bouncing between the ends, each
// trip darker and more smeared. The two springs have different travel times (33 and 41 ms) and a slow random
// wobble, so the tail does not ring on fixed notes. It runs at about 24 kHz: a real tank has nothing above.
// Not measured on a real unit: travel times, decay (about 2.4 s) and bandwidth are those usual for the type.
//
// For the pedal: slack() stretches or tightens the springs, ring() sets how long they go on, kick() knocks the box. A knock shakes the
// anchors at both ends, and a hard one makes the coils slap each other and the pan a few times more; the springs then swing for a second
// or two and bend what is still ringing.
// For the reverb suite: wait() is a delay before the springs, feed() what goes into them (0 = the tail rings out alone), weight() how
// loud a kick is beside this circuit's signal, twin() another tank of the same make, only() a pick-up on one of the springs. Untouched, none of all these changes a sample.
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
        early.assign ((size_t) kEarly, 0.0);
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
            bounce[s] = (s ? 0.80 : 0.83) * hold;
        }
        outHp.setHighPass (fs, 90.0, 0.7);
        reset();
    }

    void reset()
    {
        for (int i = 0; i < 2; ++i) { down[i].reset(); up[i].reset(); loopLp[i].reset(); loopHp[i].reset(); std::fill (line[i].begin(), line[i].end(), 0.0); std::fill (inLine[i], inLine[i] + kInLine, 0.0); }
        for (auto& a : in) a = {};
        for (auto& a : back) a = {};
        std::fill (early.begin(), early.end(), 0.0); waited = waitFor; gate = gateTo;
        knock = 0.0; slaps = 0; swing = swingTo = 0.0; swingAt = 0.0;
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

    void slack (double k) { loose = std::clamp (k, 0.5, 1.3); }         // travel times: 1 = the tank
    void ring (double k) { keep = std::clamp (k, 0.3, 1.15); }          // what comes back at each trip: 1 = the tank
    void kick (double strength)
    {
        knock += 0.03 * heavy * strength; swingTo += 26.0 * strength; slaps = (int) (1.0 + 7.0 * strength); nextSlap = (int) (fs * (0.012 + 0.020 * chance()));
    }
    void wait (double seconds) { waitFor = std::clamp (seconds * fs, 0.0, (double) kEarly - 4.0); }     // up to 0.2 s
    void feed (double g) { gateTo = g; }
    void weight (double k) { heavy = k; }
    void twin() { seed = 40503u; dice = 7177u; }
    void only (int spring) { heard = spring; }                          // the pick-up hears just this one: 0 or 1
    double swinging() const { return swing; }                           // where the coils are, about -1..1

private:
    double chance() { dice = dice * 1664525u + 1013904223u; return (double) (dice >> 8) / 16777216.0; }

    static constexpr int kStretch = 3, kIn = 50, kLoop = 70, kInLine = 2048, kEarly = 8192;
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
        gate = std::abs (gateTo - gate) < 1.0e-4 ? gateTo : gate + (gateTo - gate) / (0.006 * fs); x *= gate;
        early[(size_t) (w & (kEarly - 1))] = x;
        waited = std::abs (waitFor - waited) < 1.0e-3 ? waitFor : waited + (waitFor - waited) / (0.05 * fs);
        if (waited > 0.0) x = read (early.data(), kEarly - 1, waited);
        double thud = 0.0, bend = 0.0;
        if (knock > 1.0e-5 || slaps > 0)
        {
            if (slaps > 0 && --nextSlap <= 0) { --slaps; knock += 0.003 * heavy * slaps * (0.4 + 0.6 * chance()); nextSlap = (int) (fs * (0.010 + 0.055 * chance())); }
            thud = knock * (2.0 * chance() - 1.0 + 0.5); knock *= 1.0 - 1.0 / (0.0022 * fs);
        }
        if (swingTo > 1.0e-3)
        {
            swingAt += 2.0 * kPi * 3.4 / fs; swingTo *= 1.0 - 1.0 / (0.55 * fs);
            if (swingAt > 2.0 * kPi) swingAt -= 2.0 * kPi;
            bend = std::min (swingTo, 40.0) * std::sin (swingAt); swing = bend / 26.0;
        }
        else { swing = 0.0; swingAt = 0.0; }
        double v[2] { x + thud, x - 0.7 * thud }, r[2];
        for (auto& a : in) a.process (v, phase);
        v[0] += 0.5 * thud; v[1] += 0.3 * thud;
        for (int s = 0; s < 2; ++s)
        {
            wob[s] += (goal[s] - wob[s]) * 6.0 / fs;
            inLine[s][w & (kInLine - 1)] = v[s];
            v[s] = read (inLine[s], kInLine - 1, pre[s] * loose);
            r[s] = read (line[s].data(), size - 1, loop[s] * loose + wob[s] + (s ? 0.8 : 1.0) * bend);
        }
        for (auto& a : back) a.process (r, phase);
        double y[2];
        for (int s = 0; s < 2; ++s)
        {
            r[s] = loopHp[s].process (loopLp[s].process (r[s]));
            y[s] = v[s] - bounce[s] * keep * r[s];           // the ends reflect with the sign turned over
        }
        line[0][(size_t) (w & (size - 1))] = y[0] + 0.06 * y[1];   // a little crosstalk through the frame
        line[1][(size_t) (w & (size - 1))] = y[1] + 0.06 * y[0];
        ++w; if (++phase >= kStretch) phase = 0;
        if (heard >= 0) return outHp.process (y[heard]);
        return outHp.process (y[0] - 0.85 * y[1]);            // magnets wired out of phase: cancels the direct hum
    }

    double fs = 24000.0; int ratio = 4, count = 0, size = 4096, w = 0, phase = 0, wobCount = 0, heard = -1;
    unsigned seed = 7, dice = 99;
    double loose = 1.0, keep = 1.0, knock = 0.0, swing = 0.0, swingTo = 0.0, swingAt = 0.0; int slaps = 0, nextSlap = 0;
    Biquad down[2], up[2], loopLp[2], loopHp[2], outHp;
    Ap in[kIn], back[kLoop];
    std::vector<double> line[2], early;
    double waitFor = 0.0, waited = 0.0, gate = 1.0, gateTo = 1.0, heavy = 1.0;
    double inLine[2][kInLine] {};
    double pre[2] {}, loop[2] {}, bounce[2] { 0.83, 0.80 }, wob[2] {}, goal[2] {}, last = 0.0, next = 0.0;
};
} // namespace decade
