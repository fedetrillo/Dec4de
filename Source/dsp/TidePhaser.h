// TidePhaser.h - the two-knob phaser of a black Japanese box of the eighties: four TX-429D between seven op-amps on a 9 V battery.
//
//   in     10n, 10k, 1M to the volts of a zener; a follower
//   phase  four times: 10k and 10k round the minus side, 10n into the plus side and from there 110k // a TX-429D to the zener. 33k take the
//          fourth stage back to the minus side of the second: the shifted sound goes round, which makes the peak between the notches sharp
//   out    guitar and shifted sound by 15k each, 10k back: two thirds of their sum. The lower notch is some 30 dB deep, the upper 15, because of the 33k
//   sweep  15u charged by 4k7 + SPEED 500k from an op-amp that turns over at 150k / 620k of its swing, through 150k and 10n: that delay is
//          longer than it looks, and is what keeps the fastest sweep at ten a second instead of fourteen. INTENSITY takes up to 100 / 168 of it
//   gates  2M5 from INTENSITY and 1M from the trimmer into 100n: over some 2 Hz the sweep shrinks and rounds, a wobble instead of a swoop
//
// The TX-429D is a MOS-FET whose gate is a resistor from one end of the channel to the other (pins 4 and 6). 4n7 and 1M make its far end follow
// the sound, so the gate stays as far above the channel all along it, and the part is a resistor for big sounds too. So nothing bends here
// but the op-amps: this is the clean one of the phasers. tests/test_tidephaser.cpp has the audio path whole beside it.
// Chosen, as there is no data sheet at hand: how it opens (0.56 mA/V2, softly), and the trimmers: VR1 half way, VR2 (trim 0.5) where the sweep at
// full INTENSITY just closes it. The 5.1 V zener on half a milliampere gives 4.5 V. Left out: that below 34 Hz the gate does not follow, noise.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class TidePhaser
{
public:
    struct Params { double intensity = 0.7, speed = 0.4, trim = 0.5; };      // 0..1

    void prepare (double sampleRate)
    {
        fs = sampleRate; const double k = 2.0 * fs; gc = k * 10e-9; gi = 1.0 / (1.01e6 + 1.0 / gc);
        turn = 1.0 / (fs * 150e3 * 10e-9); smooth = 1.0 - std::exp (-(1.0 / kSwept + 1e-6) / (fs * 100e-9)); reset();
    }
    void reset() { now = want; tune(); slow = 0.0; held = kRail * (1.0 - kBack); gate = rest; ci = 0.0; for (auto& m : mem) m = 0.0; }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (fs <= 0) return;
        const auto glide = [] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); return true; };
        const bool i = glide (now.intensity, p.intensity), s = glide (now.speed, p.speed), t = glide (now.trim, p.trim); if (i || s || t) tune();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        sweep();
        const double i = gi * (x - ci); ci += 2.0 * i / gc; const double in = rail (1e6 * i);      // the 10n of the input
        const double g = gc + 1.0 / 110e3 + (fixed > 0 ? 1.0 / fixed : conductance), a = gc / g, q = 2.0 * a - 1.0; double b[4]; for (int n = 0; n < 4; ++n) b[n] = mem[n] / g;
        // each stage gives twice its plus side less what came in; the second also hears the fourth, solved at once
        const double v1 = rail (q * in + 2.0 * b[0]);
        const auto second = [&] (double v4) { return (2.0 + kRound) * (a * v1 + b[1]) - v1 - kRound * v4; };
        double v2 = (second (0.0) - kRound * 2.0 * (q * b[2] + b[3])) / (1.0 + kRound * q * q);
        double v3 = rail (q * rail (v2) + 2.0 * b[2]), v4 = q * v3 + 2.0 * b[3];
        if (std::abs (v4) > kRail || std::abs (v2) > kRail) { v4 = rail (v4); v2 = rail (second (v4)); v3 = rail (q * v2 + 2.0 * b[2]); v4 = rail (q * v3 + 2.0 * b[3]); }
        const double e[4] { in, v1, v2, v3 }; for (int n = 0; n < 4; ++n) { const double p = a * e[n] + b[n]; mem[n] = -(2.0 * gc * (e[n] - p) + mem[n]); }
        return rail (-(in + v4) / 1.5);      // the 470 ohm of the output lose nothing into an amplifier
    }
    double opened() const { return std::clamp ((gate + 0.02) / 0.36, 0.0, 1.0); }      // for the lights, 0..1: 1 is the notches high up
    double ohms() const { return 1.0 / (1.0 / 110e3 + conductance); }                        // of a cell with its 110k
    void hold (double ohm) { fixed = ohm; }                                              // for the test: a resistor for each TX-429D

private:
    static constexpr double kRail = 3.2, kFlip = 3.7, kBack = 150.0 / 620.0, kRound = 10.0 / 33.0, kSwept = 2.0e6, kBeta = 0.56e-3, kSoft = 0.03;      // all volts from the zener's
    static double rail (double v) { return std::clamp (v, -kRail, kRail); }
    void tune()
    {
        const double c = std::pow (504.7 / 4.7, 1.0 - now.speed); lag = 1.0 / (fs * 4.7e3 * c * 15e-6);      // the pot is made so that its end is not crowded
        depth = now.intensity * (100.0 / 168.0) / (1.0 + kSwept / 1e6); rest = 0.16 + 0.5 * (now.trim - 0.5);
    }
    void sweep()
    {
        const double o = std::clamp (-held / (1.0 - kBack), -kFlip, kFlip); held += turn * (slow - held - o); slow += lag * (o - slow);
        gate += smooth * (rest - depth * slow - gate); const double s = gate / kSoft; conductance = kBeta * kSoft * (s > 30.0 ? s : std::log1p (std::exp (s)));
    }
    Params want, now; double fs = 0, gc = 0, gi = 0, ci = 0, mem[4] {}, turn = 0, smooth = 0, lag = 0, slow = 0, held = 0, gate = 0, rest = 0, depth = 0, conductance = 0, fixed = 0;
};
} // namespace decade
