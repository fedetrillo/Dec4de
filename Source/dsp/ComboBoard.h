// ComboBoard.h - the sound of CL4SSICB04RD: two manuals, each with a machine of its own (ComboMachines.h), and the effects both can use.
//
//   twelve oscillators, their octaves by halves  ->  the notes the keys reach, by buses  ->  the filters of the machine, solved whole  ->  wah  ->  ensemble  ->
//   (vibrato and glide move the oscillators; percussion, sustain and soft are in each key)                                       then both manuals, BALANCE, springs
//
// All the keys sound at once, as in them all. A note asked for by two keys is the same note, louder: nothing beats inside a manual.
// Runs at twice the rate of the host, in steps of up to kStep samples; what moves does so in a straight line within each step.
// Nothing here allocates after prepare. Chosen by ear, with no drawing behind: the times and ranges of the common knobs, and the ensemble but for its two
// oscillators (0.8 and 6.4 Hz, measured by their owners), its three phases and the 185 steps of its delays.
#pragma once
#include <utility>
#include <vector>
#include "ComboMachines.h"
#include "QuickMath.h"
#include "SpringTank.h"

namespace decade
{
namespace combo
{
// ------------------------------------------------------------------ three delays that never agree
class Ensemble
{
public:
    void prepare (double rate) { fs = rate; int n = 1; while (n < (int) (0.012 * fs) + 8) n <<= 1; line.assign ((size_t) n, 0.0f); mask = n - 1; for (int i = 0; i < 4; ++i) low[i].setLowPass (fs, 7800.0, i % 2 ? 1.0 : 0.62); reset(); }
    void reset() { std::fill (line.begin(), line.end(), 0.0f); for (auto& f : low) f.reset(); at = 0; }
    struct Motion { double from[3] {}, to[3] {}; };      // the three delays, in samples, over a step
    static Motion motion (double slow, double fast, double slowPhase, double fastPhase, double nextSlow, double nextFast, double fs)
    {
        Motion m; for (int i = 0; i < 3; ++i) { const double k = 2.0943951 * i; m.from[i] = fs * (4.4e-3 + 1.9e-3 * slow * std::sin (slowPhase + k) + 0.36e-3 * fast * std::sin (fastPhase + k)); m.to[i] = fs * (4.4e-3 + 1.9e-3 * slow * std::sin (nextSlow + k) + 0.36e-3 * fast * std::sin (nextFast + k)); } return m;
    }
    void process (const float* x, float* l, float* r, int n, const Motion& m, float width)
    {
        const float near = 0.5f + 0.5f * width, far = 0.5f - 0.5f * width;
        for (int i = 0; i < n; ++i)
        {
            line[(size_t) at] = (float) low[1].process (low[0].process (x[i])); float d[3];
            for (int k = 0; k < 3; ++k)
            {
                const double t = m.from[k] + (m.to[k] - m.from[k]) * i / n; const int whole = (int) t; const float f = (float) (t - whole); const auto tap = [&] (int back) { return line[(size_t) ((at - whole - back) & mask)]; };
                const float a = tap (-1), b = tap (0), c = tap (1), e = tap (2), c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c); d[k] = ((c3 * f + c2) * f + c1) * f + b;
            }
            const float a = near * d[0] + far * d[1] + 0.5f * d[2], b = far * d[0] + near * d[1] + 0.5f * d[2], mid = (float) low[2].process (a + b), side = (float) low[3].process (a - b); l[i] = 0.62f * (mid + side); r[i] = 0.62f * (mid - side); at = (at + 1) & mask;
        }
    }
private:
    double fs = 96000.0; std::vector<float> line; int mask = 0, at = 0; Biquad low[4];
};

// ------------------------------------------------------------------ the wah: a peak that moves by hand or by itself
struct Wah
{
    void reset() { a = b = 0.0; }
    void process (float* x, int n, double from, double to, float mixFrom, float mixTo, double fs)      // hertz, at both ends of the step
    {
        const double g0 = std::tan (kPi * from / fs), g1 = std::tan (kPi * to / fs), k = 1.0 / 4.5;
        for (int i = 0; i < n; ++i) { const double t = (double) i / n, g = g0 + (g1 - g0) * t, v0 = x[i], h = 1.0 / (1.0 + g * (g + k)), v1 = h * (a + g * (v0 - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; const float w = (float) (0.55 * v1 + 0.35 * v2), q = mixFrom + (mixTo - mixFrom) * (float) t; x[i] += q * (1.9f * w - x[i]); }
    }
    double a = 0.0, b = 0.0;
};

// ------------------------------------------------------------------ a manual
class Manual
{
public:
    struct Params { int machine = 0; Stops stops {}; bool vibrato = true, perc = false, sustain = false, glide = false; };
    struct Common { double percTime = 0.4, repeat = 0.0, sustain = 0.5, soft = 0.0, glide = -1.0, glideTime = 0.12, ratio = 1.0; };      // seconds, hertz, semitones; ratio: tune, bend

    void prepare (double rate, unsigned seed)
    {
        fs = rate; for (auto& p : phase) p = seed = seed * 1664525u + 1013904223u; for (auto& d : drift) { seed = seed * 1664525u + 1013904223u; d = (double) (seed >> 8) / 8388608.0 - 1.0; }
        shown = -1; reset();
    }
    void reset() { keys = {}; for (auto& b : amp) for (auto& t : b) t = 0.0f; shape.fill (0.0f); touched.fill (false); live = 0; down = 0; for (auto& n : nets) n.reset(); crescendo = 0.0; first = 0.0; slide = 0.0; bassEnv = 0.0; bassKey = -1; again = 0.0; hpX = hpY = 0.0f; fade = 0.0f; stopsNow = {}; fresh = true; quiet = 0; }

    void on (int note, float force)
    {
        if (note < 0 || note > 127) return; auto& k = keys[(size_t) note];
        if (k.count++ == 0) { if (down++ == 0) { first = 1.0; started = true; slideFrom = true; } else slideFrom = slideFrom || k.env < 1.0e-3; k.fall = 1.0; k.gain = force; if (! k.used) { k.used = true; k.env = 0.0; } }
        else k.gain = force; quiet = 0;
    }
    void off (int note) { if (note < 0 || note > 127) return; auto& k = keys[(size_t) note]; if (k.count > 0 && --k.count == 0) --down; }
    void allOff() { for (auto& k : keys) k.count = 0; down = 0; }
    bool sounding() const { return quiet < 4000; } int held() const { return down; } bool holds (int note) const { return keys[(size_t) note].count > 0; }

    // adds nothing: writes n samples (up to kStep)
    static constexpr int kStep = 16;
    void process (float* y, int n, const Params& p, const Common& c, double vibrato)
    {
        // another machine: down in 5 ms, change, and up again with the keys where they are
        if (shown < 0) take (p); const float aim = p.machine == shown ? 1.0f : 0.0f, fadeWas = fade, step = (float) (n / (0.005 * fs)); fade = aim > fade ? std::min (aim, fade + step) : std::max (aim, fade - step); if (aim < 0.5f && fade <= 0.0f) take (p);
        const auto& m = *mach; if (p.machine == shown) { const double glideStops = fresh ? 1.0 : 1.0 - quick::exp (-n / (0.008 * fs)); fresh = false; for (int i = 0; i < m.stopCount(); ++i) { auto& v = stopsNow[(size_t) i]; v = m.stop (i).bar ? v + (float) glideStops * (p.stops[(size_t) i] - v) : p.stops[(size_t) i]; } for (int k = 0; k < m.stages(); ++k) if (const unsigned w = m.wiring (stopsNow, k); w != wired[(size_t) k]) draw (k); }
        if (down == 0 && quiet >= 4000) { std::fill (y, y + n, 0.0f); started = false; return; }
        const double dt = n / fs;

        // ---- the oscillators
        if (std::exchange (slideFrom, false) && p.glide) slide = c.glide; slide *= quick::exp (-dt / std::max (0.004, 0.33 * c.glideTime)); if (! p.glide) slide = 0.0;
        const double ratio = c.ratio * quick::exp2 ((slide + (p.vibrato ? vibrato : 0.0)) / 12.0); std::array<std::uint32_t, 12> inc; for (size_t i = 0; i < 12; ++i) inc[i] = (std::uint32_t) (ratio * base[i]);

        // ---- the keys
        if (c.repeat > 0.0) { again += dt * c.repeat; if (again >= 1.0) { again -= std::floor (again); for (auto& k : keys) k.fall = 1.0; first = 1.0; } } else again = 0.0;
        const bool strings = m.strings(); const double hold = std::max (p.sustain ? 0.02 + c.sustain : 0.0012, strings ? 0.012 + 0.0035 * std::pow (10.0, 0.265 * stopsNow[7]) * 4.0 : 0.0);
        const double rise = 1.0 - quick::exp (-dt / (0.0003 + (p.sustain ? c.soft : 0.0) + (strings ? 0.004 : 0.0))), die = quick::exp (-dt / hold), fall = quick::exp (-dt / c.percTime);
        if (strings) { if (started) crescendo = 0.0; const double t = 0.004 * std::pow (10.0, 0.25 * stopsNow[6]); if (down > 0) crescendo += (1.0 - crescendo) * (1.0 - quick::exp (-dt / t)); } started = false;
        if (const double t = m.percussion (stopsNow); t > 0.0) first *= quick::exp (-dt / t);

        for (int t = 0; t < live; ++t) for (int b = 0; b < m.buses(); ++b) want[(size_t) b][(size_t) list[(size_t) t]] = 0.0f; std::array<float, kBuses> load {}; std::array<float, kRanks> level {}; for (int r = 0; r < m.rankCount(); ++r) level[(size_t) r] = m.level (r, stopsNow);
        int lowest = -1; double top = 0.0;
        for (int note = 0; note < 128; ++note)
        {
            auto& k = keys[(size_t) note]; if (! k.used) continue; const bool d = k.count > 0; k.env = d ? k.env + rise * (1.0 - k.env) : k.env * die; k.fall *= fall; if (! d && k.env < 2.0e-5) { k = {}; continue; } if (d && lowest < 0) lowest = note; top = std::max (top, k.env);
            const float e = (float) (k.env * k.gain * (p.perc ? k.fall : 1.0));
            for (int r = 0; r < m.rankCount(); ++r)
            {
                const auto rank = ranks[(size_t) r]; if (level[(size_t) r] == 0.0f || rank.bass) continue; int tone = note + rank.semis - kLowest; if (tone >= kTones) { if (! rank.folds) continue; while (tone >= kTones) tone -= 12; } if (tone < 0) continue;
                const int bus = busOf[(size_t) r][(size_t) note]; add (bus, tone + kTones * rank.kind, level[(size_t) r] * (float) (rank.first ? first * k.env * k.gain : e * (strings ? crescendo : 1.0))); load[(size_t) bus] += e;
            }
        }
        if (strings)
        {
            const bool d = lowest >= 0 && lowest < kBassTop; if (d) bassKey = lowest; bassEnv = d ? bassEnv + rise * (1.0 - bassEnv) : bassEnv * quick::exp (-dt / std::min (hold, 0.6));
            if (bassKey >= 0 && bassEnv > 2.0e-5) for (int r = 0; r < m.rankCount(); ++r) if (ranks[(size_t) r].bass && level[(size_t) r] > 0.0f) if (const int tone = bassKey + ranks[(size_t) r].semis - kLowest; tone >= 0) add (ranks[(size_t) r].bus, tone + kTones * ranks[(size_t) r].kind, level[(size_t) r] * (float) bassEnv);
        }

        // ---- the notes, each made once and given to every bus that wants it
        float bus[kBuses][kStep] {}; const float per = 1.0f / (float) n; int kept = 0;
        for (int t = 0; t < live; ++t)
        {
            const int tone = list[(size_t) t]; float w[kStep]; bool made = false, stays = false;
            for (int b = 0; b < m.buses(); ++b)
            {
                float& a = amp[(size_t) b][(size_t) tone]; const float to = want[(size_t) b][(size_t) tone]; if (a == 0.0f && to == 0.0f) continue; if (! made) { make (tone, w, n, inc[(size_t) (tone % kTones % 12)]); made = true; }
                const float d = (to - a) * per; for (int i = 0; i < n; ++i) bus[b][i] += w[i] * (a + d * (float) (i + 1)); a = to; stays = stays || to != 0.0f;
            }
            if (stays) list[(size_t) kept++] = tone; else touched[(size_t) tone] = false;
        }
        live = kept; for (size_t i = 0; i < 12; ++i) phase[i] += inc[i] * (std::uint32_t) n;

        // ---- the filters
        Gains to {}; m.gains (stopsNow, to); std::array<float, kBuses> rob; for (int b = 0; b < m.buses(); ++b) { const double lo = m.loading (b); rob[(size_t) b] = lo > 0.0 ? (float) ((1.0 + lo) / (std::max (1.0f, load[(size_t) b]) + lo)) : 1.0f; }
        float in[kIns][kStep] {}, out[kStep] {}; bool fed[kIns] {};
        for (int k = 0; k < m.inputs(); ++k) for (int b = 0; b < m.buses(); ++b) { float& g = gain[(size_t) k][(size_t) b]; const float goal = to[(size_t) k][(size_t) b] * rob[(size_t) b], d = (goal - g) * per; if (g != 0.0f || goal != 0.0f) { fed[k] = true; for (int i = 0; i < n; ++i) in[k][i] += bus[b][i] * (g + d * (float) (i + 1)); } g = goal; }
        for (int k = 0; k < m.stages(); ++k)
        {
            const auto& s = stage[(size_t) k]; auto& net = nets[(size_t) k]; bool any = false; for (int j = 0; j < s.inputs; ++j) any = any || fed[s.first + j]; if (! any && net.stored() < 1.0e-6f) { net.reset(); continue; }      // nothing goes in and nothing is left inside
            float* const goes = s.to < 0 ? out : in[s.to]; if (s.to >= 0) fed[s.to] = true; float u[LinearNet::kIns]; for (int i = 0; i < n; ++i) { for (int j = 0; j < s.inputs; ++j) u[j] = in[s.first + j][i]; goes[i] += s.gain * net.process (u, s.inputs); }
        }
        const float loud = (float) m.loud(), fd = (fade - fadeWas) * per; float peak = 0.0f; for (int i = 0; i < n; ++i) { const float x = out[i]; hpY = hpK * (hpY + x - hpX); hpX = x; y[i] = loud * hpY * (fadeWas + fd * (float) (i + 1)); peak = std::max (peak, std::abs (y[i])); }
        quiet = down > 0 || live > 0 || peak > 1.0e-6f ? 0 : quiet + 1;
    }
    float now (int stop) const { return stopsNow[(size_t) stop]; }

private:
    struct Key { int count = 0; bool used = false; double env = 0.0, fall = 1.0; float gain = 1.0f; };
    void add (int bus, int tone, float a) { if (! touched[(size_t) tone]) { touched[(size_t) tone] = true; list[(size_t) live++] = tone; for (auto& b : want) b[(size_t) tone] = 0.0f; } want[(size_t) bus][(size_t) tone] += a; }
    void draw (int k) { auto& net = nets[(size_t) k]; wired[(size_t) k] = mach->wiring (stopsNow, k); net.begin (fs); mach->build (net, stopsNow, k); net.finish(); }
    void take (const Params& p)
    {
        shown = p.machine; mach = &machine (shown); stopsNow = p.stops; for (int k = 0; k < mach->stages(); ++k) { stage[(size_t) k] = mach->stage (k); nets[(size_t) k].reset(); draw (k); }
        for (int r = 0; r < mach->rankCount(); ++r) { ranks[(size_t) r] = mach->rank (r); for (int note = 0; note < 128; ++note) { int tone = note + ranks[(size_t) r].semis - kLowest; while (tone >= kTones) tone -= 12; busOf[(size_t) r][(size_t) note] = (std::uint8_t) mach->busOf (r, note, std::max (0, tone)); } }
         for (auto& b : amp) b.fill (0.0f); for (auto& g : gain) g.fill (0.0f);
        touched.fill (false); live = 0; hpK = (float) std::exp (-2.0 * kPi * mach->lowCut() / fs); hpX = hpY = 0.0f;
        for (int i = 0; i < 12; ++i) base[(size_t) i] = 440.0 * std::exp2 ((i + kLowest - 69 + 0.01 * mach->spread() * drift[(size_t) i]) / 12.0) / fs * 4294967296.0;
        for (int t = 0; t < kTones * mach->kinds(); ++t) { const auto w = mach->wave (t / kTones, t % kTones); wave[(size_t) t] = { w.saw, (float) w.duty, (float) (1.0 - std::exp (-2.0 * kPi * std::min (w.corner, 0.45 * fs) / fs)) }; }
    }
    // a note, with its corners rounded so that it does not fold, and then as its circuit rounds them
    void make (int tone, float* w, int n, std::uint32_t step)
    {
        const int oct = tone % kTones / 12; std::uint32_t p = phase[(size_t) (tone % kTones % 12)] << oct; const std::uint32_t inc = step << oct; const float dt = (float) inc * 2.3283064e-10f, inv = 1.0f / dt; const auto& s = wave[(size_t) tone];
        auto corner = [dt, inv] (float t) { return t < dt ? (t * inv - 1.0f) * (1.0f - t * inv) : t > 1.0f - dt ? ((t - 1.0f) * inv + 1.0f) * ((t - 1.0f) * inv + 1.0f) : 0.0f; };
        if (s.saw) for (int i = 0; i < n; ++i, p += inc) { const float t = (float) p * 2.3283064e-10f; w[i] = 1.0f - 2.0f * t + corner (t); }
        else { const float d = s.duty, hi = 2.0f - 2.0f * d, low = -2.0f * d; for (int i = 0; i < n; ++i, p += inc) { const float t = (float) p * 2.3283064e-10f, u = t < d ? t - d + 1.0f : t - d; w[i] = (t < d ? hi : low) + corner (t) - corner (u); } }
        float y = shape[(size_t) tone]; for (int i = 0; i < n; ++i) { y += s.k * (w[i] - y); w[i] = y; } shape[(size_t) tone] = y;
    }

    struct Shape { bool saw; float duty, k; };
    double fs = 96000.0; const Machine* mach = nullptr; int shown = -1; std::array<LinearNet, kStages> nets; std::array<Stage, kStages> stage {}; std::array<unsigned, kStages> wired {}; std::array<std::array<std::uint8_t, 128>, kRanks> busOf {}; std::array<Rank, kRanks> ranks {}; std::array<Shape, kVoices> wave {}; 
    std::array<std::uint32_t, 12> phase {}; std::array<double, 12> drift {}, base {}; std::array<Key, 128> keys {}; int down = 0, live = 0, quiet = 0; bool started = false, slideFrom = false, fresh = true;
    std::array<std::array<float, kVoices>, kBuses> amp {}, want {}; std::array<int, kVoices> list {}; std::array<bool, kVoices> touched {}; std::array<float, kVoices> shape {}; Gains gain {};
    Stops stopsNow {}; double crescendo = 0.0, first = 0.0, slide = 0.0, bassEnv = 0.0, again = 0.0; int bassKey = -1; float hpK = 0.0f, hpX = 0.0f, hpY = 0.0f, fade = 0.0f;
};

// ------------------------------------------------------------------ the whole
class Board
{
public:
    struct Params
    {
        Manual::Params manual[2]; double tune = 0.0, bend = 0.0, wheel = 0.0, balance = 0.0;      // semitones; -1..1
        double vibSpeed = 0.5, vibDepth = 0.4, percDecay = 0.4, percRepeat = 0.0, susLength = 0.4, susSoft = 0.0, glideRange = -1.0, glideTime = 0.3, ensSlow = 0.5, ensFast = 0.5, ensWidth = 0.6, wahTune = 0.5, wahAuto = 0.0, springs = 0.4, springTone = 0.5;      // 0..1 but glideRange, in semitones
        bool ensemble[2] {}, wah[2] {}, spring[2] {};
    };
    static constexpr int kStep = Manual::kStep;
    void prepare (double rate) { fs = rate; manuals[0].prepare (fs, 20261230u); manuals[1].prepare (fs, 1968u); for (auto& e : ens) e.prepare (fs); tank.prepare (fs); reset(); }
    void reset() { for (auto& m : manuals) m.reset(); for (auto& e : ens) e.reset(); for (auto& w : wahs) w.reset(); tank.reset(); vib = slow = fast = sweep = 0.0; ensMix[0] = ensMix[1] = wahMix[0] = wahMix[1] = send[0] = send[1] = 0.0f; side[0] = side[1] = 1.0f; wet = 0.0f; toneLow = 0.0; wahHz = 700.0; rest[0] = rest[1] = tankRest = 1 << 20; }
    Manual& manual (int i) { return manuals[i]; }

    void process (float* l, float* r, int n, const Params& p)      // up to kStep
    {
        const double dt = n / fs, turn = 2.0 * kPi; auto go = [turn, dt] (double& ph, double hz) { ph += turn * hz * dt; if (ph > turn) ph -= turn; return ph; };
        const double v = go (vib, 3.0 + 6.5 * p.vibSpeed), depth = 0.6 * p.vibDepth * p.vibDepth + 0.5 * p.wheel, wobble = std::sin (v);
        Manual::Common c; c.percTime = 0.03 * std::pow (60.0, p.percDecay); c.repeat = p.percRepeat < 0.02 ? 0.0 : 2.0 + 12.0 * p.percRepeat; c.sustain = 0.05 * std::pow (50.0, p.susLength); c.soft = 0.25 * p.susSoft * p.susSoft; c.glide = p.glideRange; c.glideTime = 0.02 * std::pow (60.0, p.glideTime); c.ratio = quick::exp2 ((p.tune + p.bend) / 12.0);
        const double s0 = slow, f0 = fast; go (slow, 0.8); go (fast, 6.4); const auto motion = Ensemble::motion (2.0 * p.ensSlow, 2.0 * p.ensFast, s0, f0, slow < s0 ? slow + turn : slow, fast < f0 ? fast + turn : fast, fs);
        const double wasHz = wahHz; go (sweep, 0.25 * std::pow (28.0, p.wahAuto)); const double hz = 260.0 * std::pow (11.0, p.wahTune) * (p.wahAuto > 0.02 ? quick::exp2 (1.1 * std::sin (sweep)) : 1.0); wahHz += (1.0 - quick::exp (-dt / 0.01)) * (hz - wahHz);
        const float glide = (float) (1.0 - quick::exp (-dt / 0.012)), per = 1.0f / (float) n; std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); float forTank[kStep] {};
        for (int k = 0; k < 2; ++k)
        {
            const float goal = (float) std::min (1.0, k == 0 ? 1.0 - p.balance : 1.0 + p.balance), sideWas = side[k]; side[k] += glide * (goal - side[k]); const float ensWas = ensMix[k], wahWas = wahMix[k], sendWas = send[k];
            ensMix[k] = near (ensMix[k], p.ensemble[k], glide); wahMix[k] = near (wahMix[k], p.wah[k], glide); send[k] = near (send[k], p.spring[k], glide);
            float x[kStep], a[kStep], b[kStep]; manuals[k].process (x, n, p.manual[k], c, depth * wobble); rest[k] = manuals[k].sounding() ? 0 : std::min (rest[k] + n, 1 << 20); if (rest[k] > (int) (0.05 * fs)) continue;
            if (wahWas > 0.0f || wahMix[k] > 0.0f) wahs[k].process (x, n, wasHz, wahHz, wahWas, wahMix[k], fs);
            if (ensWas > 0.0f || ensMix[k] > 0.0f) { ens[k].process (x, a, b, n, motion, (float) p.ensWidth); for (int i = 0; i < n; ++i) { const float e = ensWas + (ensMix[k] - ensWas) * per * (float) i; a[i] = x[i] + e * (a[i] - x[i]); b[i] = x[i] + e * (b[i] - x[i]); } } else for (int i = 0; i < n; ++i) a[i] = b[i] = x[i];
            for (int i = 0; i < n; ++i) { const float t = per * (float) i, g = sideWas + (side[k] - sideWas) * t; l[i] += g * a[i]; r[i] += g * b[i]; forTank[i] += (sendWas + (send[k] - sendWas) * t) * g * 0.5f * (a[i] + b[i]); }
        }
        // the springs: struck by the sound without its lows, and heard darker or brighter
        const bool fed = send[0] > 0.0f || send[1] > 0.0f, play = fed && (rest[0] == 0 || rest[1] == 0); tankRest = play ? 0 : std::min (tankRest + n, 1 << 24); const float wetWas = wet; wet += glide * ((float) (3.2 * p.springs * p.springs) - wet);
        if (tankRest < (int) (6.0 * fs)) { const double k = 1.0 - quick::exp (-turn * 900.0 * std::pow (7.0, p.springTone) / fs); for (int i = 0; i < n; ++i) { toneLow += k * (tank.process (forTank[i]) - toneLow); const float w = (wetWas + (wet - wetWas) * per * (float) i) * (float) toneLow; l[i] += w; r[i] += w; } }
    }
    bool silent() const { return ! manuals[0].sounding() && ! manuals[1].sounding() && tankRest > (int) (6.0 * fs); }
private:
    static float near (float v, bool on, float k) { v += k * ((on ? 1.0f : 0.0f) - v); return ! on && v < 1.0e-4f ? 0.0f : v; }
    double fs = 96000.0; Manual manuals[2]; Ensemble ens[2]; Wah wahs[2]; SpringTank tank; double vib = 0.0, slow = 0.0, fast = 0.0, sweep = 0.0, wahHz = 700.0, toneLow = 0.0; float ensMix[2] {}, wahMix[2] {}, send[2] {}, side[2] { 1.0f, 1.0f }, wet = 0.0f; int rest[2] {}, tankRest = 0;
};
}
}
