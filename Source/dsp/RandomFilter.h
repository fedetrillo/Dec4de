// RandomFilter.h - a resonant filter moved by the playing or by chance, Chicago, early seventies: two 3080s, three 741s, +-9 V.
//
//   input   47n, 100k, a follower (22k), 150n into 100k of the filter and 100k of the range pot. The bypass takes this point
//   filter  two transconductance amplifiers in a loop, 1n and 30n, each fed by 100k over 3k3; 1M around the first one sets the resonance:
//           Q 10 at any frequency, 20 dB at the peak. The output is the band-pass, by 3k3 and 150n into 100k
//   control a PNP with its base to ground turns the current into its emitter into the bias of both, by 22k each, with 150n (1.7 ms):
//           the frequency goes in a straight line with the current. 1M from +9 V and 2M7 at the collector keep it from closing altogether
//   FILTER  the range pot, 22k and a 741 with 1M and two diodes: peaks of one side, 45 times; 3k3 and 4u7 (100k across), and 22k to the emitter
//   S/H     the reverse-biased junction of a 2N3904 amplified by a 741, a 10k preset (RANDOM), a JFET that closes for 1 ms onto 47n, a JFET follower
//           and 22k to the emitter; the preset CENTER, 100k between the supplies, reaches it by 100k. The clock is a 741 with 150n, 330k + 2M
//
// Not on the drawing: how loud the noise is ("selected for noise"; 2.5 V RMS here), how much the JFETs drop (1.5 V) and the taper of SPEED
// (even steps to the ear, 1.7 to 12 a second). The amplifiers bend at their inputs as the real ones do, tanh of 52 mV, which rounds the peak off
// when played hard. Left out: their offsets, which would thump a little with each step.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace decade
{
class RandomFilter
{
public:
    struct Params { double range = 0.5, speed = 0.5, random = 0.5, center = 0.5; bool hold = true; };      // 0..1

    void prepare (double sampleRate)
    {
        rate = sampleRate; every = std::max (1, (int) std::lround (rate / 12000.0)); step = every / rate; warp = kPi / rate;
        hpIn = 1.0 - std::exp (-1.0 / (47e-9 * 110e3 * rate)); hpFol = 1.0 - std::exp (-1.0 / (150e-9 * 50e3 * rate)); hpOut = 1.0 - std::exp (-1.0 / (150e-9 * 103.3e3 * rate));
        reset();
    }
    void reset()
    {
        now = want; h1 = h2 = h3 = s1 = s2 = v1 = env = 0.0; ve = 0.55; held = 0.0; noise = 0.0; clock = kLow; high = true; count = 0; seed = 0x2545f491u;
        for (int i = 0; i < 4000; ++i) control();       // settled, the clock running
        env = settledEnv(); bias = target(); tune();
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (every == 0) return;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.2 * (b - a); };
        glide (now.range, p.range); glide (now.speed, p.speed); glide (now.random, p.random); glide (now.center, p.center); now.hold = p.hold;
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        h1 += hpIn * (x - h1); double in = x - h1; h2 += hpFol * (in - h2); in -= h2;
        // the rectifier: its diode holds what the 4u7 has whenever the amplifier gives less
        const double pot = 100e3 * now.range * (1.0 - now.range), peak = std::min (kSwing - 0.6, -in * now.range * 1e6 / (22e3 + pot)), rect = std::max (peak, env * (1e6 / 1003.3e3));
        env += ((rect - env) / 3.3e3 - env / 100e3 - (now.hold ? 0.0 : (env - ve) / 22e3)) / (4.7e-6 * rate);
        if (--count <= 0) { count = every; control(); bias += (1.0 - std::exp (-step / (150e-9 * 11e3))) * (target() - bias); tune(); }
        g += slope;
        const double y = filter (in); h3 += hpOut * (y - h3); return y - h3;
    }
    double frequency() const { return hertz (bias); }            // where the filter is now
    double opened() const { return std::clamp (std::log2 (frequency() / 130.0) / 6.0, 0.0, 1.0); }      // the same, 0..1 by octaves
    double stepsPerSecond() const { return 1.0 / (period() + 0.93e-3); }

private:
    static constexpr double kPi = 3.14159265358979, kVt = 0.02585, kSwing = 8.0, kLow = -kSwing * 47.0 / 69.0, kC1 = 1e-9, kC2 = 30e-9, kDrop = 1.5, kNoise = 2.5;
    // what each input gives at the amplifiers: 100k over 3k3, and 1M beside it
    static constexpr double kNode = 1.0 / 100e3 + 1.0 / 3.3e3 + 1.0 / 1e6, kIn = 1.0 / (100e3 * kNode), kDamp = 1.0 / (1e6 * kNode), kFeed = 3.3 / 103.3;

    double clockOhms() const { return 2.33e6 * std::pow (0.33 / 2.33, now.speed); }
    double period() const { return clockOhms() * 150e-9 * std::log ((1.0 + 47.0 / 69.0) / (1.0 - 47.0 / 69.0)); }
    double random()
    {
        double s = 0; for (int i = 0; i < 4; ++i) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; s += seed / 4294967296.0 - 0.5; }
        return s * 1.7320508;       // variance 1
    }
    void control()      // noise, clock and the 47n that remembers
    {
        noise += 0.8 * (kNoise * 1.2247 * random() - noise);
        if (high)
        {
            const double wiper = now.random * std::clamp (noise, -kSwing, kSwing), ohms = 500.0 + 10e3 * now.random * (1.0 - now.random);
            held += (1.0 - std::exp (-step / (47e-9 * ohms))) * (wiper - held);
            clock += (1.0 - std::exp (-step / (150e-9 * 3.3e3))) * (kSwing - 0.6 - clock); if (clock >= -kLow) high = false;
        }
        else { clock += (1.0 - std::exp (-step / (150e-9 * clockOhms()))) * (-kSwing - clock); if (clock <= kLow) high = true; }
    }
    double target()     // amperes into each amplifier's bias
    {
        const double a = now.center, v1_ = now.hold ? held + kDrop : env, v2_ = 18.0 * a - 9.0, r2 = 100e3 + 100e3 * a * (1.0 - a);
        const double c = 9.0 / 1e6 + v1_ / 22e3 + (now.hold ? v2_ / r2 : 0.0), s = 1.0 / 1e6 + 1.0 / 22e3 + (now.hold ? 1.0 / r2 : 0.0);
        for (int i = 0; i < 12; ++i)
        {
            const double e = 1e-14 * std::exp (std::min (ve, 0.8) / kVt), d = (e + ve * s - c) / (e / kVt + s); ve -= std::clamp (d, -0.1, 0.1); if (std::abs (d) < 1e-6) break;
        }
        return 0.5 * (0.995 * 1e-14 * std::exp (std::min (ve, 0.8) / kVt) + 7.3 / 2.7e6);
    }
    double settledEnv() { double e = 0.4; if (! now.hold) for (int i = 0; i < 40; ++i) { env = e; target(); e = (ve / 22e3) / (1.0 / 22e3 + 1.0 / 100e3 + 1.0 / 1003.3e3); } return now.hold ? 0.0 : e; }
    static double hertz (double amps) { return amps / (2.0 * kVt) * std::sqrt (kFeed / (kC1 * kC2)) / (2.0 * kPi); }
    // the trapezoidal step of the first capacitor per volt at the input, pre-warped so that the peak falls where it should
    void tune()
    {
        const double f = std::min (hertz (bias), 0.42 * rate), to = std::tan (warp * f) / std::sqrt (kFeed * kC1 / kC2);
        if (g <= 0.0 || every <= 1) { g = to; slope = 0.0; } else slope = (to - g) / every;
    }
    static double bend (double v) { return 2.0 * kVt * std::tanh (v / (2.0 * kVt)); }
    double filter (double in)
    {
        const double k2 = g * kC1 / kC2; double v = v1, a = 0, b = 0;
        for (int i = 0; i < 20; ++i)        // the slope is never under 1: it always arrives
        {
            b = bend (kFeed * v); a = bend (s2 - k2 * b - kIn * in - kDamp * v); const double db = 1.0 - b * b / (4.0 * kVt * kVt), da = 1.0 - a * a / (4.0 * kVt * kVt);
            const double d = (v - s1 - g * a) / (1.0 + g * da * (k2 * db * kFeed + kDamp)); v -= d; if (std::abs (d) < 1e-7) break;
        }
        v = std::clamp (v, -7.0, 7.0);      // the first amplifier reaches the supplies
        b = bend (kFeed * v); const double v2 = s2 - k2 * b; a = bend (v2 - kIn * in - kDamp * v);
        s1 = std::clamp (v + g * a, -9.0, 9.0); s2 = v2 - k2 * b; v1 = v; return v;
    }
    Params want, now; double rate = 48000, step = 0, warp = 0, hpIn = 0, hpFol = 0, hpOut = 0, h1 = 0, h2 = 0, h3 = 0, s1 = 0, s2 = 0, v1 = 0, env = 0, ve = 0.55, held = 0, noise = 0, clock = 0, bias = 3e-6, g = 0, slope = 0;
    bool high = true; int every = 0, count = 0; std::uint32_t seed = 1;
};
} // namespace decade
