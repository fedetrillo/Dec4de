// VintageRoom.h - an electro-acoustic room for V1NT4GE R00M: the track is played through a speaker
// standing in a room and picked up again by a pair of microphones.
//
//   VrSpeaker  the source: cabinet voicing (70s studio monitor, 1x12 combo, small radio), PUSH (cone
//              saturation and voice-coil compression), TONE tilt, AIM (off-axis treble loss).
//   VrRoom     a shoebox whose size and surfaces morph continuously from a small 70s studio
//              (5.0 x 3.7 x 2.6 m, treated walls, carpet) to a medium recording room (8.4 x 6.2 x
//              3.4 m, harder surfaces). Early reflections come from the image sources (orders 1 and 2)
//              of the speaker, seen from each microphone through its polar pattern, so geometry, mic
//              distance, height and spacing all move the reflection pattern. The diffuse tail is a 16
//              line feedback delay network (Householder) whose line lengths follow the room and whose
//              decay is set per band (low shelf at 250 Hz, high shelf at 4 kHz around the mid decay).
//              Axial room modes are added as resonances on the feed of the room.
//   VrMic      the microphone voicings (dynamic 57 type, large condenser 87 type, ribbon 121 type,
//              ribbon 4038 type): frequency response, polar pattern, sensitivity, proximity effect.
//   VrFetComp  a feedback FET compressor in the manner of the 1176 (fixed threshold, INPUT drives it,
//              ratios 4 / 8 / 12 / 20 / all buttons), with knee, side-chain high-pass, GRIT (FET and
//              output-stage distortion) and parallel mix.
//
// The TK46 microphone preamp (EF86 -> record level -> ECC81) comes from Tk46.h and runs in the processor.
// Nothing here claims to be a measured replica: the room is a geometric model, the mics and the FET
// compressor are voiced from their published behaviour.
#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
#include "Filters.h"

namespace decade
{
namespace vr
{
    static constexpr double kC = 343.0;   // speed of sound, m/s

    inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
    inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

    // fractional delay line with linear interpolation
    struct Line
    {
        std::vector<double> buf;
        int idx = 0;
        void prepare (int n) { buf.assign ((size_t) std::max (8, n), 0.0); idx = 0; }
        void reset() { std::fill (buf.begin(), buf.end(), 0.0); idx = 0; }
        inline void push (double x) { buf[(size_t) idx] = x; if (++idx >= (int) buf.size()) idx = 0; }
        // d = samples back from the newest sample (>= 1)
        inline double read (double d) const
        {
            const int n = (int) buf.size();
            d = std::clamp (d, 1.0, (double) n - 3.0);
            double pos = (double) idx - d;
            while (pos < 0.0) pos += n;
            const int i0 = (int) pos;
            const double fr = pos - i0;
            const int i1 = i0 + 1 >= n ? 0 : i0 + 1;
            return buf[(size_t) i0] + fr * (buf[(size_t) i1] - buf[(size_t) i0]);
        }
    };

    struct Allpass
    {
        std::vector<double> buf;
        int idx = 0, len = 1;
        void prepare (int maxLen) { buf.assign ((size_t) std::max (4, maxLen + 2), 0.0); idx = 0; }
        void reset() { std::fill (buf.begin(), buf.end(), 0.0); idx = 0; }
        void setLength (int n) { len = std::clamp (n, 1, (int) buf.size() - 2); }
        inline double process (double x, double g)
        {
            const int n = (int) buf.size();
            int r = idx - len; if (r < 0) r += n;
            const double d = buf[(size_t) r];
            const double v = x + g * d;
            buf[(size_t) idx] = v;
            if (++idx >= n) idx = 0;
            return d - g * v;
        }
    };

    // a control on its way, sample by sample (5 ms), until it is there
    inline double glide (double now, double to, double fs) { now += (to - now) / (0.005 * fs); return std::abs (to - now) < 1.0e-5 ? to : now; }

    // ------------------------------------------------------------------ microphones
    enum MicType { dynamic57 = 0, condenser87, ribbon121, ribbon4038, omniFlat };

    struct MicSpec
    {
        double a, b;            // polar pattern a + b cos(theta) (b can make a negative rear lobe)
        double sensDb;          // output relative to the condenser, into the preamp
        double proxDb;          // proximity bass lift for the close mic
        double diffuseDb;       // random-incidence pickup relative to omni (directivity)
    };
    inline MicSpec micSpec (int t)
    {
        switch (t)
        {
            case dynamic57:   return { 0.37, 0.63, -10.0, 6.0, -5.7 };   // supercardioid-ish
            case condenser87: return { 0.50, 0.50,   0.0, 2.5, -4.8 };   // cardioid
            case ribbon121:   return { 0.00, 1.00, -12.0, 7.0, -4.8 };   // figure of eight
            case ribbon4038:  return { 0.00, 1.00, -14.0, 8.0, -4.8 };
            default:          return { 1.00, 0.00,   0.0, 0.0,  0.0 };   // omni, flat
        }
    }

    // frequency response of one microphone channel
    class VrMic
    {
    public:
        void prepare (double sampleRate) { fs = sampleRate; type = -1; set (condenser87); }
        void reset() { for (auto* b : { &hp, &p1, &p2, &p3, &lp }) b->reset(); }
        void set (int t)
        {
            if (t == type) return;
            type = t;
            switch (t)
            {
                case dynamic57:    // bass roll-off, presence rise peaking near 6 kHz, early top end
                    hp.setHighPass (fs, 110.0, 0.75); p1.setPeak (fs, 200.0, 0.8, 0.8); p2.setPeak (fs, 2600.0, 1.2, 2.5);
                    p3.setPeak (fs, 6000.0, 1.6, 5.0); lp.setLowPass (fs, 13500.0, 0.8); break;
                case condenser87:  // flat, a gentle lift in the top octave
                    hp.setHighPass (fs, 35.0, 0.7); p1.setPeak (fs, 180.0, 0.7, 0.5); p2.setPeak (fs, 4000.0, 0.9, 1.0);
                    p3.setHighShelf (fs, 9000.0, 2.0, 0.8); lp.setLowPass (fs, 18000.0, 0.7); break;
                case ribbon121:    // full low mids, smooth top roll-off from about 8 kHz
                    hp.setHighPass (fs, 30.0, 0.7); p1.setPeak (fs, 140.0, 0.7, 1.5); p2.setPeak (fs, 3500.0, 1.0, 0.8);
                    p3.setHighShelf (fs, 7000.0, -3.5, 0.7); lp.setLowPass (fs, 13000.0, 0.6); break;
                case ribbon4038:   // the dark BBC ribbon: warm, falls away above 6 kHz
                    hp.setHighPass (fs, 30.0, 0.7); p1.setPeak (fs, 110.0, 0.7, 2.0); p2.setPeak (fs, 1500.0, 1.0, -0.8);
                    p3.setHighShelf (fs, 5000.0, -6.5, 0.6); lp.setLowPass (fs, 11000.0, 0.6); break;
                default:
                    hp.setHighPass (fs, 20.0, 0.7); p1.setPeak (fs, 200.0, 1.0, 0.0); p2.setPeak (fs, 2000.0, 1.0, 0.0);
                    p3.setPeak (fs, 6000.0, 1.0, 0.0); lp.setLowPass (fs, 0.45 * fs, 0.7); break;
            }
        }
        inline double process (double x) { return lp.process (p3.process (p2.process (p1.process (hp.process (x))))); }
    private:
        double fs = 48000.0;
        int type = -1;
        Biquad hp, p1, p2, p3, lp;
    };

    // ------------------------------------------------------------------ speaker
    class VrSpeaker
    {
    public:
        enum Cab { monitor = 0, combo112, radio };
        struct Params { int cab = monitor; double pushDb = 0.0, tone = 0.5, aimDeg = 0.0; bool on = true; };

        void prepare (double sampleRate)
        {
            fs = sampleRate;
            env.prepare (fs, 30.0, 400.0);
            dc.setLowPass (fs, 10.0);
            applied.cab = -1;
            set (par);
            reset();
        }
        void reset() { for (auto* b : { &hp, &f1, &f2, &f3, &lp, &lp2, &tlo, &thi, &aim }) b->reset(); env.reset(); dc.reset(); fresh = true; }

        void set (const Params& p)
        {
            par = p;
            if (p.cab != applied.cab)
            {
                switch (p.cab)
                {
                    case combo112:   // open-back 12": loose bass bump, 2-3 kHz cone shout, steep top
                        hp.setHighPass (fs, 85.0, 1.1); f1.setPeak (fs, 115.0, 1.2, 2.0); f2.setPeak (fs, 2400.0, 1.4, 4.0);
                        f3.setPeak (fs, 600.0, 1.0, -1.5); lp.setLowPass (fs, 5200.0, 0.85); lp2.setLowPass (fs, 7500.0, 0.7); break;
                    case radio:      // small speaker in a box: no bass, nasal mids
                        hp.setHighPass (fs, 210.0, 1.25); f1.setPeak (fs, 420.0, 1.0, 1.5); f2.setPeak (fs, 1400.0, 1.0, 4.0);
                        f3.setPeak (fs, 3000.0, 1.5, 2.0); lp.setLowPass (fs, 5000.0, 0.75); lp2.setLowPass (fs, 7000.0, 0.7); break;
                    default:         // 70s two-way monitor: ported bass, a touch of horn edge, soft top
                        hp.setHighPass (fs, 58.0, 0.95); f1.setPeak (fs, 900.0, 1.0, -1.2); f2.setPeak (fs, 2500.0, 1.1, 1.8);
                        f3.setPeak (fs, 120.0, 1.0, 1.0); lp.setLowPass (fs, 14500.0, 0.7); lp2.setLowPass (fs, 19000.0, 0.7); break;
                }
            }
            if (p.cab != applied.cab || std::abs (p.tone - applied.tone) > 1e-4)
            {
                const double d = (p.tone - 0.5) * 2.0;   // -1 .. 1: +-6 dB tilt around 1 kHz
                tlo.setLowShelf (fs, 300.0, -6.0 * d, 0.7);
                thi.setHighShelf (fs, 3000.0, 6.0 * d, 0.7);
            }
            if (p.cab != applied.cab || std::abs (p.aimDeg - applied.aimDeg) > 0.05)
                aim.setHighShelf (fs, 2500.0, -10.0 * std::clamp (p.aimDeg / 60.0, 0.0, 1.0), 0.6);
            applied = p;
            pushTo = dbToGain (p.pushDb);         // it glides there
        }

        // x: 1 = 0 dBFS
        inline double process (double x)
        {
            if (! par.on) return x;
            if (fresh) { fresh = false; pushGain = pushTo; }
            if (pushGain != pushTo) pushGain = glide (pushGain, pushTo, fs);
            double v = x * pushGain;
            // voice-coil heating: slow loss of level on long loud passages (up to ~4 dB)
            const double e = env.process (v);
            v *= 1.0 / (1.0 + 0.5 * std::max (0.0, e - 0.3));
            // cone excursion: soft, slightly asymmetric limit
            const double k = 1.6;
            v = std::tanh (k * v + 0.08 * v * v) / k;
            v = dc.highPass (v);
            v /= pushGain;
            v = hp.process (v); v = f1.process (v); v = f2.process (v); v = f3.process (v);
            v = lp2.process (lp.process (v));
            return aim.process (thi.process (tlo.process (v)));
        }

    private:
        double fs = 48000.0, pushGain = 1.0, pushTo = 1.0;
        bool fresh = true;       // nothing has gone through yet: the controls start where they are
        Params par, applied;
        Biquad hp, f1, f2, f3, lp, lp2, tlo, thi, aim;
        EnvelopeFollower env;
        OnePole dc;
    };

    // ------------------------------------------------------------------ FET compressor (1176 manner)
    class VrFetComp
    {
    public:
        struct Params
        {
            double inDb = 6.0, outDb = 0.0;
            int ratio = 1;              // 0 = 4, 1 = 8, 2 = 12, 3 = 20, 4 = all buttons
            double attackUs = 200.0, releaseMs = 300.0;
            double knee = 0.3, grit = 0.5, mix = 1.0;
            int scHpf = 2;              // OFF, 60, 100, 150, 250 Hz
        };
        static constexpr double kThreshold = -20.0;   // dBFS at the detector, the fixed FET threshold

        void prepare (double sampleRate)
        {
            fs = sampleRate;
            for (auto& d : dc) d.setLowPass (fs, 8.0);
            lastHp = -1;
            set (par);
            reset();
        }
        void reset() { gr = 0.0; grSlow = 0.0; det = 0.0; gSm = 1.0; for (auto& h : hp) h.reset(); for (auto& d : dc) d.reset(); yPrev[0] = yPrev[1] = 0.0; fresh = true; }

        void set (const Params& p)
        {
            par = p;
            static const double ratios[5] { 4.0, 8.0, 12.0, 20.0, 20.0 };
            r = ratios[std::clamp (p.ratio, 0, 4)];
            nuke = p.ratio == 4;
            const double att = std::max (10.0, p.attackUs * (nuke ? 1.8 : 1.0)) * 1e-6;
            const double rel = std::max (0.05, p.releaseMs * (nuke ? 0.85 : 1.0) * 1e-3);
            aAtt = std::exp (-1.0 / (att * fs));
            aRel = std::exp (-1.0 / (rel * fs));
            aSlow = std::exp (-1.0 / (1.2 * fs));
            // the side-chain rectifier is smoothed (it holds the peak for a few ms), so the fastest
            // attack catches transients without the gain following each cycle of the waveform
            aDet = std::exp (-1.0 / (0.006 * fs));
            aG = std::exp (-1.0 / (0.00012 * fs));
            inTo = dbToGain (p.inDb);             // INPUT, OUTPUT and MIX glide there
            // INPUT works as threshold: give back what it adds once the unit is compressing
            outTo = dbToGain (p.outDb + 6.0 - p.inDb / r);   // +6: the return sits near the dry level at MIX 100 %
            kneeDb = 12.0 * std::clamp (p.knee, 0.0, 1.0) + 0.5;
            static const double hz[5] { 0.0, 60.0, 100.0, 150.0, 250.0 };
            const int hi = std::clamp (p.scHpf, 0, 4);
            if (hi != lastHp) { lastHp = hi; for (auto& h : hp) h.setHighPass (fs, std::max (20.0, hz[hi]), 0.7); }
            gritK = std::clamp (p.grit + (nuke ? 0.35 : 0.0), 0.0, 1.35);
        }

        inline void process (double& l, double& rr)
        {
            if (fresh) { fresh = false; inG = inTo; outG = outTo; mix = par.mix; }
            if (inG != inTo) inG = glide (inG, inTo, fs);
            if (outG != outTo) outG = glide (outG, outTo, fs);
            if (mix != par.mix) mix = glide (mix, par.mix, fs);
            const double xl = l * inG, xr = rr * inG;
            // feedback detection: the side-chain listens to the output of the gain stage
            double sl = yPrev[0], sr = yPrev[1];
            if (lastHp > 0) { sl = hp[0].process (sl); sr = hp[1].process (sr); }
            const double pk = std::max (std::abs (sl), std::abs (sr));
            det = pk > det ? pk : pk + aDet * (det - pk);
            const double lv = 20.0 * std::log10 (det + 1e-9);
            const double over = lv - kThreshold;
            double ov;   // soft knee on the detected over
            if (over <= -0.5 * kneeDb) ov = 0.0;
            else if (over >= 0.5 * kneeDb) ov = over;
            else { const double t = over + 0.5 * kneeDb; ov = t * t / (2.0 * kneeDb); }
            double target = (r - 1.0) * ov;
            if (nuke) target += 0.25 * std::min (ov, 18.0);   // all-in: over-compression, the level dips past the knee
            target = std::min (target, 36.0);
            // program-dependent release: long stretches of compression release more slowly
            grSlow = target + aSlow * (grSlow - target);
            const double relCoef = std::pow (aRel, 1.0 / (1.0 + 1.5 * std::min (1.0, grSlow / 10.0)));
            gr = target > gr ? target + aAtt * (gr - target) : target + relCoef * (gr - target);
            // the FET's own capacitance: a last tiny lag on the gain, against zipper and clicks
            gSm = std::pow (10.0, -gr / 20.0) + aG * (gSm - std::pow (10.0, -gr / 20.0));
            const double g = gSm;
            double yl = xl * g, yr = xr * g;
            yPrev[0] = yl; yPrev[1] = yr;
            // GRIT: the FET is a resistor that bends when it works hard (even harmonics that rise with
            // gain reduction), then the class A output stage and transformer round the peaks
            if (gritK > 0.0)
            {
                const double a = gritK * (0.04 + 0.30 * std::min (gr, 20.0) / 20.0);
                yl = dc[0].highPass (yl + a * yl * std::abs (yl));
                yr = dc[1].highPass (yr + a * yr * std::abs (yr));
                const double d = 0.35 + 1.2 * gritK;
                yl = std::tanh (yl * d) / d; yr = std::tanh (yr * d) / d;
            }
            l = (1.0 - mix) * l + mix * yl * outG;
            rr = (1.0 - mix) * rr + mix * yr * outG;
        }
        double gainReductionDb() const { return gr; }

    private:
        double fs = 48000.0, r = 8.0, inG = 1.0, outG = 1.0, inTo = 1.0, outTo = 1.0, mix = 1.0, kneeDb = 4.0, aAtt = 0.0, aRel = 0.0, aSlow = 0.0, gritK = 0.5;
        bool fresh = true;
        double gr = 0.0, grSlow = 0.0, det = 0.0, gSm = 1.0, aDet = 0.0, aG = 0.0, yPrev[2] {};
        bool nuke = false;
        int lastHp = -1;
        Params par;
        Biquad hp[2];
        OnePole dc[2];
    };

    // ------------------------------------------------------------------ gate on the return
    // A downward gate after the compressor: it lets the room through while the key is over the
    // threshold, holds, then closes over RELEASE down to RANGE. Keyed from the dry track (the classic
    // gated drum room) or from the room itself. Stereo linked.
    class VrGate
    {
    public:
        struct Params { double threshDb = -30.0, holdMs = 80.0, releaseMs = 160.0, rangeDb = 40.0; };

        void prepare (double sampleRate) { fs = sampleRate; set (par); reset(); }
        void reset() { env = 0.0; gDb = -par.rangeDb; holdLeft = 0; open = false; }
        void set (const Params& p)
        {
            par = p;
            thrOpen = dbToGain (p.threshDb);
            thrClose = dbToGain (p.threshDb - 4.0);              // hysteresis, so it doesn't chatter on the threshold
            holdN = (int) (std::max (0.0, p.holdMs) * 0.001 * fs);
            relStep = std::max (0.0, p.rangeDb) / std::max (1.0, std::max (5.0, p.releaseMs) * 0.001 * fs);   // dB per sample
            aEnv = std::exp (-1.0 / (0.004 * fs));
            aOpen = std::exp (-1.0 / (0.0003 * fs));
        }
        // key = |key sample|; returns the gain to apply
        inline double process (double key)
        {
            env = key > env ? key : key + aEnv * (env - key);
            if (env > thrOpen || (open && env > thrClose)) { open = true; holdLeft = holdN; }
            else if (holdLeft > 0) --holdLeft;
            else open = false;
            if (open || holdLeft > 0) gDb = 0.0 + aOpen * (gDb - 0.0);
            else gDb = std::max (-par.rangeDb, gDb - relStep);
            return dbToGainFast (gDb);
        }
        bool isOpen() const { return gDb > -3.0; }

    private:
        static inline double dbToGainFast (double db) { return std::exp (db * 0.11512925464970229); }
        double fs = 48000.0, env = 0.0, gDb = -40.0, thrOpen = 0.03, thrClose = 0.02, relStep = 0.005, aEnv = 0.0, aOpen = 0.0;
        int holdN = 0, holdLeft = 0;
        bool open = false;
        Params par;
    };
} // namespace vr

// ===================================================================== the room
class VrRoom
{
public:
    static constexpr int kLines = 16, kTaps = 25;   // taps per mic: direct + 6 first-order + 18 second-order images

    struct Params
    {
        double character = 0.35;   // 0 = small 70s studio .. 1 = medium recording room
        double size = 0.5;         // 0..1: 0.8x .. 1.25x around the character's dimensions
        double decay = 0.8;        // mid-band RT60, s
        double loMul = 1.0, hiMul = 1.0;   // low / high band decay relative to the room's own balance
        double earlyDb = 0.0;      // early reflection level
        double diffusion = 0.55;   // 0..1
        double preDelayMs = 0.0;
        double modes = 0.5;        // 0..1 axial mode resonances
        double micDist = 1.4, micHeight = 1.2, micSpread = 0.41;  // m, m, 0..1 (spacing = 6 m x spread^2)
        int micType = vr::dynamic57;
        bool roomOn = true;
        int cab = 0;               // the speaker stand height follows the cabinet
    };

    // SPREAD 0..1 -> spacing between the pair: 0 .. 6 m, fine near the usual 0.5 - 2 m
    static double spreadMetres (double s) { s = std::clamp (s, 0.0, 1.0); return 6.0 * s * s; }

    // geometry, for the editor's drawing
    struct Geometry { double Lx, Ly, Lz; double sx, sy, sz; double mx[2], my[2], mz[2]; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double maxSec = 0.20 + 0.09;   // longest second-order path in the biggest room + pre-delay
        src.prepare ((int) std::ceil (fs * maxSec) + 16);
        const double maxLineMs = kLineMs[kLines - 1] * kScaleMax + 3.0;
        for (int i = 0; i < kLines; ++i)
        {
            lines[i].prepare ((int) std::ceil (fs * 0.001 * maxLineMs) + 16);
            lineAp[i].prepare ((int) std::ceil (fs * 0.001 * 6.0));
            lfoPh[i] = 0.137 * i;
        }
        for (int i = 0; i < 4; ++i) inAp[i].prepare ((int) std::ceil (fs * 0.001 * kInApMs[i] * kScaleMax) + 4);
        for (auto& m : modeF) m.reset();
        erLp1[0].setLowPass (fs, 9000.0); erLp1[1].setLowPass (fs, 9000.0);
        erLp2[0].setLowPass (fs, 5500.0); erLp2[1].setLowPass (fs, 5500.0);
        lateHp[0].setHighPass (fs, 45.0, 0.7); lateHp[1].setHighPass (fs, 45.0, 0.7);
        for (int c = 0; c < 2; ++c) mic[c].prepare (fs);
        first = true;
        set (par);
        reset();
    }

    void reset()
    {
        src.reset();
        for (auto& l : lines) l.reset();
        for (auto& a : lineAp) a.reset();
        for (auto& a : inAp) a.reset();
        for (auto& b : lo) b.reset();
        for (auto& b : hi) b.reset();
        for (auto& m : modeF) m.reset();
        for (int c = 0; c < 2; ++c) { erLp1[c].reset(); erLp2[c].reset(); lateHp[c].reset(); mic[c].reset(); }
        for (auto& t : tap) for (auto& x : t) { x.d = x.dT; x.g = x.gT; }
        for (int i = 0; i < kLines; ++i) lenCur[i] = lenT[i];
        fresh = true;
    }

    // call once per small chunk (32 samples) with the smoothed parameters
    void set (const Params& p)
    {
        par = p;
        const double m = std::clamp (p.character, 0.0, 1.0);
        const double sc = 0.8 + 0.45 * std::clamp (p.size, 0.0, 1.0);
        const double Lx = vr::lerp (5.0, 8.4, m) * sc, Ly = vr::lerp (3.7, 6.2, m) * sc, Lz = vr::lerp (2.6, 3.4, m) * (0.9 + 0.2 * p.size);
        geo.Lx = Lx; geo.Ly = Ly; geo.Lz = Lz;
        // surfaces (pressure reflection coefficients): treated 70s room -> harder live room
        const double bW = vr::lerp (0.62, 0.80, m), bF = vr::lerp (0.55, 0.86, m), bC = vr::lerp (0.58, 0.72, m);

        // speaker 1/5 of the way into the room, on its stand; the pair faces it
        // a far pair pushes the speaker back towards its wall (down to 0.5 m from it)
        const double dist = std::clamp (p.micDist, 0.25, Lx - 0.8);
        geo.sx = std::max (0.5, std::min (0.2 * Lx, Lx - 0.3 - dist)); geo.sy = 0.5 * Ly;
        geo.sz = p.cab == 0 ? 1.0 : (p.cab == 1 ? 0.45 : 1.1);
        const double spacing = std::min (spreadMetres (p.micSpread), Ly - 0.5);
        for (int c = 0; c < 2; ++c)
        {
            geo.mx[c] = geo.sx + dist;
            geo.my[c] = geo.sy + (c == 0 ? -0.5 : 0.5) * spacing;
            geo.mz[c] = std::clamp (p.micHeight, 0.2, Lz - 0.2);
        }
        const auto spec = vr::micSpec (p.micType);

        // ---- image sources, orders 0..2
        struct Img { double pos; int n; };
        auto images = [] (double s, double L, Img out[5])
        {
            out[0] = { s, 0 }; out[1] = { -s, 1 }; out[2] = { 2 * L - s, 1 }; out[3] = { s + 2 * L, 2 }; out[4] = { s - 2 * L, 2 };
        };
        Img ix[5], iy[5], iz[5];
        images (geo.sx, Lx, ix); images (geo.sy, Ly, iy); images (geo.sz, Lz, iz);
        for (int c = 0; c < 2; ++c)
        {
            // the mic faces the speaker
            double ax = geo.sx - geo.mx[c], ay = geo.sy - geo.my[c], az = geo.sz - geo.mz[c];
            const double an = std::sqrt (ax * ax + ay * ay + az * az) + 1e-9; ax /= an; ay /= an; az /= an;
            int k = 0;
            for (int a = 0; a < 5; ++a)
                for (int b = 0; b < 5; ++b)
                    for (int d = 0; d < 5; ++d)
                    {
                        const int order = ix[a].n + iy[b].n + iz[d].n;
                        if (order > 2 || k >= kTaps) continue;
                        const double dx = ix[a].pos - geo.mx[c], dy = iy[b].pos - geo.my[c], dz = iz[d].pos - geo.mz[c];
                        const double r = std::max (0.15, std::sqrt (dx * dx + dy * dy + dz * dz));
                        const double cosT = (dx * ax + dy * ay + dz * az) / r;
                        // reflections: one surface per bounce on each axis (x walls, y walls, floor or ceiling)
                        double refl = std::pow (bW, ix[a].n) * std::pow (bW, iy[b].n);
                        if (iz[d].n > 0) refl *= (iz[d].pos < 0.0 || iz[d].pos > 2 * Lz) ? bF * (iz[d].n == 2 ? bC : 1.0) : bC * (iz[d].n == 2 ? bF : 1.0);
                        auto& t = tap[c][k++];
                        t.order = order;
                        t.dT = r / vr::kC * fs;
                        t.gT = refl / r * (spec.a + spec.b * cosT);
                    }
            for (; k < kTaps; ++k) { tap[c][k].gT = 0.0; tap[c][k].dT = 10.0; }
        }

        // ---- diffuse tail
        const double V = Lx * Ly * Lz;
        const double lenScale = (Lx + Ly + Lz) / (5.0 + 3.7 + 2.6);
        const double rtMid = std::clamp (p.decay, 0.1, 6.0);
        // the room's own balance: the small treated room loses its top and its bottom sooner
        const double rtLo = std::clamp (rtMid * vr::lerp (0.85, 1.12, m) * p.loMul, 0.08, 9.0);
        const double rtHi = std::clamp (rtMid * vr::lerp (0.45, 0.68, m) * p.hiMul, 0.05, 9.0);
        const bool coefs = first || std::abs (rtMid - lastRt[0]) > 1e-3 || std::abs (rtLo - lastRt[1]) > 1e-3 || std::abs (rtHi - lastRt[2]) > 1e-3
                        || std::abs (lenScale - lastScale) > 1e-3;
        for (int i = 0; i < kLines; ++i) lenT[i] = std::max (16.0, fs * 0.001 * kLineMs[i] * lenScale);
        if (coefs)
        {
            lastRt[0] = rtMid; lastRt[1] = rtLo; lastRt[2] = rtHi; lastScale = lenScale;
            for (int i = 0; i < kLines; ++i)
            {
                const double secs = (lenT[i] + 0.5 * lineAp[i].len) / fs;   // loop length incl. half the in-loop allpass
                const double dbMid = -60.0 * secs / rtMid, dbLo = -60.0 * secs / rtLo, dbHi = -60.0 * secs / rtHi;
                gMid[i] = vr::dbToGain (dbMid);
                lo[i].setLowShelf (fs, 250.0, dbLo - dbMid, 0.7);
                hi[i].setHighShelf (fs, 4000.0, dbHi - dbMid, 0.7);
            }
        }
        for (int i = 0; i < kLines; ++i) lineAp[i].setLength ((int) (fs * 0.001 * kLineApMs[i] * std::sqrt (lenScale)));
        for (int i = 0; i < 4; ++i) inAp[i].setLength ((int) (fs * 0.001 * kInApMs[i] * lenScale));
        apG = 0.35 + 0.35 * std::clamp (p.diffusion, 0.0, 1.0);
        lineApG = 0.15 + 0.45 * std::clamp (p.diffusion, 0.0, 1.0);

        // reverberant level: ~ RT / V (Sabine), through the mic's directivity
        lateGain = 0.55 * std::sqrt (rtMid / 0.8) * std::pow (60.0 / V, 0.35) * vr::dbToGain (spec.diffuseDb + 4.8);
        early = vr::dbToGain (p.earlyDb);
        preDelay = std::clamp (p.preDelayMs, 0.0, 80.0) * 0.001 * fs;
        // the tail starts once the first reflections have arrived
        lateDelay = preDelay + (0.6 * std::min (Lx, Ly) / vr::kC) * fs;

        // axial modes (first two of each dimension), strongest in the small room
        const double mAmt = std::clamp (p.modes, 0.0, 1.0) * vr::lerp (1.0, 0.45, m);
        const double dims[3] { Lx, Ly, Lz };
        if (first || std::abs (mAmt - lastModes) > 1e-3 || std::abs (Lx - lastLx) > 1e-3)
        {
            lastModes = mAmt; lastLx = Lx;
            for (int d = 0; d < 3; ++d)
                for (int n = 1; n <= 2; ++n)
                    modeF[d * 2 + n - 1].setPeak (fs, n * vr::kC / (2.0 * dims[d]), 6.0, mAmt * (n == 1 ? 6.0 : 3.5) * (d == 2 ? 0.7 : 1.0));
        }

        for (int c = 0; c < 2; ++c) mic[c].set (p.micType);
        if (first) { for (auto& t : tap) for (auto& x : t) { x.d = x.dT; x.g = x.gT; } for (int i = 0; i < kLines; ++i) lenCur[i] = lenT[i]; }
        first = false;

        // rough energy of the wet output for a unit-RMS input (for the processor's level normalisation)
        double eDir = 0.0, eEr = 0.0;
        for (int c = 0; c < 2; ++c)
            for (auto& t : tap[c]) (t.order == 0 ? eDir : eEr) += t.gT * t.gT;
        double eLate = 0.0;
        for (int i = 0; i < kLines; ++i) eLate += 1.0 / std::max (1e-3, 1.0 - gMid[i] * gMid[i]);
        eLate *= lateGain * lateGain * 0.25 / kLines * 2.0;
        energy = 0.5 * eDir + (p.roomOn ? 0.5 * early * early * eEr * 0.6 + eLate * 0.5 : 0.0);
    }

    double wetEnergy() const { return energy; }
    const Geometry& geometry() const { return geo; }

    // mono source in, the two microphone signals out (before the mic voicing gain staging)
    inline void process (double x, double& outL, double& outR)
    {
        // modes colour what the room is excited with
        double xm = x;
        for (auto& f : modeF) xm = f.process (xm);
        src.push (xm);

        // smooth tap movement (~25 ms): continuous morphs glide instead of clicking
        const double kd = 1.0 - std::exp (-1.0 / (0.025 * fs));
        if (fresh) { fresh = false; preCur = preDelay; lateCur = lateDelay; }
        if (preCur != preDelay) { preCur += kd * (preDelay - preCur); if (std::abs (preDelay - preCur) < 1e-4) preCur = preDelay; }
        if (lateCur != lateDelay) { lateCur += kd * (lateDelay - lateCur); if (std::abs (lateDelay - lateCur) < 1e-4) lateCur = lateDelay; }
        double dir[2] {}, e1[2] {}, e2[2] {};
        for (int c = 0; c < 2; ++c)
            for (auto& t : tap[c])
            {
                t.d += kd * (t.dT - t.d);
                t.g += kd * (t.gT - t.g);
                if (t.g == 0.0) continue;
                const double v = t.g * src.read (t.d + preCur);
                (t.order == 0 ? dir[c] : (t.order == 1 ? e1[c] : e2[c])) += v;
            }
        double L = dir[0], R = dir[1];
        if (par.roomOn)
        {
            L += early * (erLp1[0].lowPass (e1[0]) + erLp2[0].lowPass (e2[0]) * 1.0);
            R += early * (erLp1[1].lowPass (e1[1]) + erLp2[1].lowPass (e2[1]) * 1.0);

            // ---- diffuse tail: input diffusion, then the FDN
            double d = src.read (lateCur) * 0.6 + 0.15 * (e2[0] + e2[1]);
            for (auto& a : inAp) d = a.process (d, apG);
            const double kl = 1.0 - std::exp (-1.0 / (0.12 * fs));
            std::array<double, kLines> o;
            double sum = 0.0;
            for (int i = 0; i < kLines; ++i)
            {
                lenCur[i] += kl * (lenT[i] - lenCur[i]);
                lfoPh[i] += kLfoHz[i] / fs; if (lfoPh[i] >= 1.0) lfoPh[i] -= 1.0;
                const double mod = 0.00025 * fs * std::sin (6.283185307179586 * lfoPh[i]);
                double v = lines[i].read (lenCur[i] + mod);
                v = lineAp[i].process (v, lineApG);
                v = hi[i].process (lo[i].process (v)) * gMid[i];
                o[i] = v;
                sum += v;
            }
            const double hh = 2.0 / kLines * sum;
            double tL = 0.0, tR = 0.0;
            for (int i = 0; i < kLines; ++i)
            {
                lines[i].push (o[i] - hh + (i & 1 ? -d : d) * kInSign[i]);
                tL += o[i] * kOutL[i];
                tR += o[i] * kOutR[i];
            }
            L += lateGain * lateHp[0].process (tL * 0.25);
            R += lateGain * lateHp[1].process (tR * 0.25);
        }
        outL = mic[0].process (L);
        outR = mic[1].process (R);
    }

private:
    struct Tap { double d = 10.0, dT = 10.0, g = 0.0, gT = 0.0; int order = 0; };
    static constexpr double kScaleMax = 1.75;
    static constexpr double kLineMs[kLines]   = { 11.3, 12.7, 13.9, 15.1, 16.7, 18.1, 19.9, 21.4, 23.3, 25.1, 27.2, 29.3, 31.7, 33.9, 36.1, 38.9 };
    static constexpr double kLineApMs[kLines] = { 1.1, 1.7, 2.3, 1.3, 2.9, 1.9, 2.6, 1.5, 3.1, 2.1, 1.2, 2.7, 1.8, 3.3, 1.4, 2.4 };
    static constexpr double kLfoHz[kLines]    = { 0.21, 0.37, 0.53, 0.71, 0.29, 0.47, 0.63, 0.89, 0.33, 0.41, 0.59, 0.77, 0.25, 0.51, 0.67, 0.83 };
    static constexpr double kOutL[kLines]     = { 1, -1, 1, 0, 1, 0, -1, 1, -1, 1, 0, 1, -1, 0, 1, -1 };
    static constexpr double kOutR[kLines]     = { 0, 1, -1, 1, -1, 1, 0, 1, 1, 0, -1, 1, 0, -1, 1, 1 };
    static constexpr double kInSign[kLines]   = { 1, 1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, 1, -1, -1, 1 };
    static constexpr double kInApMs[4]        = { 1.4, 2.3, 3.6, 5.1 };

    double fs = 48000.0;
    Params par;
    Geometry geo {};
    vr::Line src;
    std::array<std::array<Tap, kTaps>, 2> tap {};
    std::array<vr::Line, kLines> lines;
    std::array<vr::Allpass, kLines> lineAp;
    std::array<vr::Allpass, 4> inAp;
    std::array<Biquad, kLines> lo, hi;
    std::array<double, kLines> gMid {}, lenT {}, lenCur {}, lfoPh {};
    std::array<Biquad, 6> modeF;
    OnePole erLp1[2], erLp2[2];
    Biquad lateHp[2];
    vr::VrMic mic[2];
    double apG = 0.5, lineApG = 0.3, lateGain = 0.5, early = 1.0, preDelay = 0.0, lateDelay = 0.0, preCur = 0.0, lateCur = 0.0, energy = 1.0;
    double lastRt[3] { -1, -1, -1 }, lastScale = -1.0, lastModes = -1.0, lastLx = -1.0;
    bool first = true, fresh = true;
};

} // namespace decade
