// PitchTrack.h - guitar / bass to synth: a monophonic pitch follower for 2VC0's GUITAR input.
// The input is low-passed and decimated 4x; every hop (64 decimated samples, ~5 ms at 48 kHz) a YIN
// estimate runs on the newest window (long enough for a bass low E, 41 Hz). An envelope follower with
// hysteresis gives the gate: a pluck opens it, the note sounds once a pitch has been confirmed (or after
// 25 ms with the last good pitch), and new stable pitches while it is open are reported as legato moves.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include "Filters.h"

namespace decade
{
class PitchTrack
{
public:
    struct Event { enum Type { None, On, Move, Off } type = None; double note = 0.0; float vel = 1.0f; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dec = std::max (1, (int) std::round (fs / 12000.0));
        dfs = fs / dec;
        aa1.setLowPass (fs, 2400.0, 0.54); aa2.setLowPass (fs, 2400.0, 1.31);
        hp.setHighPass (fs, 30.0, 0.7);
        ring.assign (kRing, 0.0f); d.assign ((size_t) kRing / 4 + 2, 0.0);
        env.prepare (fs, 1.0, 120.0);
        reset();
    }
    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        w = 0; dcount = 0; hopCount = 0; open = false; sounding = false; waitSamples = 0; lastNote = -1.0; candidate = -1.0; candCount = 0;
        aa1.reset(); aa2.reset(); hp.reset(); env.reset();
    }
    void setThresholdDb (double db) { thrOn = std::pow (10.0, db / 20.0); thrOff = thrOn * 0.5; }

    float level() const { return (float) env.env; }
    double currentNote() const { return lastNote; }

    // per input sample; returns an event when something happens
    Event process (double x, bool quantise)
    {
        Event ev;
        const double e = env.process (x);
        x = aa2.process (aa1.process (hp.process (x)));
        if (++dcount >= dec)
        {
            dcount = 0;
            ring[(size_t) w] = (float) x;
            w = (w + 1) & (kRing - 1);
            if (++hopCount >= kHop) { hopCount = 0; analyse(); }
        }
        // gate with hysteresis
        if (! open && e > thrOn) { open = true; waitSamples = (int) (0.025 * fs); peakAtOpen = e; confirmed = false; }
        else if (open && e < thrOff) { open = false; if (sounding) { sounding = false; ev.type = Event::Off; return ev; } }
        if (! open) return ev;
        peakAtOpen = std::max (peakAtOpen, e);

        if (! sounding)
        {
            --waitSamples;
            if (confirmed || (waitSamples <= 0 && lastNote > 0.0))
            {
                sounding = true;
                ev.type = Event::On; ev.note = quantise ? std::round (lastNote) : lastNote;
                ev.vel = (float) std::clamp (0.35 + 0.65 * std::sqrt (peakAtOpen / std::max (thrOn * 30.0, 1.0e-6)), 0.0, 1.0);
                reported = ev.note;
            }
        }
        else if (fresh)
        {
            const double n = quantise ? std::round (lastNote) : lastNote;
            if (std::abs (n - reported) > (quantise ? 0.5 : 0.02))
            {
                ev.type = Event::Move; ev.note = n; reported = n;
            }
        }
        fresh = false;
        return ev;
    }

private:
    static constexpr int kRing = 2048, kHop = 64;

    void analyse()
    {
        // YIN (cumulative mean normalised difference) over 41..1400 Hz
        const int tauMax = std::min (kRing / 4, (int) (dfs / 40.0)), tauMin = std::max (2, (int) (dfs / 1400.0));
        const int len = tauMax;                             // window = longest period
        const int start = (w - len - tauMax + kRing * 4) & (kRing - 1);
        d.assign ((size_t) tauMax + 2, 0.0);
        double en = 0.0;
        for (int i = 0; i < len; ++i) { const double v = ring[(size_t) ((start + i) & (kRing - 1))]; en += v * v; }
        if (en < 1.0e-9) return;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0.0;
            for (int i = 0; i < len; ++i)
            {
                const double a = ring[(size_t) ((start + i) & (kRing - 1))], b = ring[(size_t) ((start + i + tau) & (kRing - 1))];
                s += (a - b) * (a - b);
            }
            d[(size_t) tau] = s;
        }
        double run = 0.0; int best = -1;
        d[0] = 1.0;
        for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; d[(size_t) tau] = d[(size_t) tau] * tau / std::max (run, 1.0e-12); }
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (d[(size_t) tau] < 0.15)
            {
                while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) return;
        // parabolic refinement
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2.0 * b + c;
        const double t = best + (std::abs (den) > 1.0e-12 ? 0.5 * (a - c) / den : 0.0);
        const double hz = dfs / t;
        const double note = 69.0 + 12.0 * std::log2 (hz / 440.0);
        // two hops in agreement (within 40 cents) make a pitch
        if (candidate > 0.0 && std::abs (note - candidate) < 0.4) { if (++candCount >= 1) { lastNote = note; confirmed = true; fresh = true; } }
        else candCount = 0;
        candidate = note;
    }

    std::vector<float> ring;
    std::vector<double> d;
    Biquad aa1, aa2, hp;
    EnvelopeFollower env;
    double fs = 48000.0, dfs = 12000.0, thrOn = 0.01, thrOff = 0.005, peakAtOpen = 0.0, lastNote = -1.0, candidate = -1.0, reported = 0.0;
    int dec = 4, dcount = 0, hopCount = 0, w = 0, waitSamples = 0, candCount = 0;
    bool open = false, sounding = false, confirmed = false, fresh = false;
};
}
