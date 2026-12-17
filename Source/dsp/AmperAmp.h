// AmperAmp.h - 4MPER: a 1 W battery amp built into an 80s Spanish push-button telephone.
#pragma once
#include "Filters.h"
#include <cmath>

// Signal path (per sample, run oversampled):
//   in -> VOLUME (input pot, audio taper) -> tremolo (LFO on the drive) -> coupling cap (~70 Hz)
//      -> LM386-style power amp: gain 20..200 set by GAIN (pins 1-8), output swings around Vs/2 and
//         clips softly and asymmetrically against the 9 V battery rails, with sag through the
//         battery's internal resistance and a crossover dead zone that grows as the battery dies
//      -> 220 uF output cap into the 8 ohm speaker (~90 Hz)
// The speaker / handset voicings live in AmperSpeaker / AmperEarpiece (run at the base rate).
// TODO: replace the generic LM386 with the phone's own hands-free amp once Fede finds the schematic.
namespace decade
{
class AmperAmp
{
public:
    struct Params
    {
        double volume = 0.6;   // 0..1
        double gain = 0.5;     // 0..1 -> 20..200
        double battery = 1.0;  // 1 = fresh 9.4 V, 0 = nearly flat (~5.4 V)
    };

    void prepare (double fs)
    {
        this->fs = fs;
        inHp.setLowPass (fs, 70.0); inHp.reset();
        outHp.setLowPass (fs, 90.0); outHp.reset();
        bw.setLowPass (fs, 22000.0, 0.707); bw.reset();
        sagA = std::exp (-1.0 / (0.040 * fs));
        supplyNow = vBat();
        iAvg = 0.0;
    }
    void reset() { inHp.reset(); outHp.reset(); bw.reset(); supplyNow = vBat(); iAvg = 0.0; }
    void setParams (const Params& p) { prm = p; }

    // x in volts at the jack; tremGain is the tremolo multiplier (0..1); returns volts across the speaker
    inline double process (double x, double tremGain)
    {
        const double v = prm.volume;
        const double vol = v * v * (0.25 + 0.75 * v);           // audio-taper pot
        double s = x * vol * tremGain;
        s = inHp.highPass (s);
        const double A = 20.0 * std::pow (10.0, prm.gain);      // 20..200
        double y = A * s;

        // rails: the LM386 output sits at Vs/2; high side gives up ~1.3 V, low side ~0.8 V
        const double half = 0.5 * supplyNow;
        const double lp = std::max (0.3, half - 1.3), ln = std::max (0.3, half - 0.8);
        y = y >= 0.0 ? softLimit (y, lp) : -softLimit (-y, ln);
        // crossover notch of the class-AB output: almost nothing on a fresh battery, gated fuzz when it dies
        const double dz = 0.015 + 0.20 * (1.0 - prm.battery) * (1.0 - prm.battery);
        y -= dz * std::tanh (y / (dz + 1e-9)) * 0.9;
        y = bw.process (y);

        // battery sag: current into 8 ohm plus quiescent, through the internal resistance
        const double i = std::abs (y) / 8.0 + 0.004;
        iAvg = i + sagA * (iAvg - i);
        supplyNow = std::max (3.0, vBat() - rInt() * iAvg);

        return outHp.highPass (y);
    }
    double supply() const { return supplyNow; }

private:
    double vBat() const { return 5.4 + 4.0 * prm.battery; }
    double rInt() const { return 1.8 + 22.0 * (1.0 - prm.battery); }
    static inline double softLimit (double y, double L)
    {
        const double r = y / L;
        return L * r / std::pow (1.0 + std::pow (r, 2.5), 1.0 / 2.5);
    }

    Params prm;
    double fs = 48000.0, sagA = 0.999, supplyNow = 9.4, iAvg = 0.0;
    OnePole inHp, outHp;
    Biquad bw;
};

// Tremolo: a transistor-style LFO, sine bent towards a choppier shape as DEPTH rises.
class AmperTremolo
{
public:
    void prepare (double fs) { this->fs = fs; }
    void reset() { phase = 0.0; }
    // rate 0..1 -> 1..11 Hz; depth 0..1. Returns the gain multiplier for this sample.
    inline double next (double rate, double depth, bool on)
    {
        const double hz = 1.0 + 10.0 * rate * rate;
        phase += hz / fs; if (phase >= 1.0) phase -= 1.0;
        double l = 0.5 + 0.5 * std::sin (2.0 * kPi * phase);   // 0..1
        const double k = 1.0 + 4.0 * depth;                     // steeper edges at high depth
        l = 0.5 + 0.5 * std::tanh (k * (l - 0.5)) / std::tanh (0.5 * k) ;
        const double d = on ? depth : 0.0;
        dSm += 0.002 * (d - dSm);
        return 1.0 - dSm * (1.0 - l);
    }
    double lfo() const { return 0.5 + 0.5 * std::sin (2.0 * kPi * phase); }
private:
    double fs = 48000.0, phase = 0.0, dSm = 0.0;
};

// The hands-free speaker (~57 mm) behind the slotted grille of the plastic phone body.
class AmperSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 360.0, 1.1);
        f[1].setHighPass (fs, 200.0, 0.7);
        f[2].setPeak (fs, 540.0, 2.0, 3.5);     // body resonance
        f[3].setPeak (fs, 1600.0, 1.4, 4.0);    // cone break-up
        f[4].setPeak (fs, 3200.0, 3.0, 3.0);    // grille slots
        f[5].setPeak (fs, 4500.0, 2.5, -6.0);
        f[6].setLowPass (fs, 6500.0, 0.8);
        f[7].setLowPass (fs, 8500.0, 0.7);
        for (auto& b : f) b.reset();
    }
    inline double process (double x)
    {
        for (auto& b : f) x = b.process (x);
        return 0.6 * x;
    }
private:
    Biquad f[8];
};

// The handset earpiece: a small dynamic capsule, telephone band (300-3400 Hz), a bit of grit.
class AmperEarpiece
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 300.0, 0.54);
        f[1].setHighPass (fs, 300.0, 1.31);
        f[2].setPeak (fs, 1000.0, 1.5, 4.0);
        f[3].setPeak (fs, 2600.0, 2.5, 5.0);
        f[4].setLowPass (fs, 3400.0, 0.54);
        f[5].setLowPass (fs, 3400.0, 1.31);
        for (auto& b : f) b.reset();
    }
    inline double process (double x)
    {
        x = std::tanh (1.6 * x) / 1.6;
        for (auto& b : f) x = b.process (x);
        return 1.1 * x;
    }
private:
    Biquad f[6];
};

// MICRO: the handset earpiece used as a microphone (the classic trick: the small dynamic receiver,
// not the carbon / electret mic), into the two-transistor line-powered mic amp of a handset adapter
// (2N3904 common emitter + 2N3906, R5 330, R6 2k2 / R7 4k7 / R8 3k3 bias and feedback, C6 10u in,
// C5 .02u out to the line, C7 .02u across the supply).
// The receiver as a mic: no lows, a big honky resonance near 1 kHz, a second peak near 3 kHz, nothing
// above ~4.5 kHz, low output. The amp: ~26 dB, a ~6 V line supply, soft asymmetric BJT clipping, and the
// .02u coupling into the line's ~600 ohm thinning the bottom further.
class AmperMicro
{
public:
    void prepare (double fs)
    {
        cap[0].setHighPass (fs, 280.0, 0.7);
        cap[1].setPeak (fs, 950.0, 3.0, 9.0);       // receiver diaphragm resonance
        cap[2].setPeak (fs, 2900.0, 3.5, 6.0);
        cap[3].setPeak (fs, 1800.0, 2.5, -4.0);
        cap[4].setLowPass (fs, 4300.0, 1.0);
        cap[5].setLowPass (fs, 5200.0, 0.6);
        inHp.setLowPass (fs, 15.0);                 // C6 10u into the bias divider
        outHp.setLowPass (fs, 420.0);               // C5 .02u into ~600 ohm and the line network
        for (auto& b : cap) b.reset();
        inHp.reset(); outHp.reset();
    }
    // x in volts at the jack; level 0..1 = how loud you play into the receiver
    inline double process (double x, double level)
    {
        double s = x * (0.05 + 0.6 * level * level);
        for (auto& b : cap) s = b.process (s);
        s = inHp.highPass (s);
        // feedback pair: ~20x, swing limited by the ~6 V line supply (more room up than down)
        double y = 20.0 * s;
        y = y >= 0.0 ? 2.4 * std::tanh (y / 2.4) : -1.4 * std::tanh (-y / 1.4);
        y = outHp.highPass (y);
        return 0.3 * y;    // back to roughly guitar level for the amp
    }
private:
    Biquad cap[6];
    OnePole inHp, outHp;
};
}

