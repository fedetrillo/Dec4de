#include "PedalDef.h"
const PedalConfig& pedalConfig()
{
    static auto gold = [] (float v, float t, float b, bool high) { return SlotSetting { pedalGold51, true, { { v, t, b }, { high } } }; };
    static auto hug = [] (float v, float s, float t, bool tone = true) { return SlotSetting { pedalRiffsHug, true, { { v, s, t }, { tone } } }; };
    static auto oct = [] (float dry, float up, float d1, float d2) { return SlotSetting { pedalOctaFuzz, true, { { dry, up, d1, d2, 6, 5, 0, 6 }, { true, false } } }; };
    static auto bend = [] (float s, float v, float t) { return SlotSetting { pedalToneBender, true, { { s, v, t }, {} } }; };
    static auto rat = [] (float d, float f, float v, bool turbo = false, bool dirty = false) { return SlotSetting { pedalRat, true, { { d, f, v }, { turbo, dirty } } }; };
    static auto scream = [] (float d, float t, float l) { return SlotSetting { pedalScreamer, true, { { d, t, l }, {} } }; };
    static auto face = [] (float v, float f, float b, bool chaos = true) { return SlotSetting { pedalFuzzFace, true, { { v, f, b }, { chaos } } }; };
    static auto stack = [] (float b, float v, float t, float d, int gain, int sub, bool boost = false, bool first = false, bool drive = true)
        { return SlotSetting { pedalRockStack, true, { { b, v, t, d }, { gain == 1, gain == 2, sub == 1, sub == 2, first, boost, drive } } }; };
    static auto trench = [] (float f, float t, float v) { return SlotSetting { pedalTrench, true, { { f, t, v }, {} } }; };
    static auto orbit = [] (float s, float d, bool fast) { return SlotSetting { pedalOrbit, true, { { s, d }, { fast } } }; };
    static auto wave = [] (float o, float i) { return SlotSetting { pedalWaveCutter, true, { { o, i }, {} } }; };
    static auto wasp = [] (float g, float e) { return SlotSetting { pedalWasp, true, { { g, e }, {} } }; };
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
        { "Full House",    { oct (10, 0, 5, 0), scream (4, 5, 7), bend (3, 5, 5), rat (2, 4, 4), gold (6, 5, 10, true) }, -2 },
        { "Happy Face",    { face (5, 10, 10, false) }, 6.1f },
        { "Not Boring",    { face (5, 10, 2.5f) }, 0 },
        { "Face Into Screamer", { face (4, 8, 8), scream (3, 5, 6) }, 2.6f },
        { "Stack At Seven", { stack (3, 5, 5, 7, 1, 1) }, -4.6f },
        { "Stack Edge",    { stack (3, 6, 6, 2, 0, 0) }, 0.2f },
        { "Stack Deep Solo", { stack (1.5f, 4, 5, 8, 2, 2, true) }, -5.9f },
        { "Only The Boost", { stack (2.5f, 5, 5, 5, 1, 0, true, false, false) }, 1.5f },
        { "No Man's Land", { trench (8, 5, 5) }, -0.8f },
        { "Dark Trench",   { trench (4, 1.5f, 5) }, 2.4f },
        { "Trench And Sub", { oct (8, 0, 7, 0), trench (10, 7, 5) }, -2.7f },
        { "Slow Orbit",    { orbit (3, 10, false) }, 8 },
        { "Fast Orbit",    { orbit (3, 10, true) }, 8 },
        { "Orbiting Valve", { gold (7, 5.5f, 10, true), orbit (5, 9, false) }, 3.6f },
        { "Cut To Square", { wave (5, 9) }, -0.2f },
        { "Rough Edges",   { wave (9, 3.5f) }, 4.2f },
        { "Square Orbit",  { wave (5, 7), orbit (4, 8, true) }, 2.4f },
        { "Dying Battery", { wasp (7, 9) }, 0.8f },
        { "Wasp Sting",    { wasp (9, 6), gold (6, 5, 10, true) }, 3.6f },
        { "Wasp In Orbit", { wasp (7, 10), orbit (4, 10, false) }, -2.5f } } };
    return c;
}
