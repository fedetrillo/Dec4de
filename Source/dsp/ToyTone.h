// ToyTone.h - the one bit voice and the three drum sounds of the 1981 pocket keyboard with a calculator in it.
//
// Every sound is a pattern of ones and zeroes (16 to the cycle) times an envelope of 15 levels, which a diode, a capacitor and a transistor
// round off on their way out. The patterns, the times of the envelope, the parts of that circuit and the rhythms were measured by PolyValens
// for his VL1 emulator (2006; later kept by Jean Pierre Cimalando, github.com/linuxmao-org/vl1-emulator), given away as CC0-1.0 or MIT.
// What makes the sound is written anew here: exact edges without aliasing, and voices that can be several.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace decade
{
namespace toy
{
// One cycle of ones and zeroes. at() is its second integral, periodic: from three of its points comes the wave as heard through a triangle
// two samples wide, which is what keeps the edges clean, however many of them fall in one sample.
struct Bits
{
    static constexpr int kMost = 16;
    int n = 16; std::uint32_t bits = 0; double mean = 0.0; std::array<double, kMost> a {}, b {};
    Bits() { set (16, 0xff); }
    Bits (int cells, std::uint32_t pattern) { set (cells, pattern); }
    bool one (int k) const { return (bits >> k & 1u) != 0; }
    void set (int cells, std::uint32_t pattern)
    {
        n = cells; bits = pattern; int ones = 0; for (int k = 0; k < n; ++k) ones += one (k); mean = (double) ones / n;
        const double h = 1.0 / n; double f = 0.0, sum = 0.0;                                  // the first integral at the start of each cell, and its mean
        for (int k = 0; k < n; ++k) { const double c = (one (k) ? 1.0 : 0.0) - mean; b[(size_t) k] = f; sum += h * (f + 0.5 * c * h); f += c * h; }
        double g = 0.0;
        for (int k = 0; k < n; ++k) { const double c = (one (k) ? 1.0 : 0.0) - mean; b[(size_t) k] -= sum; a[(size_t) k] = g; g += h * (b[(size_t) k] + 0.5 * c * h); }
    }
    int cell (double p) const { return std::min (n - 1, (int) (p * n)); }
    double at (double p) const { const int k = cell (p); const double t = p - (double) k / n; return a[(size_t) k] + t * (b[(size_t) k] + t * 0.5 * ((one (k) ? 1.0 : 0.0) - mean)); }
};
struct Reader       // one that runs through it
{
    double p = 0.0, d = 0.01, before = 0.0;       // phase, last step and the phase before it
    void start (double at = 0.0) { p = at; before = at - d; before -= std::floor (before); }
    // step: cycles per sample, below 1/2. Gives the wave around zero
    double next (const Bits& w, double step)
    {
        step = std::clamp (step, 1.0e-6, 0.49); double q = p + step; q -= std::floor (q);
        const double y = 2.0 * ((w.at (q) - w.at (p)) / step - (w.at (p) - w.at (before)) / d) / (step + d);
        before = p; p = q; d = step; return y;
    }
};

enum Wave { piano, fantasy, violin, flute, guitar1, guitar2, horn, electro1, electro2, electro3, own, kWaves };
struct Shape { int cells; std::uint32_t bits; double pitch; bool jumps; };      // jumps: an octave down and back with the tempo
inline const Shape& shape (int wave)
{
    static constexpr Shape s[] {
        { 16, 0x07ff, 1.0, false }, { 2, 1, 2.0, false }, { 16, 0x56ef, 1.0, false }, { 2, 1, 1.0, false }, { 16, 0x0081, 0.5, false }, { 16, 0x033d, 0.5, false }, { 7, 1, 0.5, false },
        { 16, 0x07ff, 1.0, true }, { 2, 1, 2.0, true }, { 16, 0x56ef, 1.0, true }, { 16, 0x00ff, 1.0, false } };
    return s[std::clamp (wave, 0, (int) kWaves - 1)];
}

struct Tone        // the eight digits, and what was not in it
{
    int wave = piano, attack = 0, decay = 4, level = 5, time = 3, release = 2, vibrato = 0, tremolo = 0; std::uint32_t own = 0xff;
    bool smooth = false; double twin = 0.0, twinRatio = 1.0, glideMs = 0.0;
};

// 15 levels up and down. The times count in units of 12 ms
class Steps
{
public:
    static constexpr double kUnit = 0.012;
    void prepare (double r) { rate = r; phase = idle; level = 0; }
    void on (const Tone& t)
    {
        static constexpr int from[] { 15, 11, 7, 5, 4, 4, 3, 3, 3, 3 }, units[] { 0, 1, 4, 7, 10, 13, 16, 19, 22, 25 };
        const int a = digit (t.attack); level = from[a]; letGo = false; phase = attack; go (a == 0 ? 0.018 : units[a] * kUnit / (15 - level));
    }
    void off (const Tone& t) { if (phase == attack) letGo = true; else if (phase != idle && phase != release) toRelease (t); }      // an attack always ends
    void stop() { phase = idle; level = 0; }
    bool sounding() const { return phase != idle; } bool held() const { return phase != idle && phase != release && ! letGo; }
    double next (const Tone& t)
    {
        if (phase == idle) return 0.0;
        if ((left -= 1.0) <= 0.0) tick (t);
        if (! t.smooth || phase == idle || length <= 0.0) return level / 15.0;
        const double part = std::clamp (1.0 - left / length, 0.0, 1.0); return std::max (0.0, level + (phase == attack ? (level < 15 ? part : 0.0) : -part)) / 15.0;
    }
private:
    enum Phase { idle, attack, decay, sustain, release };
    static int digit (int v) { return std::clamp (v, 0, 9); }
    static constexpr double kEver = 1.0e18;
    void go (double seconds) { length = seconds * rate; left += length; if (left < 0.0 || left > length) left = length; }
    void toRelease (const Tone& t)
    {
        static constexpr int units[] { 0, 26, 48, 73, 96, 116, 142, 167, 193, 217 }; const int r = digit (t.release); phase = release; if (r == 0) { stop(); return; } left = 0.0; go (units[r] * kUnit / 14.0);
    }
    static int resting (const Tone& t) { static constexpr int l[] { 1, 2, 4, 6, 8, 10, 12, 13, 14, 15 }; return l[digit (t.level)]; }
    void toSustain (const Tone& t)
    {
        static constexpr int units[] { 0, 79, 154, 231, 312, 389, 467, 543, 615, -1 }; const int s = digit (t.time); phase = sustain; level = std::min (level, resting (t));
        if (s == 0) { stop(); return; } left = 0.0; if (units[s] < 0) { length = 0.0; left = kEver; } else go (units[s] * kUnit / 15.0);
    }
    void tick (const Tone& t)
    {
        static constexpr int units[] { 0, 9, 18, 27, 39, 48, 58, 67, 78, 87 };
        switch (phase)
        {
            case attack:
                if (level < 15) { ++level; if (level < 15) { go (length / rate); return; } }
                if (letGo) toRelease (t); else if (digit (t.decay) == 0) toSustain (t); else { phase = decay; left = 0.0; go (units[digit (t.decay)] * kUnit / 15.0); }
                return;
            case decay: --level; if (level <= resting (t)) toSustain (t); else go (units[digit (t.decay)] * kUnit / 15.0); return;
            case sustain: if (digit (t.time) == 9) { left = kEver; length = 0.0; return; } [[fallthrough]];
            case release: if (--level <= 0) stop(); else go (length > 0.0 ? length / rate : 0.012); return;
            case idle: return;
        }
    }
    double rate = 96000.0, left = 0.0, length = 0.0; int level = 0; Phase phase = idle; bool letGo = false;
};

class Voice
{
public:
    void prepare (double r)
    {
        rate = r; steps.prepare (r); cap = 0.0; gate = 0.0; pitch = target = 60.0; charge = 1.0 / (600.0 * 3.3e-6 * r); discharge = 1.0 / (33000.0 * 3.3e-6 * r); gateStep = 1.0 / (0.0006 * r); lastWave = -1;
    }
    // from: the note before it, for GLIDE to start there
    void on (double note, double gain, const Tone& t, bool slides, double from = -1.0)
    {
        const bool was = steps.sounding(); target = note; slideNow = slides && was;
        if (! was) pitch = t.glideMs > 0.0 && from >= 0.0 ? from : note; else if (! slides && t.glideMs <= 0.0) pitch = note;
        loud = gain; if (slideNow && steps.held()) return;          // the same note goes on to another place
        if (! was && gate <= 0.0) { one.start(); two.start (0.37); }
        steps.on (t); turn = shake = 0.0;
    }
    void off (const Tone& t) { steps.off (t); }
    void cut() { steps.stop(); }
    bool sounding() const { return steps.sounding() || gate > 0.0; } bool held() const { return steps.held(); } double note() const { return target; }
    double level() const { return gate * cap / 4.4; }
    // hz: of the note 69; jump: whether the ELECTRO sounds are in their lower half
    double next (const Tone& t, double hz, bool jump)
    {
        const double e = steps.next (t); const bool open = steps.sounding(); gate = open ? std::min (1.0, gate + gateStep) : std::max (0.0, gate - gateStep); if (gate <= 0.0) return 0.0;
        if (t.wave != lastWave || (t.wave == own && t.own != lastOwn)) { lastWave = t.wave; lastOwn = t.own; const auto& s = shape (t.wave); wave.set (s.cells, t.wave == own ? t.own : s.bits); scale = s.pitch; jumps = s.jumps; }
        if (pitch != target) { const double ms = slideNow ? std::max (60.0, t.glideMs) : t.glideMs; if (ms <= 0.0) pitch = target; else { pitch += (target - pitch) * std::min (1.0, 3000.0 / (ms * rate)); if (std::abs (pitch - target) < 0.001) pitch = target; } }
        if (pitch != tuned) { tuned = pitch; ratio = std::exp2 ((pitch - 69.0) / 12.0); }
        double f = ratio * hz * scale; if (jumps && jump) f *= 0.5;
        if (t.vibrato > 0) { f *= 1.0 + 0.0075 * t.vibrato * std::sin (turn); turn += 6.283185307179586 * 15.0 / t.vibrato / rate; if (turn > 6.283185307179586) turn -= 6.283185307179586; }      // the higher, the deeper and slower
        double in = e; if (t.tremolo > 0) { in *= 0.5 + 0.5 * std::cos (shake); shake += 6.283185307179586 * 35.0 / t.tremolo / rate; if (shake > 6.283185307179586) shake -= 6.283185307179586; }
        // the capacitor fills through the diode while the wave is up, and empties by itself
        const double v = 5.0 * in - 0.6; if (v > cap && wave.one (wave.cell (one.p))) cap += std::min (1.0, charge) * (v - cap); else cap -= discharge * cap;
        const double amount = std::max (0.0, 0.131033183 * cap * cap + 0.246632173 * cap - 0.219399434) * (1.0 / 3.40256);
        double y = one.next (wave, f / rate) + wave.mean; if (t.twin > 0.0) y += t.twin * (two.next (wave, f * t.twinRatio / rate) + wave.mean);
        return y * amount * gate * loud;
    }
private:
    double rate = 96000.0, pitch = 60.0, target = 60.0, tuned = -1.0, ratio = 1.0, scale = 1.0, loud = 1.0, cap = 0.0, gate = 0.0, charge = 0.0, discharge = 0.0, gateStep = 0.0, turn = 0.0, shake = 0.0;
    bool jumps = false, slideNow = false; int lastWave = -1; std::uint32_t lastOwn = 0; Bits wave; Reader one, two; Steps steps;
};

// ---- the drums: a beep, the same one an octave up, and a hiss
enum Drum { po, pi, sha, dum, ka, tss, clap, bell, kDrums };      // the three of 1981, and five of ours that it could have had: one bit, a falling staircase of fifteen levels, nothing else
struct Kit { double tune = 1.0, length = 1.0, drop = 0.0; };      // drop: octaves it falls while it sounds
class Drummer
{
public:
    void prepare (double r) { rate = r; which = -1; last = 0.0; }
    void hit (int drum, double gain) { which = drum; at = 0.0; loud = gain; beep.start(); second.start(); } void stop() { which = -1; }
    bool sounding() const { return which >= 0 || std::abs (last) > 1.0e-6; }
    double next (const Kit& k)
    {
        double y = 0.0;
        if (which >= 0)
        {
            const double t = at / k.length; at += 1.0 / rate;       // seconds of the original
            if (which == sha)
            {
                const int step = t < 0.04 ? (int) (t / 0.005) : 8 + (int) ((t - 0.04) / 0.02);
                if (step >= 14) which = -1; else y = (15 - step) / 15.0 * hiss (50000.0 * k.tune * (k.drop > 0.0 ? std::exp2 (-k.drop * std::min (1.0, t * 8.0)) : 1.0) / rate);
            }
            else if (which > sha)
            {
                static constexpr double stair[] { 0.014, 0.009, 0.024, 0.0085, 0.019 }; const int step = (int) (t / stair[which - dum]), up = 15 - step; const double bent = k.tune * (k.drop > 0.0 ? std::exp2 (-k.drop * std::min (1.0, (double) step / 8.0)) : 1.0), hiss0 = 1.0 / rate;
                auto tone = [&] (Reader& r, double hz) { return 0.5 + r.next (square, std::min (0.45, hz * bent / rate)); };
                if (step >= 15) which = -1;
                else if (which == dum) y = up / 15.0 * 1.25 * tone (beep, 52.0 * std::exp2 (2.4 * std::exp2 (-0.9 * step)));      // it falls a stair at a time
                else if (which == ka) y = up / 15.0 * (0.6 * hiss (17000.0 * bent * hiss0) + (step < 7 ? 0.5 * tone (beep, step < 2 ? 392.0 : 196.0) : 0.0));
                else if (which == tss) y = up / 15.0 * 0.85 * hiss (62000.0 * bent * hiss0, true);
                else if (which == clap) { const int burst = (int) (t / 0.011); y = (burst < 3 ? 1.0 - (t - 0.011 * burst) / 0.011 : up / 15.0) * hiss (12500.0 * bent * hiss0); }
                else { const double a = tone (beep, 554.0), b = tone (second, 831.0); y = up / 15.0 * (step < 2 ? 1.0 : 0.7) * (a + b - 2.0 * a * b); }      // two beeps through one gate: either, not both
            }
            else
            {
                const double hz = which == po ? 780.0 : 1560.0; const int step = (int) (t * hz / 2.0);       // a level less every two cycles, 30 of them
                if (step >= 15) which = -1; else y = (15 - step) / 15.0 * (0.5 + beep.next (square, std::min (0.45, hz * k.tune * (k.drop > 0.0 ? std::exp2 (-k.drop * std::min (1.0, t * hz / 30.0 * 1.6)) : 1.0) / rate)));
            }
        }
        last += (y * loud - last) * std::min (1.0, 60000.0 / rate); return last;
    }
private:
    double hiss (double clocks, bool metal = false)       // a shift register of 16 bits, heard as the mean of what comes out during a sample
    {
        double left = clocks, sum = 0.0;
        while (left > 0.0) { const double take = std::min (left, toNext); if (reg & (metal ? 0x200u : 0x8000u)) sum += take; left -= take; toNext -= take; if (toNext <= 1.0e-12) { toNext = 1.0; const unsigned b = metal ? ~((reg >> 9) ^ (reg >> 6)) & 1u : ~((reg >> 15) ^ (reg >> 14) ^ (reg >> 12) ^ (reg >> 3)) & 1u; reg = ((reg << 1) | b) & (metal ? 0x3ffu : 0xffffu); } }
        return sum / clocks;
    }
    double rate = 96000.0, at = 0.0, loud = 1.0, last = 0.0, toNext = 1.0; int which = -1; unsigned reg = 0; Bits square { 2, 1 }; Reader beep, second;
};

// the ten rhythms: what sounds and when, in eighths of a beat
struct Beat { int drum, at; };
struct Rhythm { const char* name; int length; std::array<Beat, 18> beats; int count; };
inline const std::array<Rhythm, 10>& rhythms()
{
    struct R { const char* name; const char* text; };       // o Po, i Pi, x Sha; a digit is how many eighths of a beat each lasts from there on
    static const std::array<Rhythm, 10> all = []
    {
        static constexpr R r[10] { { "MARCH", "8ox" }, { "WALTZ", "8oxx" }, { "4 BEAT", "8oxxx" }, { "SWING", "8i6x2i" }, { "ROCK 1", "4oixxoixi" }, { "ROCK 2", "4oix2io4ooxi" },
            { "BOSSANOVA", "4ixxioxixoxiooixo" }, { "SAMBA", "4ixixooxixixiooox" }, { "RHUMBA", "4i2xx4xixxixx2xx4ixixoo" }, { "BEGUINE", "4o2xx4xxixox" } };
        std::array<Rhythm, 10> out {};
        for (size_t i = 0; i < 10; ++i)
        {
            auto& q = out[i]; q.name = r[i].name; int len = 8;
            for (const char* c = r[i].text; *c != 0; ++c) { if (*c >= '0' && *c <= '9') { len = *c - '0'; continue; } if (q.count < 18) q.beats[(size_t) q.count++] = { *c == 'o' ? po : *c == 'i' ? pi : sha, q.length }; q.length += len; }
        }
        return out;
    }();
    return all;
}
} // namespace toy
} // namespace decade
