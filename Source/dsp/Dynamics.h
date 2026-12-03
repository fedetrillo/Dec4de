// Dynamics.h - noise gate and built-in cabinet voicings.
#pragma once
#include "Filters.h"

namespace decade
{

// Hysteresis noise gate: opens above the threshold, closes 6 dB below it after
// a short hold. Fast open, smooth close.
class NoiseGate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        env.prepare (fs, 0.3, 40.0);
        aOpen = std::exp (-1.0 / (0.0008 * fs));
        aClose = std::exp (-1.0 / (0.070 * fs));
        holdSamples = (int) (0.040 * fs);
        reset();
    }
    void reset() { env.reset(); gain = 0.0; open = false; holdCount = 0; }
    void setThresholdDb (double db) { thr = std::pow (10.0, db / 20.0); }

    inline double process (double x)
    {
        double e = env.process (x);
        if (e > thr) { open = true; holdCount = holdSamples; }
        else if (e < 0.5 * thr) { if (holdCount > 0) --holdCount; else open = false; }
        else if (holdCount > 0) --holdCount;
        const double target = open ? 1.0 : 0.0;
        const double a = target > gain ? aOpen : aClose;
        gain = target + a * (gain - target);
        return x * gain;
    }
    double currentGain() const { return gain; }

private:
    double fs = 48000, thr = 0.001, gain = 0, aOpen = 0, aClose = 0;
    int holdSamples = 0, holdCount = 0;
    bool open = false;
    EnvelopeFollower env;
};

// Approximate speaker voicings (open-back combo, close mic) for 8", 10", 12", 15".
// Each is four biquads: low cut + cone resonance, a mid shape, presence, top roll-off.
class CabVoicing
{
public:
    enum Size { in6 = 0, in8, in10, in12 };

    void prepare (double sampleRate) { fs = sampleRate; current = -1; setSize (in10); reset(); }
    void reset() { for (auto& f : f4) f.reset(); }

    void setSize (int s)
    {
        if (s == current) return;
        current = s;
        switch (s)
        {
            case in6:  f4[0].setHighPass (fs, 150, 0.85); f4[1].setPeak (fs, 1000, 1.0, 3.5); f4[2].setPeak (fs, 2800, 1.3, 2.0); f4[3].setLowPass (fs, 4000, 0.8); break;
            case in8:  f4[0].setHighPass (fs, 115, 0.9); f4[1].setPeak (fs, 650, 1.2, -2.5); f4[2].setPeak (fs, 1900, 1.1, 4.0); f4[3].setLowPass (fs, 4600, 0.9); break;
            case in10: f4[0].setHighPass (fs, 90, 0.95); f4[1].setPeak (fs, 140, 1.4, 2.0);  f4[2].setPeak (fs, 2200, 1.0, 3.5); f4[3].setLowPass (fs, 5200, 0.85); break;
            case in12:
            default:   f4[0].setHighPass (fs, 72, 1.0);  f4[1].setPeak (fs, 400, 0.9, -2.0); f4[2].setPeak (fs, 2600, 1.1, 4.0); f4[3].setLowPass (fs, 5000, 1.0); break;
        }
    }

    inline double process (double x)
    {
        for (auto& f : f4) x = f.process (x);
        return x;
    }

private:
    double fs = 48000;
    int current = -1;
    Biquad f4[4];
};

} // namespace decade
