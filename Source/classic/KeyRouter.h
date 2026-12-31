#pragma once
// KeyRouter.h - one keyboard for two manuals: which of them hears each key. No sound here, and nothing of the DAW: tests/render_classic.cpp plays it dry.
//   BOTH    every key plays the two            SPLIT   the keys below the split play the lower, the rest the upper
//   UPPER / LOWER   only that one              two channels: channel 1 is the upper and channel 2 the lower, whatever the mode
//   HOLD    the lower keeps its last chord until the next one. In BOTH only chords of three keys or more reach the lower, and it keeps them:
//           what is played over them, a note or two at a time, is for the upper alone
//   A key pressed in the window names its manual (screenUpper, screenLower instead of a channel), and only that one hears it
//   The arpeggiator and the steps can have the keys of either manual (or of both), and play that one instead of them
#include <array>
#include <cstdint>

namespace classic
{
enum Keys { both, split, upper, lower };
constexpr int screenUpper = 101, screenLower = 102;

class KeyRouter
{
public:
    struct Sink      // what hears it. manual: 0 upper, 1 lower
    {
        virtual ~Sink() = default;
        virtual void keyOn (int manual, int key, float vel) = 0; virtual void keyOff (int manual, int key) = 0;
        virtual void stepsOn (int key, float vel) = 0; virtual void stepsOff (int key) = 0;
    };
    struct Settings { int mode = both, splitAt = 60; bool hold = false, twoChannels = false; int steps = 0; };      // steps: which manuals they play, 1 upper, 2 lower, 3 both; 0: they are off

    explicit KeyRouter (Sink& s) : sink (s) {}
    void set (const Settings& s)
    {
        const bool other = s.mode != now.mode || s.twoChannels != now.twoChannels || s.steps != now.steps || s.splitAt != now.splitAt;
        if (other) { const auto was = keys; letGo(); now = s; for (int k = 0; k < 128; ++k) if (was[(size_t) k].down) down (k, was[(size_t) k].vel, was[(size_t) k].channel); }      // what is down goes on in its new place
        else if (now.hold && ! s.hold) { now = s; for (int k = 0; k < 128; ++k) if (latched[(size_t) k] && ! keys[(size_t) k].low) lowOff (k); } else now = s;
    }
    void keyDown (int k, float vel, int channel) { if (k < 0 || k > 127) return; if (keys[(size_t) k].down) up (k); keys[(size_t) k].wait = false; down (k, vel, channel); }
    void keyUp (int k) { if (k < 0 || k > 127 || ! keys[(size_t) k].down) return; if (pedal) keys[(size_t) k].wait = true; else up (k); }
    void sustain (bool on) { pedal = on; if (! on) for (int k = 0; k < 128; ++k) if (keys[(size_t) k].wait) up (k); }
    void allOff() { pedal = false; letGo(); }
    bool holding() const { for (bool b : latched) if (b) return true; return false; }

private:
    struct Key { bool down = false, wait = false, high = false, low = false; float vel = 0.0f; int channel = 1; };
    bool toUpper (int k, int channel) const { return channel > 16 ? channel == screenUpper : now.twoChannels ? channel != 2 : now.mode == both || now.mode == upper || (now.mode == split && k >= now.splitAt); }
    bool toLower (int k, int channel) const { return channel > 16 ? channel == screenLower : now.twoChannels ? channel == 2 : now.mode == both || now.mode == lower || (now.mode == split && k < now.splitAt); }
    bool chordsOnly (int channel) const { return channel <= 16 && now.hold && now.mode == both && ! now.twoChannels; }

    void down (int k, float vel, int channel)
    {
        auto& key = keys[(size_t) k]; key.down = true; key.vel = vel; key.channel = channel;
        // the two hear the steps: they are one player, and it takes the key once
        if (toUpper (k, channel) && ! ((now.steps & 1) != 0 && (now.steps & 2) != 0 && toLower (k, channel))) { key.high = true; if ((now.steps & 1) != 0) sink.stepsOn (k, vel); else sink.keyOn (0, k, vel); }
        if (! toLower (k, channel)) return; if (! chordsOnly (channel)) { takeLow (k); return; }
        int n = 0; for (auto& q : keys) n += q.down && ! q.wait; if (n >= 3) for (int i = 0; i < 128; ++i) if (keys[(size_t) i].down && ! keys[(size_t) i].wait && ! keys[(size_t) i].low) takeLow (i);
    }
    void takeLow (int k)
    {
        auto& key = keys[(size_t) k]; bool any = false; for (auto& q : keys) any = any || q.low;
        const bool fresh = now.hold && ! any, had = latched[(size_t) k]; key.low = true; latched[(size_t) k] = true;
        if (! had) { if ((now.steps & 2) != 0) sink.stepsOn (k, key.vel); else sink.keyOn (1, k, key.vel); }
        if (fresh) for (int i = 0; i < 128; ++i) if (i != k && latched[(size_t) i]) lowOff (i);      // a new chord takes the place of the held one, without a hole between them
    }
    void lowOff (int k) { latched[(size_t) k] = false; if ((now.steps & 2) != 0) sink.stepsOff (k); else sink.keyOff (1, k); }
    void up (int k)
    {
        auto& key = keys[(size_t) k]; if (key.high) { if ((now.steps & 1) != 0) sink.stepsOff (k); else sink.keyOff (0, k); }
        const bool low = key.low; key = {}; if (low && ! now.hold) lowOff (k);
    }
    void letGo() { for (int k = 0; k < 128; ++k) { if (keys[(size_t) k].down) up (k); if (latched[(size_t) k]) lowOff (k); } }

    Sink& sink; Settings now; std::array<Key, 128> keys {}; std::array<bool, 128> latched {}; bool pedal = false;      // latched: what the lower has down
};
}
