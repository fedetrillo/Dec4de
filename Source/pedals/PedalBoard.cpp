#include "PedalDef.h"
const PedalConfig& pedalConfig()
{
    static auto gold = [] (float v, float t, float b, bool high) { return SlotSetting { pedalGold51, true, { { v, t, b }, { high } } }; };
    static auto hug = [] (float v, float s, float t, bool tone = true) { return SlotSetting { pedalRiffsHug, true, { { v, s, t }, { tone } } }; };
    static auto oct = [] (float dry, float up, float d1, float d2) { return SlotSetting { pedalOctaFuzz, true, { { dry, up, d1, d2, 6, 5, 0, 6 }, { true, false } } }; };
    static auto bend = [] (float s, float v, float t) { return SlotSetting { pedalToneBender, true, { { s, v, t }, {} } }; };
    static auto rat = [] (float d, float f, float v, bool turbo = false, bool dirty = false) { return SlotSetting { pedalRat, true, { { d, f, v }, { turbo, dirty } } }; };
    static auto scream = [] (float d, float t, float l) { return SlotSetting { pedalScreamer, true, { { d, t, l }, {} } }; };
    static const PedalConfig c { "ZURR4 P3D4LS", 5, 0, {
        { "All Three",     { oct (10, 0, 6, 0), hug (5, 6, 5), gold (6, 5, 10, true) }, -1 },
        { "Gold Push",     { gold (7.5f, 6, 10, true) }, 0 },
        { "Hug Into Gold", { hug (4, 7, 5), gold (7, 5.5f, 10, true) }, -2.5f },
        { "Double Gold",   { gold (6.5f, 6, 10, true), gold (8, 5, 9, false) }, 5 },
        { "Sub Riff",      { oct (8, 0, 8, 3), hug (6, 8, 4) }, 1 },
        { "Octave Up",     { oct (7, 7, 0, 0), gold (10, 5, 10, false) }, 4 },
        { "Empty Board",   {} },
        { "Bent Tone",     { bend (7, 5, 5) }, -2.2f },
        { "Bender Into Gold", { bend (4, 5, 4), gold (6, 6, 10, true) }, -5 },
        { "Low Bender",    { oct (8, 0, 7, 0), bend (8, 5, 3) }, -2 },
        { "Rodent",        { rat (6, 4, 5) }, -2.7f },
        { "Turbo Into Gold", { rat (4, 3, 4, true), gold (6, 5, 10, true) }, -9.3f },
        { "Dirty Octave",  { oct (8, 0, 6, 0), rat (7, 5, 6, false, true) }, -1.6f },
        { "Mid Push",      { scream (3, 5, 8) }, 0.8f },
        { "Screamer Into Rodent", { scream (3, 6, 7), rat (4, 5, 5) }, -2 },
        { "Full House",    { oct (10, 0, 5, 0), scream (4, 5, 7), bend (3, 5, 5), rat (2, 4, 4), gold (6, 5, 10, true) }, -2 } } };
    return c;
}
