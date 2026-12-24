// SquareWave.h - a distortion generator of 1979 with one 741 (drawing by G. Divos, 2003, traced from pictures; a second
// layout of the same board gives 6.6k for R5 and other pot curves).
//
//   in     1n5 to ground, 10n, 10k -> + input, held at half the battery through 1M (and 1M // 1M with 1u)
//   741    non-inverting, 1M // 15p over 47n + 5k6 + INTENSITY 500k: gain 3 to 180
//   out    1u, 10k -> two germanium diodes to ground, 1n5 -> OUTPUT 10k
//
// The 741 is what gives the sound: its input pair and the 30p inside are solved here, so at full INTENSITY it has some
// 5 kHz of bandwidth left and slews at half a volt per microsecond: big notes turn into trapezes, not squares.
// Not on the drawing (it says so): the diodes, taken as 1N34A, and the pots: INTENSITY log, wired so that the gain goes up
// evenly, OUTPUT linear. Chosen here: how far the 741 swings on 9 V (3.4 V up, 3.0 V down) and 1k in front.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class SquareWave
{
public:
    struct Params { double output = 0.5, intensity = 0.5; };            // 0..1

    void prepare (double rate)
    {
        h = 1.0 / rate; aIn = 1.0 - std::exp (-h / (1e3 * 1.5e-9)); aHp = 1.0 - std::exp (-h / (1.51e6 * 10e-9));
        set (now); reset();
    }
    void reset() { sIn = sHp = q4 = q5 = vo = slope = q6 = v = 0.0; }
    void set (const Params& p)
    {
        now = p; level = std::clamp (p.output, 0.0, 1.0);
        rg = 5.6e3 + 500e3 * (std::pow (32.0, 1.0 - std::clamp (p.intensity, 0.0, 1.0)) - 1.0) / 31.0;
    }

    // guitar volts in, volts at the output jack
    inline double process (double x)
    {
        // ---- to the + input
        sIn += aIn * (x - sIn); sHp += aHp * (sIn - sHp); const double p = (sIn - sHp) * (1.0 / 1.0067);

        // ---- the 741: d vo / dt = slew * tanh (vd / 4 Vt); the - input hangs from the feedback and from 47n + rg
        const double g5 = 2.0 * 15e-12 / h, gf = 1e-6 + g5, a4 = h / (2.0 * 47e-9), gg = 1.0 / (rg + a4), sum = 1.0 / (gf + gg);     // trapezoidal
        const double base = (q4 * gg - q5) * sum, fb = gf * sum;                  // v- = base + fb * vo
        double y = vo + h * slope;
        for (int it = 0; it < 12; ++it)
        {
            const double t = std::tanh ((p - base - fb * y) * kPair), f = y - vo - 0.5 * h * (slope + kSlew * t), d = 1.0 + 0.5 * h * kSlew * (1.0 - t * t) * kPair * fb, s = f / d;
            y -= std::clamp (s, -1.0, 1.0); if (std::abs (s) < 1e-7) break;
        }
        slope = kSlew * std::tanh ((p - base - fb * y) * kPair);
        if (y > kUp) { y = kUp; slope = 0.0; } else if (y < -kDown) { y = -kDown; slope = 0.0; }
        vo = y;
        const double m = base + fb * y, i4 = (m - q4) * gg; q4 += 2.0 * a4 * i4; q5 = 2.0 * g5 * (y - m) - q5;        // q4: 47n's volts and half a step of its current; q5: the 15p's history

        // ---- 1u + 10k into the diodes, 1n5 and the pot
        const double e = y - q6, c7 = 1.5e-9 / h;
        double u = v;
        for (int it = 0; it < 20; ++it)
        {
            const double k = 1.0 / (kN * 0.02585), a = std::exp (std::min (30.0, std::abs (u) * k)), id = std::copysign (kIs * (a - 1.0), u);
            const double f = (u - e) * 1e-4 + u * 1e-4 + id + c7 * (u - v), d = 2e-4 + kIs * a * k + c7, s = std::clamp (f / d, -0.08, 0.08);
            u -= s; if (std::abs (s) < 1e-7) break;
        }
        v = u; q6 += h * 1e6 * (e - u) * 1e-4;
        return level * v;
    }
    double opamp() const { return vo; }
private:
    static constexpr double kSlew = 0.5e6, kPair = 1.0 / 0.1034, kUp = 3.4, kDown = 3.0, kIs = 2.0e-7, kN = 1.3;      // 0.77 MHz of gain-bandwidth
    double h = 1.0 / 96000.0, aIn = 1, aHp = 0, level = 0.5, rg = 80e3;
    double sIn = 0, sHp = 0, q4 = 0, q5 = 0, vo = 0, slope = 0, q6 = 0, v = 0;
    Params now;
};
} // namespace decade
