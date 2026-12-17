// MiniChannel.h - MINICH4NNEL: one channel of a 4-track cassette portastudio (Tascam Porta One, service manual).
//
//   MiniChannelStrip   (runs oversampled) MIC/LINE input amp (dual opamp on a +10 V single supply, so it
//                      clips early and a little lopsided) with TRIM 0..40 dB -> shelving EQ (LOW 100 Hz,
//                      HIGH 10 kHz, +-10 dB, around another opamp) -> channel FADER -> REC bus amp.
//   MiniCassette       the record/playback path: dbx II encode (2:1, pre-emphasis, RMS detector) ->
//                      cassette at 4.8 cm/s on Type II tape (record EQ, saturating oxide, gap / spacing
//                      loss, head bump, wow and flutter, hiss, worn-tape dropouts) -> dbx II decode (1:2).
//                      The decoder only tracks the encoder when the tape is perfect, so a dull or worn tape
//                      makes it "breathe", like the real thing. PITCH shifts the playback speed +-15 %
//                      (granular varispeed) and moves the tape's response with it. The transport keys
//                      spin the tape down (STOP) and back up (PLAY).
//   MiniCueAmp         the NJM386 cue / headphone amp (MONITOR CUE).
#pragma once
#include "Filters.h"
#include "Tape.h"
#include <cmath>
#include <algorithm>

namespace decade
{

namespace minich
{
    // an opamp output stage near its rails: clean up to ~80 % of the swing, then a rounded hard clip
    inline double rail (double v, double pos, double neg)
    {
        const double r = v >= 0.0 ? pos : neg;
        const double a = std::abs (v) / r;
        const double y = a / std::pow (1.0 + std::pow (a, 6.0), 1.0 / 6.0);
        return std::copysign (y * r, v);
    }
}

// --------------------------------------------------------------------------------------------- channel
class MiniChannelStrip
{
public:
    struct Params
    {
        bool mic = false;       // MIC: +20 dB transistor head amp in front of the opamp
        double trim = 0.5;      // 0..1 -> 0..40 dB
        double lowDb = 0.0;     // +-10
        double highDb = 0.0;    // +-10
        double fader = 0.75;    // 0..1 (scale 0..10)
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        inHp.setHighPass (fs, 18.0, 0.7);
        rf.setLowPass (fs, std::min (40000.0, 0.45 * fs), 0.7);
        micHp.setHighPass (fs, 60.0, 0.6);
        lastLow = lastHigh = 99.0;
        setParams (par);
        reset();
    }
    void reset() { for (auto* b : { &inHp, &rf, &micHp, &low, &high }) b->reset(); micNoise.s = 0x1234567u; }

    void setParams (const Params& p)
    {
        par = p;
        if (std::abs (p.lowDb - lastLow) > 1e-3) { low.setLowShelf (fs, 100.0, p.lowDb, 0.6); lastLow = p.lowDb; }
        if (std::abs (p.highDb - lastHigh) > 1e-3) { high.setHighShelf (fs, 10000.0, p.highDb, 0.6); lastHigh = p.highDb; }
        // LINE: TRIM -10..+30 dB (the -10 dBV line pad), MIC: +10..+50 dB
        trimGain = std::pow (10.0, ((p.mic ? 10.0 : -10.0) + 40.0 * p.trim) / 20.0);
        // the channel fader: audio taper, 0 dB around 7.5, +5 dB at the top, off at the bottom
        const double f = std::clamp (p.fader, 0.0, 1.0) / 0.75;
        faderGain = p.fader <= 0.0005 ? 0.0 : f * f;
    }

    // v in volts at the jack; returns volts on the REC bus (nominal -10 dBV = 0.447 V peak)
    inline double process (double v)
    {
        v = inHp.process (rf.process (v));
        if (par.mic)
        {
            v = micHp.process (v) + micNoise.next() * 2.0e-6;               // head amp hiss (~ -110 dBV)
            v = minich::rail (v * 10.0, 1.6, 1.4) / 10.0;                   // its single transistor runs out early
        }
        v = minich::rail (v * trimGain, 3.9, 4.2);                          // input amp U107 (+10 V supply)
        drive = std::max (drive * 0.9999, std::abs (v) / 3.9);
        v = high.process (low.process (v));
        v = minich::rail (v, 3.9, 4.2);                                     // EQ amp
        v *= faderGain;
        return minich::rail (v * 1.4, 3.9, 4.2) / 1.4;                      // REC bus amp
    }

    double driveLevel() const { return drive; }   // 1 = input amp at its rail

private:
    double fs = 48000, trimGain = 1, faderGain = 1, lastLow = 99, lastHigh = 99, drive = 0;
    Params par;
    Biquad inHp, rf, micHp, low, high;
    tape::Noise micNoise;
};

// --------------------------------------------------------------------------------------------- dbx II
namespace minich
{
    // the RMS detector both halves share (same weighting, same time constant), so an ideal tape tracks
    struct DbxDetector
    {
        Biquad hp, hp2, tilt; double p = 0, a = 0, at = 0;
        void prepare (double fs)
        {
            hp.setHighPass (fs, 30.0, 0.54); hp2.setHighPass (fs, 30.0, 1.3);     // full band, like the encoder input
            tilt.setHighShelf (fs, 2500.0, 3.0, 0.7);
            a = std::exp (-1.0 / (0.030 * fs));    // release
            at = std::exp (-1.0 / (0.0015 * fs));  // attack: fast, so a sudden note is not boosted for long
            reset();
        }
        void reset() { hp.reset(); hp2.reset(); tilt.reset(); p = 1.0e-6; }
        inline double level() const { return std::sqrt (p + 1.0e-12); }
        inline void push (double x) { const double w = tilt.process (hp2.process (hp.process (x))); const double w2 = w * w; p = w2 + (w2 > p ? at : a) * (p - w2); }
    };
}

// --------------------------------------------------------------------------------------------- cassette
class MiniCassette
{
public:
    struct Params
    {
        bool dbx = true;
        double pitch = 0.0;     // -0.15 .. +0.15
        double wow = 0.3, flutter = 0.3, hiss = 0.3, age = 0.2;   // 0..1
        bool play = true;       // false = stopped (tape spins down, the deck monitors the input again)
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare ((int) std::ceil (fs * 1.5));
        shifter.prepare ((int) std::ceil (fs * (kShiftMs + kWinMs + 5.0) * 0.001));
        oxide.prepare (fs);
        encDet.prepare (fs); decDet.prepare (fs);
        encPre.setHighShelf (fs, 1600.0, 8.0, 0.7);
        encHp1.setHighPass (fs, 32.0, 0.54); encHp2.setHighPass (fs, 32.0, 1.31);
        decDe.setHighShelf (fs, 1600.0, -8.0, 0.7);
        lowLoss.setHighPass (fs, 30.0, 0.7);
        hissHp.setHighPass (fs, 700.0, 0.6);
        dropLp.setLowPass (fs, 3.0);
        wowLp.setLowPass (fs, 0.9);
        lastSpeed = -1.0; lastAge = -1.0;
        updateTape (1.0, par.age);
        noise.s = 0xC0A5E77u; hissN.s = 0x5EEDu; dropN.s = 0xD0D0u;
        reset();
    }

    void reset()
    {
        line.reset(); shifter.reset(); oxide.reset(); encDet.reset(); decDet.reset();
        for (auto* b : { &encHp1, &encHp2, &encPre, &decDe, &recPre, &playDe, &gap1, &gap2, &bump, &lowLoss, &hissHp, &hissLp }) b->reset();
        dropLp.reset(); wowLp.reset();
        ph1 = 0.13; ph2 = 0.71; ph3 = 0.4; ph4 = 0.0;
        extra = 0.0; vel = par.play ? 1.0 : 0.0; tapeGain = par.play ? 1.0 : 0.0;
        shPhase = 0.5; pitchSm = 0.0; wasPlaying = par.play;
    }

    void set (const Params& p) { par = p; }

    // x: REC bus, 1.0 = 0 VU peak. Returns the tape (decoded) at the same scale. `direct` is the
    // input as the deck hears it when the tape stops.
    inline double process (double x, double direct)
    {
        // ---- transport: speed, spin-down / spin-up
        pitchSm += 0.0005 * (par.pitch - pitchSm);
        const double speed = 1.0 + pitchSm;
        if (std::abs (speed - lastSpeed) > 0.002 || std::abs (par.age - lastAge) > 0.01) updateTape (speed, par.age);
        if (par.play && ! wasPlaying && tapeGain <= 0.0) { extra = 0.0; vel = 0.0; }        // re-threaded from a full stop
        wasPlaying = par.play;
        if (par.play)
        {
            if (vel < 1.0) vel = std::min (1.0, vel + 1.0 / (0.12 * fs));                 // capstan grabs the tape
            const double catchUp = std::clamp (extra / (0.05 * fs), 0.0, 0.15);          // then pulls in the slack
            extra = std::max (0.0, extra + (1.0 - (vel + catchUp)));
            tapeGain = std::min (1.0, tapeGain + 1.0 / (0.05 * fs));
        }
        else
        {
            vel = std::max (0.0, vel - (0.25 + vel) / (0.9 * fs));                       // the motor winds down
            extra = std::min (extra + (1.0 - vel), fs * 1.2);
            if (vel < 0.05) tapeGain = std::max (0.0, tapeGain - 1.0 / (0.08 * fs));
        }

        // ---- dbx II encode
        double e = x;
        if (par.dbx)
        {
            // feedback encoder: its detector reads its own output, exactly what the decoder reads from the
            // tape, and both use only the past samples, so a perfect tape decodes exactly (h = 1 / g)
            e = encPre.process (encHp2.process (encHp1.process (x)));   // dbx band-limits its input first
            const double g = std::clamp (kRef / encDet.level(), 0.02, 25.0);
            e *= g;
            encDet.push (e);
        }
        // ---- record: record EQ into the oxide
        double v = recPre.process (e);
        v = oxide.process (v * 0.42) / 0.42;          // MOL about +8 VU
        // tape -> transport (wow, flutter, slack)
        line.push (v);
        double w = readTape();
        // ---- playback head: playback EQ, gap and spacing losses, head bump
        w = playDe.process (w);
        w = gap2.process (gap1.process (w));
        // worn tape: dropouts (brief losses of contact, mostly the highs)
        if (par.age > 0.0)
        {
            const double d = dropLp.lowPass (dropN.next());
            const double dip = std::max (0.0, d * 18.0 - (1.0 - par.age) * 3.0 - 0.6);
            w *= 1.0 / (1.0 + dip * par.age * 2.0);
        }
        // hiss of the tape at playback (slower tape = hiss further down in frequency)
        w += hissLp.process (hissHp.process (hissN.next())) * kHissLevel * par.hiss * (1.0 + 0.8 * par.age);
        // ---- dbx II decode
        if (par.dbx)
        {
            // the gain the encoder used for this sample, from the same history it saw
            const double h = std::clamp (decDet.level() / kRef, 1.0 / 25.0, 50.0);
            decDet.push (w);
            w = decDe.process (w * h) * 1.12;           // decoder trim (calibrated on a healthy tape)
        }
        // head bump and the low-end loss of the playback head: applied after the decoder (the dbx band
        // limits below the bump, so a real deck decodes the lows as they went in and the head colours them)
        w = lowLoss.process (bump.process (w));
        w = shift (w, speed);
        return tapeGain * w + (1.0 - tapeGain) * direct;
    }

    double latencySamples() const { return (kCentreMs + kShiftMs + 0.5 * kWinMs) * 0.001 * fs; }
    double speedNow() const { return vel * (1.0 + pitchSm); }    // for the reels and the counter
    bool dbxOn() const { return par.dbx; }

private:
    static constexpr double kCentreMs = 8.0, kShiftMs = 2.0, kWinMs = 40.0;
    static constexpr double kRef = 0.15, kHissLevel = 0.004;

    void updateTape (double speed, double age)
    {
        lastSpeed = speed; lastAge = age;
        // 4.8 cm/s, Type II with 70 us playback EQ: wavelengths shrink with the speed
        recPre.setHighShelf (fs, 3000.0 * speed, 10.0, 0.7);
        playDe.setHighShelf (fs, 3000.0 * speed, -10.0, 0.7);
        const double wear = 1.0 - 0.45 * age;
        gap1.setLowPass (fs, std::min (12500.0 * speed * wear, 0.45 * fs), 0.6);
        gap2.setLowPass (fs, std::min (15000.0 * speed * wear, 0.45 * fs), 0.75);
        bump.setPeak (fs, 50.0 * speed, 1.2, 1.8);
        hissLp.setLowPass (fs, std::min (9000.0 * speed, 0.45 * fs), 0.7);
    }

    inline double readTape()
    {
        const double wf = par.wow, fl = par.flutter, ag = par.age;
        const double sp = std::max (0.2, vel);
        ph1 += 0.6 * sp / fs;  if (ph1 >= 1.0) ph1 -= 1.0;     // capstan
        ph2 += 2.1 * sp / fs;  if (ph2 >= 1.0) ph2 -= 1.0;     // pinch roller
        ph3 += 9.0 * sp / fs;  if (ph3 >= 1.0) ph3 -= 1.0;     // scrape flutter
        ph4 += 0.21 * sp / fs; if (ph4 >= 1.0) ph4 -= 1.0;     // reel eccentricity
        const double rnd = wowLp.lowPass (noise.next()) * 10.0;
        // depth: 1 = 0.35 % wow and 0.25 % flutter (a tired portastudio), delay = deviation / (2 pi f)
        const double wowAmt = wf * (1.0 + 0.6 * ag);
        double ms = wowAmt * (0.0035 / (2.0 * kPi * 0.6)) * 1000.0 * std::sin (2.0 * kPi * ph1)
                  + wowAmt * (0.0012 / (2.0 * kPi * 0.21)) * 1000.0 * std::sin (2.0 * kPi * ph4)
                  + wowAmt * rnd * 0.25
                  + fl * (0.0010 / (2.0 * kPi * 2.1)) * 1000.0 * std::sin (2.0 * kPi * ph2)
                  + fl * (0.0015 / (2.0 * kPi * 9.0)) * 1000.0 * std::sin (2.0 * kPi * ph3) * (0.7 + 0.3 * noise.next());
        return line.read ((kCentreMs + ms) * 0.001 * fs + extra);
    }

    // granular varispeed: two taps sliding through a short window, Hann crossfaded. At PITCH 0 the taps
    // settle on the window's centre, which is then a plain delay (no combing).
    inline double shift (double x, double speed)
    {
        shifter.push (x);
        const double win = kWinMs * 0.001 * fs, base = kShiftMs * 0.001 * fs;
        const double rate = speed - 1.0;
        if (std::abs (rate) > 1.0e-4) { shPhase -= rate / win; shPhase -= std::floor (shPhase); }
        else { double dlt = 0.5 - shPhase; if (std::abs (dlt) > 1.0e-6) shPhase += std::clamp (dlt, -0.5 / win, 0.5 / win); }
        double y = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            double f = shPhase + 0.5 * k; f -= std::floor (f);
            const double wgt = std::sin (kPi * f);
            y += wgt * wgt * shifter.read (base + f * win);
        }
        return y;
    }

    double fs = 48000, lastSpeed = -1, lastAge = -1;
    double ph1 = 0, ph2 = 0, ph3 = 0, ph4 = 0, extra = 0, vel = 1, tapeGain = 1, shPhase = 0.5, pitchSm = 0;
    bool wasPlaying = true;
    Params par;
    tape::Delay line, shifter;
    tape::Oxide oxide;
    tape::Noise noise, hissN, dropN;
    minich::DbxDetector encDet, decDet;
    Biquad encHp1, encHp2, encPre, decDe, recPre, playDe, gap1, gap2, bump, lowLoss, hissHp, hissLp;
    OnePole dropLp, wowLp;
};

// --------------------------------------------------------------------------------------------- cue amp
// NJM386 cue / headphone amp: narrow band, a hint of crossover grit
class MiniCueAmp
{
public:
    void prepare (double fs) { hp.setHighPass (fs, 110.0, 0.7); lp.setLowPass (fs, std::min (7500.0, 0.45 * fs), 0.7); hp.reset(); lp.reset(); }
    inline double process (double x)
    {
        double v = lp.process (hp.process (x)) * 1.3;
        v = v - 0.004 * std::tanh (v * 400.0);           // class AB dead zone
        return minich::rail (v, 1.2, 1.2) / 1.3;
    }
private:
    Biquad hp, lp;
};

} // namespace decade
