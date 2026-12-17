// SynthFx.h - 2VC0's effects rack: DISTORTION (mono, runs oversampled with the voice),
// then stereo MOD (flanger / phaser / chorus), DELAY (tempo-sync, ping-pong, darkening repeats)
// and REVERB (8-line FDN hall with size, decay, damping and a little modulation).
#pragma once
#include "Filters.h"
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace decade
{

// ---------------------------------------------------------------- DISTORTION
// pre-emphasis -> asymmetric diode-ish clip -> tone tilt; MIX blends with the clean synth.
class SynthDrive
{
public:
    void prepare (double fs_) { fs = fs_; pre.setHighPass (fs, 60.0, 0.707); post.setLowPass (fs, 7000.0, 0.707); dc.setLowPass (fs, 8.0); reset(); }
    void reset() { pre.reset(); post.reset(); dc.reset(); }
    void set (double drive01, double tone01, double mix01)
    {
        drive = drive01; mix = mix01;
        if (std::abs (tone01 - tone) > 1e-4) { tone = tone01; post.setLowPass (fs, 900.0 * std::pow (16.0, tone), 0.6); }
    }
    inline double process (double x)
    {
        const double g = std::pow (10.0, (drive * 42.0) / 20.0);          // 0..+42 dB
        double v = pre.process (x) * g;
        v = v > 0.0 ? std::tanh (v) : std::tanh (0.7 * v) / 0.7 * 0.85;    // asymmetric
        v = post.process (v);
        v -= dc.lowPass (v);
        const double makeup = 0.55 / (0.4 + 0.6 * std::tanh (g * 0.25));
        return x + mix * (v * makeup - x);
    }
private:
    double fs = 96000, drive = 0, tone = -1, mix = 1;
    Biquad pre, post;
    OnePole dc;
};

// ---------------------------------------------------------------- MOD: flanger / phaser / chorus
class SynthMod
{
public:
    enum Type { Flanger = 0, Phaser = 1, Chorus = 2 };
    void prepare (double fs_)
    {
        fs = fs_;
        for (auto& b : buf) b.assign ((size_t) std::ceil (fs * 0.05) + 4, 0.0f);
        reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        w = 0; ph = 0; fbL = fbR = 0;
        for (auto& s : apL) s = 0; for (auto& s : apR) s = 0;
    }
    void set (int type_, double rateHz, double depth01, double feedback01, double mix01)
    { type = type_; rate = rateHz; depth = depth01; fb = feedback01; mix = mix01; }

    inline void process (double inL, double inR, double& outL, double& outR)
    {
        ph += rate / fs; if (ph >= 1.0) ph -= 1.0;
        const double lfoL = 0.5 - 0.5 * std::cos (2.0 * kPi * ph);
        const double phR = ph + (type == Chorus ? 0.25 : 0.5);
        const double lfoR = 0.5 - 0.5 * std::cos (2.0 * kPi * (phR - std::floor (phR)));
        double wl, wr;
        if (type == Phaser)
        {
            wl = phaser (inL + fbL * 0.85 * fb, lfoL, apL); wr = phaser (inR + fbR * 0.85 * fb, lfoR, apR);
            fbL = wl; fbR = wr;
            // a phaser is the 50/50 sum: MIX 0.5 gives the deepest notches
        }
        else
        {
            double msL, msR;
            if (type == Flanger) { msL = 0.4 + 7.0 * depth * lfoL; msR = 0.4 + 7.0 * depth * lfoR; }
            else                 { msL = 9.0 + 9.0 * depth * lfoL; msR = 9.0 + 9.0 * depth * lfoR; }
            const double f = type == Flanger ? 0.92 * (2.0 * fb - 1.0) : 0.25 * fb;   // flanger feedback is bipolar
            buf[0][(size_t) w] = (float) std::tanh (inL + f * fbL);
            buf[1][(size_t) w] = (float) std::tanh (inR + f * fbR);
            wl = read (0, msL); wr = read (1, msR);
            fbL = wl; fbR = wr;
            w = (w + 1) % (int) buf[0].size();
        }
        if (type == Phaser) { outL = inL + mix * (wl - inL); outR = inR + mix * (wr - inR); }
        else { outL = inL * (1.0 - 0.5 * mix) + 0.7 * mix * wl; outR = inR * (1.0 - 0.5 * mix) + 0.7 * mix * wr; }
    }

private:
    double read (int c, double ms)
    {
        const int n = (int) buf[c].size();
        double rp = w - ms * 0.001 * fs; while (rp < 0) rp += n;
        const int i0 = (int) rp; const double fr = rp - i0;
        const double a = buf[c][(size_t) i0], b = buf[c][(size_t) ((i0 + 1) % n)];
        return a + fr * (b - a);
    }
    double phaser (double x, double lfo, std::array<double, 6>& st)
    {
        // 6 first-order allpasses swept 200 Hz .. 200 Hz * 2^(5*depth)
        const double f = 180.0 * std::exp2 (0.5 + 5.0 * depth * lfo);
        const double t = std::tan (kPi * std::min (f, 0.45 * fs) / fs);
        const double a = (t - 1.0) / (t + 1.0);
        double y = x;
        for (auto& s : st)
        {
            const double o = a * y + s;
            s = y - a * o;
            y = o;
        }
        return y;
    }
    std::array<std::vector<float>, 2> buf;
    std::array<double, 6> apL {}, apR {};
    int w = 0, type = 2;
    double fs = 48000, ph = 0, rate = 0.5, depth = 0.5, fb = 0.3, mix = 0.5, fbL = 0, fbR = 0;
};

// ---------------------------------------------------------------- DELAY
class SynthDelay
{
public:
    void prepare (double fs_)
    {
        fs = fs_;
        for (auto& b : buf) b.assign ((size_t) std::ceil (fs * 2.1) + 4, 0.0f);
        reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        w = 0; lpL.reset(); lpR.reset(); hpL.reset(); hpR.reset(); timeSm = -1;
    }
    void set (double timeMs, double feedback01, double tone01, double mix01, bool pingPong_)
    {
        target = std::clamp (timeMs, 1.0, 2000.0); fb = feedback01; mix = mix01; pingPong = pingPong_;
        if (std::abs (tone01 - tone) > 1e-4)
        {
            tone = tone01;
            const double lp = 1200.0 * std::pow (12.0, tone), hp = 40.0 + 260.0 * (1.0 - tone);
            lpL.setLowPass (fs, lp, 0.6); lpR.setLowPass (fs, lp, 0.6); hpL.setHighPass (fs, hp, 0.6); hpR.setHighPass (fs, hp, 0.6);
        }
        if (timeSm < 0) timeSm = target;
    }
    inline void process (double inL, double inR, double& outL, double& outR)
    {
        timeSm += (target - timeSm) * 0.0005;          // time changes glide (tape-like pitch bend)
        const double d = timeSm * 0.001 * fs;
        const double dl = read (0, d), dr = read (1, d);
        const double f = 0.95 * fb;
        double wl, wr;
        if (pingPong)
        {
            const double mono = 0.5 * (inL + inR);
            wl = mono + f * hpL.process (lpL.process (dr));
            wr = f * hpR.process (lpR.process (dl));
        }
        else
        {
            wl = inL + f * hpL.process (lpL.process (dl));
            wr = inR + f * hpR.process (lpR.process (dr));
        }
        buf[0][(size_t) w] = (float) (std::tanh (0.8 * wl) / 0.8);
        buf[1][(size_t) w] = (float) (std::tanh (0.8 * wr) / 0.8);
        w = (w + 1) % (int) buf[0].size();
        outL = inL + mix * dl; outR = inR + mix * dr;
    }
private:
    double read (int c, double d)
    {
        const int n = (int) buf[c].size();
        double rp = w - d; while (rp < 0) rp += n;
        const int i0 = (int) rp; const double fr = rp - i0;
        const double a = buf[c][(size_t) i0], b = buf[c][(size_t) ((i0 + 1) % n)];
        return a + fr * (b - a);
    }
    std::array<std::vector<float>, 2> buf;
    int w = 0;
    double fs = 48000, target = 375, timeSm = -1, fb = 0.35, mix = 0.3, tone = -1;
    bool pingPong = true;
    Biquad lpL, lpR, hpL, hpR;
};

// ---------------------------------------------------------------- REVERB (8-line FDN)
class SynthReverb
{
public:
    static constexpr int L = 8;
    void prepare (double fs_)
    {
        fs = fs_;
        for (int i = 0; i < L; ++i) line[i].assign ((size_t) std::ceil (fs * 0.001 * kMs[i] * 2.2) + 8, 0.0);
        for (int i = 0; i < 4; ++i) ap[i].assign ((size_t) std::ceil (fs * 0.001 * kApMs[i]) + 4, 0.0);
        pre.assign ((size_t) std::ceil (fs * 0.12) + 4, 0.0);
        reset();
        size = -1; set (0.5, 0.5, 0.5, 0.25);
    }
    void reset()
    {
        for (auto& b : line) std::fill (b.begin(), b.end(), 0.0);
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.0);
        std::fill (pre.begin(), pre.end(), 0.0);
        for (auto& d : damp) d.reset();
        for (auto& i : wi) i = 0; for (auto& i : apIdx) i = 0; preIdx = 0; mph = 0;
        hpL.reset(); hpR.reset();
    }
    void set (double size01, double decay01, double damp01, double mix01)
    {
        mix = mix01;
        if (std::abs (size01 - size) > 1e-4 || std::abs (decay01 - decay) > 1e-4 || std::abs (damp01 - dampv) > 1e-4)
        {
            size = size01; decay = decay01; dampv = damp01;
            const double scale = 0.45 + 1.5 * size;
            const double rt60 = 0.4 + 9.0 * decay * decay;
            for (int i = 0; i < L; ++i)
            {
                len[i] = fs * 0.001 * kMs[i] * scale;
                gain[i] = std::pow (10.0, -3.0 * (len[i] / fs) / rt60);
                damp[i].setLowPass (fs, 16000.0 * std::pow (0.12, dampv));
            }
            preLen = (int) (fs * 0.001 * (4.0 + 40.0 * size));
            hpL.setHighPass (fs, 90.0, 0.7); hpR.setHighPass (fs, 90.0, 0.7);
        }
    }
    inline void process (double inL, double inR, double& outL, double& outR)
    {
        // pre-delay + 4 series allpasses of diffusion on the mono sum
        const int pn = (int) pre.size();
        pre[(size_t) preIdx] = 0.5 * (inL + inR);
        double x = pre[(size_t) ((preIdx - preLen + pn) % pn)];
        preIdx = (preIdx + 1) % pn;
        for (int i = 0; i < 4; ++i)
        {
            auto& b = ap[i]; const int n = (int) b.size();
            const double d = b[(size_t) apIdx[i]];
            const double v = x + 0.62 * d;
            b[(size_t) apIdx[i]] = v;
            x = d - 0.62 * v;
            apIdx[i] = (apIdx[i] + 1) % n;
        }
        // FDN with Householder feedback, gently modulated read taps
        mph += 0.7 / fs; if (mph >= 1) mph -= 1;
        std::array<double, L> o {};
        double sum = 0;
        for (int i = 0; i < L; ++i)
        {
            const auto& b = line[i]; const int n = (int) b.size();
            const double mod = (i & 1 ? 1.0 : -1.0) * 0.0012 * fs * std::sin (2.0 * kPi * (mph + 0.125 * i)) * (0.3 + size);
            double rp = wi[i] - len[i] - mod; while (rp < 0) rp += n;
            const int i0 = (int) rp; const double fr = rp - i0;
            o[i] = b[(size_t) i0] + fr * (b[(size_t) ((i0 + 1) % n)] - b[(size_t) i0]);
            o[i] = damp[i].lowPass (o[i]) * gain[i];
            sum += o[i];
        }
        const double h = 2.0 / L * sum;
        for (int i = 0; i < L; ++i)
        {
            auto& b = line[i];
            b[(size_t) wi[i]] = o[i] - h + (i < 4 ? x : -x) * 0.5;
            wi[i] = (wi[i] + 1) % (int) b.size();
        }
        double wl = 0, wr = 0;
        for (int i = 0; i < L; ++i) { (i & 1 ? wr : wl) += o[i]; }
        wl = hpL.process (wl * 0.55); wr = hpR.process (wr * 0.55);
        outL = inL * (1.0 - 0.4 * mix) + mix * wl;
        outR = inR * (1.0 - 0.4 * mix) + mix * wr;
    }
private:
    static constexpr double kMs[L] { 37.1, 41.3, 47.9, 53.3, 59.7, 67.1, 73.9, 81.7 };
    static constexpr double kApMs[4] { 4.7, 6.1, 8.3, 11.9 };
    std::array<std::vector<double>, L> line;
    std::array<std::vector<double>, 4> ap;
    std::vector<double> pre;
    std::array<OnePole, L> damp;
    std::array<double, L> len {}, gain {};
    std::array<int, 4> apIdx {};
    std::array<int, L> wi {};
    int preIdx = 0, preLen = 0;
    double fs = 48000, size = -1, decay = -1, dampv = -1, mix = 0.25, mph = 0;
    Biquad hpL, hpR;
};

} // namespace decade
