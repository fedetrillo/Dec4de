// Octaver.h - "analog" monophonic octaver (+1, -1, -2), zero latency.
//
// -1 / -2 : OC-2 style. A Schmitt trigger on the low-passed fundamental clocks
//           two flip-flops (divide by 2 and by 4). Their square waves flip the
//           polarity of the filtered guitar signal, so the sub octaves keep the
//           guitar's own envelope instead of sounding like a synth.
// +1      : Octavia style full-wave rectification of the filtered signal.
//
// The detector always listens to the clean input, even when the voices are
// mixed after the saturation stage (that's what keeps tracking stable).
//
// Robustness: a YIN period estimate (every ~10 ms on a decimated copy) drives
// (a) the detector low-pass, kept just above the fundamental, and (b) a
// refractory window that ignores extra zero crossings caused by strong
// harmonics. Still zero added latency: the estimate only steers the trigger.

#pragma once
#include "Filters.h"
#include <vector>

namespace decade
{

class Octaver
{
public:
    struct Voices { double up = 0, down1 = 0, down2 = 0, env = 0; };

    // lowestHz: lowest fundamental to track (50 for guitar, ~28 for 5-string bass)
    void prepare (double sampleRate, double lowestHz = 50.0)
    {
        fs = sampleRate;
        hpIn.setLowPass (fs, lowestHz < 50.0 ? 0.7 * lowestHz : 50.0);
        env.prepare (fs, 1.0, 120.0);
        gateEnv.prepare (fs, 2.0, 60.0);
        dcUp.setLowPass (fs, 25.0);
        slewStep = 2.0 / (0.0008 * fs);   // ~0.8 ms polarity crossfade (de-click)
        trackHz = toneHz = adaptHz = -1.0;
        dec = std::max (1, (int) std::lround (fs / 12000.0));
        decFs = fs / dec;
        tauMax = (int) (decFs / lowestHz);
        tauMin = (int) (decFs / 1300.0);
        W = (int) (decFs * std::max (0.030, 1.1 / lowestHz));
        ring.assign ((size_t) (W + tauMax + 8), 0.0);
        frame.assign (ring.size(), 0.0);
        dfn.assign ((size_t) tauMax + 2, 0.0);
        hop = (int) (fs * 0.010);
        setTracking (450.0);
        setTone (1800.0);
        reset();
    }

    void reset()
    {
        hpIn.reset(); lp1.reset(); lp2.reset(); lpUp.reset(); dcUp.reset();
        toneD1.reset(); toneD2.reset(); toneUp.reset(); env.reset(); gateEnv.reset();
        schmitt = 1; ff1 = ff2 = 1; s1 = s2 = 1.0; gate = 0.0; swPrev = 0.0; armed = false; lpSw.reset();
        std::fill (ring.begin(), ring.end(), 0.0);
        ringPos = 0; decCount = 0; hopCount = 0; sinceTrig = 1 << 20; periodBase = 0.0; voiced = false;
        adaptHz = -1.0;
    }

    // Low-pass corner of the pitch detector: lower = steadier tracking on low notes.
    void setTracking (double hz)
    {
        if (std::abs (hz - trackHz) < 0.5) return;
        trackHz = hz;
        applyDetectorCutoff();
    }

    // Low-pass on the generated voices (sub octaves get muddy without it).
    void setTone (double hz)
    {
        if (std::abs (hz - toneHz) < 0.5) return;
        toneHz = hz;
        toneD1.setLowPass (fs, hz, 0.707);
        toneD2.setLowPass (fs, 0.6 * hz, 0.707);
        toneUp.setLowPass (fs, std::min (2.0 * hz, 0.4 * fs), 0.707);
    }

    inline Voices process (double x)
    {
        double h = hpIn.highPass (x);
        double t = lp2.process (lp1.process (h));     // 4th-order low-pass: ~fundamental
        double e = env.process (t);

        // feed the pitch estimator (decimated copy of the low-passed input)
        if (++decCount >= dec)
        {
            decCount = 0;
            ring[(size_t) ringPos] = lpYin.process (h);
            if (++ringPos >= (int) ring.size()) ringPos = 0;
        }
        else lpYin.process (h);
        if (++hopCount >= hop) { hopCount = 0; estimatePeriod(); }

        // OC-2 style: the signal that gets switched keeps some of the string's harmonics
        // (2nd-order filter an octave above the fundamental), the comparator works on the
        // cleaner 4th-order copy
        const double sw = lpSw.process (h);

        // Schmitt trigger with hysteresis relative to the envelope,
        // plus a refractory window of 70 % of the estimated period
        ++sinceTrig;
        double th = 0.2 * e + 1e-6;
        bool allowed = ! voiced || sinceTrig > 0.7 * periodBase;
        if (schmitt < 0 && t > th && allowed)
        {
            schmitt = 1;
            sinceTrig = 0;
            armed = true;               // one flip per cycle...
        }
        else if (schmitt > 0 && t < -th)
            schmitt = -1;

        // ...done exactly where the switched signal crosses zero (going down), so the
        // polarity flip never cuts the waveform: the sub stays a continuous wave
        if (armed && swPrev > 0.0 && sw <= 0.0)
        {
            armed = false;
            ff1 = -ff1;                 // divide by 2
            if (ff1 > 0) ff2 = -ff2;    // divide by 4
        }
        swPrev = sw;
        s1 = ff1; s2 = ff2;

        // noise gate so the flip-flops don't chatter on decays / silence
        double ge = gateEnv.process (h);
        double target = ge > 0.0015 ? 1.0 : (ge < 0.0007 ? 0.0 : gate);
        gate += 0.002 * (target - gate);

        Voices v;
        v.down1 = 1.6 * toneD1.process (sw * s1) * gate;
        v.down2 = 1.8 * toneD2.process (sw * s2) * gate;
        // rectify the tracked (near-sinusoidal) fundamental: |sin| is a clean octave up;
        // a little of the wider-band signal keeps some Octavia bite
        double u = 0.95 * t + 0.05 * lpUp.process (h);
        double r = std::abs (u);
        v.up = toneUp.process (2.4 * (r - dcUp.lowPass (r))) * gate;
        v.env = e;
        return v;
    }

private:
    void applyDetectorCutoff()
    {
        // follow the fundamental when we know it, never above the user's Tracking limit
        double hz = voiced ? std::min (trackHz, 1.25 * fs / periodBase) : trackHz;
        hz = std::max (hz, 60.0);
        if (std::abs (hz - adaptHz) < 0.02 * hz) return;
        adaptHz = hz;
        lp1.setLowPass (fs, hz, 0.707);
        lpSw.setLowPass (fs, std::min (2.2 * hz, 0.4 * fs), 0.6);
        lp2.setLowPass (fs, hz, 0.707);
        lpUp.setLowPass (fs, std::min (1.5 * hz, 0.4 * fs), 0.707);
        lpYin.setLowPass (fs, std::min (trackHz * 1.5, 0.2 * decFs), 0.707);
    }

    // YIN (de Cheveigne & Kawahara 2002) on the decimated ring buffer
    void estimatePeriod()
    {
        const int n = (int) ring.size();
        const int len = W + tauMax;
        for (int i = 0; i < len; ++i)
        {
            int k = ringPos - len + i; while (k < 0) k += n;
            frame[(size_t) i] = ring[(size_t) k];
        }
        double energy = 0.0;
        for (int i = 0; i < W; ++i) energy += frame[(size_t) i] * frame[(size_t) i];
        if (energy < 1e-7 * W) { voiced = false; applyDetectorCutoff(); return; }

        double run = 0.0; dfn[0] = 1.0;
        int best = -1;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0.0;
            for (int i = 0; i < W; ++i) { double q = frame[(size_t) i] - frame[(size_t) (i + tau)]; d += q * q; }
            run += d;
            dfn[(size_t) tau] = run > 0 ? d * tau / run : 1.0;
        }
        for (int tau = std::max (2, tauMin); tau < tauMax; ++tau)
            if (dfn[(size_t) tau] < 0.2)
            {
                while (tau + 1 < tauMax && dfn[(size_t) tau + 1] < dfn[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) { voiced = false; applyDetectorCutoff(); return; }
        double a = dfn[(size_t) best - 1], b = dfn[(size_t) best], c = dfn[(size_t) best + 1];
        double den = a - 2 * b + c;
        double frac = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
        periodBase = (best + std::clamp (frac, -0.5, 0.5)) * dec;
        voiced = true;
        applyDetectorCutoff();
    }

    double fs = 48000, trackHz = -1, toneHz = -1, slewStep = 0.05;
    OnePole hpIn, dcUp;
    Biquad lp1, lp2, lpSw, lpUp, lpYin, toneD1, toneD2, toneUp;
    std::vector<double> ring, frame, dfn;
    int dec = 4, tauMax = 240, tauMin = 9, W = 360, hop = 480;
    int ringPos = 0, decCount = 0, hopCount = 0, sinceTrig = 0;
    double decFs = 12000, periodBase = 0, adaptHz = -1;
    bool voiced = false;
public:
    double debugPeriod() const { return voiced ? periodBase : 0.0; }
private:
    EnvelopeFollower env, gateEnv;
    int schmitt = 1, ff1 = 1, ff2 = 1;
    double s1 = 1, s2 = 1, gate = 0, swPrev = 0;
    bool armed = false;
};

} // namespace decade
