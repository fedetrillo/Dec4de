// Limiter.h - stereo-linked look-ahead peak limiter (output safety).
// 1.5 ms look-ahead, gain ramps down before the peak arrives, smooth release.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace decade
{

class Limiter
{
public:
    void prepare (double sampleRate, double ceilingDb = -0.3)
    {
        fs = sampleRate;
        look = std::max (1, (int) std::round (0.0015 * fs));
        bufL.assign ((size_t) look + 1, 0.0f);
        bufR.assign ((size_t) look + 1, 0.0f);
        peaks.assign ((size_t) look + 1, 0.0f);
        ceiling = (float) std::pow (10.0, ceilingDb / 20.0);
        rel = (float) std::exp (-1.0 / (0.080 * fs));
        reset();
    }
    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        std::fill (peaks.begin(), peaks.end(), 0.0f);
        pos = 0; gain = 1.0f; reduction = 0.0f;
    }
    int latency() const { return look; }

    // processes in place; returns nothing, keeps gain reduction for metering
    inline void process (float& l, float& r, bool active = true)
    {
        const float pk = std::max (std::abs (l), std::abs (r));
        bufL[(size_t) pos] = l; bufR[(size_t) pos] = r; peaks[(size_t) pos] = pk;
        const int rd = (pos + 1) % (look + 1);            // oldest sample = output now
        // gain needed for the loudest sample inside the look-ahead window
        float wmax = 0.0f;
        for (float p : peaks) wmax = std::max (wmax, p);
        const float target = (active && wmax > ceiling) ? ceiling / wmax : 1.0f;
        // the window already contains the sample leaving now, so dropping straight to
        // the target when a peak enters the look-ahead keeps every output under the ceiling
        if (target < gain) gain = target;
        else               gain = target + rel * (gain - target);
        float ol = bufL[(size_t) rd] * gain, orr = bufR[(size_t) rd] * gain;
        // final safety clip (only touches samples the ramp could not fully catch)
        if (std::abs (ol) > ceiling * 1.0001f || std::abs (orr) > ceiling * 1.0001f) ++clipCount;
        if (active) { ol = std::clamp (ol, -ceiling, ceiling); orr = std::clamp (orr, -ceiling, ceiling); }
        l = ol; r = orr;
        reduction = 1.0f - gain;
        pos = rd;                                          // advance ring
    }
    float gainReduction() const { return reduction; }
    long clipCount = 0;   // samples the final safety clip had to touch (diagnostics)

private:
    double fs = 48000;
    int look = 72, pos = 0;
    float ceiling = 0.966f, rel = 0.999f, gain = 1.0f, reduction = 0.0f;
    std::vector<float> bufL, bufR, peaks;
};

} // namespace decade
