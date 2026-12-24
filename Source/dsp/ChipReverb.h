// ChipReverb.h - a stereo reverb on one chip of the 2000s, after the FV-1's data sheet (Spin Semiconductor, 2017).
//
// From the data sheet: stereo in and out; a watch crystal, 32768 Hz, so that nothing above 15 kHz gets through (up to 48 kHz with another
// clock, and then everything is shorter and brighter); 32768 words of delay memory, one second; three knobs whose meaning each program
// chooses; a lamp that lights for 30 ms when a converter is within a few tenths of a dB of full scale; and what the programs in its ROM do.
// Not in the data sheet: how those programs are made. These are ours, written within the chip's limits. Two of its eight are no reverbs
// (a test, and a pitch shifter): SHIMMER and REVERSE take their places, as an outside memory would. That a word of the delay memory keeps
// ten bits and an exponent is from memory too, not from the sheet.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace decade
{
class ChipReverb
{
public:
    enum Program { hall, plate, chorus, flange, tremolo, pitchEcho, shimmer, reverse, kPrograms };
    struct Params { int program = hall; double a = 0.5, b = 0.5, c = 0.5, clock = 0.5, swirl = 0.5, wait = 0.0; bool on = true, hold = false; };      // knobs 0..1; wait in seconds
    static constexpr double kCrystal = 32768.0;
    static double clockAt (double knob) { return kCrystal * (knob < 0.5 ? std::pow (2.0, 2.0 * knob - 1.0) : std::pow (48000.0 / kCrystal, 2.0 * knob - 1.0)); }      // 16384 .. 32768 .. 48000 Hz
    // what the knobs of a program say, in seconds, hertz and semitones
    static double hallSeconds (double k) { return 1.83 * std::pow (10.0, k); }
    static double plateSeconds (double k) { return 0.35 * std::pow (16.0, k); }
    static double rateAt (double k) { return 0.1 * std::pow (80.0, k); }
    static int semitones (double k) { return (int) std::lround (24.0 * k) - 12; }
    static double echoSeconds (double k) { return 0.06 + 0.74 * k; }
    static double reverseSeconds (double k) { return 0.10 + 0.30 * k; }

    void prepare (double rate)
    {
        fs = rate; early.assign ((size_t) (0.21 * fs) + 8, {}); soft = 1.0 - std::exp (-kEvery / (0.02 * fs)); slide = 1.0 - std::exp (-kEvery / (0.1 * fs));
        for (int i = 0; i <= kSpan * kTight; ++i) { const double x = (double) i / kTight, w = x / kSpan; window[(size_t) i] = (float) (w >= 1.0 ? 0.0 : bessel (8.0 * std::sqrt (1.0 - w * w)) / bessel (8.0)); }
        reset();
    }
    void reset()
    {
        p = want; now = want.program; mute = fade = 1.0; std::fill (early.begin(), early.end(), Pair {}); head = 0; waited = want.wait * fs; tick = kEvery; in.fill ({}); out.fill ({}); inAt = outAt = 0; phase = 0.0; clip = 0.0; loud = 0.0; clear(); tune (true);
    }
    void set (const Params& n) { want = n; }

    // full scale in, what the converters give out. The straight sound is not here
    void process (double& l, double& r)
    {
        if (++tick >= kEvery) { tick = 0; tune (false); }
        early[(size_t) head] = { (float) l, (float) r }; double at = (double) head - waited; if (at < 0) at += (double) early.size();
        const size_t a = (size_t) at, b = (a + 1) % early.size(); const float f = (float) (at - (double) a);
        Pair x { early[a].l + f * (early[b].l - early[a].l), early[a].r + f * (early[b].r - early[a].r) }; if (waited < 1.0) x = { (float) l, (float) r };
        if (++head == (int) early.size()) head = 0;
        inAt = (inAt + 1) & (kLine - 1); in[(size_t) inAt] = x;
        const double step = hz / fs; phase += step;
        while (phase >= 1.0) { phase -= 1.0; const Pair y = run (fetch (in, inAt, phase / step, pull, std::min (1.0, hz / fs))); outAt = (outAt + 1) & (kLine - 1); out[(size_t) outAt] = y; }
        const Pair y = fetch (out, outAt, phase, push, 1.0); l = y.l; r = y.r;
        loud = std::max (0.5 * (std::abs (l) + std::abs (r)), loud * fall); clip = std::max (0.0, clip - 1.0 / fs);
    }
    bool clipping() const { return clip > 0.0; }
    double tail() const { return loud; }

private:
    struct Pair { float l = 0, r = 0; };
    static constexpr int kWords = 32768, kEvery = 32, kLine = 512, kSpan = 16, kTight = 256;
    static constexpr double kTwoPi = 6.283185307179586;
    static double bessel (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= 0.25 * x * x / (k * k); s += t; } return s; }

    // a converter: a band-limited look between the samples. `back`: how many of them ago; `edge`: the band, of half their rate; `slow` (up to 1): the look is as much wider when the other side is the slower
    Pair fetch (const std::array<Pair, kLine>& from, int newest, double back, double edge, double slow) const
    {
        const double reach = kSpan / slow, centre = back + reach; const int first = (int) std::ceil (centre - reach), last = std::min (kLine - 2, (int) std::floor (centre + reach));
        double l = 0, r = 0; const double w = kTwoPi * 0.5 * edge; double s = std::sin (w * (first - centre)), c = std::cos (w * (first - centre)); const double ds = std::sin (w), dc = std::cos (w);
        for (int i = first; i <= last; ++i)
        {
            const double d = i - centre, q = std::abs (d) * slow * kTight; const int k = std::min ((int) q, kSpan * kTight - 1); const double win = window[(size_t) k] + (q - k) * (window[(size_t) k + 1] - window[(size_t) k]);
            const double h = win * (std::abs (d) < 1.0e-6 ? edge : s / (kTwoPi * 0.5 * d)); const auto& v = from[(size_t) ((newest - i) & (kLine - 1))]; l += h * v.l; r += h * v.r;
            const double n = s * dc + c * ds; c = c * dc - s * ds; s = n;
        }
        return { (float) l, (float) r };
    }

    // ---- the chip: its memory slides by one word every sample
    float word (int at) const { return ram[(size_t) ((base + at) & (kWords - 1))]; }
    void put (int at, float v)
    {
        v = std::clamp (v, -1.0f, 1.0f); if (std::abs (v) < 1.0e-6f) v = 0.0f;       // 24 bits in the sum, ten and an exponent in the memory
        std::uint32_t u; std::memcpy (&u, &v, 4); u = (u + 0x2000u) & 0xffffc000u; std::memcpy (&v, &u, 4); ram[(size_t) ((base + at) & (kWords - 1))] = v;
    }
    float between (int at, double back) const { const int i = (int) back; const float f = (float) (back - i), v = word (at + i); return v + f * (word (at + i + 1) - v); }
    float allpass (float x, int at, int length, float g) { const float d = word (at + length), s = x + g * d; put (at, s); return d - g * s; }
    float allpass (float x, int at, double length, float g) { const float d = between (at, length), s = x + g * d; put (at, s); return d - g * s; }
    void clear() { ram.assign ((size_t) kWords, 0.0f); base = 0; low.fill (0.0f); high.fill (0.0f); ring.fill (0.0f); ramp = 0.0; }
    // a turn of the ring: treble and bass that get lost on the way
    float worn (float x, int k) { auto& a = high[(size_t) k]; a += treble * (x - a); x += dull * (a - x); auto& b = low[(size_t) k]; b += bass * (x - b); return x - thin * b; }

    Pair run (Pair x)
    {
        for (float v : { x.l, x.r }) if (std::abs (v) > 0.97f) clip = 0.03;
        fade += 0.006 * (std::max (0.0, mute) - fade); const float open = gate * (float) fade; x.l = std::clamp (x.l, -1.0f, 1.0f) * open; x.r = std::clamp (x.r, -1.0f, 1.0f) * open;      // it goes quiet while the program changes
        base = (base - 1) & (kWords - 1); turn[0] += speed[0]; turn[1] += speed[1]; for (auto& t : turn) if (t >= 1.0) t -= 1.0;
        Pair y; switch (now) { case hall: y = ringOfFour (x, false); break; case plate: y = plateOf (x); break; case shimmer: y = ringOfFour (x, true); break; case pitchEcho: y = echoes (x); break; case reverse: y = backwards (x); break; default: y = swinging (x); break; }
        const float g = (float) fade * level[(size_t) now]; y.l *= g; y.r *= g; for (float v : { y.l, y.r }) if (std::abs (v) > 0.97f) clip = 0.03;
        return { std::clamp (y.l, -1.0f, 1.0f), std::clamp (y.r, -1.0f, 1.0f) };
    }

    // REVERB 1 and SHIMMER: four stages in a ring, each two all-passes and a delay; first echoes from the way in
    Pair ringOfFour (Pair x, bool shining)
    {
        static constexpr int inL[4] { 139, 211, 347, 521 }, inR[4] { 163, 241, 311, 487 }, one[4] { 1103, 1409, 1511, 1187 }, two[4] { 1621, 1297, 2003, 1483 }, line[4] { 3011, 3301, 3607, 2687 };
        int at = 0; float l = 0.5f * x.l, r = 0.5f * x.r;
        for (int i = 0; i < 4; ++i) { l = allpass (l, at, inL[i], 0.6f); at += inL[i] + 1; r = allpass (r, at, inR[i], 0.6f); at += inR[i] + 1; }
        int lines[4]; float z = ring[0]; const double swing = 14.0 * p.swirl; const float s0 = (float) std::sin (kTwoPi * turn[0]), s1 = (float) std::sin (kTwoPi * turn[1]);
        for (int i = 0; i < 4; ++i)
        {
            float v = worn (z, i) * back + (i == 0 ? l : i == 2 ? r : i == 1 ? 0.5f * r : 0.5f * l);
            const double moved = i == 0 ? s0 : i == 2 ? s1 : i == 1 ? -s1 : -s0;
            v = allpass (v, at, one[i] - 20.0 + swing * moved, 0.6f); at += one[i] + 1; v = allpass (v, at, two[i], 0.5f); at += two[i] + 1;
            lines[i] = at; z = word (at + line[i]); put (at, v); at += line[i] + 1;
            if (shining && i == 1) { const float up = octave (at, 0.5f * (z + word (lines[0] + 1500))); z += shine * (0.8f * up - 0.4f * z); at += 2002; }
        }
        ring[0] = z;
        float yl = 0, yr = 0;
        if (! shining) { constexpr int n = 2850; put (at, l); put (at + n + 1, r); for (auto [t, g] : { std::pair { 641, 0.30f }, { 1297, 0.40f }, { 1933, 0.45f }, { 2711, 0.45f } }) { yl += g * word (at + t); yr += g * word (at + n + 1 + t + 61); } }
        yl += 0.9f * word (lines[0] + 1217) + 0.8f * word (lines[1] + 2399) + 0.7f * word (lines[2] + 683) + 0.6f * word (lines[3] + 1879);
        yr += 0.9f * word (lines[2] + 1361) + 0.8f * word (lines[3] + 2113) + 0.7f * word (lines[0] + 887) + 0.6f * word (lines[1] + 1601);
        return { yl, yr };
    }
    // an octave up: two readers at twice the speed that take turns
    float octave (int at, float x)
    {
        constexpr double n = 2000.0; put (at, x); ramp += 1.0 / n; if (ramp >= 1.0) ramp -= 1.0; float y = 0;
        for (int k = 0; k < 2; ++k) { const double t = std::fmod (ramp + 0.5 * k, 1.0), w = std::sin (0.5 * kTwoPi * t); y += (float) (w * w) * between (at, (1.0 - t) * n); }
        return y;
    }
    // REVERB 2: a small ring, dense from the start, in which every all-pass moves
    Pair plateOf (Pair x)
    {
        static constexpr int inL[4] { 101, 173, 263, 389 }, inR[4] { 113, 191, 239, 419 }, one[4] { 677, 941, 811, 1069 }, line[4] { 1201, 1493, 1361, 1723 };
        int at = 0; float l = 0.5f * x.l, r = 0.5f * x.r;
        for (int i = 0; i < 4; ++i) { l = allpass (l, at, inL[i], 0.65f); at += inL[i] + 1; r = allpass (r, at, inR[i], 0.65f); at += inR[i] + 1; }
        int lines[4]; float z = ring[0]; const double swing = 11.0 * p.swirl; const double s[4] { std::sin (kTwoPi * turn[0]), std::cos (kTwoPi * turn[1]), -std::cos (kTwoPi * turn[0]), std::sin (kTwoPi * turn[1]) };
        for (int i = 0; i < 4; ++i)
        {
            float v = worn (z, i) * back + (i % 2 == 0 ? l : r); v = allpass (v, at, one[i] - 14.0 + swing * s[i], 0.6f); at += one[i] + 1;
            lines[i] = at; z = word (at + line[i]); put (at, v); at += line[i] + 1;
        }
        ring[0] = z;
        return { 0.6f * l + word (lines[0] + 211) + 0.8f * word (lines[1] + 997) + 0.7f * word (lines[2] + 541) + 0.6f * word (lines[3] + 1301),
                 0.6f * r + word (lines[1] + 263) + 0.8f * word (lines[2] + 1103) + 0.7f * word (lines[3] + 607) + 0.6f * word (lines[0] + 853) };
    }
    // CHORUS, FLANGE and TREMOLO, each with a small reverb: A its mix, B the rate, C how much of the effect
    Pair swinging (Pair x)
    {
        static constexpr int inA[4] { 151, 229, 337, 503 }, one[2] { 1399, 1213 }, two[2] { 1777, 1571 }, line[2] { 4421, 3989 };
        int at = 0; const double t = turn[0]; const float sl = (float) std::sin (kTwoPi * t), sr = (float) std::cos (kTwoPi * t), much = (float) p.c; Pair y;
        if (now == tremolo) { const float gl = 1.0f - much * (0.5f + 0.5f * sl), gr = 1.0f - much * (0.5f + 0.5f * sr); y = { x.l * gl * 0.7f, x.r * gr * 0.7f }; }
        else
        {
            constexpr int n = 1300; const bool jet = now == flange; const double mid = jet ? 75.0 : 420.0, reach = jet ? 68.0 : 90.0;
            const float dl = between (at, mid + reach * sl), dr = between (at + n + 1, mid + reach * sr); put (at, x.l + (jet ? 0.6f * much * dl : 0.0f)); put (at + n + 1, x.r + (jet ? 0.6f * much * dr : 0.0f));
            y = { 0.7f * (x.l + much * dl), 0.7f * (x.r + much * dr) }; if (! jet) { y.l += 0.25f * much * between (at, 610.0 - 70.0 * sr); y.r += 0.25f * much * between (at + n + 1, 610.0 - 70.0 * sl); }
        }
        at = 2602; float v = 0.35f * (y.l + y.r); for (int n : inA) { v = allpass (v, at, n, 0.6f); at += n + 1; }
        int lines[2]; float z = ring[0]; const double swing = 12.0 * p.swirl;
        for (int i = 0; i < 2; ++i)
        {
            float u = worn (z, i) * back + v; u = allpass (u, at, one[i] - 20.0 + swing * std::sin (kTwoPi * (turn[1] + 0.25 * i)), 0.6f); at += one[i] + 1; u = allpass (u, at, two[i], 0.55f); at += two[i] + 1;
            lines[i] = at; z = word (at + line[i]); put (at, u); at += line[i] + 1;
        }
        ring[0] = z; const float m = 1.5f * (float) p.a;
        return { y.l + m * (word (lines[0] + 311) + 0.8f * word (lines[1] + 1709) + 0.6f * word (lines[0] + 3203)), y.r + m * (word (lines[1] + 457) + 0.8f * word (lines[0] + 1511) + 0.6f * word (lines[1] + 2903)) };
    }
    // PITCH ECHO: A how far, in semitones; B the time of the echoes; C how much of them
    Pair echoes (Pair x)
    {
        constexpr double n = 1800.0; const double ratio = std::pow (2.0, semitones (p.a) / 12.0); put (0, 0.5f * (x.l + x.r)); float v = 0;
        ramp += (ratio - 1.0) / n; ramp -= std::floor (ramp);
        for (int k = 0; k < 2; ++k) { const double t = std::fmod (ramp + 0.5 * k, 1.0), w = std::sin (0.5 * kTwoPi * t); v += (float) (w * w) * between (0, (1.0 - t) * n + 1.0); }
        int at = 1810; const double t = kept; const float e = between (at, t), f = between (at, 0.75 * t); auto& lp = high[0]; lp += 0.45f * (e - lp); put (at, 0.8f * v + 0.55f * (float) (0.3 + 0.9 * p.c) * lp); at += 26900;
        float l = f, r = e; for (int d : { 173, 401 }) { l = allpass (l, at, d, 0.5f); at += d + 1; r = allpass (r, at, d + 41, 0.5f); at += d + 42; }
        const float m = 1.1f * (float) p.c; return { 0.6f * v + m * l, 0.6f * v + m * r };
    }
    // REVERSE: A how long a piece, B treble, C how much goes round again
    Pair backwards (Pair x)
    {
        const double n = kept; put (0, 0.6f * (x.l + x.r) + 0.75f * (float) p.c * ring[0]); ramp += 1.0 / n; if (ramp >= 1.0) ramp -= 1.0; float v = 0;      // the reader walks away at twice the speed the memory slides: it hears backwards
        for (int k = 0; k < 2; ++k) { const double t = std::fmod (ramp + 0.5 * k, 1.0), w = t < 0.85 ? t / 0.85 : (1.0 - t) / 0.15; v += (float) (w * w * (1.5 - 0.5 * w)) * between (0, 2.0 * t * n + 2.0); }
        v = worn (v, 0); ring[0] = v; int at = 27000; float l = v, r = v;
        for (int d : { 211, 397, 701, 1093 }) { l = allpass (l, at, d, 0.6f); at += d + 1; } at = 29500; for (int d : { 257, 353, 787, 997 }) { r = allpass (r, at, d, 0.6f); at += d + 1; }
        return { l, r };
    }

    void tune (bool jump)
    {
        const double c = jump ? 1.0 : soft; if (now != want.program) { mute -= 0.06; if (mute <= -0.5) { mute = 0.0; now = want.program; clear(); fresh = true; } } else mute = std::min (1.0, std::max (0.0, mute) + 0.06);
        for (auto [to, from] : { std::pair { &p.a, want.a }, { &p.b, want.b }, { &p.c, want.c }, { &p.swirl, want.swirl } }) *to += c * (from - *to);
        p.clock += (jump ? 1.0 : slide) * (want.clock - p.clock); waited += (jump ? 1.0 : slide) * (want.wait * fs - waited);
        hz = clockAt (p.clock); pull = 0.945 * std::min (1.0, hz / fs); push = 0.945 * std::min (1.0, fs / hz); fall = std::exp (-1.0 / (0.06 * fs));
        const bool rings = now == hall || now == shimmer || now == plate, mixes = now == chorus || now == flange || now == tremolo, held = want.hold && now != pitchEcho && now != reverse;
        gate += (float) c * ((want.on && ! held ? 1.0f : 0.0f) - gate);
        const double T = now == plate ? plateSeconds (p.a) : rings ? hallSeconds (p.a) : 2.2, turnTime = now == plate ? 0.071 : rings ? 0.2098 : 0.215;      // seconds a stage takes
        const double b = std::pow (10.0, -3.0 * turnTime / T); back += (float) (c * ((held ? 1.0 : now == shimmer ? std::min (b, 0.93 - 0.08 * p.b) : b) - back));      // SHIMMER adds to the ring: less may go round
        const double hf = now == reverse ? p.b : now == shimmer ? p.c : rings ? p.b : 0.55, lf = rings && now != shimmer ? p.c : 0.6;
        dull += (float) c * ((held ? 0.0f : (float) (0.85 * std::pow (1.0 - hf, 1.5))) - dull); thin += (float) c * ((held ? 0.0f : (float) (0.55 * std::pow (1.0 - lf, 1.5))) - thin); shine += (float) c * ((float) (now == shimmer && ! held ? 0.95 * p.b : 0.0) - shine);
        treble = (float) (1.0 - std::exp (-kTwoPi * 2600.0 / kCrystal)); bass = (float) (1.0 - std::exp (-kTwoPi * 180.0 / kCrystal));
        speed[0] = mixes ? rateAt (p.b) / hz : 0.53 / kCrystal; speed[1] = 0.79 / kCrystal;
        const double length = kCrystal * (now == reverse ? reverseSeconds (p.a) : echoSeconds (p.b)); kept += (jump || fresh ? 1.0 : 0.2 * slide) * (length - kept); fresh = false;
    }
    static constexpr std::array<float, kPrograms> level { 1.25f, 1.3f, 1.2f, 1.1f, 1.3f, 1.3f, 1.4f, 1.35f };

    std::vector<float> ram; int base = 0, now = 0, tick = 0, head = 0, inAt = 0, outAt = 0; std::vector<Pair> early; std::array<Pair, kLine> in {}, out {}; std::array<float, kSpan * kTight + 1> window {};
    std::array<float, 4> low {}, high {}, ring {}; float back = 0, dull = 0, thin = 0, shine = 0, treble = 0, bass = 0, gate = 1;
    Params p, want; bool fresh = false; double fs = 48000, hz = kCrystal, phase = 0, pull = 1, push = 1, waited = 0, soft = 1, slide = 1, mute = 1, fade = 1, ramp = 0, kept = 8000, clip = 0, loud = 0, fall = 0; double turn[2] {}, speed[2] {};
};
} // namespace decade
