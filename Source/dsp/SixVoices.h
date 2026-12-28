// SixVoices.h - 2SIX's voices: the 1983 Italian six voice polysynth, from its schematics of October 1983 (part numbers are theirs).
//
//   HFO  two high frequency oscillators, A and B, for the whole instrument; a divider gives every voice its clock. So the voices
//        of one side never beat with each other and octaves are locked: what moves is A against B, and each has its own slow
//        triangle (LFO I on A, LFO II on B, one SPEED for both, never in step)
//   WAVE the clock empties C2 / C6 (12 n): a ramp from 0 to 4.8 V. An LM393 against the pulse width voltage makes the pulse
//   MIX  R5, R9 into R38 (A) or R10 + R39 (B) with R14 47 k behind; both waves on share their 10 k. T2 pulls B down through R11: "half" is -4 dB
//   VCF  SSM2044: a differential pair, four stages (10 n, 10 n, 10 n and, on a stage twelve times slower, 820 p), and the way back
//        to its input. IC3 gives it 2.32 octaves per volt of CUTOFF or envelope
//   ADSR SSM2056: exponential, towards 6.5 V up to 5, then to the sustain, then to ground. One, for the filter, the amplifier or both
//   VCA  SSM2024 through R66 and D6: what is left of the envelope under a diode's drop is silence, so tails end sooner than the envelope
//
// There are two of them, as with its expander: voices 1 to 6 and 7 to 12, each six with its own oscillators, divider and LFOs. The knobs are one.
// What the instrument never had (levels that move, a second envelope, unison, spread...) adds nothing at its default.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace decade
{

class SixVoices
{
public:
    static constexpr int kSix = 6, kUnits = 2, kVoices = kSix * kUnits;
    struct Env { double a = 0.0, d = 0.5, s = 0.7, r = 0.3; };              // 0..1
    struct Params
    {
        struct Osc { bool saw = true, pulse = false; int foot = 1; double width = 0.0, level = 1.0; bool pwm = false, lfo = false, bend = true; } a, b;   // foot: 0 16', 1 8', 2 4'
        double tune = 0.0, coarse = 0.0, fine = 0.0;                        // semitones; coarse and fine move B alone
        double noise = 0.0;
        double cutoff = 0.7, reso = 0.0, track = 0.0, envAmt = 0.4; bool lfo3Vcf = false;
        double speed12 = 0.3, depth12 = 0.0, speed3 = 0.3, depth3 = 0.0; bool square3 = false, wheel12 = true, wheel3 = false;
        Env env; int envTo = 2;                                             // 0 VCA, 1 VCF, 2 both
        bool velLevel = true, velAttack = false; double bendRange = 2.0;
        // never on the instrument
        bool second = false; Env env2; int voices = kVoices, unison = 1; double detune = 0.3, spread = 0.0, vintage = 0.2;
    };

    void prepare (double rate)
    {
        fs = rate; hpK = 1.0 - std::exp (-2.0 * kPi * 15.0 / fs); nzK = 1.0 - std::exp (-2.0 * kPi * 20000.0 / fs); reset();
    }
    void reset()
    {
        for (int i = 0; i < kVoices; ++i) { v[(size_t) i] = {}; v[(size_t) i].ph[0] = 0.137 * i; v[(size_t) i].ph[1] = std::fmod (0.41 + 0.219 * i, 1.0); }
        for (int u = 0; u < kUnits; ++u) units[(size_t) u] = { { 0.31 * u, 0.37 + 0.29 * u, 0.0 }, { 0.1 + 0.43 * u, 0.6 + 0.27 * u } }; next = 0; clock = 0; nz = 0.0; tick = 0; held = false; bend = wheel = 0.0; seed = 0x2545f491u; set (p); control();
    }
    void set (const Params& q)
    {
        p = q; for (int i = live(); i < kVoices; ++i) v[(size_t) i].key = v[(size_t) i].gate = false;
        auto times = [this] (const Env& e, Rates& r) { r.k = e; r.s = 5.0 * e.s; };
        times (p.env, rates[0]); times (p.env2, rates[1]);
    }
    void setBend (double unit) { bend = unit; }
    void setWheel (double unit) { wheel = unit; }

    void noteOn (int note, double vel)
    {
        const int want = std::clamp (p.unison, 1, live()); std::array<bool, kVoices> used {};
        for (int u = 0; u < want; ++u)
        {
            int at = -1;
            for (int i = 0; i < live(); ++i) if (! used[(size_t) i] && v[(size_t) i].note == note && v[(size_t) i].sounding()) { at = i; break; }      // the same key takes its own voice again
            if (at < 0) at = pick (used);
            used[(size_t) at] = true; start (at, note, vel, want > 1 ? 2.0 * u / (want - 1) - 1.0 : 0.0, want > 1);
        }
    }
    void noteOff (int note) { for (auto& x : v) if (x.key && x.note == note) { x.key = false; if (! held) x.gate = false; } }
    void sustain (bool on) { held = on; if (! on) for (auto& x : v) if (! x.key) x.gate = false; }
    void allOff() { held = false; for (auto& x : v) x.key = x.gate = false; }

    float level (int i) const { return (float) (v[(size_t) i].amp / kFull); }               // for the six lamps
    int lastVoice() const { return newest; }
    double cutoffHz() const { return v[(size_t) newest].hz; }
    double lfoValue (int i) const { return tri (units[0].lfo[i]); }

    void process (double& left, double& right)
    {
        if (tick == 0) control();
        const double at = (double) ++tick / kControl; if (tick == kControl) tick = 0;

        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        nz += nzK * ((double) (int32_t) seed / 2147483648.0 * 5.5 - nz);
        const double noise = p.noise * p.noise * nz * (220.0 / 27220.0) / kPair;
        left = right = 0.0;
        std::array<Voice*, kVoices + 1> up; int n = 0;
        for (auto& x : v)
        {
            for (int o = 0; o < 2; ++o) { x.ph[o] += x.dt[o]; if (x.ph[o] >= 1.0) x.ph[o] -= 1.0; }
            if (x.awake) up[(size_t) n++] = &x;
        }
        // the filters go two at a time; an odd one goes with itself
        const int alone = n & 1; if (alone) up[(size_t) n++] = &spare;
        for (int i = 0; i < n; i += 2)
        {
            Voice* const x[2] { up[(size_t) i], up[(size_t) i + 1] }; const int m = alone && i + 2 == n ? 1 : 2; Two in {}, h {}, y; double ctl[2] {};
            for (int k = 0; k < m; ++k)
            {
                auto& q = *x[k]; const double mix = wave (q, 0) + wave (q, 1);
                q.hp += hpK * (mix - q.hp);                                      // C11
                in[k] = (mix - q.hp) * (220.0 / 22220.0) / kPair + noise;
                h[k] = q.h0 + at * (q.h1 - q.h0); ctl[k] = q.c0 + at * (q.c1 - q.c0);
            }
            y = filter (*x[0], *x[1], in, h);
            for (int k = 0; k < m; ++k)
            {
                const double w = 0.039 * sat (y[k]);                             // the 2044's current into R61 and P9
                const double out = 0.105 * sat (w / 0.105) * ctl[k];
                left += out * x[k]->gl; right += out * x[k]->gr;
            }
        }
    }

private:
    static constexpr double kPi = 3.14159265358979323846, kPair = 0.052, kFull = 0.352;
    static constexpr int kControl = 8;
    struct Rates { Env k; double s = 0.0; };
    struct Unit { double lfo[3], walk[2]; double ma = 0.0, mb = 0.0, width[2] { 0.5, 0.5 }, l3 = 0.0; };       // what each six shares
    struct Voice
    {
        int note = 60; bool key = false, gate = false, awake = false; double vel = 1.0; std::int64_t born = 0;
        double ph[2] {}, dt[2] {}, env[2] {}; int stage[2] { 2, 2 }; double kp = 0.0;
        double hp = 0.0, s[4] {}, x[4] {}, h0 = 0.0, h1 = 0.0, c0 = 0.0, c1 = 0.0, amp = 0.0, hz = 1000.0;
        double offset = 0.0, side = 0.0; bool uni = false; double gl = 1.0, gr = 1.0;
        bool sounding() const { return key || gate || amp > 1.0e-4; }
    };

    static double tri (double t) { return t < 0.5 ? 4.0 * t - 1.0 : 3.0 - 4.0 * t; }
    static double sat (double z) { if (z > 3.0) return 1.0; if (z < -3.0) return -1.0; const double q = z * z; return z * (27.0 + q) / (27.0 + 9.0 * q); }
   #if defined (__GNUC__) || defined (__clang__)
    typedef double Two __attribute__ ((vector_size (16)));                 // the same sum for two voices at once
    static Two slope (Two z)                                                // sat (z) / z
    {
        const Two q = z * z, three { 3.0, 3.0 }, c { 27.0, 27.0 }, one { 1.0, 1.0 }, a = z < 0.0 ? -z : z; const auto far = a > three;
        return (far ? one : c + q) / (far ? a : c + 9.0 * q);
    }
   #else       // Visual C++ has no such vectors: the same, one and then the other
    struct Two
    {
        double v[2];
        double operator[] (int i) const { return v[i]; }
        double& operator[] (int i) { return v[i]; }
        friend Two operator+ (Two a, Two b) { return { { a.v[0] + b.v[0], a.v[1] + b.v[1] } }; }
        friend Two operator- (Two a, Two b) { return { { a.v[0] - b.v[0], a.v[1] - b.v[1] } }; }
        friend Two operator* (Two a, Two b) { return { { a.v[0] * b.v[0], a.v[1] * b.v[1] } }; }
        friend Two operator/ (Two a, Two b) { return { { a.v[0] / b.v[0], a.v[1] / b.v[1] } }; }
        friend Two operator* (double k, Two a) { return { { k * a.v[0], k * a.v[1] } }; }
        Two& operator-= (Two b) { return *this = *this - b; }
    };
    static Two slope (Two z)
    {
        const auto one = [] (double x) { const double q = x * x, a = std::abs (x); return a > 3.0 ? 1.0 / a : (27.0 + q) / (27.0 + 9.0 * q); };
        return { { one (z.v[0]), one (z.v[1]) } };
    }
   #endif
    static double blep (double t, double d)
    {
        if (t < d) { t /= d; return t + t - t * t - 1.0; }
        if (t > 1.0 - d) { t = (t - 1.0) / d; return t * t + t + t + 1.0; }
        return 0.0;
    }
    // how far each voice is from its trimmers' ideal, fixed for ever: cutoff, time, width, level
    static double off (int voice, int what)
    {
        static constexpr double t[kVoices][4] { { 0.3, -0.5, 0.2, 0.1 }, { -0.8, 0.4, -0.7, -0.4 }, { 0.6, 0.9, 0.5, 0.6 }, { -0.2, -0.8, 0.9, -0.9 }, { 1.0, 0.2, -0.3, 0.8 }, { -0.6, -0.3, -1.0, -0.2 },
                                                  { -0.4, 0.7, -0.1, 0.5 }, { 0.8, -0.6, 0.6, -0.7 }, { -1.0, 0.1, -0.5, 0.3 }, { 0.1, 1.0, 0.8, -0.1 }, { 0.5, -0.9, -0.8, 0.9 }, { -0.3, 0.3, 0.4, -0.6 } };
        return t[voice][what];
    }

    int live() const { return std::clamp (p.voices, 1, kVoices); }
    // the two sixes take the keys in turns: 1, 7, 2, 8...
    int seatOf (int n) const { return live() <= kSix ? n : (n % kUnits) * kSix + n / kUnits; }
    int pick (const std::array<bool, kVoices>& used)
    {
        for (int n = 0; n < live(); ++n) { const int place = (next + n) % live(), i = seatOf (place); if (! used[(size_t) i] && ! v[(size_t) i].sounding()) { next = (place + 1) % live(); return i; } }
        int best = -1;                                                      // let go of already, else the oldest
        for (int pass = 0; pass < 2 && best < 0; ++pass)
            for (int i = 0; i < live(); ++i) { const auto& x = v[(size_t) i]; if (used[(size_t) i] || (pass == 0 && x.gate)) continue; if (best < 0 || x.born < v[(size_t) best].born) best = i; }
        return best;
    }
    void start (int i, int note, double vel, double place, bool uni)
    {
        auto& x = v[(size_t) i]; x.note = note; x.vel = vel; x.key = x.gate = true; x.born = ++clock; x.stage[0] = x.stage[1] = 0; x.awake = true; newest = i;
        x.offset = place; x.uni = uni; static constexpr double seat[kSix] { -0.35, 0.35, -0.75, 0.75, -1.0, 1.0 }; x.side = uni ? place : i < kSix ? seat[i] : -seat[i - kSix];
    }
    // the divider's numbers, C to B: a note is a whole count of the clock, a cent or so from equal temperament
    static double divided (int note)
    {
        static constexpr double div[12] { 478, 451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253 };
        const int c = ((note % 12) + 12) % 12, oct = (note - c) / 12 - 5; return 440.0 * std::exp2 ((double) oct) * 284.0 / div[c];
    }

    double wave (const Voice& x, int o) const
    {
        const auto& q = o == 0 ? p.a : p.b; const int me = (int) (&x - v.data()); if (q.level <= 0.0 || ! (q.saw || q.pulse)) return 0.0;
        const double ph = x.ph[o], d = x.dt[o]; double saw = 0.0, pulse = 0.0;
        if (q.saw) saw = 4.8 * (ph - 0.5 * blep (ph, d));
        if (q.pulse)
        {
            const double t = units[(size_t) (me / kSix)].width[o] + 0.04 * p.vintage * off (me, 2);
            if (t <= 0.002) pulse = 5.0;
            else if (t < 0.998)
            {
                double u = ph - t; if (u < 0.0) u += 1.0;
                pulse = 5.0 * ((ph >= t ? 1.0 : 0.0) + 0.5 * blep (u, d) - 0.5 * blep (ph, d));
            }
        }
        const double way = o == 0 ? 47.0 : 44.0;                            // R38, or R10 + R39
        const double y = q.saw && q.pulse ? (saw / 10.0 + pulse / 13.3) / (1.0 / 10.0 + 1.0 / 13.3 + 1.0 / way) / way : q.saw ? saw / (10.0 + way) : pulse / (13.3 + way);
        return 47.0 * y * q.level;
    }

    // four stages one after the other and the way back from the last to the pair at the input, trapezoidal, solved together
    Two filter (Voice& v0, Voice& v1, Two in, Two h)
    {
        Two s[4], y[4]; for (int i = 0; i < 4; ++i) { s[i] = Two { v0.s[i], v1.s[i] }; y[i] = Two { v0.x[i], v1.x[i] }; }
        const Two one { 1.0, 1.0 }; Two u = in; if (lastK > 0.0) u -= lastK * Two { sat (y[3][0]), sat (y[3][1]) };
        for (int it = 0; it < 2; ++it)
        {
            const Two g0 = slope (u), back = lastK * slope (y[3]); Two A {}, B = g0;                  // what drives the next stage: A + B u
            Two a[4], b[4];
            for (int i = 0; i < 4; ++i) { const Two g = slope (y[i]), n = one / (one + h * g); a[i] = (s[i] + h * A) * n; b[i] = h * B * n; A = g * a[i]; B = g * b[i]; }
            u = (in - back * a[3]) / (one + back * b[3]);
            for (int i = 0; i < 4; ++i) y[i] = a[i] + b[i] * u;
        }
        for (int i = 0; i < 4; ++i) { s[i] = 2.0 * y[i] - s[i]; v0.s[i] = s[i][0]; v1.s[i] = s[i][1]; v0.x[i] = y[i][0]; v1.x[i] = y[i][1]; }
        return y[3];
    }

    void envelope (Voice& x, int e, double times)
    {
        const auto& r = rates[(size_t) e]; double& c = x.env[e]; const double step = kControl / fs;
        auto secs = [] (double k) { return 0.001 * std::pow (5800.0, k); };                      // 1 ms .. 5.8 s, where P10 leaves it
        if (! x.gate) { c += (0.0 - c) * (1.0 - std::exp (-step / (0.68 * times * secs (r.k.r)))); return; }
        if (x.stage[e] == 0)
        {
            const double k = p.velAttack ? std::max (0.0, r.k.a - 0.6 * x.vel) : r.k.a;
            c += (6.5 - c) * (1.0 - std::exp (-1.466 * step / (times * secs (k)))); if (c >= 5.0) { c = 5.0; x.stage[e] = 1; }
        }
        else c += (r.s - c) * (1.0 - std::exp (-step / (0.68 * times * secs (r.k.d))));
    }

    // everything slow, every kControl samples
    void control()
    {
        const double step = kControl / fs;
        auto rate = [] (double k, double top) { return 0.05 + top * k * k * k; };
        const double f12 = rate (p.speed12, 47.0), f3 = rate (p.speed3, 13.0);                   // C95, C96 33 n; C107 120 n
        auto deep = [] (double k) { return k * k; };
        const double d12 = std::min (1.0, deep (p.depth12) + (p.wheel12 ? deep (wheel) * 0.3 : 0.0)), d3 = std::min (1.0, deep (p.depth3) + (p.wheel3 ? deep (wheel) : 0.0));
        const double b = bend * p.bendRange, warm = 0.006 + 0.05 * p.vintage;                    // nobody trims P3 so well that A and B stand still
        auto knob = [] (double k) { return 0.5 + 0.46 * k; };                                    // the ramp's height the comparator waits for
        for (int n = 0; n < kUnits; ++n)
        {
            auto& u = units[(size_t) n]; const double own = n == 0 ? 1.0 : 0.93;
            const double f[3] { f12 * own, 1.07 * f12 * own, f3 * own }; for (int i = 0; i < 3; ++i) { u.lfo[i] += f[i] * step; if (u.lfo[i] >= 1.0) u.lfo[i] -= std::floor (u.lfo[i]); }
            for (int i = 0; i < 2; ++i) { u.walk[i] += (i == 0 ? 0.071 : 0.113) * own * step; if (u.walk[i] >= 1.0) u.walk[i] -= 1.0; }
            u.l3 = 2.5 * d3 * (p.square3 ? (u.lfo[2] < 0.5 ? 1.0 : -1.0) : tri (u.lfo[2]));
            const double wa = warm * (std::sin (2.0 * kPi * u.walk[0]) - 0.5 * n), wb = warm * (0.4 + std::sin (2.0 * kPi * u.walk[1]) + 0.4 * n);
            const double sa = p.tune + wa + (p.a.bend ? b : 0.0) + (p.a.lfo ? 7.0 * d12 * tri (u.lfo[0]) : 0.0) + 12.0 * (p.a.foot - 1);
            const double sb = p.tune + wb + p.coarse + p.fine + (p.b.bend ? b : 0.0) + (p.b.lfo ? 7.0 * d12 * tri (u.lfo[1]) : 0.0) + 12.0 * (p.b.foot - 1);
            u.ma = std::exp2 (sa / 12.0) / fs; u.mb = std::exp2 (sb / 12.0) / fs;
            u.width[0] = knob (p.a.width) + (p.a.pwm ? u.l3 * 0.847 / 4.8 : 0.0); u.width[1] = knob (p.b.width) + (p.b.pwm ? u.l3 * 0.847 / 4.8 : 0.0);
        }
        lastK = 5.6 * std::max (0.0, p.reso * 1.04 - 0.04);

        for (int i = 0; i < kVoices; ++i)
        {
            auto& x = v[(size_t) i]; const auto& u = units[(size_t) (i / kSix)]; const double hz = divided (x.note) * (x.uni ? std::exp2 (p.detune * p.detune * 0.5 * x.offset / 12.0) : 1.0);
            x.dt[0] = std::min (0.45, hz * u.ma); x.dt[1] = std::min (0.45, hz * u.mb * (x.uni ? std::exp2 (0.004 * x.offset * p.detune) : 1.0));
            x.c0 = x.c1; x.h0 = x.h1; if (! x.awake) { x.amp = 0.0; x.c0 = x.c1 = 0.0; continue; }

            const double times = std::exp2 (0.45 * p.vintage * off (i, 1));
            envelope (x, 0, times); if (p.second) envelope (x, 1, times);
            const double lev = (p.velLevel ? std::max (0.02, x.vel) : 1.0) * 4.31;             // the processor hands the key's force to its converter as it comes. IC5, between the ADSR and TP17: both ways take it
            auto ota = [] (double volts) { return sat (volts * 0.0099 / 0.105) / 0.4395; };      // 5 V gives 1
            const double e1 = lev * ota (x.env[0]), ef = p.second ? lev * ota (x.env[1]) : p.envTo > 0 ? e1 : 0.0;
            x.kp += (x.gate ? 5.0 - x.kp : -x.kp) * (1.0 - std::exp (-step / (x.gate ? 0.0005 : 0.010)));
            const double drop = (p.envTo != 1 || p.second ? e1 : x.kp * 0.862) - 0.79;           // D6 and the 2024's own threshold
            x.c1 = drop > 1.0 ? drop / 10.0 : 0.006 * std::log1p (std::exp (drop / 0.06));       // mA through R66
            x.c1 *= std::exp2 (0.33 * p.vintage * off (i, 3)); x.amp = x.c1;

            double oct = 11.6 * (p.cutoff - 1.0) + 2.32 * 0.862 * p.envAmt * ef + 0.35 * p.vintage * off (i, 0);
            oct += p.track * (x.note - 60) / 12.0 + (p.lfo3Vcf ? 1.79 * u.l3 : 0.0);
            x.hz = std::clamp (14000.0 * std::exp2 (oct), 16.0, std::min (20000.0, 0.45 * fs));
            x.h1 = std::tan (kPi * x.hz / fs); if (x.h0 <= 0.0) x.h0 = x.h1;
            const double pan = p.spread * x.side, level = p.unison > 1 && x.uni ? 1.0 / std::sqrt ((double) p.unison) : 1.0;
            x.gl = level * std::sqrt (1.0 - std::clamp (pan, -1.0, 1.0)); x.gr = level * std::sqrt (1.0 + std::clamp (pan, -1.0, 1.0));
            if (! x.gate && x.c1 < 2.0e-7 && x.c0 < 2.0e-7) { x.awake = false; for (double& q : x.s) q = 0.0; for (double& q : x.x) q = 0.0; x.hp = 0.0; x.h1 = 0.0; }
        }
    }

    Params p; std::array<Voice, kVoices> v; Voice spare; std::array<Rates, 2> rates {}; std::array<Unit, kUnits> units {}; double lastK = 0.0;
    double fs = 96000.0, hpK = 0, nzK = 1, nz = 0, bend = 0, wheel = 0; std::uint32_t seed = 1; std::int64_t clock = 0; int next = 0, tick = 0, newest = 0; bool held = false;
};

} // namespace decade
