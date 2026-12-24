#pragma once
// AcidDrive.h - CH1CL3's own distortion, four of them on a selector. DRIVE and TONE are the same for all.
//   soft  SynthDrive: one lopsided tanh           hard  an op-amp against its rails, with the bass held back so that it stays tight
//   fuzz  two transistors in a row, the second starved: nearly square, and it chokes on the tails      fold  what goes over the top comes back down, again and again
// hard and fold are averaged between samples (first-order antiderivative), so they alias little at 2x.
#include "SynthFx.h"

namespace decade
{
class AcidDrive
{
public:
    enum Type { soft = 0, hard, fuzz, fold };
    void prepare (double fs_) { fs = fs_; gentle.prepare (fs); tone = -1.0; tight.setHighPass (fs, 180.0, 0.6); mid.setLowPass (fs, 5200.0, 0.7); low.setHighPass (fs, 45.0, 0.707); dc.setLowPass (fs, 8.0); reset(); }
    void reset() { gentle.reset(); for (auto* b : { &tight, &mid, &low, &post }) b->reset(); dc.reset(); last = lastF = env = 0.0; }
    void set (Type t, double drive01, double tone01)
    {
        if (t != type) { type = t; reset(); }
        drive = drive01; gentle.set (drive, tone01, 1.0);
        if (std::abs (tone01 - tone) > 1e-4) { tone = tone01; post.setLowPass (fs, 900.0 * std::pow (16.0, tone), 0.6); }
    }
    double process (double x)
    {
        if (type == soft) return gentle.process (x);
        double v = 0.0;
        if (type == hard) { const double t = tight.process (x); v = 0.50 * average (std::pow (10.0, (8.0 + 40.0 * drive) / 20.0) * (0.35 * x + t), clip, clipInt); }
        else if (type == fuzz)
        {
            const double a = std::tanh (std::pow (10.0, (12.0 + 36.0 * drive) / 20.0) * low.process (x)); env += (std::abs (a) > env ? 0.02 : 0.0004) * (std::abs (a) - env);
            v = 0.27 * std::tanh (6.0 * (mid.process (a) + 0.22) - 1.6 * (1.0 - env));
        }
        else v = 0.62 * average ((1.0 + 11.0 * drive * drive + 3.0 * drive) * 2.2 * low.process (x), [] (double u) { return std::sin (u); }, [] (double u) { return -std::cos (u); });
        v = post.process (v); return v - dc.lowPass (v);
    }
private:
    static double clip (double u) { return std::clamp (u, -1.0, 1.0); }
    static double clipInt (double u) { const double a = std::abs (u); return a < 1.0 ? 0.5 * u * u : a - 0.5; }
    template <class F, class I> double average (double u, F f, I whole)
    {
        const double d = u - last, w = whole (u), y = std::abs (d) > 1e-5 ? (w - lastF) / d : f (0.5 * (u + last)); last = u; lastF = w; return y;
    }
    SynthDrive gentle; Biquad tight, mid, low, post; OnePole dc; Type type = soft; double fs = 96000.0, drive = 0.0, tone = -1.0, last = 0.0, lastF = 0.0, env = 0.0;
};
} // namespace decade
