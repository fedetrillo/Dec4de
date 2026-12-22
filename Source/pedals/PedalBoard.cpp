#include "PedalDef.h"
const PedalConfig& pedalConfig()
{
    static auto gold = [] (float v, float t, float b, bool high) { return SlotSetting { pedalGold51, true, { { v, t, b }, { high } } }; };
    static auto hug = [] (float v, float s, float t, bool tone = true) { return SlotSetting { pedalRiffsHug, true, { { v, s, t }, { tone } } }; };
    static auto oct = [] (float dry, float up, float d1, float d2) { return SlotSetting { pedalOctaFuzz, true, { { dry, up, d1, d2, 6, 5, 0, 6 }, { true, false } } }; };
    static const PedalConfig c { "ZURR4 P3D4LS", 5, 0, {
        { "All Three",     { oct (10, 0, 6, 0), hug (5, 6, 5), gold (6, 5, 10, true) }, -1 },
        { "Gold Push",     { gold (7.5f, 6, 10, true) }, 0 },
        { "Hug Into Gold", { hug (4, 7, 5), gold (7, 5.5f, 10, true) }, -2.5f },
        { "Double Gold",   { gold (6.5f, 6, 10, true), gold (8, 5, 9, false) }, 5 },
        { "Sub Riff",      { oct (8, 0, 8, 3), hug (6, 8, 4) }, 1 },
        { "Octave Up",     { oct (7, 7, 0, 0), gold (10, 5, 10, false) }, 4 },
        { "Empty Board",   {} } } };
    return c;
}
