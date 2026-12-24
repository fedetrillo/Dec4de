// BrickReverb.h - a pedal built round a sealed reverb module of three echo chips, with a loop of its own round the outside. Our circuit and our values.
//
//   module    what its makers and those who have opened one say: three PT2399 of 30 to 40 ms, the clock of one of them slowly pushed about, a decay of
//             2.85 s in the long version, 1.5 V of peak before it clips, 3 dB lost from in to out. How the three are joined inside is sealed: here each
//             one hears a bit of all of them (the matrix below keeps the energy), through a low-pass, and what is lost per turn is set for that decay
//   loop      module -> DAMP (a pot and a capacitor) -> an op-amp -> DECAY -> back into the module through a coupling capacitor. The switch says how
//             much DECAY can give: DEEP rings long and always dies; ENDLESS holds, and near the top it sings by itself. What holds it then are the
//             op-amp, which rounds over, and the module, which clips
//   MIX       a pot from the straight sound to the module, then VOLUME
//   on        off: nothing more goes in, the straight sound passes as it came, and what is inside rings out
//   fall      ours: while it is held the loop opens over the edge and the three clocks slow down to half, so what is inside goes down an octave.
//             Let go and it climbs back
// Also ours, at rest in the middle or at 0: SIZE (the three clocks), DRIFT (more push on the slow clock, and a little on the others), LOWS (the coupling
// capacitor of the loop) and a wait before the module.
#pragma once
#include "TailReverb.h"

namespace decade
{
class BrickReverb
{
public:
    struct Params { double mix = 0.5, volume = 0.5, damp = 0.5, decay = 0.4, dry = 1.0, size = 0.5, drift = 0.3, lows = 0.5, wait = 0.0; bool endless = false, on = true, fall = false; };      // 0..1; wait in seconds
    static constexpr double kSeconds[3] { 0.0311, 0.0373, 0.0437 };

    // a second unit: its parts are not quite the same
    void twin() { static constexpr double o[3] { 1.043, 0.968, 1.027 }; for (int i = 0; i < 3; ++i) off[i] = o[i]; seed = 40503u; turnAt = 0.31; }
    void prepare (double rate)
    {
        fs = rate; for (int i = 0; i < 3; ++i) { chip[i].prepare (fs, seed * (2u * (unsigned) i + 1u) + 77u); chip[i].quiet (0.0018); }      // the maker's figure is 77 dB under a volt
        early.assign ((size_t) (0.21 * fs) + 8, 0.0f); soft = 1.0 - std::exp (-kEvery / (0.02 * fs)); slide = 1.0 - std::exp (-kEvery / (0.15 * fs));
        sink = 1.0 - std::exp (-kEvery / (1.1 * fs)); gate = 1.0 - std::exp (-1.0 / (0.004 * fs)); fade = std::exp (-1.0 / (0.06 * fs));
        inner = pole (5200.0); edge = pole (6800.0); block = pole (9.0); reset();
    }
    void reset()
    {
        p = want; for (auto& c : chip) c.reset(); for (int i = 0; i < 3; ++i) heard[i] = inside[i] = 0.0;
        std::fill (early.begin(), early.end(), 0.0f); head = tick = 0; turn = turnAt; turn2 = 0.6; waited = want.wait * fs; open = want.on ? 1.0 : 0.0; fallen = want.fall ? 1.0 : 0.0; slow = fallen;
        s1 = s2 = damped = thin = loop = level = under = 0.0; tune (true);
    }
    void set (const Params& n) { want = n; }

    // volts in, volts out
    double process (double x)
    {
        if (++tick >= kEvery) { tick = 0; tune (false); }
        early[(size_t) head] = (float) x; const int size = (int) early.size(); double r = (double) head - waited; if (r < 0) r += size;
        const int a = (int) r; const double f = r - a, late = early[(size_t) a] + f * (early[(size_t) ((a + 1) % size)] - early[(size_t) a]), go = waited < 1.0 ? x : late; if (++head == size) head = 0;
        open += gate * ((want.on ? 1.0 : 0.0) - open);

        const double to = kPush * open * go + loop, sum = (2.0 / 3.0) * (inside[0] + inside[1] + inside[2]);      // the matrix: 1 - 2/3 of all three
        static constexpr double into[3] { 0.62, -0.55, 0.56 };
        for (int i = 0; i < 3; ++i) { heard[i] = chip[i].process (into[i] * to + turnGain[i] * (inside[i] - sum)); inside[i] += inner * (heard[i] - inside[i]); }
        const double m = 0.80 * heard[0] - 0.66 * heard[1] + 0.72 * heard[2];
        s1 += edge * (m - s1); s2 += edge * (s1 - s2); damped += dampPole * (s2 - damped);
        const double amp = kRound * std::tanh (kMake * damped / kRound);
        thin += lowPole * (amp - thin); under += block * (amp - under); loop = back * (amp - thin);
        const double wet = amp - under; level = std::max (std::abs (wet), level * fade);
        return x * dryGain * p.dry + wet * wetGain;
    }
    double tail() const { return level; }                 // volts: for the picture
    double depth() const { return slow; }                 // 0..1: how far it has fallen
    double seconds (int i) const { return time[i]; }

private:
    static constexpr int kEvery = 32; static constexpr double kPush = 1.6, kMake = 1.35, kRound = 0.55;
    double pole (double hz) const { return 1.0 - std::exp (-6.283185307 * hz / fs); }
    void tune (bool jump)
    {
        const double c = jump ? 1.0 : soft, d = jump ? 1.0 : slide; auto go = [] (double& v, double to, double k) { v += k * (to - v); };
        go (p.mix, want.mix, c); go (p.volume, want.volume, c); go (p.damp, want.damp, c); go (p.decay, want.decay, c); go (p.dry, want.dry, c); go (p.drift, want.drift, c); go (p.lows, want.lows, c);
        go (p.size, want.size, d); go (waited, want.wait * fs, d); go (most, want.endless ? kEndless : kDeep, c); go (alive, want.on ? 1.0 : 0.0, c);
        go (fallen, want.fall ? 1.0 : 0.0, d); go (slow, want.fall ? 1.0 : 0.0, jump ? 1.0 : sink);
        turn += kEvery * 0.43 / fs; if (turn >= 1.0) turn -= 1.0; turn2 += kEvery * 0.27 / fs; if (turn2 >= 1.0) turn2 -= 1.0;
        const double big = std::pow (1.8, 2.0 * p.size - 1.0) * std::pow (2.0, slow), w = std::sin (6.283185307 * turn), v = std::sin (6.283185307 * turn2);
        const double sway[3] { 0.010 * p.drift * p.drift * v, -0.008 * p.drift * p.drift * w, (0.0012 + 0.014 * p.drift) * w };
        for (int i = 0; i < 3; ++i)
        {
            time[i] = off[i] * big * kSeconds[i] * (1.0 + sway[i]); chip[i].clock (time[i]);
            turnGain[i] = std::pow (10.0, -3.0 * kSeconds[i] / kDecay) * 1.005;                // the resistors do not know about SIZE: a slower clock rings longer
        }
        dampPole = pole (650.0 * std::pow (14.0, p.damp)); lowPole = pole (420.0 * std::pow (0.12, p.lows));
        back = (1.0 - fallen) * most * p.decay + fallen * kOver;
        const double dryMix = std::min (1.0, 2.0 - 2.0 * p.mix), wetMix = std::min (1.0, 2.0 * p.mix), loud = 4.0 * p.volume * p.volume;
        dryGain = alive * dryMix * loud + (1.0 - alive); wetGain = wetMix * loud * kWet * (1.0 - 0.45 * fallen);      // falling is loud: it sings all the way
    }
    static constexpr double kDecay = 3.0, kDeep = 0.062, kEndless = 0.115, kOver = 0.17, kWet = 0.95;
    EchoChip chip[3]; Params p, want; std::vector<float> early; int head = 0, tick = 0; std::uint32_t seed = 2463534242u;
    double off[3] { 1, 1, 1 }, time[3] {}, turnGain[3] {}, heard[3] {}, inside[3] {};
    double fs = 96000, soft = 1, slide = 1, sink = 1, gate = 1, fade = 0, inner = 1, edge = 1, block = 0, dampPole = 1, lowPole = 0, back = 0, most = kDeep, alive = 1, open = 1, fallen = 0, slow = 0, waited = 0;
    double turn = 0, turn2 = 0, turnAt = 0, s1 = 0, s2 = 0, damped = 0, thin = 0, under = 0, loop = 0, level = 0, dryGain = 1, wetGain = 1;
};
} // namespace decade
