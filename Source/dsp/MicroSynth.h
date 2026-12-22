// MicroSynth.h - S1NT3: a late-70s analog guitar synthesizer (four voices from the string, a swept
// three-pole OTA filter and a squelch/attack-delay VCA), from the 1978 schematics of the guitar and
// the bass versions (they differ only in the envelope smoothing caps and the sweep generator's range).
//
// node 1 = A2A preamp ............................ GUITAR voice (R6 100K lin -> R5 13K)
//          |-> 700 Hz 3-pole low-pass (A2B) = node 3
//          |      |-> full-wave rectifier (A3B/A3A, SQUELCH offset) -> 413 Hz HP (C12/R26) .. OCTAVE voice (R28 -> R29 8.2K)
//          |      |-> comparator (A6A) -> 1.25 kHz LP (R34/C15) -> OTA A8, gain = envelope .. SQUARE voice (R36 -> R37 13K)
//          |      '-> adaptive Schmitt trigger (A15/A16) -> CD4013 /2
//          '-> OTA A18 x (flip-flop) = sub-octave track & hold -> R63 10K / C24 82n ........ SUB-OCTAVE voice (R61)
// envelope: log amp (A4A) -> smoothing filter (A4B) -> peak follower (A5B); squelch detector (A5A);
//           attack detector (A7B, TRIGGER pot) fires the VCF sweep and restarts the VCA.
// VCF: three CA3094 OTA integrators (A10-A12, 3.3 nF each) with RESONANCE feedback. The sweep generator
//      (A13 + C28) jumps to START FREQ on each attack and glides to STOP FREQ at SWEEP RATE.
// VCA: CA3094 (A14); opens after an ATTACK DELAY (R101 + C30 10u), closes on silence (squelch).
#pragma once
#include "Filters.h"
#include <cmath>
#include <algorithm>

namespace decade
{
class MicroSynth
{
public:
    struct Params
    {
        bool bass = false;
        double guitar = 0.5, octave = 0.0, sub = 0.5, square = 0.5;   // voice sliders 0..1 (100K lin)
        double resonance = 0.3, start = 0.8, stop = 0.2, rate = 0.5;  // filter sliders 0..1
        double trigger = 0.6, attackDelay = 0.0, squelch = 0.3;       // 0..1
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        lp700[0].setLowPass (fs, 1.0 / (2 * kPi * 2.2e3 * 0.1e-6));      // R7 C1  ~723 Hz
        lp700[1].setLowPass (fs, 1.0 / (2 * kPi * 3.3e3 * 0.022e-6));    // R8 C2  ~2.2 kHz
        lp700[2].setLowPass (fs, 1.0 / (2 * kPi * 33e3 * 0.0022e-6));    // R9 C3  ~2.2 kHz
        octLp.setLowPass (fs, 1.0 / (2 * kPi * 27e3 * 0.0018e-6));       // R16 C5 ~3.3 kHz
        octHp.setLowPass (fs, 1.0 / (2 * kPi * 820.0 * 0.47e-6));        // C12 R26 ~413 Hz (used as high-pass)
        octHp2.setLowPass (fs, 25.0);
        sqLp.setLowPass (fs, 1.0 / (2 * kPi * 2.7e3 * 0.047e-6));        // R34 C15 ~1.25 kHz
        sqHp.setLowPass (fs, 1.0 / (2 * kPi * 2.7e3 * 1.0e-6));          // C6 R17 ~59 Hz (high-pass)
        subLp.setLowPass (fs, 1.0 / (2 * kPi * 10e3 * 0.082e-6));        // R63 C24 ~194 Hz
        subLp2.setLowPass (fs, 1.0 / (2 * kPi * 3.9e3 * 0.1e-6));        // R55 C21: the flip-flop edge into A18
        inHp.setLowPass (fs, 1.0 / (2 * kPi * 4.7e3 * 1.0e-6));          // input coupling
        outHp.setLowPass (fs, 1.0 / (2 * kPi * 47e3 * 1.0e-6));          // C29 R96
        setModel (bass);
        reset();
    }

    void reset()
    {
        for (auto* f : { &lp700[0], &lp700[1], &lp700[2], &octLp, &octHp, &octHp2, &sqLp, &sqHp, &subLp, &subLp2, &inHp, &outHp, &smooth[0], &smooth[1], &smooth[2] })
            f->reset();
        env = peakP = peakN = 0; ff = 1; armed = true; schmittHigh = false; sqState = -1;
        vcf[0] = vcf[1] = vcf[2] = 0; sweep = 0; vca = 0; gateOpen = false; refractory = 0;
        logFast = logSlow = -100; triggers = 0; silent = 0;
    }

    void setParams (const Params& np)
    {
        if (np.bass != bass) { bass = np.bass; setModel (bass); }
        p = np;
        // the sweep generator: START / STOP are two voltages, the cutoff is exponential in them
        const double lo = bass ? 35.0 : 70.0, hi = bass ? 3500.0 : 7000.0;
        fStart = lo * std::pow (hi / lo, p.start);
        fStop  = lo * std::pow (hi / lo, p.stop);
        // SWEEP RATE: OTA integrator current; the bass board's 12K (R69) makes it slower
        const double tauMs = (bass ? 2.2 : 1.0) * 1600.0 * std::pow (6.0 / 1600.0, p.rate);
        sweepCoef = std::exp (-1.0 / (0.001 * tauMs * fs));
        // ATTACK DELAY: R101 (100K) + R99 into C30 (10u): from instant to about a second
        const double atkMs = 1.0 + 1100.0 * p.attackDelay * p.attackDelay;
        vcaAtt = std::exp (-1.0 / (0.001 * atkMs * fs));
        vcaRel = std::exp (-1.0 / (0.001 * (bass ? 60.0 : 35.0) * fs));
        // TRIGGER pot: how big a jump in the log envelope (dB) counts as a new note
        trigDb = 16.0 - 14.0 * p.trigger;
        // SQUELCH: below this the VCA closes and the octave rectifier gives nothing
        squelchV = 0.004 * std::pow (60.0, p.squelch);
        // resonance feedback around the three OTA stages (3 poles: oscillation at k = 8)
        k = 6.6 * p.resonance;
    }

    // x in volts at the input jack; returns volts at the output jack
    inline double process (double x)
    {
        // ---- A2A preamp (PRE-AMP GAIN trim set to about 6x)
        const double n1 = sat (6.0 * inHp.highPass (x), 7.5);
        // ---- envelope: rectified, log-amp + smoothing filter (3 RC), peak follower
        double e = std::abs (n1);
        for (auto& s : smooth) e = s.lowPass (e);
        env = e > env ? e + envAtt * (env - e) : e + envRel * (env - e);

        // ---- node 3: 700 Hz low-pass for the trackers
        double n3 = n1;
        for (auto& f : lp700) n3 = f.lowPass (n3);

        // OCTAVE: full-wave rectifier with the SQUELCH offset, then AC coupled
        double oct = std::max (0.0, std::abs (n3) - 0.35 * squelchV);
        oct = octLp.lowPass (oct);
        oct = octHp.highPass (oct);
        oct = octHp2.highPass (oct);

        // SQUARE: comparator with a little hysteresis on the high-passed node 3; OTA gain follows the envelope
        const double sIn = sqHp.highPass (n3);
        const double hyst = 0.012;
        if (sqState < 0 && sIn > hyst) sqState = 1;
        else if (sqState > 0 && sIn < -hyst) sqState = -1;
        double sq = sqLp.lowPass ((double) sqState);
        sq = sq * std::min (env, 3.0) * 0.9;

        // SUB-OCTAVE: adaptive Schmitt trigger (thresholds = half of the tracked peaks) -> /2 flip-flop
        peakP = n3 > peakP ? n3 : peakP * peakDecay;
        peakN = -n3 > peakN ? -n3 : peakN * peakDecay;
        // (the flip-flop is clocked on the zero crossing after the trigger armed, so the track & hold
        //  joins the half cycles without a step)
        if (! schmittHigh && n3 > 0.5 * peakP && peakP > 0.01) schmittHigh = true;
        else if (schmittHigh && n3 < 0.0 && prevN3 >= 0.0) { schmittHigh = false; ff = -ff; }
        prevN3 = n3;
        const double ffs = subLp2.lowPass (ff);
        double sub = subLp.lowPass (otaMul (1.6 * n3, ffs));

        // ---- attack detector: jump of the log envelope
        const double lg = 20.0 * std::log10 (env + 1.0e-5);
        logFast = lg + lfC * (logFast - lg);
        logSlow = lg + lsC * (logSlow - lg);
        if (refractory > 0) --refractory;
        const double rise = logFast - logSlow;
        const bool above = env > squelchV;
        if (armed && refractory == 0 && above && (rise > trigDb || ! gateOpen))
        {
            armed = false; refractory = (int) (0.045 * fs);
            sweep = 1.0;                      // VCF: back to START FREQ
            if (p.attackDelay > 0.02) vca *= 0.0;  // VCA: the attack delay starts again
            ++triggers;
        }
        if (! armed && rise < 0.4 * trigDb) armed = true;

        // squelch: the VCA closes when the envelope falls under the threshold (with some hysteresis)
        if (gateOpen) { if (env < 0.7 * squelchV) { if (++silent > (int) (0.012 * fs)) gateOpen = false; } else silent = 0; }
        else if (above) { gateOpen = true; silent = 0; }

        // ---- sweep generator: glides START -> STOP
        sweep *= sweepCoef;
        const double fc = fStop * std::pow (fStart / fStop, sweep);

        // ---- voice mixer into the VCF's virtual earth
        const double mix = pot (p.guitar, 13e3) * n1 + pot (p.octave, 8.2e3) * 2.6 * oct
                         + pot (p.square, 13e3) * sq + pot (p.sub, 20e3) * 1.0 * sub;

        // ---- VCF: three OTA one-poles (tanh input stage) with resonance feedback
        const double g = 1.0 - std::exp (-2.0 * kPi * std::min (fc, 0.2 * fs) / fs);
        double in = 0.55 * mix - k * vcf[2];
        for (int i = 0; i < 3; ++i)
        {
            vcf[i] += g * 1.6 * (std::tanh (in / 1.6) - std::tanh (vcf[i] / 1.6));
            in = vcf[i];
        }
        double y = vcf[2] * (1.0 + 0.45 * k);

        // ---- VCA
        const double tgt = gateOpen ? 1.0 : 0.0;
        vca = tgt > vca ? tgt + vcaAtt * (vca - tgt) : tgt + vcaRel * (vca - tgt);
        y = otaMul (y, vca);
        return outHp.highPass (y);
    }

    double cutoff() const { return std::log (fStop * std::pow (fStart / fStop, sweep) / 30.0) / std::log (8000.0 / 30.0); }
    double vcaLevel() const { return vca; }
    double envelope() const { return env; }
    int triggerCount() const { return triggers; }

private:
    static inline double sat (double x, double rail) { return rail * std::tanh (x / rail); }
    // CA3094 as a multiplier: tanh of the differential input times the control
    static inline double otaMul (double x, double c) { return 2.0 * std::tanh (x / 2.0) * c; }
    // a 100K lin slider loaded by the mixing resistor into a virtual earth (relative to the wiper at 10)
    static inline double pot (double a, double rs)
    {
        a = std::clamp (a, 0.0, 1.0);
        return (a / (a * (1.0 - a) * 100e3 + rs)) * rs;
    }

    void setModel (bool isBass)
    {
        // smoothing filter: guitar C8 1u / C9 0.47u / C10 56n, bass 2.2u / 1u / 0.1u
        const double c8 = isBass ? 2.2e-6 : 1.0e-6, c9 = isBass ? 1.0e-6 : 0.47e-6, c10 = isBass ? 0.1e-6 : 0.056e-6;
        smooth[0].setLowPass (fs, 1.0 / (2 * kPi * 3.3e3 * c8));
        smooth[1].setLowPass (fs, 1.0 / (2 * kPi * 2.2e3 * c9));
        smooth[2].setLowPass (fs, 1.0 / (2 * kPi * 22e3 * c10));
        envAtt = std::exp (-1.0 / (0.001 * 0.5 * fs));
        envRel = std::exp (-1.0 / (0.001 * (isBass ? 90.0 : 45.0) * fs));
        peakDecay = std::exp (-1.0 / (0.001 * (isBass ? 60.0 : 30.0) * fs));
        lfC = std::exp (-1.0 / (0.001 * 3.0 * fs));
        lsC = std::exp (-1.0 / (0.001 * (isBass ? 120.0 : 70.0) * fs));
    }

    Params p;
    bool bass = false;
    double fs = 48000.0;
    OnePole lp700[3], octLp, octHp, octHp2, sqLp, sqHp, subLp, subLp2, inHp, outHp, smooth[3];
    double prevN3 = 0, env = 0, envAtt = 0, envRel = 0, peakP = 0, peakN = 0, peakDecay = 0, ff = 1;
    bool schmittHigh = false, armed = true, gateOpen = false;
    int sqState = -1, refractory = 0, silent = 0, triggers = 0;
    double logFast = -100, logSlow = -100, lfC = 0, lsC = 0, trigDb = 10;
    double vcf[3] {}, k = 0, sweep = 0, sweepCoef = 0, fStart = 2000, fStop = 200;
    double vca = 0, vcaAtt = 0, vcaRel = 0, squelchV = 0.01;
};
}
