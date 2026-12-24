// StageSprings.h - a spring reverb for the stage, with its two drawings behind one lever: Craig Anderton's "Stage Center Reverb"
// (Guitar Player, September 1976) and the pedal General Guitar Gadgets made of it (J.D. Sleep, 2017).
//
//                    1976                          2017
//   in               22n, 1M, follower             470n, 2M2, follower
//   to the tank      22k + 22n, 470k // 220p       22k + 100n, 500k trimmer // 25p
//   from the tank    47k, 2M2                      the same
//   the reverb pot   220n, 50k, 4k7                470n, 50k, 15k to ground, 4k7
//   both             10n to ground and 4k7 into the mixer, whose 33k are the output; the straight sound by a 50k pot and 10k
//
// The drawings call the pot of the straight sound MIX and the one of the reverb DWELL. Here they are DIRECT and REVERB, and DWELL is the
// trimmer, how hard the springs are driven, which is what the word means on every other box. 9 V on each side: the amplifiers stop at
// 7.5 V, and the one before the tank does so easily with DWELL up. The drawing turns the sound over; that is undone here.
// The tank is SpringTank.h. How much it loses is chosen here (800 ohm in, some millivolts out). Not on the drawings: TENSION and KICK.
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class StageSprings
{
public:
    struct Params { double direct = 0.55, reverb = 0.5, dwell = 0.4, tension = 0.5, kick = 0.6; bool old = false, kill = false; double dry = 1.0; };      // 0..1; dry: how much of the straight sound gets out, 1 = as it was

    void prepare (double rate) { fs = rate; slew = 1.0 - std::exp (-1.0 / (0.012 * rate)); tank.prepare (rate); reset(); }
    void reset()
    {
        tank.reset(); p = want; for (auto* f : { &in, &toMix, &toTank, &feed, &fromTank, &out }) f->reset(); xNode = 0; tune(); shut = p.kill ? 0.0 : 1.0; tank.slack (stretch());
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves
    void kick() { tank.kick (0.15 + 0.85 * want.kick); }

    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        const double a = rail (in.highPass (x)), dry = toMix.highPass (a);
        // ---- into the springs and out of them
        const double b = rail (feed.lowPass (toTank.highPass (a)) * drive), back = tank.process (b * kLoss), c = rail (back * 2.2e6 / 47e3), wet = fromTank.highPass (c);
        // ---- the reverb pot, its 10n, and the kill switch across it
        const double k = p.reverb, rp = 50e3 * k * (1 - k) + 1.0, g0 = p.old ? 0.0 : 1 / 15e3, v = wet * k / (1 + rp * g0), rs = 1.0 / (1 / rp + g0) + 4.7e3;
        shut += slew * ((want.kill ? 0.0 : 1.0) - shut);
        const double cT = 10e-9 * fs; xNode = (v / rs + cT * xNode) / (1 / rs + 1 / 4.7e3 + cT);
        // ---- the mixer
        const double d = p.direct, i = dry * d * p.dry / (10e3 + 50e3 * d * (1 - d)) + shut * xNode / 4.7e3;
        return out.highPass (rail (33e3 * i));
    }
    SpringTank& springs() { return tank; }
    double other = 1.0, longer = 1.0;               // for the reverb suite: another tank's travel time, and how long the springs go on, beside TENSION
    double swinging() const { return tank.swinging(); }

private:
    static constexpr double kLoss = 0.005;
    static double rail (double v) { const double a = std::abs (v); if (a < 6.0) return v; return std::copysign (6.0 + 1.5 * std::tanh ((a - 6.0) / 1.5), v); }
    double stretch() const { return other * (1.25 - 0.4 * p.tension - 0.2 * p.tension * p.tension); }      // tight springs are short and quick; the middle is the tank as it is
    void tune()
    {
        const double g = 1.0 - std::pow (1.0 - slew, 32.0); auto go = [g] (double& a, double b) { a += g * (b - a); };
        go (p.direct, want.direct); go (p.reverb, want.reverb); go (p.dwell, want.dwell); go (p.tension, want.tension); go (p.dry, want.dry); p.old = want.old; p.kill = want.kill;
        const double r = (p.old ? 470e3 : 500e3) * p.dwell * p.dwell + 2e3, c = p.old ? 220e-12 : 25e-12, hz = 1.0 / (2 * kPi); drive = r / 22e3;
        in.setLowPass (fs, p.old ? hz / (1e6 * 22e-9) : hz / (2.2e6 * 470e-9)); toMix.setLowPass (fs, p.old ? hz / (50e3 * 220e-9) : hz / (50e3 * 470e-9));
        toTank.setLowPass (fs, p.old ? hz / (22e3 * 22e-9) : hz / (22e3 * 100e-9)); feed.setLowPass (fs, std::min (0.45 * fs, hz / (r * c)));
        fromTank.setLowPass (fs, p.old ? hz / (50e3 * 220e-9) : hz / (50e3 * 470e-9)); out.setLowPass (fs, 16.0);
        tank.slack (stretch()); tank.ring (longer * (1.06 - 0.12 * p.tension));
    }
    double fs = 48000.0, slew = 0.01, drive = 1.0, xNode = 0.0, shut = 1.0; unsigned tick = 0; Params p, want; SpringTank tank;
    OnePole in, toMix, toTank, feed, fromTank, out;
};
} // namespace decade
