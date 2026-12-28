// Tape.h - open-reel / cassette tape as a sound: shared by G2S7 (Geloso G257 tape recorder) and meant
// for the planned cassette portastudio.
//
//   TapeMachine  record through a slow, cheap mono machine and play it back: record pre-emphasis,
//                saturating oxide (soft, with a little memory so loud lows squash the highs),
//                playback de-emphasis, gap / spacing loss, the low "head bump", wow and flutter
//                (a modulated delay: slow wow + scrape flutter + a drifting random part) and hiss.
//   TapeEcho     a tape delay (record head -> loop -> playback head): TIME, REPEATS, MIX; every pass
//                goes through the tape again (saturation, band-limiting, its own wow).
#pragma once
#include "Filters.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace decade
{

namespace tape
{
    // small xorshift noise source, -1..1
    struct Noise
    {
        uint32_t s = 0x9E3779B9u;
        inline double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s * (2.0 / 4294967295.0) - 1.0; }
    };

    // fractional delay line, cubic (Hermite) read
    struct Delay
    {
        std::vector<float> buf; int w = 0, mask = 0;
        void prepare (int maxSamples)
        {
            int n = 1; while (n < maxSamples + 4) n <<= 1;
            buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
        }
        void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
        inline void push (double x) { buf[(size_t) w] = (float) x; w = (w + 1) & mask; }
        // d samples behind the newest one (d >= 1)
        inline double read (double d) const
        {
            d = std::clamp (d, 1.0, (double) mask - 3.0);
            const double pos = (double) w - 1.0 - d;
            const double fl = std::floor (pos);
            const int i = (int) fl; const double t = pos - fl;
            auto at = [&] (int k) { return (double) buf[(size_t) ((i + k) & mask)]; };
            const double y0 = at (-1), y1 = at (0), y2 = at (1), y3 = at (2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        }
    };

    // wow + flutter speed deviation -> delay in samples around a centre
    struct Transport
    {
        double fs = 48000, ph1 = 0, ph2 = 0, ph3 = 0, drift = 0, driftT = 0;
        OnePole driftLp;
        Noise n;
        void prepare (double sampleRate, uint32_t seed) { fs = sampleRate; n.s = seed; driftLp.setLowPass (fs, 0.7); reset(); }
        void reset() { ph1 = 0.13; ph2 = 0.71; ph3 = 0.4; driftLp.reset(); }
        // wow: depth 0..1 (1 = about 0.6 % wow, 0.2 % flutter: a tired portable)
        inline double delayMs (double wow, double wowHz)
        {
            ph1 += wowHz / fs; if (ph1 >= 1.0) ph1 -= 1.0;           // capstan / reel wow
            ph2 += 7.3 / fs;   if (ph2 >= 1.0) ph2 -= 1.0;           // scrape flutter
            ph3 += 0.23 / fs;  if (ph3 >= 1.0) ph3 -= 1.0;           // slow reel eccentricity
            const double rnd = driftLp.lowPass (n.next()) * 9.0;     // drifting part
            // delay amplitude (ms) = speed deviation / (2 pi f)
            const double wowMs = wow * (0.006 / (2.0 * kPi * wowHz)) * 1000.0;
            const double fltMs = wow * (0.002 / (2.0 * kPi * 7.3)) * 1000.0;
            const double slowMs = wow * (0.004 / (2.0 * kPi * 0.23)) * 1000.0;
            return wowMs * std::sin (2.0 * kPi * ph1) + fltMs * std::sin (2.0 * kPi * ph2)
                 + slowMs * std::sin (2.0 * kPi * ph3) * 0.5 + wow * rnd * 0.35;
        }
    };

    // The oxide as it magnetises (Jiles and Atherton's model, 1986, as Chowdhury took it to tape, DAFx 2019), for a tape that is biased
    // as it should: part of the magnetisation follows the field and comes back (kGives), the rest lags behind it and stays (the
    // hysteresis loop). The grains' pull on each other is left out, it changes nothing at these levels: without it each step has an
    // exact answer, which cannot blow up. A small signal goes through at 1; it saturates where Oxide does.
    struct Hysteresis
    {
        static constexpr double kFull = 0.66, kGives = 0.85, kCoercive = 0.12;
        double h = 0.0, stays = 0.0;
        void reset() { h = stays = 0.0; }
        static double langevin (double x) { return std::abs (x) < 1.0e-2 ? x * (1.0 / 3.0) * (1.0 - x * x * (1.0 / 15.0)) : 1.0 / std::tanh (x) - 1.0 / x; }
        inline double process (double x)
        {
            const double to = kFull * langevin (x * (3.0 / kFull)), dh = x - h, pull = to - stays;
            if (pull * dh > 0.0) stays += pull * (1.0 - std::exp (-std::abs (dh) / kCoercive));      // a wall moves only the way the field goes
            h = x;
            return (kGives * to + (1.0 - kGives) * stays) * (1.0 / kGives);
        }
    };

    // oxide: soft saturation with a slow "memory" (bias-point shift) so loud lows compress the rest
    struct Oxide
    {
        double env = 0, a = 0, mix = 0.0, by = 0.01;
        bool magnetic = false;          // which tape: this curve, or Hysteresis. Changing it is a 10 ms crossfade
        Hysteresis magnet;
        void prepare (double fs) { a = std::exp (-1.0 / (0.03 * fs)); by = 1.0 / (0.01 * fs); reset(); }
        void reset() { env = 0; magnet.reset(); mix = magnetic ? 1.0 : 0.0; }
        inline double process (double x, bool withMagnet = false)
        {
            magnetic = withMagnet;
            if (! magnetic && mix <= 0.0) return curve (x);
            if (mix <= 0.0) magnet.reset();
            mix = magnetic ? std::min (1.0, mix + by) : std::max (0.0, mix - by);
            const double y = magnet.process (x);
            return mix >= 1.0 ? y : mix * y + (1.0 - mix) * curve (x);
        }
        inline double curve (double x)
        {
            const double ax = std::abs (x);
            env = ax > env ? ax : ax + a * (env - ax);
            const double k = 1.0 + 0.25 * std::min (env, 4.0);          // heavier signals -> softer knee
            const double y = std::tanh (x * k) / k;
            return y + 0.04 * y * y * (1.0 / (1.0 + env));                // a trace of even order
        }
    };
}

class TapeMachine
{
public:
    struct Params
    {
        double rec = 0.5;     // 0..1 record level (drive into the oxide)
        double wow = 0.3;     // 0..1
        double hiss = 0.3;    // 0..1
        bool magnetic = false;    // which tape: tape::Oxide
    };

    void prepare (double sampleRate, uint32_t seed = 0x51ED27u)
    {
        fs = sampleRate;
        line.prepare ((int) std::ceil (fs * 0.03));
        transport.prepare (fs, seed);
        hissNoise.s = seed * 2654435761u + 1u;
        oxide.prepare (fs);
        // slow speed (4.75 cm/s): strong treble pre-emphasis, early gap loss, head bump around 60 Hz
        preEmph.setHighShelf (fs, 2500.0, 9.0, 0.8);
        deEmph.setHighShelf (fs, 2500.0, -9.0, 0.8);
        gap1.setLowPass (fs, std::min (7000.0, 0.45 * fs), 0.6);
        gap2.setLowPass (fs, std::min (9500.0, 0.45 * fs), 0.75);
        bump.setPeak (fs, 62.0, 1.3, 3.0);
        lowLoss.setHighPass (fs, 38.0, 0.7);
        hissHp.setHighPass (fs, 900.0, 0.6);
        hissLp.setLowPass (fs, std::min (8000.0, 0.45 * fs), 0.7);
        reset();
    }

    void reset()
    {
        line.reset(); transport.reset(); oxide.reset();
        for (auto* b : { &preEmph, &deEmph, &gap1, &gap2, &bump, &lowLoss, &hissHp, &hissLp }) b->reset();
    }

    void set (const Params& p) { par = p; }

    // x: signal normalised so that 1.0 is "0 VU" on the record meter; returns the same scale
    inline double process (double x)
    {
        const double drive = std::pow (10.0, (-14.0 + 30.0 * par.rec) / 20.0);   // -14 .. +16 dB
        double v = preEmph.process (x * drive);
        v = oxide.process (v * 0.7, par.magnetic) / 0.7;
        v = deEmph.process (v);
        v = gap2.process (gap1.process (v));
        v = lowLoss.process (bump.process (v));
        // transport
        line.push (v);
        const double d = (kCentreMs + transport.delayMs (par.wow, 0.55)) * 0.001 * fs;
        v = line.read (d);
        // hiss, at playback (independent of the record level)
        const double h = hissLp.process (hissHp.process (hissNoise.next())) * 0.0035 * par.hiss * par.hiss * 4.0;
        return (v + h) / drive;
    }

    // centre delay of the transport (latency of the tape path)
    double latencySamples() const { return kCentreMs * 0.001 * fs; }

private:
    static constexpr double kCentreMs = 8.0;
    double fs = 48000;
    Params par;
    tape::Delay line;
    tape::Transport transport;
    tape::Oxide oxide;
    tape::Noise hissNoise;
    Biquad preEmph, deEmph, gap1, gap2, bump, lowLoss, hissHp, hissLp;
};

class TapeEcho
{
public:
    struct Params
    {
        double timeMs = 320.0;   // 60 .. 900
        double repeats = 0.4;    // 0..1 (past ~0.9 it runs away, held by the tape)
        double mix = 0.3;        // 0..1
        double wow = 0.3;
        bool magnetic = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare ((int) std::ceil (fs * 1.0));
        transport.prepare (fs, 0xEC40u);
        oxide.prepare (fs);
        loopLp.setLowPass (fs, std::min (3800.0, 0.45 * fs), 0.6);
        loopHp.setHighPass (fs, 140.0, 0.6);
        timeSm.setLowPass (fs, 1.5);   // the motor takes a moment to settle on a new speed (pitchy glide)
        timeSm.y = par.timeMs;
        reset();
    }
    void reset() { line.reset(); transport.reset(); oxide.reset(); loopLp.reset(); loopHp.reset(); fb = 0; timeSm.y = par.timeMs; }
    void set (const Params& p) { par = p; }

    inline double process (double x)
    {
        const double t = timeSm.lowPass (par.timeMs);
        const double d = (t + transport.delayMs (par.wow * 0.6, 0.8)) * 0.001 * fs;
        const double wet = line.read (d);
        const double g = 1.15 * par.repeats;
        double rec = x + g * fb;
        rec = oxide.process (rec * 1.4, par.magnetic) / 1.4;
        line.push (rec);
        fb = loopHp.process (loopLp.process (wet));
        return x + par.mix * 1.2 * fb;
    }

private:
    double fs = 48000, fb = 0;
    Params par;
    tape::Delay line;
    tape::Transport transport;
    tape::Oxide oxide;
    Biquad loopLp, loopHp;
    OnePole timeSm;
};

} // namespace decade
