// TwoVco.h - 2VC0: a small two-oscillator analog monosynth (Fede's block diagram, 2026-12-17).
//
//   VCO 1 (ramp) ----------------------\
//   VCO 2 (ramp / pulse, PW%, PWM,  ----> MIXER -> SV-VCF (LP / BP, FREQ, Q) -> VCA (INITIAL + AR) -> out
//          hard SYNC to VCO 1)          /
//   NOISE ------------------------------/
//
//   AR envelope: ATTACK, RELEASE, AMOUNT, GATE / TRIG mode, REPEAT, ONE SHOT
//   LFO: ramp / rect / tri / saw, AMOUNT, FREQ, HI / LOW range
//   8 routing switches: AR and LFO into VCO 1, VCO 2, VCF and VCA.
//
// Runs at the oversampled rate (the processor uses 2x). Oscillators are PolyBLEP (sync included),
// the filter is a zero-delay-feedback state-variable with a soft-saturating integrator loop, so high Q
// sings and self-oscillates without blowing up. A little per-oscillator drift keeps it alive.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "QuickMath.h"

namespace decade
{

class TwoVco
{
public:
    struct Params
    {
        // VCO 1 / VCO 2 (semitones relative to the played note)
        double vco1Tune = 0.0, vco2Tune = 0.0, vco2Fine = 0.0;
        bool vco2Square = false;        // false = ramp, true = pulse
        double pw = 0.5;                // 0.05..0.95
        bool pwm = false, sync = false;
        bool vco1Ar = false, vco1Lfo = false, vco2Ar = false, vco2Lfo = false;
        // mixer 0..1
        double mix1 = 0.8, mix2 = 0.8, mixNoise = 0.0;
        // filter
        double cutoffHz = 2000.0, q = 0.3;        // q 0..1
        bool bandPass = false, vcfAr = true, vcfLfo = false;
        double kbdTrack = 0.5;                    // 0..1 (ADVANCED)
        // VCA
        double initial = 0.0;                     // 0..1
        bool vcaAr = true, vcaLfo = false;
        // envelope
        double attackMs = 5.0, releaseMs = 300.0, arAmount = 0.5;
        bool trigMode = false, repeat = false;
        // LFO
        int lfoWave = 2;                          // 0 ramp, 1 rect, 2 tri, 3 saw
        double lfoHz = 5.0, lfoAmount = 0.0;
        // ADVANCED
        double glideMs = 0.0, velocity = 0.5, drift = 0.5;
        // external audio (guitar / bass) into the mixer, 0..1
        double mixExt = 0.0;
        // ESTADO: 0 = fresh from the factory .. 1 = forty years in a shed (drift, mistuning, a leaky VCA,
        // a tired filter, slow capacitors, hiss, 50 Hz hum and crackle)
        double age = 0.0;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        setParams (p); reset();
    }

    void reset()
    {
        ph1 = 0.0; ph2 = 0.37; lfoPh = 0.0; env = 0.0; stage = Idle;
        ic1 = ic2 = 0.0; driftA = driftB = 0.0; vcaSm = 0.0; dc = 0.0;
        curNote = targetNote = 60.0; gateOn = false; lfoHeld = 0.0; lastLfoRect = 0.0;
    }

    void setParams (const Params& np)
    {
        p = np; baseCut = std::log2 (std::max (20.0, p.cutoffHz));
        const double qn = std::clamp (p.q, 0.0, 1.0) * (1.0 - 0.12 * p.age);          // tired resonance
        k = 2.0 * std::pow (1.0 - qn, 1.6) + 0.004 - 0.03 * qn * qn;                   // goes slightly negative at the top: self-oscillation
    }

    // ---- note control (mono, called by the processor's voice / arp logic)
    void noteOn (double note, float vel, bool legato)
    {
        targetNote = (double) note;
        // GLIDE slides from the last pitch whenever a note was still sounding; otherwise jump
        if (p.glideMs <= 0.0 || (stage == Idle && ! legato)) curNote = targetNote;
        if (! legato) settle = -0.18 * p.age;          // an old oscillator lands flat and pulls up into tune
        velGain = 1.0 - p.velocity * (1.0 - std::clamp ((double) vel, 0.0, 1.0));
        gateOn = true;
        if (! legato || p.trigMode) startEnv();
    }
    void noteOff() { gateOn = false; if (! p.trigMode && stage != Idle) stage = Release; }
    void oneShot() { startEnv(); if (! gateOn) shotPending = true; }
    void setPitchBend (double semis) { bend = semis; }
    // pitch following (guitar tracking): move the target without retriggering
    void glideTo (double note) { targetNote = note; if (p.glideMs <= 0.0) curNote = note; }
    bool isGateOn() const { return gateOn; }

    // ---- meters for the GUI
    double envValue() const { return env; }
    double lfoValue() const { return lfoOut; }
    double cutoffNow() const { return lastCut; }

    inline double process (double ext = 0.0)
    {
        // ---------------- LFO
        const double lfoHz = p.lfoHz;
        lfoPh += lfoHz / fs;
        if (lfoPh >= 1.0) lfoPh -= 1.0;
        double l;
        switch (p.lfoWave)
        {
            case 0:  l = 2.0 * lfoPh - 1.0; break;                       // ramp up
            case 1:  l = lfoPh < 0.5 ? 1.0 : -1.0; break;                // rect
            case 2:  l = 4.0 * std::abs (lfoPh - 0.5) - 1.0; break;      // triangle
            default: l = 1.0 - 2.0 * lfoPh; break;                       // saw down
        }
        // round the rect's corners a touch (an analog LFO square is not instant)
        lfoSm += (l - lfoSm) * lfoSmA;
        lfoOut = (p.lfoWave == 1 ? lfoSm : l);
        const double lfo = lfoOut * p.lfoAmount;

        // ---------------- AR envelope
        switch (stage)
        {
            case Attack:
                env += attackInc * (1.25 - env);                // RC charge toward a level above 1: analog-ish curve
                if (env >= 1.0) { env = 1.0; stage = (p.trigMode || shotPending) ? Release : Hold; shotPending = false; }
                break;
            case Hold:
                if (! gateOn) stage = Release;
                break;
            case Release:
                env *= releaseMul;
                if (env < 1.0e-4)
                {
                    env = 0.0; stage = Idle;
                    if (p.repeat && gateOn) startEnv();
                }
                break;
            default: break;
        }
        if (p.repeat && gateOn && stage == Hold) stage = Release;   // REPEAT cycles A-R while a key is held
        const double ar = env * p.arAmount;

        // ---------------- pitch
        if (curNote != targetNote)
        {
            const double d = targetNote - curNote;
            curNote += d * glideA;
            if (std::abs (d) < 1.0e-4) curNote = targetNote;
        }
        // slow drift: random walk filtered to ~0.3 Hz, a few cents
        // slow drift: a new random target every second or so, approached smoothly (values ~ -1..1)
        if (--driftCount <= 0) { driftTA = rnd(); driftTB = rnd(); driftCount = (int) (fs * (0.6 + 0.8 * std::abs (rnd()))); }
        driftA += driftLp * (driftTA - driftA);
        driftB += driftLp * (driftTB - driftB);
        const double a = p.age;
        const double cents = p.drift * 0.06 + a * 0.22;                // drift: a few cents new, a quarter tone old
        settle *= settleA;
        const double stretch = a * 0.012 * (curNote - 60.0);           // worn expo converter: octaves no longer quite octaves
        const double base = curNote + bend + settle + stretch;
        double n1 = base + p.vco1Tune + cents * driftA;
        double n2 = base + p.vco2Tune + p.vco2Fine + cents * driftB + a * 0.11;   // VCO 2 has wandered sharp
        if (p.vco1Ar) n1 += 24.0 * ar;
        if (p.vco1Lfo) n1 += 12.0 * lfo;
        if (p.vco2Ar) n2 += 24.0 * ar;
        if (p.vco2Lfo) n2 += 12.0 * lfo;
        const double f1 = std::clamp (noteHz (n1), 0.5, 0.45 * fs);
        const double f2 = std::clamp (noteHz (n2), 0.5, 0.45 * fs);
        const double dt1 = f1 / fs, dt2 = f2 / fs;

        // ---------------- VCO 1 (ramp, master)
        ph1 += dt1;
        bool wrapped = false; double wrapFrac = 0.0;
        if (ph1 >= 1.0) { ph1 -= 1.0; wrapped = true; wrapFrac = ph1 / dt1; }
        double o1 = 2.0 * ph1 - 1.0 - polyBlep (ph1, dt1);

        // ---------------- VCO 2 (ramp / pulse, sync to VCO 1)
        double pw = p.pw;
        if (p.pwm) pw += 0.45 * lfoOut * std::max (0.3, p.lfoAmount);   // PWM from the LFO (works even at low AMOUNT)
        pw = std::clamp (pw, 0.03, 0.97);
        const double prev2 = ph2;
        ph2 += dt2;
        double o2;
        if (p.sync && wrapped)
        {
            // hard sync: reset at VCO 1's wrap point, with a BLEP for the jump
            const double before = waveVal (prev2 + dt2 * (1.0 - wrapFrac), pw);
            ph2 = dt2 * wrapFrac;
            const double after = waveVal (ph2, pw);
            o2 = after + 0.5 * (before - after) * blepStep (wrapFrac);
            o2 += bandLimitCorners (ph2, dt2, pw);
        }
        else
        {
            if (ph2 >= 1.0) ph2 -= 1.0;
            o2 = waveVal (ph2, pw) + bandLimitCorners (ph2, dt2, pw);
        }

        // ---------------- noise (white, from a 32-bit LFSR-ish generator)
        const double nz = rnd();

        // ---------------- mixer (passive summing into the filter: gentle saturation when hot)
        double mix = p.mix1 * o1 + p.mix2 * o2 + p.mixNoise * nz * 0.9 + p.mixExt * ext * 5.0;
        mix = 0.55 * mix;

        // ---------------- SV-VCF
        double cutOct = baseCut;
        cutOct += p.kbdTrack * (curNote - 60.0) / 12.0;
        cutOct += a * (-0.45 + 0.25 * driftA);                          // the filter has drifted down and wanders
        if (p.vcfAr) cutOct += 6.0 * ar * velGainEnv();
        if (p.vcfLfo) cutOct += 3.0 * lfo;
        const double fc = std::clamp (quick::exp2 (cutOct), 15.0, 0.42 * fs);
        lastCut = fc;
        const double g = std::tan (3.14159265358979 * fc / fs);
        // ZDF SVF with tanh on the band state (TPT, Zavalishin), one Newton-free step: saturate the stored state
        const double s1 = sat (ic1), s2 = ic2;
        const double hp = (mix - (k * s1) - g * s1 - s2) / (1.0 + g * (k + g));
        const double bp = g * hp + s1;
        const double lp = g * bp + s2;
        ic1 = g * hp + bp; ic2 = g * bp + lp;
        ic1 = std::clamp (ic1, -6.0, 6.0); ic2 = std::clamp (ic2, -6.0, 6.0);
        double y = p.bandPass ? bp * (0.6 + 0.8 * k) : lp;

        // ---------------- VCA
        double gain = p.initial;
        if (p.vcaAr) gain += env * velGain;
        if (p.vcaLfo) gain *= 1.0 - 0.5 * p.lfoAmount * (1.0 - lfoOut);   // tremolo
        gain = std::clamp (gain, 0.0, 1.0);
        vcaSm += (gain - vcaSm) * 0.02;                // a few us of slew: no zipper on GATE edges
        y *= vcaSm * vcaSm * (3.0 - 2.0 * vcaSm) + a * 0.012;      // OTA-ish curve near zero; an old VCA never quite closes

        if (a > 0.0)
        {
            // hiss, mains hum (50 Hz and its buzz) and the odd crackle of dirty contacts
            humPh += 50.0 / fs; if (humPh >= 1.0) humPh -= 1.0;
            const double hum = std::sin (6.283185307 * humPh) + 0.35 * std::sin (6.283185307 * 3.0 * humPh) + 0.15 * std::sin (6.283185307 * 5.0 * humPh);
            y += a * (0.0035 * rnd() + 0.004 * a * hum);
            if (crackle > 1.0e-4) { y += crackle * rnd(); crackle *= crackleA; }
            else if ((double) (uint32_t) (seed >> 1) * (1.0 / 2147483648.0) < a * a * 2.5 / fs) crackle = 0.06 * a;
            // dried-out coupling caps: the top end goes dull
            hfLp += (y - hfLp) * hfA;
            y = hfLp;
        }

        // DC blocker (the BP output / asymmetric PW carries DC)
        dc += (y - dc) * dcA;
        return quick::tanh (0.9 * (y - dc)) / 0.9;
    }

    void updateRates()
    {
        attackInc = 1.0 - std::exp (-1.0 / (0.001 * std::max (0.5, p.attackMs * (1.0 + 0.5 * p.age)) * fs * 0.72));
        releaseMul = std::exp (-1.0 / (0.001 * std::max (2.0, p.releaseMs * (1.0 + 0.6 * p.age)) * fs / 4.6));
        settleA = std::exp (-1.0 / (0.09 * fs));
        crackleA = std::exp (-1.0 / (0.0015 * fs));
        hfA = 1.0 - std::exp (-2.0 * 3.14159265358979 * std::min (0.45 * fs, 20000.0 * std::pow (0.3, p.age)) / fs);
        glideA = p.glideMs > 0.0 ? 1.0 - std::exp (-1.0 / (0.001 * p.glideMs * fs / 3.0)) : 1.0;
        driftLp = 1.0 - std::exp (-2.0 * 3.14159265358979 * (0.3 + 0.9 * p.age) / fs);
        lfoSmA = 1.0 - std::exp (-2.0 * 3.14159265358979 * 400.0 / fs);
        dcA = 1.0 - std::exp (-2.0 * 3.14159265358979 * 12.0 / fs);
    }

private:
    enum Stage { Idle, Attack, Hold, Release };

    void startEnv() { stage = Attack; }
    double velGainEnv() const { return 0.5 + 0.5 * velGain; }

    static double noteHz (double n) { return 440.0 * quick::exp2 ((n - 69.0) / 12.0); }
    static double sat (double x) { return x / std::sqrt (1.0 + 0.12 * x * x); }    // soft, keeps small-signal gain 1

    static double polyBlep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    // residual of a unit step that happened frac samples ago (0..1): smooths the sync jump
    static double blepStep (double frac) { const double t = 1.0 - frac; return t * t; }

    double waveVal (double ph, double pw) const
    {
        ph -= std::floor (ph);
        if (p.vco2Square) return ph < pw ? 1.0 : -1.0;
        return 2.0 * ph - 1.0;
    }
    double bandLimitCorners (double ph, double dt, double pw) const
    {
        if (p.vco2Square)
        {
            double ph2s = ph - pw; if (ph2s < 0.0) ph2s += 1.0;
            return polyBlep (ph, dt) - polyBlep (ph2s, dt);
        }
        return -polyBlep (ph, dt);
    }

    double rnd()
    {
        seed = seed * 1664525u + 1013904223u;
        return (double) (int32_t) seed * (1.0 / 2147483648.0);
    }

    Params p; double baseCut = 11.0, k = 1.0;             // log2 of the cutoff, and the damping: they only move with the knobs
    double fs = 96000.0;
    double ph1 = 0, ph2 = 0, lfoPh = 0, lfoSm = 0, lfoOut = 0, lfoHeld = 0, lastLfoRect = 0;
    double env = 0, attackInc = 0.01, releaseMul = 0.999;
    Stage stage = Idle;
    bool gateOn = false, shotPending = false;
    double curNote = 60, targetNote = 60, bend = 0, glideA = 1, velGain = 1;
    double ic1 = 0, ic2 = 0, vcaSm = 0, dc = 0, dcA = 0.001, lastCut = 1000;
    double driftA = 0, driftB = 0, driftLp = 1e-5, lfoSmA = 0.05;
    double driftTA = 0, driftTB = 0; int driftCount = 0;
    double settle = 0, settleA = 0.9999, humPh = 0, crackle = 0, crackleA = 0.99, hfLp = 0, hfA = 1;
    uint32_t seed = 0x2C0FFEEu;
};

} // namespace decade
