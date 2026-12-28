// SlowSwell.h - the attack-delay pedal of 1979: it is shut between notes, and each one fades in without its pick (Boss SG-1).
//
//   sound     1k, 0.1u -> follower (220k to 4.5 V, 10k) -> 22k, 1u -> the FET (2SK30A, 470k across it) shorts it to a 5.6 V reference
//             -> 1u -> follower (1M, 10k) -> 1k, 1u, 100k
//   gate      1M from the timing capacitor and 1M from the output by 33n: half the sound on the gate keeps the FET straight, and the 33n
//             makes the gate go half the way with the timing capacitor and creep the rest, 66 ms: that is the long tail of the swell
//   timing    0.5u, 47k up to the reference (FET on, shut) and ATTACK 20k down to the detector's collectors, 47n there
//   detector  1u, SENS 100k + 1k -> 22n, 220k -> op-amp, 3k9 + 1u / 1M (257 times) -> 390k // 1n -> 4k7 and 4k7 -> 1u each -> two transistors,
//             one for each half of the wave, whose emitters stand by a diode on the trimmer: how far the gate goes, 10k + trimmer, 10u
//
// The drawing doubts the trimmer ("25k?"), shows the reference as a plain diode and 1u at the gate. The published clones (General Guitar
// Gadgets, Aion Onyx) say 10k, a 5.6 V zener and 33n, and with 1u the gate would need seconds: theirs are used. Where to leave the trimmer is
// in Aion's papers too: 5 dB of loss at 1 kHz, -20 dBm. That is TRIM in the middle: the FET just about to let go. Below, the swell comes
// slower and darkens the loud notes; above, sooner and clean; a guitar sings best a little above. Chosen here: the FET (3 mA, -1.9 V).
// Added: past the middle of ATTACK (there, the 20k are all in) the timing capacitor grows, only on the way down, up to 60 times.
// Left out: the electronic switch.
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"

namespace decade
{
class SlowSwell
{
public:
    struct Params { double sens = 0.8, attack = 0.5, trim = 0.6; };      // 0..1

    void prepare (double rate) { fs = rate; slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); reset(); }
    void reset()
    {
        p = want; for (auto* f : { &in, &side, &low, &mid, &out }) f->reset(); tuneNow();
        well = foot; coll = time = kRef; creep = 0.0; va = 0.0; base[0] = base[1] = 0.0; tick = 0;
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        const double v = in.highPass (x), dt = 1.0 / fs;
        detect (v, dt);
        // ---- the FET between the sound and the reference, with half of the sound on its gate
        const double c = time - kRef, half = 0.5 * (c + creep); double bias = half; bool stuck = false;
        const double g = 1.0 / 22e3, load = 1.0 / 470e3 + 1.0 / 700e3;
        for (int k = 0; k < 12; ++k)
        {
            const double gate = std::min (0.55, bias + 0.5 * va); stuck = bias + 0.5 * va > 0.55; const double dg = stuck ? 0.0 : 0.5;
            double a, da, b, db; square (gate + kOff, a, da); square (gate - va + kOff, b, db);
            const double f = (va - v) * g + va * load + kBeta * (a - b), d = g + load + kBeta * (da * dg - db * (dg - 1.0)), s = f / d;
            va -= s; if (std::abs (s) < 1e-9) break;
        }
        const double gate = stuck ? 0.55 : half + 0.5 * va; creep += (gate - creep - va) / 1e6 * dt / 33e-9;
        return 0.98 * out.highPass (va);
    }
    double open() const { return std::clamp (1.0 - (0.5 * (time - kRef + creep) + kOff) / kOff, 0.0, 1.0); }      // 0 shut, 1 the FET lets go
    double timing() const { return time; }
    double gateVolts() const { return 0.5 * (time - kRef + creep); }

private:
    static constexpr double kRef = 5.6, kOff = 1.9, kBeta = 3e-3 / (kOff * kOff);
    static double soft (double x, double w) { const double z = x / w; return z > 30 ? x : z < -30 ? 0.0 : w * std::log1p (std::exp (z)); }
    // the FET's half: the square of what is above cutoff, rounded below it; and its slope
    static void square (double v, double& s, double& d)
    {
        static constexpr double w = 0.052; const double z = v / w;
        if (z > 30) { s = v * v; d = 2 * v; } else if (z < -30) s = d = 0.0; else { const double e = std::exp (z), q = w * std::log1p (e); s = q * q; d = 2 * q * e / (1 + e); }
    }
    void detect (double v, double dt)
    {
        // ---- a 741: gain times bandwidth a megahertz, 257 times, and 1.5 V short of either end of its 9 V
        const double s = side.highPass (v * wiper), amp = std::clamp (low.lowPass (s + 256.0 * mid.highPass (s)), -3.0, 3.0);
        // ---- in two halves. The upper one runs out of supply before the lower
        const double drive[2] { std::min (-amp, 3.0), std::min (amp, 1.45) }; double pull = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            const double vb = drive[k] - base[k], on = soft (vb - 0.62, 0.026) / 4.7e3, back = soft (-0.6 - vb, 0.026) / 4.7e3;
            base[k] += (on - back + vb / 100e3) * dt / 1e-6; pull += 300.0 * on;
        }
        // ---- the collectors come down onto the emitters, those by a diode onto the trimmer
        const double floorV = well + 0.6, gp = 1.0 / pot, a = dt / 47e-9; double k = (coll + a * gp * time) / (1.0 + a * gp), got = 0.0;
        if (k > floorV && pull > 1e-9) { const double to = std::max (floorV, k - a * pull); got = (k - to) / a; k = to; }
        coll = k; well += ((foot - well) / feed + got) * dt / 10e-6;
        const double i = (kRef - time) / 47e3 + (coll - time) * gp; time += i * dt / (0.5e-6 * (i < 0.0 ? grown : 1.0));
    }
    void tuneNow()
    {
        wiper = 0.98 * (1e3 + 100e3 * (std::pow (100.0, p.sens) - 1.0) / 99.0) / 101e3;
        pot = 300.0 + 20e3 * std::min (1.0, 2.0 * p.attack); grown = p.attack > 0.5 ? std::pow (60.0, 2.0 * p.attack - 1.0) : 1.0;
        const double t = kTrim + (p.trim < 0.5 ? 0.10 : -0.8) * std::abs (p.trim - 0.5); foot = kRef * t * 10e3 / 20e3; feed = (20e3 - 10e3 * t) * 10e3 * t / 20e3 + 100.0;
        in.setLowPass (fs, 8.0); side.setLowPass (fs, 33.0); mid.setLowPass (fs, 41.0); low.setLowPass (fs, 3900.0); out.setLowPass (fs, 1.6);
    }
    void tune()
    {
        auto go = [this] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) < 1e-5 ? b : a + slew * (b - a); return true; };
        const bool a = go (p.sens, want.sens), b = go (p.attack, want.attack), c = go (p.trim, want.trim); if (a || b || c) tuneNow();
    }
    static constexpr double kTrim = 0.746;     // where the trimmer meets Aion's figure
    double fs = 48000.0, slew = 0.1, wiper = 1.0, pot = 1e4, grown = 1.0, foot = 1.0, feed = 5e3;
    double well = 1.0, coll = kRef, time = kRef, creep = 0.0, va = 0.0, base[2] {}; unsigned tick = 0; Params p, want; OnePole in, side, low, mid, out;
};
} // namespace decade
