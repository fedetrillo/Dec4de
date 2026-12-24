#pragma once
// Fill.h - TR31NT4's fills: the last part of a bar, made out of the pattern that plays. The same seed gives the same fill, and nothing is allocated:
// the audio thread makes them as the bar arrives.
//   what comes out is the whole bar: up to "from" it is the pattern's, and from there on, the fill
#include "Pattern.h"

namespace drum
{
struct Bar { int from = 0, to = 16, steps = 16; };      // of the pattern, and how many steps a bar of four beats has
// a pattern in bars; what is left over at the end, if it is short, belongs to the last one
inline int barsOf (int length, int steps) { return juce::jmax (1, (length + steps / 2) / steps); }
inline Bar barOf (int length, int steps, int index) { const int n = barsOf (length, steps), i = juce::jmin (index / steps, n - 1); return { i * steps, i == n - 1 ? length : (i + 1) * steps, steps }; }

struct FillAsk { int length = 1; double hot = 0.5; int style = 0; juce::uint32 pads = 0xfff; juce::int64 seed = 1; };      // length: a beat, half a bar, a bar; pads: the ones that sound

inline Pattern makeFill (const Pattern& p, Bar bar, const FillAsk& ask)
{
    enum { build = 0, toms, threes, stutter, gap, hats, kMotifs };
    static constexpr int kOdds[8][kMotifs] { { 3, 1, 1, 3, 3, 3 }, { 3, 1, 2, 4, 3, 1 }, { 2, 1, 2, 5, 2, 1 }, { 2, 1, 3, 4, 4, 1 }, { 4, 2, 5, 3, 1, 1 }, { 3, 3, 3, 4, 2, 0 }, { 2, 5, 5, 1, 1, 1 }, { 5, 6, 2, 1, 1, 0 } };      // by style
    juce::Random r (ask.seed * 7919 + 17); for (int i = 0; i < 4; ++i) r.nextInt();
    Pattern f; f.length = juce::jlimit (1, kSteps, bar.to - bar.from); const int beat = juce::jmax (1, bar.steps / 4), len = ask.length >= 2 ? f.length : juce::jmin (f.length, ask.length == 1 ? 2 * beat : beat), from = f.from = f.length - len; const double hot = juce::jlimit (0.0, 1.0, ask.hot);
    for (size_t k = 0; k < kPads; ++k) for (int i = 0; i < f.length; ++i) f.tracks[k][(size_t) i] = p.tracks[k][(size_t) (bar.from + i)];
    const auto was = f.tracks; auto can = [&ask] (int k) { return ((ask.pads >> k) & 1) != 0; }; auto chance = [&r] (double x) { return r.nextDouble() < x; };

    // ---- who leads: the snare or the clap this pattern leans on
    int lead = -1, most = -1; for (int k : { 2, 4, 3 }) { if (! can (k)) continue; int n = 0; for (int i = 0; i < p.length; ++i) if (const auto& h = p.tracks[(size_t) k][(size_t) i]; h.on) n += h.vel; if (n > most) { most = n; lead = k; } }
    if (lead < 0) for (int k : { 1, 5, 7, 9, 0, 6 }) if (lead < 0 && can (k)) lead = k; if (lead < 0) lead = 2;
    int line[5] {}, voices = 0; for (int k : { 9, 7, 5 }) if (can (k)) line[voices++] = k; if (voices == 0) { line[voices++] = lead; if (can (4) && lead != 4) line[voices++] = 4; if (can (1)) line[voices++] = 1; }
    const bool kick = can (0); const int other = can (4) && lead != 4 ? 4 : can (2) && lead != 2 ? 2 : lead;

    int motif = 0; { const auto& o = kOdds[juce::jlimit (0, 7, ask.style)]; int sum = 0; for (int m = 0; m < kMotifs; ++m) sum += o[m]; int x = r.nextInt (sum); while (x >= o[motif]) x -= o[motif++]; }
    if (motif == stutter) { int n = 0; for (size_t k : { 0u, 1u, 2u, 3u, 4u, 5u, 7u, 9u }) for (int i = 0; i < f.length; ++i) n += was[k][(size_t) i].on; if (n < 3) motif = build; } if (motif == gap && len < 2 * beat) motif = toms; if (motif == hats && ! can (10)) motif = build;

    auto put = [&f, from] (int k, int i, double vel, int hits = 1) { auto& h = f.tracks[(size_t) k][(size_t) (from + i)]; const auto bend = h.bend; const int was2 = h.on ? h.vel : 0; h = {}; h.on = true; h.vel = (juce::int8) juce::jlimit (28, 127, juce::jmax (was2, juce::roundToInt (vel))); h.hits = (juce::int8) hits; h.bend = bend; };
    // how much a place of the beat asks for a hit
    auto weight = [&] (int i) { const int q = (from + i) % beat; if (q == 0) return 1.0; if (beat % 2 == 0 && q % (beat / 2) == 0) return 0.72; if (beat <= 4 || q % (beat / 4) == 0) return 0.40; return 0.12; };
    auto wants = [&] (int i, double x) { const double w = weight (i); return w >= 1.0 ? x > 0 || chance (0.8) : chance (w * (0.45 + 0.95 * x) + 0.25 * x * i / len - 0.18 * (1.0 - x)); };
    auto swell = [&] (int i) { return 66 + 42.0 * (i + 1) / len + 12.0 * (weight (i) >= 1.0) - 14.0 * (weight (i) < 0.5) + r.nextInt (9) - 4; };

    // ---- what stays of the pattern under it: its kick and what keeps the time; the rest makes room
    for (int k = 0; k < kPads; ++k) for (int i = 0; i < len; ++i)
    {
        auto& h = f.tracks[(size_t) k][(size_t) (from + i)]; if (! h.on) continue; const bool time = k == 6 || k == 8 || k == 10, strong = weight (i) >= 1.0;
        if (motif == stutter || (motif == gap && i > 0)) h = {}; else if (k == 0) { if (! strong && chance (0.4 * hot)) h = {}; } else if (time) { if (chance (strong ? 0.25 * hot : 0.7 * hot) || (motif == hats && k == 6)) h = {}; } else if (k != 11) h = {};
    }
    if (motif == build || motif == hats) for (int i = 0; i < len; ++i)
    {
        const auto& mine = was[(size_t) lead][(size_t) (from + i)]; if (mine.on && mine.vel > 90) put (lead, i, mine.vel);      // its accents stay where they are
        if (motif == hats && weight (i) > 0.6 && weight (i) < 1.0) put (10, i, 92 + r.nextInt (16)); if (wants (i, motif == hats ? 0.7 * hot : hot)) put (lead, i, motif == hats && weight (i) < 1.0 ? swell (i) - 26 : swell (i));
    }
    else if (motif == toms)
        for (int i = 0; i < len; ++i)
        {
            if (! wants (i, 0.15 + 0.85 * hot)) continue; const int parts = voices + (len > beat ? 1 : 0), at = juce::jmin (parts - 1, i * parts / len); put (len > beat ? (at == 0 ? lead : line[at - 1]) : line[at], i, swell (i) + 4); if (kick && weight (i) >= 1.0 && chance (0.6)) put (0, i, 100);
        }
    else if (motif == threes)
    {
        const int start = r.nextInt (2) * 2; for (int i = 0; i < len; ++i)
        {
            const int g = (i + start) % 8; const bool head = g == 0 || g == 3 || g == 6; if (head) { const bool low = kick && chance (0.45); put (low ? 0 : line[r.nextInt (voices)], i, 98 + r.nextInt (20)); if (! low && kick && i == 0) put (0, i, 104); } else if (chance (0.15 + 0.85 * hot)) put (g % 3 == 1 ? lead : other, i, 58 + 34.0 * i / len + r.nextInt (14));
        }
    }
    else if (motif == stutter)      // a piece of itself, again and again, shorter each time
    {
        int src = 0, best = -1; const int whole = juce::jmin (beat, f.length); for (int s = 0; s + whole <= f.length; s += juce::jmax (1, beat / 2)) { int n = r.nextInt (3); for (size_t k = 0; k < kPads; ++k) for (int i = 0; i < whole; ++i) if (was[k][(size_t) (s + i)].on) n += k == (size_t) lead ? 4 : k == 0 ? 2 : 1; if (n > best) { best = n; src = s; } }
        int size = whole; if (chance (hot)) size = juce::jmax (1, size * 3 / 4); for (int i = 0, at = 0; i < len; ++i, ++at)
        {
            if (at >= size) { at = 0; const double done = (double) i / len; size = done >= 0.75 && hot > 0.3 ? juce::jmax (1, beat / 4) : done >= 0.5 ? juce::jmax (1, beat / 2) : size; }
            for (size_t k = 0; k < kPads; ++k) if (auto h = was[k][(size_t) (src + at)]; h.on) { h.vel = (juce::int8) juce::jlimit (28, 127, juce::roundToInt (h.vel * (0.72 + 0.36 * (i + 1) / len))); h.chance = 10; f.tracks[k][(size_t) (from + i)] = h; }
        }
    }
    else      // gap: nothing, and then all at once
    {
        const int back = juce::jmax (beat, len / 2 - (chance (0.5) ? 0 : beat / 2)), start = len - juce::jmin (len, back); if (kick) put (0, 0, 118); if (hot > 0.5 && can (11) && was[11][(size_t) from].on) put (11, 0, 100);
        for (int i = start; i < len; ++i) if (i == start || wants (i, 0.3 + 0.7 * hot)) { const int at = (i - start) * (voices + 1) / juce::jmax (1, len - start); put (at == 0 ? lead : line[juce::jmin (voices, at) - 1], i, swell (i) + 6); }
    }

    // ---- the way out: something always pushes into the next bar, and the last steps may roll
    auto newAt = [&] (int i) { int n = 0; for (size_t k = 0; k < kPads; ++k) if (k != 6 && k != 8) n += f.tracks[k][(size_t) (from + i)].on; return n; };
    if (len > 1 && newAt (len - 1) == 0 && (hot > 0.25 || newAt (len - 2) == 0)) put (motif == toms ? line[voices - 1] : lead, len - 1, swell (len - 1)); if (len == 1) put (lead, 0, 112);
    for (int i = juce::jmax (0, len - juce::jmax (1, beat / 2)); i < len; ++i) for (int k : { lead, line[0], line[voices - 1] }) if (auto& h = f.tracks[(size_t) k][(size_t) (from + i)]; h.on && h.hits == 1 && chance (0.55 * hot * hot + 0.08)) h.hits = (juce::int8) (beat <= 4 && chance (0.35 * hot) ? 3 : 2);
    // never the pattern as it was
    bool same = true; for (size_t k = 0; k < kPads; ++k) for (int i = 0; i < len; ++i) same = same && f.tracks[k][(size_t) (from + i)] == was[k][(size_t) (from + i)]; if (same) for (int i = juce::jmax (0, len - 3); i < len; ++i) put (other, i, swell (i));
    return f;
}
// a fill in its bar: before it starts, the pattern's own steps
inline Pattern inBar (const Pattern& fill, const Pattern& p, Bar bar)
{
    Pattern q = fill; const int off = (bar.to - bar.from) - fill.length; for (size_t k = 0; k < kPads; ++k) for (int i = 0; i < juce::jmin (fill.from, fill.length); ++i) { const int at = bar.from + off + i; q.tracks[k][(size_t) i] = at >= 0 && at < p.length ? p.tracks[k][(size_t) at] : Hit(); } return q;
}
// how a bar starts after one: a crash and the kick, if they are not there
inline Hit landing (int pad) { Hit h; h.on = true; h.vel = pad == 11 ? 108 : 116; return h; }
}
