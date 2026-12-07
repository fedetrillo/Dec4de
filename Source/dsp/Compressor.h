// Compressor.h - a full-featured feed-forward compressor for the front of a bass chain.
//
//   detector  peak or RMS (10 ms window), on a side-chain with an optional high-pass (so the low
//             string does not pump everything)
//   curve     threshold, ratio (1:1 .. 20:1, the top end acts as a limiter), soft knee (0-24 dB)
//   timing    attack / release on the gain-reduction (log) domain, with program-dependent release
//             available ("AUTO": quicker after short peaks, slower after long ones)
//   output    makeup gain (manual, plus optional auto makeup from the curve), parallel MIX
#pragma once
#include <cmath>
#include <algorithm>
#include "Filters.h"

namespace decade
{
class Compressor
{
public:
    struct Params
    {
        double thresholdDb = -20.0, ratio = 4.0, kneeDb = 6.0;
        double attackMs = 10.0, releaseMs = 150.0;
        bool autoRelease = false, rms = false, autoMakeup = false;
        double scHpfHz = 20.0;          // <= 20 = off
        double makeupDb = 0.0, mix = 1.0;
    };

    void prepare (double sampleRate) { fs = sampleRate; reset(); setParams (p); }
    void reset() { env = 0.0; grDb = 0.0; slow = 0.0; ms = 0.0; hpf.reset(); }

    void setParams (const Params& np)
    {
        p = np;
        attCoef = std::exp (-1.0 / (0.001 * std::max (0.05, p.attackMs) * fs));
        relCoef = std::exp (-1.0 / (0.001 * std::max (5.0, p.releaseMs) * fs));
        slowCoef = std::exp (-1.0 / (0.001 * std::max (5.0, p.releaseMs * 6.0) * fs));
        rmsCoef = std::exp (-1.0 / (0.010 * fs));
        hpfOn = p.scHpfHz > 20.5;
        if (hpfOn) hpf.setHighPass (fs, p.scHpfHz, 0.707);
        // auto makeup: half the reduction the curve applies to a signal at 0 dBFS... -> a level
        // that keeps a typically compressed bass at about the same loudness
        const double atZero = std::max (0.0, -p.thresholdDb) * (1.0 - 1.0 / std::max (1.0, p.ratio));
        makeup = std::pow (10.0, (p.makeupDb + (p.autoMakeup ? 0.5 * atZero : 0.0)) / 20.0);
    }

    // static curve: gain reduction (dB, >= 0) for a detector level in dB
    double curve (double levelDb) const
    {
        const double over = levelDb - p.thresholdDb, k = std::max (0.0, p.kneeDb), slope = 1.0 - 1.0 / std::max (1.0, p.ratio);
        if (k > 0.0 && std::abs (over) <= 0.5 * k) return slope * (over + 0.5 * k) * (over + 0.5 * k) / (2.0 * k);
        return over > 0.0 ? slope * over : 0.0;
    }

    inline double process (double x)
    {
        double s = hpfOn ? hpf.process (x) : x;
        double lv;
        if (p.rms) { ms = rmsCoef * ms + (1.0 - rmsCoef) * s * s; lv = std::sqrt (ms); }
        else lv = std::abs (s);
        const double levelDb = 20.0 * std::log10 (lv + 1e-9);
        const double target = curve (levelDb);
        if (target > grDb) grDb = attCoef * grDb + (1.0 - attCoef) * target;
        else if (p.autoRelease)
        {
            // two-stage release: a fast part that follows short peaks and a slow part that holds
            // the reduction a long passage has built up
            slow = std::max (target, slowCoef * slow + (1.0 - slowCoef) * grDb);
            const double fast = relCoef * grDb + (1.0 - relCoef) * target;
            grDb = std::max (fast, std::min (grDb, slow * 0.6));
        }
        else grDb = relCoef * grDb + (1.0 - relCoef) * target;
        if (! p.autoRelease) slow = grDb;
        const double wet = x * std::pow (10.0, -grDb / 20.0) * makeup;
        return p.mix * wet + (1.0 - p.mix) * x;
    }

    double gainReductionDb() const { return grDb; }

private:
    Params p;
    double fs = 48000.0, env = 0.0, grDb = 0.0, slow = 0.0, ms = 0.0, makeup = 1.0;
    double attCoef = 0.0, relCoef = 0.0, slowCoef = 0.0, rmsCoef = 0.0;
    bool hpfOn = false;
    Biquad hpf;
};
} // namespace decade
