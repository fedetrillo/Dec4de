#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

// The sound of the bus mixer, with no JUCE in it.
namespace mix
{
constexpr int kLatency = 2048;                  // reported from the start and never changed: Luna reads it only once
constexpr int kBands = 19, kHop = 64;           // half-octave bands, 31.5 Hz to 16 kHz; one reading every 64 samples
constexpr double kPi = 3.14159265358979323846;
inline double bandHz (int b) { return 31.5 * std::pow (2.0, b * 0.5); }
inline float toDb (float power) { return 10.0f * std::log10 (power + 1.0e-12f); }
inline float fromDb (float db) { return std::pow (10.0f, db * 0.05f); }

// Zero-delay state variable filter with fixed poles; only its band-pass is used.
struct Pole
{
    float a1 = 0, a2 = 0, k = 1;
    void set (double hz, double q, double rate)
    {
        const double g = std::tan (kPi * std::min (hz, rate * 0.46) / rate);
        k = (float) (1.0 / q); a1 = (float) (1.0 / (1.0 + g * (g + k))); a2 = (float) (g * a1);
    }
    struct State { float s1 = 0, s2 = 0; };
    float band (float x, State& s) const noexcept        // peak gain 1 at the centre
    {
        const float g = a2 / a1, v3 = x - s.s2, v1 = a1 * s.s1 + a2 * v3, v2 = s.s2 + a2 * s.s1 + g * a2 * v3;
        s.s1 = 2.0f * v1 - s.s1; s.s2 = 2.0f * v2 - s.s2;
        return k * v1;
    }
};

// One reading of a bus as it sits in the panorama: how loud each band is next to the bus's own loudest one.
enum Channel { left, right, mid, side, numChannels };
struct Reading
{
    float shape[numChannels][kBands] {};        // 0 to 1
    float hit = 0.0f;                           // 0 to 1, only at the start of a hit
};

// The readings of one bus by song position, written by its own copy and read by the ones that yield to it.
struct Track
{
    static constexpr int frames = 1024, audio = 1 << 15;
    struct Frame { std::atomic<std::int64_t> tag { -1 }; std::array<std::atomic<float>, numChannels * kBands + 1> v {}; };
    std::array<Frame, frames> ring;
    std::vector<std::atomic<float>> sound = std::vector<std::atomic<float>> (2 * audio);
    std::atomic<std::int64_t> last { -1 };      // newest frame

    void put (std::int64_t frame, const Reading& r) noexcept
    {
        auto& f = ring[(size_t) (frame & (frames - 1))];
        f.tag.store (-1, std::memory_order_release);
        size_t n = 0; for (auto& c : r.shape) for (float x : c) f.v[n++].store (x, std::memory_order_relaxed);
        f.v[n].store (r.hit, std::memory_order_relaxed);
        f.tag.store (frame, std::memory_order_release); last.store (frame, std::memory_order_release);
    }
    bool get (std::int64_t frame, Reading& r) const noexcept
    {
        // a very large block can ask for a moment that isn't there yet: the newest one stands in
        const auto l = last.load (std::memory_order_acquire);
        if (frame > l && frame - l < 8192 / kHop) frame = l;
        if (frame < 0) return false;
        auto& f = ring[(size_t) (frame & (frames - 1))];
        if (f.tag.load (std::memory_order_acquire) != frame) return false;
        size_t n = 0; for (auto& c : r.shape) for (float& x : c) x = f.v[n++].load (std::memory_order_relaxed);
        r.hit = f.v[n].load (std::memory_order_relaxed);
        return f.tag.load (std::memory_order_acquire) == frame;
    }
    void putSound (std::int64_t pos, float l, float r) noexcept { const auto i = (size_t) (pos & (audio - 1)) * 2; sound[i].store (l, std::memory_order_relaxed); sound[i + 1].store (r, std::memory_order_relaxed); }
    void getSound (std::int64_t pos, float& l, float& r) const noexcept { const auto i = (size_t) (pos & (audio - 1)) * 2; l = sound[i].load (std::memory_order_relaxed); r = sound[i + 1].load (std::memory_order_relaxed); }
    void clear() noexcept { last = -1; for (auto& f : ring) f.tag = -1; for (auto& s : sound) s = 0.0f; }
};

// Listens to a bus and turns it into readings.
class Ears
{
public:
    void prepare (double sr)
    {
        rate = sr;
        for (int b = 0; b < kBands; ++b)
        {
            pole[(size_t) b].set (bandHz (b), 2.4, sr);
            fall[b] = std::exp (-(float) kHop / (float) (sr * std::max (0.020, 1.2 / bandHz (b))));   // low notes need longer to be read steadily
        }
        refFall = 2.0f * kHop / (float) sr; clear();
    }
    void clear() { for (auto& c : st) c = {}; for (auto& e : env) for (float& x : e) x = 0; sumL.fill (0); sumR.fill (0); sumX.fill (0); ref = -40.0f; quick = slow = 0; hit = 0; low = 0; hitSum = 0; }
    void feed (float l, float r) noexcept
    {
        for (size_t b = 0; b < kBands; ++b)
        {
            const float x = pole[b].band (l, st[0][b]), y = pole[b].band (r, st[1][b]);
            sumL[b] += x * x; sumR[b] += y * y; sumX[b] += x * y;
        }
        hitSum += l * l + r * r;
    }
    // after every kHop samples
    const Reading& read() noexcept
    {
        float lv[numChannels][kBands], top = -120.0f;
        for (size_t b = 0; b < kBands; ++b)
        {
            const float L = sumL[b] / kHop, R = sumR[b] / kHop, X = sumX[b] / kHop;
            const float p[numChannels] { L, R, std::max (0.0f, (L + R + 2 * X) * 0.5f), std::max (0.0f, (L + R - 2 * X) * 0.5f) };
            for (size_t c = 0; c < numChannels; ++c)
            {
                auto& e = env[c][b]; e = p[c] > e ? p[c] : p[c] + (e - p[c]) * fall[b];
                lv[c][b] = toDb (e) + 0.75f * (float) ((int) b - 10);                   // 1.5 dB per octave, so consonants and attacks count too
                if (c < 2) top = std::max (top, lv[c][b]);
            }
            sumL[b] = sumR[b] = sumX[b] = 0;
        }
        // the loudest band of the last seconds is the yardstick: "5 dB" means 5 dB whatever the level of the bus
        ref = top > ref ? top : std::max (-60.0f, ref - refFall);
        for (size_t c = 0; c < numChannels; ++c) for (size_t b = 0; b < kBands; ++b)
            now.shape[c][b] = lv[c][b] < -70.0f ? 0.0f : std::clamp ((lv[c][b] - ref + 30.0f) / 30.0f, 0.0f, 1.0f);
        // a hit: the level jumps well over what it was
        const float e = hitSum / kHop; hitSum = 0;
        const float t = (float) kHop / (float) rate;
        quick += (e - quick) * (e > quick ? 1.0f : 1.0f - std::exp (-t / 0.030f));
        const float jump = toDb (quick) - toDb (slow);
        slow += (quick - slow) * (1.0f - std::exp (-t / (quick > slow ? 0.060f : 0.120f)));
        hit = std::max (hit * std::exp (-t / 0.045f), toDb (e) < -60.0f ? 0.0f : std::clamp ((jump - 3.0f) / 6.0f, 0.0f, 1.0f));
        now.hit = hit;
        return now;
    }
private:
    double rate = 48000;
    std::array<Pole, kBands> pole; std::array<std::array<Pole::State, kBands>, 2> st {};
    float fall[kBands] {}, env[numChannels][kBands] {}, ref = -40, refFall = 0, quick = 0, slow = 0, hit = 0, low = 0, hitSum = 0;
    std::array<float, kBands> sumL {}, sumR {}, sumX {};
    Reading now;
};

// Two channels through 19 dips whose depth can move on every sample without clicks. Adds no delay.
class Dips
{
public:
    void prepare (double sr)
    {
        for (int b = 0; b < kBands; ++b) pole[(size_t) b].set (bandHz (b), 2.0, sr);
        // neighbours overlap, so find what each dip has to do for the sum to be what was asked
        double m[kBands][2 * kBands] {};
        for (int r = 0; r < kBands; ++r) { m[r][kBands + r] = 1.0; for (int c = 0; c < kBands; ++c) m[r][c] = responseDb (c, bandHz (r), sr, 0.7) / (20.0 * std::log10 (0.7)); }
        for (int i = 0; i < kBands; ++i)
        {
            int p = i; for (int r = i; r < kBands; ++r) if (std::abs (m[r][i]) > std::abs (m[p][i])) p = r;
            for (int c = 0; c < 2 * kBands; ++c) std::swap (m[i][c], m[p][c]);
            const double d = m[i][i]; for (auto& x : m[i]) x /= d;
            for (int r = 0; r < kBands; ++r) if (r != i) { const double f = m[r][i]; for (int c = 0; c < 2 * kBands; ++c) m[r][c] -= f * m[i][c]; }
        }
        for (int r = 0; r < kBands; ++r) for (int c = 0; c < kBands; ++c) solve[r][c] = (float) m[r][kBands + c];
        clear();
    }
    void clear() { st = {}; for (auto& c : gain) c.fill (0); for (auto& c : inc) c.fill (0); awake = 0; }
    // cut in dB, 0 or more, reached over the next kHop samples
    void aim (int ch, const float* cut) noexcept
    {
        for (int r = 0; r < kBands; ++r)
        {
            float d = 0; for (int c = 0; c < kBands; ++c) d += solve[r][c] * cut[c];
            d = std::clamp (d, 0.0f, 24.0f);
            const float to = d < 0.005f ? 0.0f : fromDb (-d) - 1.0f;
            inc[(size_t) ch][(size_t) r] = (to - gain[(size_t) ch][(size_t) r]) / kHop;
            if (to != 0.0f) awake = 200;
        }
        if (ch == 1 && awake > 0) --awake;
    }
    bool sleeping() const noexcept { return awake == 0; }
    void process (float& l, float& r) noexcept
    {
        float* io[2] { &l, &r };
        for (size_t c = 0; c < 2; ++c)
        {
            float x = *io[c];
            for (size_t b = 0; b < kBands; ++b) { gain[c][b] += inc[c][b]; x += gain[c][b] * pole[b].band (x, st[c][b]); }
            *io[c] = x;
        }
    }
private:
    double responseDb (int b, double hz, double sr, double g) const
    {
        const double w = std::tan (kPi * std::min (hz, sr * 0.46) / sr), w0 = std::tan (kPi * std::min (bandHz (b), sr * 0.46) / sr), x = w / w0 - w0 / w, k = 1.0 / 2.0;
        // 1 + (g - 1) k / (k + j x)
        return 10.0 * std::log10 ((g * k * g * k + x * x) / (k * k + x * x));
    }
    std::array<Pole, kBands> pole; std::array<std::array<Pole::State, kBands>, 2> st {};
    std::array<std::array<float, kBands>, 2> gain {}, inc {};
    float solve[kBands][kBands] {}; int awake = 0;
};

// Lifts the start of each hit.
class Punch
{
public:
    void prepare (double sr) { const auto c = [sr] (double ms) { return (float) (1.0 - std::exp (-1000.0 / (ms * sr))); }; upF = c (0.6); upS = c (18.0); down = c (90.0); smooth = c (0.8); clear(); }
    void clear() { f = s = 0; g = 1; }
    float gain (float l, float r, float db) noexcept
    {
        const float x = std::max (std::abs (l), std::abs (r));
        f += (x - f) * (x > f ? upF : down); s += (x - s) * (x > s ? upS : down);
        const float jump = f < 1.0e-4f ? 0.0f : std::clamp ((20.0f * std::log10 ((f + 1.0e-6f) / (s + 1.0e-6f)) - 4.0f) / 9.0f, 0.0f, 1.0f);
        g += (fromDb (db * jump) - g) * smooth;
        return g;
    }
private:
    float upF = 0, upS = 0, down = 0, smooth = 0, f = 0, s = 0, g = 1;
};

// The room every bus shares: the same walls in every copy, heard more the further back the bus stands.
class Room
{
public:
    void prepare (double sr)
    {
        static const double ms[8] { 23.7, 29.3, 34.1, 39.7, 44.9, 51.1, 57.7, 63.1 };
        for (size_t i = 0; i < 8; ++i)
        {
            len[i] = (int) (ms[i] * 0.001 * sr); line[i].assign ((size_t) len[i], 0.0f);
            keep[i] = (float) std::pow (10.0, -3.0 * ms[i] * 0.001 / 0.85);              // 0.85 s of tail
        }
        pre[0].assign ((size_t) (0.045 * sr) + 1, 0.0f); pre[1] = pre[0];
        dull = (float) (1.0 - std::exp (-2.0 * kPi * 4200.0 / sr)); thin = (float) (1.0 - std::exp (-2.0 * kPi * 220.0 / sr)); rate = sr; clear();
    }
    void clear() { for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f); for (auto& p : pre) std::fill (p.begin(), p.end(), 0.0f); at.fill (0); lp.fill (0); hp.fill (0); preAt = 0; }
    void process (float l, float r, float wet, float distance, float& outL, float& outR) noexcept
    {
        // no lows in the room: the bass and the kick stay dry
        hp[0] += (l - hp[0]) * thin; hp[1] += (r - hp[1]) * thin;
        const int n = (int) pre[0].size();
        pre[0][(size_t) preAt] = (l - hp[0]) * wet; pre[1][(size_t) preAt] = (r - hp[1]) * wet;
        // close to you, the walls answer later
        int rd = preAt - (int) ((0.030 - 0.022 * distance) * rate); if (rd < 0) rd += n;
        const float x = pre[0][(size_t) rd], y = pre[1][(size_t) rd]; if (++preAt == n) preAt = 0;
        float v[8], sum = 0;
        for (size_t i = 0; i < 8; ++i) { lp[i] += (line[i][(size_t) at[i]] - lp[i]) * dull; v[i] = lp[i] * keep[i]; sum += v[i]; }
        sum *= 0.25f;
        for (size_t i = 0; i < 8; ++i) { line[i][(size_t) at[i]] = v[i] - sum + ((i & 1) ? y : x) * ((i & 2) ? -0.5f : 0.5f) + 1.0e-20f; if (++at[i] == len[i]) at[i] = 0; }
        outL += 2.0f * (v[0] - v[2] + v[4] - v[6]); outR += 2.0f * (v[1] - v[3] + v[5] - v[7]);
    }
private:
    double rate = 48000; std::array<std::vector<float>, 8> line; std::array<int, 8> len {}, at {}; std::array<float, 8> lp {}, keep {};
    std::array<std::vector<float>, 2> pre; std::array<float, 2> hp {}; int preAt = 0; float dull = 0, thin = 0;
};

// Where a bus stands, as the window shows it.
struct Place
{
    float x = 0, z = 0.05f, width = 100, limit = 100, trim = 0; bool keepLevel = false;    // x: -0.92 to 0.92, wall to wall; z: 0 near, 1 far
    static constexpr float wall = 0.92f;
    float lowEdge() const { return std::max (-limit * 0.01f * wall, x - width * 0.01f * wall); }
    float highEdge() const { return std::min (limit * 0.01f * wall, x + width * 0.01f * wall); }
    float levelDb() const { return trim - (keepLevel ? 0.0f : 14.0f * z); }
};
// The left and the right of the bus, each put at one edge of its band. Wall to wall it changes nothing.
struct Spread
{
    float ll = 1, lr = 0, rl = 0, rr = 1;       // from left to left, from left to right...
    static Spread of (const Place& p)
    {
        const float a = std::clamp (p.lowEdge() / Place::wall, -1.0f, 1.0f), b = std::clamp (p.highEdge() / Place::wall, a, 1.0f);
        const float k = std::sqrt (0.5f + 0.25f * (b - a)), u = (float) kPi * 0.25f;
        return { k * std::cos ((a + 1) * u), k * std::sin ((a + 1) * u), k * std::cos ((b + 1) * u), k * std::sin ((b + 1) * u) };
    }
};
}
