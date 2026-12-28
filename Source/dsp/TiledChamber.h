// TiledChamber.h - an echo chamber with tiled walls: the sound goes down a line to an amplifier and a loudspeaker in an empty tiled room,
// and two microphones and their preamplifiers bring it back.
//
// From what is published:
//   the chain     a send with steep bass and top cuts, 24 dB per octave (as the filter Abbey Road put before its chamber), a tape delay before
//                 it, a small monitor with little bottom and strong upper middle, two omnidirectional condensers, slightly bright
//   the rooms     Rettinger (JAES 5-1, 1957): no chamber under 1000 cubic feet; Capitol's have some 2000 and last 5 s at most. Universal
//                 Recording, before it had one, used the tiled washroom next door. CHAMBER is of that size; POOL is a 25 m swimming bath
//   the walls     absorption of glazed tile, 0.01 at 125 Hz to 0.02 at 4 kHz, of concrete and of plasterboard, from the usual tables
//   the air       ISO 9613-1: what the air itself takes from the top at each humidity. Between tiles it is what ends the treble first
//   the amplifier the figures of the Leak TL/12 Plus: 12 W, 0.1 %, 26 dB of feedback, so clean up to where it clips, evenly
//   the preamps   the RCA BA-2A: two pentodes one after the other between transformers, 30 Hz to 15 kHz, 1 % at -26 dBm in
// Not from any paper: the exact measures of the three rooms, what is in them (door, pipes, ladders: `clutter`), and the pentodes' loads,
// because the drawing could not be read. No real room was measured.
//
// How it is done: the first reflections are the mirror images of the two loudspeakers seen from each microphone, the nearest 96 of each pair,
// exact in time and level. Then sixteen delay lines take over, at the level and the slope that Sabine's formula gives for that room, band by
// band. Between bare parallel walls the sound also runs back and forth by itself: FLUTTER, one loop per pair of walls.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "CityAmp.h"
#include "Filters.h"
#include "Tk46.h"

namespace decade
{
class TiledChamber
{
public:
    enum Room { bathroom, chamber, pool, kRooms };
    struct Params
    {
        int room = chamber;
        double send = 0.5;         // how hard the loudspeaker is driven
        double bass = 0.5;         // bass cut before it: 0 = none, 1 = up to 800 Hz
        double top = 1.0;          // top cut before it: 1 = none, 0 = from 2 kHz
        double mics = 0.5;         // 0 = by the loudspeaker .. 1 = at the far end
        double tiles = 1.0;        // how much of the walls is tiled; the rest is plasterboard
        double steam = 0.5;        // humidity of the air, 15 to 95 %
        double ripple = 0.0;       // water on the floor that moves
        double decay = 0.5;        // 0.5 = the room as it is; 0.25 .. 2 times
        double wait = 0.0;         // seconds, the tape before the send
    };
    static constexpr int kMax = 64;                                                      // samples per call, at most

    static double humidity (double steam) { return 15.0 + 80.0 * steam; }
    // dB lost per metre of air at 20 degrees C and one atmosphere, ISO 9613-1
    static double air (double f, double percent)
    {
        const double T = 293.15, psat = std::pow (10.0, -6.8346 * std::pow (273.16 / T, 1.261) + 4.6151), h = percent * psat;
        const double fO = 24.0 + 4.04e4 * h * (0.02 + h) / (0.391 + h), fN = 9.0 + 280.0 * h;
        return 8.686 * f * f * (1.84e-11 + 0.01275 * std::exp (-2239.1 / T) / (fO + f * f / fO) + 0.1068 * std::exp (-3352.0 / T) / (fN + f * f / fN));
    }
    // seconds to fall 60 dB at one of the bands below, by Sabine's formula with the air in it
    static constexpr int kBands = 4;
    static constexpr double kHz[kBands] { 125.0, 1000.0, 4000.0, 12000.0 };
    static double seconds (const Params& p, int band)
    {
        static constexpr double tile[kBands] { 0.010, 0.020, 0.020, 0.022 }, board[kBands] { 0.15, 0.04, 0.05, 0.05 }, thing[kBands] { 1.5, 1.0, 1.1, 1.2 };
        const auto& r = kRoom[p.room]; const double V = r.x * r.y * r.z, S = 2.0 * (r.x * r.y + r.y * r.z + r.x * r.z);
        const double A = S * (tile[band] + (1.0 - p.tiles) * (board[band] - tile[band] + 0.03)) + r.clutter * thing[band];
        const double m = air (kHz[band], humidity (p.steam)) / 4.343;                     // per metre, of energy
        return 0.161 * V / (A + 4.0 * m * V) * std::pow (p.decay < 0.5 ? 4.0 : 2.0, 2.0 * p.decay - 1.0);
    }

    void set (const Params& n) { want = n; }
    void prepare (double rate)
    {
        fs = rate; size = 1; while (size < (int) (0.45 * fs)) size *= 2; mask = size - 1;
        for (auto& s : spoken) s.assign ((size_t) size, 0.0f);
        for (auto& l : line) l.assign ((size_t) size, 0.0f);
        for (auto& l : spread) l.assign ((size_t) size, 0.0f);
        for (auto& l : bounce) l.assign ((size_t) size, 0.0f);
        for (auto& t : tape) t.assign ((size_t) size, 0.0f);
        TriodeStage::Config a; a.tube = tk46::EF86p; a.B = 250.0; a.Rp = 82e3; a.Rk = 1.0e3; a.Rsource = 50e3; a.Cc = 0.25e-6; a.Rleak = 1e6; a.millerHz = 26000.0; a.vMin = -8.0; a.vMax = 4.0;
        for (auto& s : side) { s.tube.configure (a); s.tube.prepare (fs); s.dc.setLowPass (fs, 12.0); }
        slide = 1.0 - std::exp (-1.0 / (0.02 * fs)); reset();
    }
    void reset()
    {
        for (auto* set : { &spoken[0], &spoken[1], &bounce[0], &bounce[1], &bounce[2], &tape[0], &tape[1] }) std::fill (set->begin(), set->end(), 0.0f);
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& l : spread) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& s : side) { for (auto* b : s.all()) b->reset(); s.tube.reset(); s.dc.reset(); }
        for (int j = 0; j < kLines; ++j) low[(size_t) j] = high[(size_t) j] = air2[(size_t) j] = {};
        for (auto& o : soft) o = 0.0f;
        at = 0; have = want; waited = want.wait * fs; tune(); images (now); images (next); mix = 1.0; level = driven(); body = bodyWanted; tail = 0.0; shut = 1.0; ripples = want.ripple;
        for (int i = 0; i < kLines; ++i) phase[(size_t) i] = 0.137 * i;
    }
    // full scale in, what the preamplifiers give out; the straight sound is not here. n up to kMax
    void process (float* l, float* r, int n)
    {
        // another room: the sound goes down in 15 ms, everything that rang in the old one is gone, and up again
        const bool leaving = want.room != have.room; if (leaving && shut <= 0.0) { reset(); shut = 0.0; }
        else if (! leaving) update();
        const double door = (want.room != have.room ? -1.0 : 1.0) / (0.015 * fs); moving += (ripples - moving) * (1.0 - std::exp (-n / (0.3 * fs)));
        float* io[2] { l, r };
        const double from = level, to = driven(), step = (to - from) / n, wanted = want.wait * fs;
        // ---- down the line: tape delay, cuts, amplifier, loudspeaker
        for (int c = 0; c < 2; ++c)
        {
            auto& s = side[(size_t) c]; double g = from, w = waited; auto& t = tape[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                t[(size_t) ((at + i) & mask)] = io[c][i]; w += slide * (wanted - w);
                double v = io[c][i];
                if (w > 0.5) { const double p = at + i - w + size; const int k = (int) p; const float f = (float) (p - k); v = t[(size_t) (k & mask)] + f * (t[(size_t) ((k + 1) & mask)] - t[(size_t) (k & mask)]); }
                g += step;
                v = s.cut[3].process (s.cut[2].process (s.cut[1].process (s.cut[0].process (v)))) * g;
                v /= std::sqrt (std::sqrt (std::sqrt (1.0 + power8 (v))));                 // feedback keeps it straight, then it clips
                const double cone = s.box[0].process (v); v = cone - 0.05 * cone * cone - 0.06 * cone * cone * cone;
                v = s.box[3].process (s.box[2].process (s.box[1].process (v)));
                spoken[(size_t) c][(size_t) ((at + i) & mask)] = (float) (v / std::pow (g, 0.75)) + 1.0e-15f;
            }
            if (c == 1) { waited = w; level = to; }
        }
        float out[2][kMax] {};
        // ---- the mirror images
        if (mix < 1.0)
        {
            float a[2][kMax] {}, b[2][kMax] {}; heard (now, a, n); heard (next, b, n);
            for (int i = 0; i < n; ++i) { mix = std::min (1.0, mix + 1.0 / (0.05 * fs)); for (int c = 0; c < 2; ++c) out[c][i] = (float) (a[c][i] + mix * (b[c][i] - a[c][i])); }
        }
        else heard (next, out, n);
        // ---- back and forth between bare walls
        for (int w = 0; w < 3; ++w)
        {
            auto& b = bounce[(size_t) w]; const int len = flutterLen[w], half = (int) (0.37 * len); const float g = flutterKeep[w], lev = flutterLevel[w]; const float k = 0.55f;
            for (int i = 0; i < n; ++i)
            {
                const int p = at + i; const float back = b[(size_t) ((p - len) & mask)]; soft[(size_t) w] += k * (back - soft[(size_t) w]);
                b[(size_t) (p & mask)] = 0.5f * (spoken[0][(size_t) (p & mask)] + spoken[1][(size_t) (p & mask)]) + g * soft[(size_t) w];
                out[w & 1][i] += lev * back; out[1 - (w & 1)][i] += lev * b[(size_t) ((p - len - half) & mask)];
            }
        }
        // ---- the rest: sixteen lines
        float o[kLines][kMax];
        for (int j = 0; j < kLines; ++j)
        {
            auto& d = line[(size_t) j]; float* y = o[j];
            if (j % 4 == 0 && moving > 1.0e-3)
            {
                double& ph = phase[(size_t) j]; ph += n * (0.45 + 0.11 * j / 4) / fs; if (ph >= 1.0) ph -= 1.0;
                const double a0 = shift[(size_t) j], a1 = moving * 0.0011 * fs * (1.0 + std::sin (2.0 * kPi * ph)); shift[(size_t) j] = a1;
                for (int i = 0; i < n; ++i)
                {
                    const double p = at + i + size - length[(size_t) j] + a0 + (a1 - a0) * (i + 1) / n; const int k = (int) p; const float f = (float) (p - k);
                    const float m1 = d[(size_t) ((k - 1) & mask)], x0 = d[(size_t) (k & mask)], x1 = d[(size_t) ((k + 1) & mask)], x2 = d[(size_t) ((k + 2) & mask)];
                    const float c1 = 0.5f * (x1 - m1), c2 = m1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - m1) + 1.5f * (x0 - x1); y[i] = ((c3 * f + c2) * f + c1) * f + x0;
                }
            }
            else copy (y, d, at - length[(size_t) j], n);
            auto& q = spread[(size_t) j]; float old[kMax]; copy (old, q, at - spreadLen[(size_t) j], n); static constexpr float g = 0.55f;
            for (int i = 0; i < n; ++i) { const float v = y[i] + g * old[i]; q[(size_t) ((at + i) & mask)] = v; y[i] = old[i] - g * v; }
            low[(size_t) j].run (y, n); high[(size_t) j].run (y, n); air2[(size_t) j].run (y, n);
            const float k = keep[(size_t) j]; for (int i = 0; i < n; ++i) y[i] *= k;
        }
        float feed[2][kMax]; for (int c = 0; c < 2; ++c) copy (feed[c], spoken[(size_t) c], at - lateAt, n);
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            body += slide * (bodyWanted - body); float a = 0, b = 0;
            for (int j = 0; j < kLines; ++j) { a += kEar[0][j] * o[j][i]; b += kEar[1][j] * o[j][i]; }
            out[0][i] += (float) body * a; out[1][i] += (float) body * b; sum = std::max (sum, (double) std::abs (body * a));
        }
        tail = std::max (sum, tail * std::exp (-n / (0.05 * fs)));
        for (int h = 1; h < kLines; h *= 2) for (int j = 0; j < kLines; j += 2 * h) for (int k = j; k < j + h; ++k) for (int i = 0; i < n; ++i) { const float a = o[k][i], b = o[k + h][i]; o[k][i] = a + b; o[k + h][i] = a - b; }
        for (int j = 0; j < kLines; ++j) for (int i = 0; i < n; ++i) line[(size_t) j][(size_t) ((at + i) & mask)] = 0.25f * (o[j][i] + ((j & 1) ? feed[1][i] : feed[0][i]) * kMouth[j]) + 1.0e-20f;
        // ---- microphones and preamplifiers
        for (int c = 0; c < 2; ++c)
        {
            auto& s = side[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                double v = s.ear[1].process (s.ear[0].process (norm * out[c][i]));
                v = -s.tube.process (kInto * v) / (kInto * std::abs (gain())); v = s.dc.highPass (v); v = s.iron[1].process (s.iron[0].process (v)); io[c][i] = (float) v;
            }
        }
        for (int i = 0; i < n; ++i) { shut = std::clamp (shut + door, 0.0, 1.0); l[i] *= (float) shut; r[i] *= (float) shut; }
        at = (at + n) & mask;
    }
    double ringing() const { return tail * norm; }                                       // how loud the late sound is

private:
    static constexpr int kLines = 16, kNear = 96;
    struct Size { double x, y, z, clutter, flutter; };                                    // metres; square metres of open window; how bare its walls face each other
    static constexpr Size kRoom[kRooms] { { 3.4, 2.6, 2.7, 1.3, 0.9 }, { 5.8, 4.1, 2.9, 0.7, 0.35 }, { 25.0, 12.5, 5.6, 30.0, 0.8 } };
    static constexpr float kEar[2][kLines] { { 1, -1, 1, 1, -1, 1, 1, -1, 1, 1, -1, -1, 1, -1, -1, 1 }, { 1, 1, -1, 1, 1, 1, -1, -1, -1, 1, 1, -1, 1, 1, 1, 1 } };
    static constexpr float kMouth[kLines] { 1, 1, -1, 1, 1, -1, -1, -1, 1, 1, 1, -1, -1, 1, -1, 1 };
    static constexpr double kSpace[kLines] { 1.000, 1.093, 1.171, 1.283, 1.379, 1.487, 1.601, 1.709, 1.823, 1.951, 2.063, 2.203, 2.333, 2.477, 2.633, 2.791 };
    static constexpr double kInto = 0.25;                                                // volts at the grid for full scale

    struct Filter
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void take (const Biquad& q) { b0 = (float) q.b0; b1 = (float) q.b1; b2 = (float) q.b2; a1 = (float) q.a1; a2 = (float) q.a2; }
        void run (float* x, int n) { float u = z1, v = z2; for (int i = 0; i < n; ++i) { const float in = x[i], y = b0 * in + u; u = b1 * in - a1 * y + v; v = b2 * in - a2 * y; x[i] = y; } z1 = u; z2 = v; }
    };
    struct Side
    {
        Biquad cut[4], box[4], ear[2], iron[2]; TriodeStage tube; OnePole dc;
        std::array<Biquad*, 12> all() { return { &cut[0], &cut[1], &cut[2], &cut[3], &box[0], &box[1], &box[2], &box[3], &ear[0], &ear[1], &iron[0], &iron[1] }; }
    };
    struct Image { int d; float g; };
    using Images = std::array<std::array<std::array<Image, kNear>, 2>, 2>;                // [microphone][loudspeaker]

    static double power8 (double v) { v *= v; v *= v; return v * v; }
    double driven() const { return std::pow (10.0, (-14.0 + 36.0 * want.send) / 20.0); }
    double gain() const { return side[0].tube.gain(); }
    void copy (float* y, const std::vector<float>& d, int from, int n) const
    {
        const int a = from & mask, first = std::min (n, size - a); std::copy_n (d.data() + a, first, y); if (first < n) std::copy_n (d.data(), n - first, y + first);
    }
    void heard (const Images& set, float (&out)[2][kMax], int n) const
    {
        for (int m = 0; m < 2; ++m) for (int s = 0; s < 2; ++s)
        {
            const float* d = spoken[(size_t) s].data();
            for (const auto& t : set[(size_t) m][(size_t) s])
            {
                const int a = (at - t.d) & mask, first = std::min (n, size - a); const float g = t.g; float* y = out[m];
                for (int i = 0; i < first; ++i) y[i] += g * d[a + i];
                for (int i = first; i < n; ++i) y[i] += g * d[i - first];
            }
        }
    }
    void update()
    {
        const auto& a = want; auto& b = have;
        if (a.bass != b.bass || a.top != b.top || a.tiles != b.tiles || a.steam != b.steam || a.decay != b.decay || a.ripple != b.ripple)
        {
            const bool other = a.tiles != b.tiles; const double mics = b.mics; b = a; b.mics = mics; tune(); if (other) moved = true;
        }
        if (a.mics != b.mics) { b.mics = a.mics; moved = true; }
        if (moved && mix >= 1.0) { moved = false; now = next; images (next); mix = 0.0; }
    }
    void tune()
    {
        const auto& p = have; const auto& r = kRoom[p.room]; const double V = r.x * r.y * r.z;
        for (auto& s : side)
        {   // 24 dB per octave each
            const double hp = 30.0 * std::pow (800.0 / 30.0, p.bass), lp = 2000.0 * std::pow (11.0, p.top);
            s.cut[0].setHighPass (fs, hp, 0.541); s.cut[1].setHighPass (fs, hp, 1.307); s.cut[2].setLowPass (fs, lp, 0.541); s.cut[3].setLowPass (fs, lp, 1.307);
            s.box[0].setHighPass (fs, 72.0, 0.8); s.box[1].setPeak (fs, 2600.0, 0.9, 3.5); s.box[2].setPeak (fs, 420.0, 0.8, -1.5); s.box[3].setLowPass (fs, 16000.0, 0.7);
            s.ear[0].setPeak (fs, 9000.0, 0.8, 3.0); s.ear[1].setLowPass (fs, 20000.0, 0.7); s.iron[0].setHighPass (fs, 22.0, 0.7); s.iron[1].setLowPass (fs, 18500.0, 0.7);
        }
        double rt[kBands]; for (int b = 0; b < kBands; ++b) rt[b] = seconds (p, b);
        // the lines begin where the 96 images end: that many have arrived after the time of a sphere that holds them
        const double reach = std::cbrt (kNear * V * 3.0 / (4.0 * kPi)) / 343.0, shortest = std::clamp (0.75 * reach, 0.011, 0.055); double total = 0.0;
        for (int j = 0; j < kLines; ++j)
        {
            length[(size_t) j] = (int) (kSpace[j] * shortest * fs) | 1; spreadLen[(size_t) j] = std::max (kMax + 1, (int) (length[(size_t) j] * (0.11 + 0.013 * ((j * 7) % 16))) | 1);
            const double secs = (length[(size_t) j] + spreadLen[(size_t) j]) / fs; total += secs * fs; double dB[kBands]; for (int b = 0; b < kBands; ++b) dB[b] = -60.0 * secs / rt[b];
            keep[(size_t) j] = (float) std::pow (10.0, dB[1] / 20.0); Biquad q;
            q.setLowShelf (fs, 300.0, dB[0] - dB[1]); low[(size_t) j].take (q); q.setHighShelf (fs, 2500.0, dB[2] - dB[1]); high[(size_t) j].take (q); q.setHighShelf (fs, 7500.0, dB[3] - dB[2]); air2[(size_t) j].take (q);
        }
        lateAt = std::max (0, (int) ((reach - shortest) * fs)); ripples = p.ripple;
        // images give 4 pi c / V of energy per second; so must the lines (each side feeds eight of them with 1/4)
        const double fall = std::pow (10.0, -3.0 * reach / rt[1]), flow = 4.0 * kPi * 343.0 / V / fs;
        bodyWanted = fall * std::sqrt (flow * total / (8.0 / 16.0 * kLines));
        const double dims[3] { r.x, r.y, r.z };
        for (int w = 0; w < 3; ++w)
        {
            flutterLen[w] = std::min (size - kMax - 1, (int) (1.37 * 2.0 * dims[w] / 343.0 * fs) + kMax) * 100 / 137; flutterKeep[w] = (float) (r.flutter * (0.55 + 0.42 * p.tiles) * std::min (1.0, 0.75 + 0.5 * p.decay));
            flutterLevel[w] = (float) (0.55 * r.flutter * p.tiles / (2.0 * dims[w]) * (w == 2 ? 0.5 : 1.0));
        }
        // as loud from room to room; half as much louder when it lasts longer
        Params rest; rest.room = p.room; auto energy = [&] (double t) { return 4.0 * kPi * 343.0 / V * t / 13.8 * 2.0; };
        norm = 1.7 / std::sqrt (std::sqrt (energy (rt[1]) * energy (seconds (rest, 1))));
    }
    // where things are, then every mirror image near enough, the nearest 96
    void images (Images& set) const
    {
        const auto& r = kRoom[have.room]; const double along = 0.24 + 0.63 * have.mics, apart = std::min (0.28 * r.y, 1.7); struct Point { double x, y, z; };
        const Point mouth[2] { { 0.13 * r.x, 0.5 * r.y - 0.23 * r.y, 0.41 * r.z }, { 0.15 * r.x, 0.5 * r.y + 0.25 * r.y, 0.44 * r.z } }, ear[2] { { along * r.x, 0.47 * r.y - apart, 0.57 * r.z }, { (along - 0.03) * r.x, 0.47 * r.y + apart, 0.61 * r.z } };
        const double back = std::sqrt (1.0 - (0.02 + 0.05 * (1.0 - have.tiles)));
        std::vector<std::pair<double, double>> all;
        for (int m = 0; m < 2; ++m) for (int s = 0; s < 2; ++s)
        {
            all.clear(); static constexpr int N = 5;
            for (int i = -N; i <= N; ++i) for (int j = -N; j <= N; ++j) for (int k = -N; k <= N; ++k) for (int u = 0; u < 8; ++u)
            {
                const int a = u & 1, b = (u >> 1) & 1, c = u >> 2, order = std::abs (2 * i - a) + std::abs (2 * j - b) + std::abs (2 * k - c);
                const double x = 2 * i * r.x + (a ? -1 : 1) * mouth[s].x - ear[m].x, y = 2 * j * r.y + (b ? -1 : 1) * mouth[s].y - ear[m].y, z = 2 * k * r.z + (c ? -1 : 1) * mouth[s].z - ear[m].z;
                const double d = std::sqrt (x * x + y * y + z * z); double g = std::pow (back, order) / std::max (0.3, d);
                if (order == 0) g *= 0.35 + 0.4 * (1.0 - have.mics);                       // the loudspeaker looks at the wall
                all.push_back ({ d, g });
            }
            std::partial_sort (all.begin(), all.begin() + kNear, all.end());
            for (int t = 0; t < kNear; ++t) set[(size_t) m][(size_t) s][(size_t) t] = { std::min (size - kMax - 1, (int) std::lround (all[(size_t) t].first / 343.0 * fs)), (float) all[(size_t) t].second };
        }
    }

    double fs = 96000.0, slide = 0.001, waited = 0.0, level = 1.0, mix = 1.0, body = 0.0, bodyWanted = 0.0, norm = 1.0, moving = 0.0, ripples = 0.0, shut = 1.0, tail = 0.0;
    int size = 8, mask = 7, at = 0, lateAt = 0; bool moved = false;
    Params want, have; std::array<Side, 2> side; Images now {}, next {};
    std::vector<float> spoken[2], tape[2], bounce[3]; std::array<std::vector<float>, kLines> line, spread;
    std::array<int, kLines> length {}, spreadLen {}; std::array<float, kLines> keep {}; std::array<Filter, kLines> low, high, air2; std::array<double, kLines> phase {}, shift {};
    int flutterLen[3] { 100, 100, 100 }; float flutterKeep[3] {}, flutterLevel[3] {}; std::array<float, 3> soft {};
};
} // namespace decade
