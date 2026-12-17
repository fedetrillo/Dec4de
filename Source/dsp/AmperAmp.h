// AmperAmp.h - 4MPER: an office intercom amp and speaker built into an 80s Amper push-button telephone.
#pragma once
#include "Filters.h"
#include <cmath>

// The amp and speaker are a transistor office intercom (Fede's schematic): see AmperIntercom.
// Fede is happy with this 70s transistor intercom (2026-12-17).
namespace decade
{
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

// The intercom amp (Fede's schematic, "FIGURA 2" of an intercom kit), the heart of 4MPER:
//   input winding of T2, a small 110 V : 6 V mains transformer used backwards as a step-up (~x18; its
//   primary inductance thins the lows, leakage + C2 10n roll the top off near 5 kHz, the little core
//   saturates on low notes) -> C1 470n -> Q1 BC548 common emitter with R1 3M3 from the output back to
//   its base (shunt feedback, gain ~ R1 / source) -> R3 470R -> Q2 TIP115 PNP Darlington, single-ended
//   class A straight into the 8 ohm speaker (~120 mA standing, ~1 V across the cone at rest)
//   -> supply: 6+6 V transformer, 1N4002s, C4 2200u, R4 15R 1W, C3 470u (sag, a touch of 100 Hz ripple).
// The class A stage pushes up to the rail but can only pull down by its ~1 V of standing voltage, so it
// cuts off hard on one side: the gated, ripping intercom sound.
// What goes into T2:
//   guitar: the jack straight onto the 6 ohm winding through VOLUME; the pickup's ~10k against 6 ohm
//           loses most of the signal, the step-up wins a little of it back;
//   MICRO:  the handset earpiece used as a microphone (Fede: the receiver, not the mic capsule):
//           no lows, a big honky resonance near 1 kHz, a second peak near 3 kHz, nothing above ~4.5 kHz.
// GAIN scales R1 (330k..3M3). DES = a tired supply (lower rail, more sag through R4).
class AmperIntercom
{
public:
    struct Params
    {
        double volume = 0.6;   // 0..1, guitar input pot
        double gain = 0.4;     // 0..1, R1 330k..3M3
        double mic = 0.0;      // 0 = guitar into T2, 1 = earpiece as a mic (crossfade)
        double level = 0.5;    // 0..1, how loud the sound hits the earpiece-mic
        double battery = 1.0;  // 1 = healthy supply, 0 = worn out
    };
    void setParams (const Params& p) { prm = p; }
    void prepare (double fs)
    {
        this->fs = fs;
        cap[0].setHighPass (fs, 300.0, 0.7);        // the receiver as a mic
        cap[1].setPeak (fs, 950.0, 3.0, 8.0);
        cap[2].setPeak (fs, 2900.0, 3.5, 5.0);
        cap[3].setLowPass (fs, 4500.0, 0.8);
        tHp.setLowPass (fs, 160.0);                 // T2 primary inductance
        tLp.setLowPass (fs, 5200.0, 0.75);          // leakage + C2
        core.setLowPass (fs, 60.0);
        c1Hp.setLowPass (fs, 25.0);
        outHp.setLowPass (fs, 20.0);                // the speaker only sees the AC
        sagA = std::exp (-1.0 / (0.007 * fs));       // R4 15R x C3 470u
        reset();
    }
    void reset()
    {
        for (auto& b : cap) b.reset();
        tLp.reset(); tHp.reset(); core.reset(); c1Hp.reset(); outHp.reset();
        vcc = 6.7; iAvg = 0.12; ph = 0.0;
    }
    // x in volts at the jack, trem = tremolo gain; returns roughly full scale = 1
    inline double process (double x, double trem)
    {
        const double v = prm.volume;
        double g = 0.006 * v * v * (0.3 + 0.7 * v) * x;
        if (prm.mic > 0.001)
        {
            double m = x * (0.002 + 0.08 * prm.level * prm.level);
            for (auto& b : cap) m = b.process (m);
            g = (1.0 - prm.mic) * g + prm.mic * m;
        }
        double s = g * trem;
        // step-up transformer with a small core: flux ~ integral of v, saturates on lows
        s = tHp.highPass (18.0 * s);
        const double flux = core.lowPass (s);
        s -= 0.6 * (flux - 0.35 * std::tanh (flux / 0.35));
        s = tLp.process (s);
        s = c1Hp.highPass (s);
        // shunt feedback: output ~ -R1 / Rsource * v; Rsource ~ 3k (8 ohm x 18^2 + windings)
        const double r1 = 330.0e3 * std::pow (10.0, prm.gain);
        double y = -(r1 / 3.0e3) * s;
        // single-ended class A into 8 ohm: ~1 V at rest, up to the rail, down only to cut-off
        const double rest = 0.96 * vcc / 6.7;
        const double up = std::max (0.5, vcc - 0.9 - rest);
        y = y >= 0.0 ? up * std::tanh (y / up) : -rest * hardish (-y / rest);
        // supply: mean current through R4, 100 Hz ripple off the reservoir
        const double i = (rest + y) / 8.0;
        iAvg = i + sagA * (iAvg - i);
        ph += 100.0 / fs; if (ph >= 1.0) ph -= 1.0;
        const double bat = prm.battery;
        const double r4 = 15.0 + 45.0 * (1.0 - bat);
        vcc = std::max (2.5, 8.6 - 2.6 * (1.0 - bat) - r4 * iAvg - (0.12 + 0.3 * (1.0 - bat)) * (1.0 - ph));
        return outHp.highPass (y) * 0.32;
    }
    double supply() const { return vcc; }
    double drive (double y) const { return std::abs (y) * 5.0 / std::max (0.5, vcc - 0.9); }
private:
    static inline double hardish (double r) { return r / std::pow (1.0 + std::pow (std::abs (r), 6.0), 1.0 / 6.0); }
    Params prm;
    double fs = 48000.0, sagA = 0.99, vcc = 6.7, iAvg = 0.12, ph = 0.0;
    Biquad cap[4], tLp;
    OnePole tHp, core, c1Hp, outHp;
};
}
