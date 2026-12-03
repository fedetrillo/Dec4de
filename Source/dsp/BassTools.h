// BassTools.h - pieces used only by C3NTURY: compressor, EQ, DI blend, bass cabinets.
#pragma once
#include "Filters.h"

namespace decade
{

// Feed-forward RMS-ish compressor with one SQUEEZE knob.
// SQUEEZE 0..1 -> threshold -6..-36 dBFS, ratio 2:1..10:1, soft knee, auto make-up.
class BassCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        setAttackMs (10.0);
        rel = std::exp (-1.0 / (0.180 * fs));
        reset();
    }
    void reset() { envDb = -120.0; grDb = 0.0; }
    void setAttackMs (double ms) { att = std::exp (-1.0 / (0.001 * std::max (0.1, ms) * fs)); }
    void setSqueeze (double s)
    {
        s = std::clamp (s, 0.0, 1.0);
        thrDb = -6.0 - 30.0 * s;
        ratio = 2.0 + 8.0 * s * s;
        makeupDb = 0.45 * (-thrDb) * (1.0 - 1.0 / ratio) * 0.6;
    }

    inline double process (double x)
    {
        const double lv = 20.0 * std::log10 (std::abs (x) + 1e-9);
        // level detector in dB (peak with attack / release)
        envDb = lv > envDb ? lv + att * (envDb - lv) : lv + rel * (envDb - lv);
        const double over = envDb - thrDb, knee = 6.0;
        double red;
        if (over <= -knee * 0.5)     red = 0.0;
        else if (over >= knee * 0.5) red = over * (1.0 - 1.0 / ratio);
        else { const double k = over + knee * 0.5; red = (1.0 - 1.0 / ratio) * k * k / (2.0 * knee); }
        grDb = red;
        return x * std::pow (10.0, (makeupDb - red) / 20.0);
    }
    double gainReductionDb() const { return grDb; }

private:
    double fs = 48000, att = 0, rel = 0, envDb = -120, grDb = 0;
    double thrDb = -20, ratio = 4, makeupDb = 0;
};

// The faceplate EQ: LOW shelf, PARAMID peak with FREQUENCY sweep, HIGH shelf (all +/-15 dB).
class CenturyEq
{
public:
    struct Params { double low = 0.5, paramid = 0.5, freq = 0.5, high = 0.5; };
    static constexpr double kLowHz = 60.0, kHighHz = 3500.0, kQ = 0.9;
    static double knobToDb (double v) { return 30.0 * (std::clamp (v, 0.0, 1.0) - 0.5); }
    static double freqHz (double v) { return 150.0 * std::pow (10.0, std::clamp (v, 0.0, 1.0)); }  // 150 Hz .. 1.5 kHz

    void prepare (double sampleRate) { fs = sampleRate; applied = { -1, -1, -1, -1 }; setParams ({}); reset(); }
    void reset() { lo.reset(); mid.reset(); hi.reset(); }
    void setParams (const Params& p)
    {
        if (p.low != applied.low) lo.setLowShelf (fs, kLowHz, knobToDb (p.low), 0.8);
        if (p.paramid != applied.paramid || p.freq != applied.freq) mid.setPeak (fs, freqHz (p.freq), kQ, knobToDb (p.paramid));
        if (p.high != applied.high) hi.setHighShelf (fs, kHighHz, knobToDb (p.high), 0.8);
        applied = p;
    }
    inline double process (double x) { return hi.process (mid.process (lo.process (x))); }

    // response for the panel display (independent of the audio instance)
    static double responseDb (const Params& p, double f, double fs = 48000.0)
    {
        Biquad a, b, c;
        a.setLowShelf (fs, kLowHz, knobToDb (p.low), 0.8);
        b.setPeak (fs, freqHz (p.freq), kQ, knobToDb (p.paramid));
        c.setHighShelf (fs, kHighHz, knobToDb (p.high), 0.8);
        return a.magnitudeDb (f, fs) + b.magnitudeDb (f, fs) + c.magnitudeDb (f, fs);
    }

private:
    double fs = 48000;
    Biquad lo, mid, hi;
    Params applied;
};

// Optional high cut on the clean DI (4th-order Linkwitz-Riley low-pass).
class DiCrossover
{
public:
    void prepare (double sampleRate) { fs = sampleRate; hz = -1; setXover (120.0); reset(); }
    void reset() { a.reset(); b.reset(); }
    void setXover (double f)
    {
        if (std::abs (f - hz) < 0.5) return;
        hz = f; a.setLowPass (fs, f, 0.70710678); b.setLowPass (fs, f, 0.70710678);
    }
    inline double process (double x) { return b.process (a.process (x)); }
private:
    double fs = 48000, hz = -1;
    Biquad a, b;
};

// Close-miked bass cabinet voicings: 1x15, 2x10, 4x10, 8x10.
class BassCabVoicing
{
public:
    enum Size { c1x15 = 0, c2x10, c4x10, c8x10 };
    void prepare (double sampleRate) { fs = sampleRate; current = -1; setSize (c4x10); reset(); }
    void reset() { for (auto& f : f5) f.reset(); }
    void setSize (int s)
    {
        if (s == current) return;
        current = s;
        switch (s)
        {
            case c1x15: f5[0].setHighPass (fs, 38, 0.9); f5[1].setPeak (fs, 80, 1.3, 3.5);  f5[2].setPeak (fs, 500, 0.9, -2.5); f5[3].setPeak (fs, 1500, 1.4, 1.5); f5[4].setLowPass (fs, 2600, 0.75); break;
            case c2x10: f5[0].setHighPass (fs, 58, 0.9); f5[1].setPeak (fs, 110, 1.2, 2.0); f5[2].setPeak (fs, 400, 1.0, -1.5); f5[3].setPeak (fs, 2200, 1.2, 4.0); f5[4].setLowPass (fs, 4800, 0.8); break;
            case c4x10: f5[0].setHighPass (fs, 48, 0.95); f5[1].setPeak (fs, 95, 1.3, 3.0); f5[2].setPeak (fs, 450, 1.0, -2.0); f5[3].setPeak (fs, 2000, 1.1, 3.5); f5[4].setLowPass (fs, 4400, 0.8); break;
            case c8x10:
            default:    f5[0].setHighPass (fs, 42, 1.0);  f5[1].setPeak (fs, 85, 1.2, 4.0);  f5[2].setPeak (fs, 300, 0.8, 1.5);  f5[3].setPeak (fs, 1800, 1.0, 2.0); f5[4].setLowPass (fs, 3600, 0.75); break;
        }
    }
    inline double process (double x) { for (auto& f : f5) x = f.process (x); return x; }
private:
    double fs = 48000;
    int current = -1;
    Biquad f5[5];
};

} // namespace decade
