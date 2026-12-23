// ChampDelay.h - the Ibanez CD10 (factory drawing PCB-ADL-0101A): an echo out of a 4096-stage bucket brigade between the two halves of a compander.
//
//   in      47n, 1k, 510k into an emitter follower; half a 4558 turned over, 47k round 47k with 10k + 6n8 across the input: treble up 15 dB,
//           from 410 Hz on. The straight sound is that too, and the mixer at the end takes the 15 dB back off everything
//   NE571   one half squeezes 2:1 into the chip, the other undoes it behind; both listen for 4.7 ms (0.47u on their 10k), 0.78 V RMS stays as it is
//   filter  10k + 10n, then 10k, 10k, 82n, 330p round a follower: 3 kHz. Behind the chip 2n2, 33n and 1n, then 39n and 470p: 3 kHz, steeper
//   MN3205  2048 samples of sound. Its clock follows a current: a 10k pot (C) from 5.1 V down to the CLOCK trimmer, 620k, and a pair of
//           transistors that makes it exponential. Turned to its end the clock is at 6.8 kHz and what is over half of that folds back down
//   REPEAT  100k linear, 1u, 15k and the REPEAT trimmer into the squeezing half, beside the 20k of the guitar: so a repeat is squeezed again
//   LEVEL   100k linear, 1u, 47k into the mixer (47k); the straight sound comes by its own 47k and always at full
//   The echo passes a transistor switch before both pots; DRY OUT is a jack that takes the straight sound off the main output.
//
// Not on the drawing: the ends of the time (20 and 300 ms, Ibanez's own figures, set here with the CLOCK trimmer), the REPEAT trimmer (2k: from
// about 9 on it runs away by itself), the "C" pot as a common 85 % half way, where the chip bends (2.5 % at 0.7 V RMS, its data sheet
// scaled from 5 V to the 8.2 V here), its noise, and how far the outputs of the NE571 swing. Left out: the whistle of the clock, the switching.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "CircuitStage.h"
#include "Filters.h"

namespace decade
{
class ChampDelay
{
public:
    struct Params { double time = 0.5, repeat = 0.4, level = 0.6; bool dryOut = false; };        // 0..1
    static constexpr int kSamples = 2048;                                   // 4096 buckets, two to a sample
    static constexpr double kShortest = 0.020, kLongest = 0.300;

    void prepare (double rate)
    {
        fs = rate; hpIn.setLowPass (fs, 6.6); hpOp.setLowPass (fs, 3.4); hpWet.setLowPass (fs, 5.0);
        // (1 + s 57k C) / ((1 + s 10k C)(1 + s 47k 100p)), and the mixer: 47k // 100p // (10k + C) over 47k
        const double c = 6.8e-9, k = 2.0 * fs, a = 57e3 * c * k, b = 10e3 * c * k, d = 47e3 * 100e-12 * k, e = 47e3 * c * k;
        const double lift1 = 1.0 + b + d + b * d, lift2 = 2.0 - 2.0 * b * d, lift3 = 1.0 - b - d + b * d;
        lift = {}; lift.b0 = (1.0 + a) / lift1; lift.b1 = 2.0 / lift1; lift.b2 = (1.0 - a) / lift1; lift.a1 = lift2 / lift1; lift.a2 = lift3 / lift1;
        const double q = b + d + e, r = b * d, d0 = 1.0 + q + r;
        drop = {}; drop.b0 = (1.0 + b) / d0; drop.b1 = 2.0 / d0; drop.b2 = (1.0 - b) / d0; drop.a1 = (2.0 - 2.0 * r) / d0; drop.a2 = (1.0 - q + r) / d0;
        listen = 1.0 - std::exp (-1.0 / (10e3 * 0.47e-6 * fs)); glide = 1.0 - std::exp (-1.0 / (0.012 * fs));
        // before the chip: Q2 runs on 0.24 mA; behind it Q5 and Q6 on a bit more
        front = CircuitStage(); front.setInput ("i", 10e3); front.addCapacitor ("i", "0", 10e-9); section (front, "i", "o", 82e-9, 330e-12, 9.1e3, 108.0); nFront = front.node ("o"); front.finalise (fs);
        behind = CircuitStage(); behind.setInput ("i", 15e3); behind.addCapacitor ("i", "0", 2.2e-9); section (behind, "i", "m", 33e-9, 1e-9, 10e3, 75.0); section (behind, "m", "o", 39e-9, 470e-12, 10e3, 90.0); nBehind = behind.node ("o"); behind.finalise (fs);
        lowest = 0.0; double top = 3.0; for (int i = 0; i < 50; ++i) { const double mid = 0.5 * (lowest + top); (current (kZener) / current (mid) > kLongest / kShortest ? lowest : top) = mid; }
        reset();
    }
    void reset()
    {
        p = want; line.fill (0.0f); w = 0; ph = held = loud[0] = loud[1] = sag = back = 0.0; tick = 0; dry = p.dryOut ? 0.0 : 1.0;
        for (auto* f : { &hpIn, &hpOp, &hpWet }) f->reset();
        lift.reset(); drop.reset(); front.reset(); behind.reset(); tune();
    }
    void set (const Params& np) { want = np; }                              // every chunk; everything glides by itself

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if ((++tick & 15) == 0) tune();
        const double op = std::clamp (lift.process (hpOp.highPass (hpIn.highPass (x))), -3.4, 3.4);
        // ---- squeezed: the cell in the feedback gives back v times what the rectifier has heard. Its bias comes round 10k, 10u, 10k, and
        //      that is all that holds the gain when nothing plays
        const double in = op + back, g = loud[0] / kUnity;
        const double v = std::clamp ((in - 2.0 * sag) / (g + 0.002), -2.4, 3.6); sag += (v - 2.0 * sag) / (10e3 * 10e-6 * fs);
        loud[0] += listen * (std::abs (v) - loud[0]);
        const double s = front.process (v, nFront);
        // ---- the chip. A sample it lets out in the middle of one of ours counts for its part of it
        double out = held; ph += step;
        while (ph >= 1.0)
        {
            ph -= 1.0; const double part = ph / step, at = s + (last - s) * part;         // part: how much of this sample is still to come
            const double next = line[(size_t) w]; line[(size_t) w] = (float) (kBend * std::tanh (at / kBend) + kGrain * noise()); w = (w + 1) & (kSamples - 1);
            const double move = smear * (next - held); held += move; out += part * move;
        }
        last = s;
        const double e = behind.process (out, nBehind);
        loud[1] += listen * (std::abs (e) - loud[1]);
        const double wet = hpWet.highPass (std::clamp (e * loud[1] / kUnity, -3.0, 3.0));
        back = regen * wet;
        return drop.process (dry * op + send * wet);
    }
    double seconds() const { return kSamples / (step * fs); }

private:
    static constexpr double kUnity = 0.7, kZener = 5.1, kBend = 1.8, kGrain = 0.0009;
    static void section (CircuitStage& c, const std::string& from, const std::string& to, double up, double down, double load, double re)
    {
        c.addResistor (from, to + "x", 10e3); c.addResistor (to + "x", to + "b", 10e3); c.addCapacitor (to + "x", to, up); c.addCapacitor (to + "b", "0", down);
        c.addLinearAmp (to + "b", "0", to, 0.998, re); c.addResistor (to, "0", load);
    }
    // the pair: what the pot sends through 620k and 9k1 joins the 3.8 uA of the 2M2, and the 9k1 sets how far apart the two bases are
    static double current (double volts) { const double i = (volts - 0.5) / 629.1e3; return (i + 3.8e-6) * std::exp (9.1e3 * i / 0.02585); }
    double noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (double) seed * (2.0 / 4294967296.0) - 1.0; }
    void tune()
    {
        const double g = tick == 0 ? 1.0 : 1.0 - std::pow (1.0 - glide, 16.0); auto go = [g] (double& a, double to) { a += g * (to - a); };
        go (p.time, want.time); go (p.repeat, want.repeat); go (p.level, want.level); go (dry, want.dryOut ? 0.0 : 1.0);
        const double k = std::clamp (p.time, 0.0, 1.0), way = 1.0 - (std::pow (32.0, 1.0 - k) - 1.0) / 31.0;
        step = kSamples / (kShortest * fs) * current (kZener + way * (lowest - kZener)) / current (kZener);
        smear = 1.0 - std::exp (-2.0 * kPi * 0.4);
        regen = 20e3 * p.repeat / (15e3 + 2e3 + 100e3 * p.repeat * (1.0 - p.repeat)); send = 47e3 * p.level / (47e3 + 100e3 * p.level * (1.0 - p.level));
    }
    Params p, want; double fs = 96000.0, listen = 0, glide = 0, lowest = 0, step = 0.1, smear = 1, regen = 0, send = 0, dry = 1, ph = 0, held = 0, last = 0, sag = 0, back = 0, loud[2] {};
    std::array<float, kSamples> line {}; int w = 0; unsigned tick = 0; std::uint32_t seed = 0x51a9bac7u;
    OnePole hpIn, hpOp, hpWet; Biquad lift, drop; CircuitStage front, behind; int nFront = 0, nBehind = 0;
};
} // namespace decade
