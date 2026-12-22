// TeslaCoil.h - T3SL4: a singing Tesla coil. The guitar does not go through the coil: it drives the
// interrupter that switches the coil on and off, and what you hear is the air around the spark.
// Three coils (schematics in project-files tesla/esquemas):
//   INTERRUPTOR - DRSSTC / SSTC with a music interrupter (Kaizer / ctc-labs: LM741 low-pass, Schmitt
//                 squarer, 555 one-shot = ON TIME). One spark burst per cycle of the note.
//   PLASMA      - the arc as a speaker (TL494 / class-E with audio on the PWM): spark power follows the
//                 waveform around an idle level; sound = derivative of the heat put into the air.
//   CHISPERO    - Fede's classic spark-gap coil (3 kV / 20 mA NST, C1 6 nF, static gap): the tank
//                 charges from the mains and the gap fires when it breaks down; the guitar only works
//                 the variac (its envelope sets the supply), so it buzzes at the mains rhythm.
#pragma once
#include "Filters.h"
#include <cmath>
#include <cstdint>

namespace decade
{
// Fast deterministic noise (xorshift), -1..1.
struct TeslaNoise
{
    uint32_t s = 0x9e3779b9u;
    inline double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s * (2.0 / 4294967295.0) - 1.0; }
    inline double uni() { return 0.5 + 0.5 * next(); }
};

// One spark burst and the sound it makes in the air: the channel heats during the on-time (a pressure
// rise), then cools (a slower pull back), and the streamers crackle while it burns.
class SparkVoice
{
public:
    void prepare (double fs)
    {
        this->fs = fs;
        crackBp[0].setHighPass (fs, 1400.0, 0.7);
        crackBp[1].setLowPass (fs, 14000.0, 0.7);
        bodyLp.setLowPass (fs, 9000.0);
        reset();
    }
    void reset()
    {
        pulseLeft = 0; pulseLen = 1; pulseAmp = 0; cool = 0; crackEnv = 0;
        for (auto& b : crackBp) b.reset();
        bodyLp.reset();
    }
    // amp: burst energy (0..~1.5), onTimeSec: burst length, chaos: 0..1 (streamer crackle, branching)
    void trigger (double amp, double onTimeSec, double chaos)
    {
        const double jitter = 1.0 + chaos * 0.35 * n.next();          // the arc never lands the same way twice
        const double a = amp * jitter;
        pulseLen = std::max (2, (int) std::round (onTimeSec * fs));
        pulseLeft = pulseLen;
        pulseAmp = a;
        coolA = std::exp (-1.0 / (fs * (0.00025 + 0.6 * onTimeSec)));
        crackEnv += a * (0.25 + 1.1 * chaos);
        crackA = std::exp (-1.0 / (fs * (0.0002 + 1.2 * onTimeSec)));
        branches = chaos * std::min (1.0, onTimeSec / 0.0002);
    }
    inline double process()
    {
        double y = 0.0;
        if (pulseLeft > 0)
        {
            // raised-sine heat pulse; the pressure is its rise (heat put in) then the cooling below
            const double t = 1.0 - (double) pulseLeft / (double) pulseLen;
            double h = std::sin (kPi * t);
            if (branches > 0.0 && n.uni() < branches * 0.02) h *= 0.4 + 0.6 * n.uni();   // streamers forking
            y += pulseAmp * h;
            cool += pulseAmp * h * 0.92;                 // heat stored in the channel
            --pulseLeft;
        }
        y -= cool * (1.0 - coolA);                     // ...given back as the channel cools
        cool *= coolA;
        y = bodyLp.lowPass (y);
        if (crackEnv > 1.0e-6)
        {
            double c = n.next() * crackEnv;
            c = crackBp[1].process (crackBp[0].process (c));
            y += c * 0.55;
            crackEnv *= crackA;
        }
        return y;
    }
    bool active() const { return pulseLeft > 0 || crackEnv > 1.0e-4 || std::abs (cool) > 1.0e-3; }
private:
    double fs = 192000.0;
    int pulseLeft = 0, pulseLen = 1;
    double pulseAmp = 0, cool = 0, coolA = 0.99, crackEnv = 0, crackA = 0.99, branches = 0;
    Biquad crackBp[2];
    OnePole bodyLp;
    TeslaNoise n;
};

class TeslaCoil
{
public:
    enum Mode { interruptor = 0, plasma, chispero };
    struct Params
    {
        int mode = interruptor;
        double power = 0.6;     // 0..1 bus / supply voltage
        double onTimeUs = 120;  // 20..400 us
        double bpsMax = 800;    // highest break rate the bridge is allowed (Hz)
        double track = 0.6;     // 0..1: raw comparator (every harmonic fires) .. clean pitch tracking
        double dyn = 0.3;       // 0..1: on-time follows how hard you play
        double arc = 0.4;       // 0..1: streamer crackle, flicker, randomness
        double bias = 0.35;     // PLASMA idle power 0..1
        double gap = 0.5;       // CHISPERO gap width 0..1 (wider = fewer, bigger bangs)
        bool mains60 = false;   // CHISPERO: 50 or 60 Hz
    };

    void prepare (double fsIn)
    {
        fs = fsIn;
        voice.prepare (fs);
        envAtt = std::exp (-1.0 / (fs * 0.001));
        envRel = std::exp (-1.0 / (fs * 0.12));
        dcIn.setLowPass (fs, 30.0);
        outHp.setLowPass (fs, 60.0);
        // PLASMA: thermophone = pressure follows d/dt of the heat; the arc's thermal mass smooths it
        thermal.setLowPass (fs, 2200.0);
        sizzle[0].setHighPass (fs, 3000.0, 0.7);
        sizzle[1].setLowPass (fs, 16000.0, 0.7);
        flick.setLowPass (fs, 18.0);
        setTrack (0.6);
        reset();
    }
    void reset()
    {
        voice.reset();
        for (auto& b : trackLp) b.reset();
        dcIn.reset(); outHp.reset(); thermal.reset(); flick.reset();
        for (auto& b : sizzle) b.reset();
        env = 0; high = false; sinceFire = 1.0e9; prevHeat = 0; arcLit = true; deadFor = 0;
        mainsPh = 0; vCap = 0; humPh = 0; lastTrack = -1;
        activity = 0;
    }
    void setParams (const Params& np)
    {
        p = np;
        if (std::abs (p.track - lastTrack) > 1.0e-3) setTrack (p.track);
    }

    // x in volts-ish (guitar ~ +-0.3), returns pressure at the mic (arbitrary units ~ +-1)
    inline double process (double x)
    {
        x = dcIn.highPass (x);
        const double a = std::abs (x);
        env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);
        double y = 0.0;
        switch (p.mode)
        {
            case interruptor: y = runInterruptor (x); break;
            case plasma:      y = runPlasma (x); break;
            default:          y = runChispero (x); break;
        }
        activity = std::max (activity * 0.99995, 0.0);
        return outHp.highPass (y);
    }

    double sparkActivity() const { return activity; }   // 0..~1 for the GUI arcs
    double capVoltage() const { return vCap; }

private:
    void setTrack (double t)
    {
        lastTrack = t;
        // the LM741 input filter: with TRACK up it rolls off lower so only the fundamental reaches the squarer
        const double fc = 4000.0 * std::pow (180.0 / 4000.0, t);
        trackLp[0].setLowPass (fs, fc, 0.6);
        trackLp[1].setLowPass (fs, fc * 1.3, 0.55);
    }

    inline double runInterruptor (double x)
    {
        double s = trackLp[1].process (trackLp[0].process (x));
        sinceFire += 1.0;
        // Schmitt squarer: hysteresis scales with the playing level (with TRACK), never below the noise floor
        const double hy = std::max (0.002, (0.02 + 0.3 * p.track) * envFiltered (s));
        bool fire = false;
        if (! high && s > hy) { high = true; fire = true; }
        else if (high && s < -hy) high = false;
        if (fire && env > 0.004)
        {
            // the bridge's limits: max break rate and ~10 % duty
            const double minGap = fs / p.bpsMax;
            if (sinceFire >= minGap)
            {
                const double period = sinceFire / fs;
                const double lvl = std::min (1.0, env / 0.25);
                double ot = p.onTimeUs * 1.0e-6 * ((1.0 - p.dyn) + p.dyn * std::sqrt (lvl));
                ot = std::min (ot, 0.12 * std::min (period, 0.05));
                ot = std::max (ot, 12.0e-6);
                // spark energy: bus voltage squared times on-time, the arc length saturates (OCD trips)
                const double e = p.power * p.power * (ot / 120.0e-6);
                const double amp = 1.4 * std::tanh (0.9 * std::sqrt (e));
                voice.trigger (amp, ot, p.arc);
                activity = std::min (1.5, activity + 0.15 + amp);
                sinceFire = 0.0;
            }
        }
        return voice.process();
    }
    double sEnv = 0;
    inline double envFiltered (double s)
    {
        const double a = std::abs (s);
        sEnv = a > sEnv ? a + 0.9 * (sEnv - a) : a + (1.0 - 1.0 / (fs * 0.03)) * (sEnv - a);
        return sEnv;
    }

    inline double runPlasma (double x)
    {
        // modulation: spark power = idle + audio, clamped between out (0) and the duty limit (1)
        const double drive = 0.8 + 5.0 * p.power;
        const double fl = 1.0 + p.arc * 0.25 * flick.lowPass (n.next() * 6.0);
        double pw = (p.bias + drive * x) * fl;
        // the arc goes out when the power falls too low and reignites with a snap
        if (pw < 0.03)
        {
            pw = 0.0;
            deadFor += 1.0;
            if (deadFor > fs * 0.0004) arcLit = false;
        }
        else
        {
            if (! arcLit) { voice.trigger (0.35 + 0.6 * p.arc, 40.0e-6, p.arc); arcLit = true; }
            deadFor = 0;
        }
        pw = pw > 1.0 ? 1.0 + 0.15 * std::tanh ((pw - 1.0) * 3.0) : pw;      // duty limit (soft knee)
        const double heat = thermal.lowPass (pw);
        double y = (heat - prevHeat) * fs / 2200.0;                          // thermophone: d(heat)/dt
        prevHeat = heat;
        // carrier hash: the arc sizzles in proportion to its power
        const double hs = sizzle[1].process (sizzle[0].process (n.next())) * pw * (0.04 + 0.22 * p.arc);
        activity = std::max (activity, 0.6 * pw);
        return 2.0 * y + hs + voice.process();
    }

    inline double runChispero (double x)
    {
        (void) x;
        // the variac follows how hard you play (fast up, slow down)
        const double supply = p.power * std::min (1.0, env / 0.12);
        const double fMains = p.mains60 ? 60.0 : 50.0;
        mainsPh += fMains / fs; if (mainsPh >= 1.0) mainsPh -= 1.0;
        const double vSrc = supply * std::sin (2.0 * kPi * mainsPh);          // NST output, normalised
        // the 20 mA NST charges C1 through its leakage: a lag of ~1.5 ms
        vCap += (vSrc - vCap) * (1.0 / (fs * 0.0015));
        const double vb = (0.18 + 0.7 * p.gap) * (1.0 + p.arc * 0.12 * n.next());   // breakdown voltage wobbles
        if (std::abs (vCap) > vb)
        {
            const double e = vCap * vCap;                                     // 1/2 C V^2
            const double amp = 2.2 * std::tanh (1.6 * e / 0.5);
            // the tank rings ~30-80 us per bang; quench depends on how hot the gap is
            voice.trigger (amp, (30.0 + 60.0 * p.gap) * 1.0e-6, std::min (1.0, 0.5 + p.arc));
            activity = std::min (1.5, activity + 0.3 + amp);
            vCap *= 0.05 * n.uni();
        }
        // the NST's own 100/120 Hz hum through the case (quiet)
        humPh += 2.0 * fMains / fs; if (humPh >= 1.0) humPh -= 1.0;
        const double hum = supply * 0.015 * (std::sin (2.0 * kPi * humPh) + 0.4 * std::sin (6.0 * kPi * humPh));
        return voice.process() + hum;
    }

    double fs = 192000.0;
    Params p;
    SparkVoice voice;
    TeslaNoise n;
    Biquad trackLp[2], sizzle[2];
    OnePole dcIn, outHp, thermal, flick;
    double env = 0, envAtt = 0, envRel = 0, sinceFire = 1.0e9, prevHeat = 0, deadFor = 0;
    bool high = false, arcLit = true;
    double mainsPh = 0, vCap = 0, humPh = 0, lastTrack = -1, activity = 0;
};
}
