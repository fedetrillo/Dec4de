#pragma once
// Player.h - the arpeggiator and the player of steps of the synths, apart from any of them: keys go in, notes come out.
// It behaves as 2VC0's (whose rules these are), plus ONE KEY: every key pressed plays the next note of the pattern, whatever key it is.
//   per block:   set (settings, samples to a beat, the host's beat or nothing)
//   per sample:  keyDown / keyUp as they come, then tick()
#include "Bank.h"

namespace steps
{
enum Mode { off, up, down, upDown, shuffled, asPlayed, pattern, oneKey, kModes };
inline double beatsOf (int rate) { static constexpr double b[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 5, rate)]; }
inline juce::StringArray rateNames() { return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; }
inline juce::StringArray modeNames() { return { "Off", "Up", "Down", "Up-Down", "Random", "As Played", "Steps", "One Key" }; }

struct Settings { int mode = off, octaves = 1, chosen = 0; double stepBeats = 0.25, gate = 0.5, swing = 0.0; bool hold = false; };

class Player
{
public:
    struct Out      // what plays the notes. In mode "off" the keys go by themselves, and this hears nothing
    {
        virtual ~Out() = default;
        virtual void play (double note, float vel, bool accent, bool slides) = 0;       // slides: the one before goes on into it
        virtual void release() = 0;                                                     // the last one played
        virtual bool playing() const = 0;                                               // whether that one is still held
    };
    Player (Bank& b, Out& o) : bank (b), out (o) { held.reserve (kKeys); latched.reserve (kKeys); }

    void reset() { held.clear(); latched.clear(); stop(); count = -1; next = 0; }
    // inHost: the song is running and this follows it; beat: where it is at the start of the block
    void set (const Settings& s, double samplesPerBeat, bool inHost, double beat)
    {
        const int was = now.mode; now = s; stepLen = s.stepBeats * samplesPerBeat; gateLen = juce::jmax (8.0, stepLen * s.gate); follows = inHost; at = beat; perSample = 1.0 / samplesPerBeat;
        if (was != s.mode) { if (running || was == oneKey) out.release(); stop(); held.clear(); latched.clear(); next = 0; }
        if (! s.hold && running && held.empty() && s.mode != off) { latched.clear(); quit(); }        // HOLD let go
        if (! inHost && ! running) count = -1;
    }
    bool active() const { return now.mode != off; }

    void keyDown (int note, float vel)
    {
        forget (held, note); const bool first = held.empty(); if (held.size() < kKeys) held.push_back ({ note, vel });
        if (now.mode == oneKey) { nextNote (vel); return; }
        if (now.hold && first && armed) latched.clear();       // a new chord takes the place of the held one
        armed = false; forget (latched, note); if (latched.size() < kKeys) latched.push_back ({ note, vel });
        if (! running) { running = true; index = step = 0; dir = 1; pos = 0.0; hitIn = -1.0; slid = false; bank.running.store (true); advance(); if (follows) count = (juce::int64) std::floor (at / now.stepBeats); }
    }
    void keyUp (int note)
    {
        forget (held, note); if (now.mode == oneKey) { if (held.empty()) out.release(); return; }
        if (now.hold) { armed = armed || held.empty(); return; }
        forget (latched, note); if (latched.empty()) quit();
    }
    // ONE KEY from a button of its own, whatever the mode
    void single (float vel) { nextNote (vel); } void singleUp() { out.release(); if (! running) { bank.running.store (false); bank.nowStep.store (-1); } }
    void allOff() { held.clear(); latched.clear(); out.release(); stop(); }
    void tick()
    {
        const double beat = at; at += perSample; if (! running) return;
        bool due = false;
        if (follows)      // the grid of the song; the swing delays every other step
        {
            const double q = beat / now.stepBeats; const auto n = (juce::int64) std::floor (q); if (n != count && q - (double) n >= ((n & 1) != 0 ? now.swing * 0.5 : 0.0)) { count = n; due = true; }
        }
        else { pos += 1.0; const double len = stepLen * (1.0 + (odd ? -0.5 : 0.5) * now.swing); if (pos >= len) { pos -= len; odd = ! odd; due = true; } }
        if (due) advance();
        else if (hitIn > 0.0 && (hitIn -= 1.0) <= 0.0) { const bool last = --hitsLeft <= 0; hit(); offIn = last && current.slide ? -1.0 : juce::jmax (8.0, gateLen / current.hits); hitIn = last ? -1.0 : hitGap; slid = last && current.slide; }
        if (offIn > 0.0 && (offIn -= 1.0) <= 0.0) out.release();
    }
private:
    static constexpr size_t kKeys = 32; struct Key { int note; float vel; };
    static void forget (std::vector<Key>& v, int note) { for (auto it = v.begin(); it != v.end(); ++it) if (it->note == note) { v.erase (it); return; } }
    void stop() { running = false; offIn = hitIn = -1.0; slid = false; odd = false; bank.running.store (false); bank.nowStep.store (-1); }
    void quit() { out.release(); stop(); }
    void advance()
    {
        if (latched.empty()) return; if (now.mode == pattern) { advanceSteps(); return; }
        std::array<int, kKeys> n {}; int k = 0; for (auto& h : latched) n[(size_t) k++] = h.note; if (now.mode != asPlayed) std::sort (n.begin(), n.begin() + k);
        const int all = k * juce::jlimit (1, 4, now.octaves); const auto note = [&] (int i) { return n[(size_t) (i % k)] + 12 * (i / k); }; int pick = 0;
        if (now.mode == upDown && all > 1) { pick = index = juce::jlimit (0, all - 1, index); if (index + dir >= all || index + dir < 0) dir = -dir; index += dir; }
        else if (now.mode == shuffled) pick = dice.nextInt (all);
        else { index %= all; pick = now.mode == down ? all - 1 - index : index; index = (index + 1) % all; }
        out.play (note (pick), latched.back().vel, false, false); offIn = gateLen;
    }
    void hit()
    {
        const auto& p = bank.live[(size_t) which]; bool any = false; for (int i = 0; i < p.length; ++i) any = any || (p.steps[(size_t) i].kind == acid::Step::play && p.steps[(size_t) i].accent);
        const float v = latched.back().vel; out.play (latched.back().note + current.pitch(), any && ! current.accent ? 0.75f * v : v, current.accent, slid && out.playing()); slid = false;      // what has accents plays the rest softer
    }
    void advanceSteps()
    {
        if (step == 0 || step >= bank.live[(size_t) which].length) { step = 0; which = now.chosen; }       // another pattern waits for the end of this one
        const auto& p = bank.live[(size_t) which]; const int i = step; step = (i + 1) % p.length; const auto& s = p.steps[(size_t) i]; const bool goesOn = step != 0 && p.steps[(size_t) step].kind == acid::Step::tie;
        bank.nowStep.store (i); bank.nowPattern.store (which); hitIn = -1.0; hitsLeft = 0;
        if (s.kind == acid::Step::tie) { slid = out.playing() && s.slide; offIn = goesOn || s.slide || ! out.playing() ? -1.0 : gateLen; return; }
        if (s.kind == acid::Step::rest || dice.nextInt (10) >= s.chance) { out.release(); offIn = -1.0; slid = false; return; }
        current = s; hitsLeft = s.hits - 1; hitGap = stepLen / s.hits; hit(); offIn = hitsLeft > 0 ? juce::jmax (8.0, gateLen / s.hits) : s.slide || goesOn ? -1.0 : gateLen;
        if (hitsLeft > 0) hitIn = hitGap; else slid = s.slide;
    }
    void nextNote (float vel)       // ONE KEY: the notes one after another, each as long as its key is down. Rests do not count
    {
        const auto& p = bank.live[(size_t) now.chosen]; if (next >= p.length) next = 0;
        for (int i = 0; i < p.length; ++i) { const int k = (next + i) % p.length; const auto& s = p.steps[(size_t) k]; if (s.kind != acid::Step::play) continue; next = k + 1; bank.nowStep.store (k); bank.nowPattern.store (now.chosen); bank.running.store (true); out.play (60 + s.pitch(), vel, s.accent, false); return; }
    }

    Bank& bank; Out& out; Settings now; std::vector<Key> held, latched; bool armed = false, running = false, follows = false, slid = false, odd = false; juce::Random dice;
    int index = 0, dir = 1, step = 0, which = 0, hitsLeft = 0, next = 0; juce::int64 count = -1; acid::Step current;
    double stepLen = 6000.0, gateLen = 3000.0, at = 0.0, perSample = 0.0, pos = 0.0, offIn = -1.0, hitIn = -1.0, hitGap = 0.0;
};
}
