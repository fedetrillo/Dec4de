// Sferasound.h - the rotating-speaker board of a 1979 Italian solid-state combo (board PA-772 of the "TR 70 OS"
// drawings, sheet 2 of 3), on its own so that the amp and the pedal suite can both run it.
//
//   in -> Qa2 / Qa1 (feedback pair: x27, 12k over 560 and 22u)
//     dry   33k -> 100k to ground -> 15k -> sum.  With the effect on, 5k6 to ground: about 13 % of it stays
//     wet   TCA740 (a tone control worked by a voltage: 68k / 1n8, treble up and down from 1.3 kHz)
//           -> TDA1022 (512-stage bucket brigade, delay = 256 clock periods) -> 6.7 kHz low-pass -> 39k -> 15k -> sum
//   sum -> Qa16 (120k feedback) -> 12k / 1k5 -> out
//   LFO   741 phase-shift oscillator, 3x 1u. Two transistors (Qa4, Qa5) stand in for its resistors: closed it runs at
//         0.55 Hz, saturated at about 5.6 Hz. SPEED (22k) opens them a little; the FAST pedal charges 100u, whose
//         voltage opens them all the way, and that is the run-up and the slowing down of the "rotor"
//   100k / 1u smooths the LFO, so the fast speed sweeps less. Its voltage drives the TCA740 and the clock at once: the
//         clock is a multivibrator (18k / 330p), so the delay follows the logarithm of an RC charge, 3 to 5 ms
//
// Worked out from the drawing: every gain, corner, speed, the ramp and the law of the delay. Chosen here: the taper of SPEED (without the first bit, where nothing happens), the trimmers
// (mid clock voltage 6.4 V, run-up about 2 s) and the TCA740's control law (3.3 dB per volt: no data
// sheet at hand). Da2 is taken the other way round from the drawing; as printed the oscillator could not hold a level.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Filters.h"

namespace decade
{
class Sferasound
{
public:
    struct Params
    {
        double speed = 0.0;         // travel 0..1: rate of SLOW, from 0.55 Hz up. FAST ignores it, as in the amp
        double depth = 1.0;         // 1 = the circuit. Not on the original
        bool on = true, fast = false;
    };

    // Allocates; nothing else does.
    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        every = std::max (1, (int) std::lround (fs / 6000.0)); dt = every * h;
        size = 1; while (size < (int) (0.016 * fs) + 8) size *= 2;
        line.assign ((size_t) size, 0.0);
        lp.setLowPass (fs, 6702.0, 0.99);
        aHp = 1.0 - std::exp (-h * 6.283185307 * 25.5); aOut = 1.0 - std::exp (-h * 6.283185307 * 40e3);
        aMute = 1.0 - std::exp (-h / 0.008); aCtl = 1.0 - std::exp (-h / (2.0 * dt));
        const Params keep = cur;
        for (int f = 0; f < 2; ++f)           // two seconds of each speed, kept: reset() starts from there, already turning
        {
            cur.fast = f == 1; s = State(); s.ramp = cur.fast ? kFull : 0.0; since = 0.0; hz = cur.fast ? 5.6 : 0.55;
            s.q[0] = 0.25; s.q[1] = 0.45; s.q[2] = 1.4;
            for (int i = 0; i < 12000; ++i) lfo();
            s.ctl = s.v17; idle[f] = s; idleHz[f] = hz;
        }
        cur = keep;
        reset();
    }
    void reset()
    {
        const int f = cur.fast ? 1 : 0;
        s = idle[f]; s.on = cur.on ? 1.0 : 0.0; hz = idleHz[f]; since = 0.0; depth = cur.depth;
        std::fill (line.begin(), line.end(), 0.0); lp.reset(); w = 0; count = 0;
    }
    // Cheap; call it as often as you like.
    void setParams (const Params& p) { cur = p; }

    // volts at the board's input -> volts at its output, which has 1.33k behind it. 0.05 to 0.2 V is what the amp feeds it.
    // Straight through it amplifies about 6.5 times.
    inline double process (double x)
    {
        // ---- feedback pair
        const double ie = (x - s.c22) * (1.0 / 560.0); s.c22 += h * (1.0 / 22e-6) * ie;
        const double y = clip (x + 12e3 * (x * (1.0 / 2.7e3) + ie), 4.9, 8.5);

        // ---- the "rotor"
        if (--count <= 0) { count = every; lfo(); }
        s.ctl += aCtl * (s.v17 - s.ctl);
        const double v = kMid + (s.ctl - kMid) * depth, up = std::exp (kLaw * (v - kMid));    // up = treble gain, 1 at rest
        const double k = 1.0 / (1.0 + up), a = 0.5 * h / (kTau * k), d = a / (1.0 + a) * (y - s.tone), low = s.tone + d;
        s.tone = low + d;
        const double t = -(up * y + (1.0 - up) * low);

        line[(size_t) w] = 4.0 * std::tanh (0.25 * t);
        const double half = 5.94e-6 * std::log ((v + 12.5) / (std::max (v, 1.6) - 1.2));      // 18k, 330p, 15 V
        s.delay = 512.0 * half;
        const double r = std::min (s.delay * fs, size - 4.0);
        const int i = (int) r; const double f = r - i;
        auto at = [&] (int n) { return line[(size_t) ((w - n) & (size - 1))]; };
        const double p0 = at (i - 1), p1 = at (i), p2 = at (i + 1), p3 = at (i + 2);
        const double c1 = 0.5 * (p2 - p0), c2 = p0 - 2.5 * p1 + 2.0 * p2 - 0.5 * p3, c3 = 0.5 * (p3 - p0) + 1.5 * (p1 - p2);
        w = (w + 1) & (size - 1);
        double wet = lp.process (kBbd * (((c3 * f + c2) * f + c1) * f + p1));
        s.hp += aHp * (wet - s.hp); wet -= s.hp;

        // ---- the two muting transistors, and the sum
        s.on += aMute * ((cur.on ? 1.0 : 0.0) - s.on);
        const double gw = (1.0 - s.on) * (1.0 / 20.0), gd = s.on * (1.0 / 5.62e3);
        const double sum = wet * (1.0 / 39e3 / 15e3) / (1.0 / 39e3 + 1.0 / 100e3 + 1.0 / 15e3 + gw)
                         + y * (1.0 / 33e3 / 15e3) / (1.0 / 33e3 + 1.0 / 100e3 + 1.0 / 15e3 + gd);
        s.out += aOut * (clip (-120e3 * sum, 3.4, 6.9) - s.out);
        return s.out * (1.5 / 13.5);
    }

    double phase() const { return s.phase; }            // 0..1, one turn; 0 = the horn faces you (shortest delay, most treble)
    double rate() const { return hz; }                  // Hz, measured on the last turn
    double sweep() const { return s.ctl - kMid; }       // volts
    double delay() const { return s.delay; }            // seconds

private:
    static constexpr double kMid = 6.4, kVref = 7.0, kRail = 13.3;       // rail: 15 V behind the 680 ohm
    static constexpr double kTau = 68e3 * 1.8e-9, kLaw = 0.38, kBbd = 0.63, kFull = 7.0;

    struct State
    {
        double c22 = 0, tone = 0, hp = 0, out = 0, on = 1, ctl = kMid, delay = 0.004, phase = 0;
        double q[3] {}, v17 = kMid, ramp = 0, last = 0;
    } s, idle[2];

    // soft limit at -lo / +hi, straight up to about two thirds of the way
    static inline double clip (double x, double lo, double hi)
    {
        const double m = x < 0.0 ? lo : hi, a = std::abs (x) / m;
        return a < 0.65 ? x : std::copysign (m * (0.65 + 0.35 * std::tanh ((a - 0.65) / 0.35)), x);
    }
    // current out of a node at v into Rs and then a transistor (base current ib) with Rp beside it
    static double branch (double v, double Rs, double Rp, double ib)
    {
        static constexpr double Vt = 0.0259, bf = 300.0, br = 5.0;
        double lo = std::min (v, 0.0), hi = std::max (v, 0.0), c = 0.5 * v;
        for (int it = 0; it < 40; ++it)
        {
            double i = 0.0, g = 0.0;
            if (ib > 0.0)
            {
                const double E = std::exp (std::clamp (-c / Vt, -40.0, 40.0)), D = 1.0 / (1.0 / bf + E / br), N = 1.0 - E * (1.0 + 1.0 / br);
                i = ib * N * D; g = ib * E / Vt * ((1.0 + 1.0 / br) * D + N * D * D / br);
            }
            const double f = c / Rp + i - (v - c) / Rs;
            (f > 0.0 ? hi : lo) = c;
            double n = c - f / (1.0 / Rp + g + 1.0 / Rs);
            if (n <= lo || n >= hi) n = 0.5 * (lo + hi);
            const double m = std::abs (n - c); c = n;
            if (m < 1e-6) break;
        }
        return (v - c) / Rs;
    }
    void slope (const double* q, double ib, double* d, double& vo) const
    {
        const double x = q[0], y = x + q[1]; vo = y + q[2];              // all relative to the 741's reference
        // 2M2 always; 150k once either tap of the 22k / 3k3 divider is a diode away: that sets the amplitude
        const double o = vo + kVref, a = o + (kRail - o) * (3.3 / 25.3) - kVref, b = o * (22.0 / 25.3) - kVref;
        double lim = 0.0;
        if (b > 0.55) lim = (b - 0.55) / 153e3; else if (a < -0.55) lim = (a + 0.55) / 153e3;
        const double i0 = -(vo / 2.2e6 + lim), i1 = i0 + branch (x, 10e3, 220e3, ib), i2 = i1 + branch (y, 18.8e3, 100e3, ib);
        d[0] = i0 * 1e6; d[1] = i1 * 1e6; d[2] = i2 * 1e6;               // into 1 uF
    }
    void lfo()
    {
        depth += 0.02 * (cur.depth - depth);
        // SPEED: 15k from the 15 V, 22k pot with 560 ohm on its wiper. FAST pulls it down and charges the 100u instead
        const double v = std::clamp (cur.speed, 0.0, 1.0), r = 22e3 * (0.06 + 0.94 * v * v), rest = 22e3 - r, R = r + rest * 560.0 / (rest + 560.0);
        const double n = cur.fast ? 0.6 : 15.0 * R / (15e3 + R), Rn = 15e3 * R / (15e3 + R);
        s.ramp = cur.fast ? std::min (kFull, s.ramp + dt * 4.0) : std::max (0.0, s.ramp - dt * 2.7);
        const double m = std::max (s.ramp, (s.ramp / 27e3 + std::max (0.0, n - 1.2) / Rn) / (1.0 / 27e3 + 1.0 / Rn));
        const double ib = std::max (0.0, m - 0.6) / 470e3;
        double d[3], e[3], vo; slope (s.q, ib, d, vo);
        double mid[3]; for (int i = 0; i < 3; ++i) mid[i] = s.q[i] + 0.5 * dt * d[i];
        slope (mid, ib, e, vo);
        for (int i = 0; i < 3; ++i) s.q[i] += dt * e[i];
        const double dv = (std::clamp (vo + kVref, 1.0, 12.5) - 0.6 - s.v17) / 0.1;           // 100k, 1u
        s.v17 += dt * dv;

        // where it is in its turn
        const double x = s.v17 - kMid; since += dt;
        if (s.last < 0.0 && x >= 0.0 && since > 0.02) { hz = 1.0 / since; since = 0.0; }
        s.last = x;
        const double p = std::atan2 (-dv / (6.283185307 * std::max (hz, 0.4)), x) * (1.0 / 6.283185307);
        s.phase = p - std::floor (p);
    }

    double fs = 0.0, h = 1.0 / 96000.0, dt = 1.0 / 6000.0, aHp = 0, aOut = 1, aMute = 1, aCtl = 1, since = 0, hz = 0, idleHz[2] {};
    int every = 16, count = 0, size = 0, w = 0;
    double depth = 1.0;             // follows Params::depth
    std::vector<double> line;
    Biquad lp;
    Params cur;
};
} // namespace decade
