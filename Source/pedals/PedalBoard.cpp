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
    // sliders in the order of the panel, squelch last
    static auto synth = [] (float trig, float sub, float dry, float oct, float square, float delay, float res, float start, float stop, float rate, bool bass = false)
        { return SlotSetting { pedalSynth, true, { { trig, sub, dry, oct, square, delay, res, start, stop, rate, 3 }, { bass } } }; };
    enum Coil { interrupter, plasma, sparkGap };
    static auto tesla = [] (Coil coil, float power, float arc, float dist, float mix, float ontime = 4.7f, float rate = 6.2f, float track = 7, float dyn = 3, float bias = 4, float gap = 4, bool hz60 = false)
        { return SlotSetting { pedalTesla, true, { { power, arc, dist, mix, ontime, rate, track, dyn, bias, gap }, { coil == plasma, coil == sparkGap, hz60 } } }; };
    static auto oil = [] (float echo, float reverb, float direct, float time, float oilHeat, bool isLong, bool isShort) { return SlotSetting { pedalOilCan, true, { { echo, reverb, direct, time, oilHeat }, { isLong, isShort } } }; };
    static auto springs = [] (float direct, float reverb, float dwell, float tension, float kick, bool old = false) { return SlotSetting { pedalSprings, true, { { direct, reverb, dwell, tension, kick }, { old, false, false } } }; };
    static auto opto = [] (float sustain, float level, float blend = 0, bool full = false) { return SlotSetting { pedalOpto, true, { { sustain, level, blend }, { full } } }; };
    static auto slap = [] (float gain, float blend, float repeats = 0, int time = 1, bool filter = true) { return SlotSetting { pedalSlapBack, true, { { gain, blend, repeats }, { time == 0, time == 2, filter } } }; };      // time: 100, 65, 45
    static auto three = [] (float volume, float attack, float heat = 5) { return SlotSetting { pedalThreeVolt, true, { { volume, attack, heat }, {} } }; };
    static auto buzz = [] (float depth, float volume) { return SlotSetting { pedalBuzzTone, true, { { depth, volume }, {} } }; };
    static auto bop = [] (float pedal, float balance, float speed, float touch, bool fuzz, bool repeat) { return SlotSetting { pedalBopWah, true, { { pedal, balance, speed, touch }, { fuzz, repeat } } }; };
    static auto sub = [] (float direct, float octave, float track = 6, bool b = true) { return SlotSetting { pedalDiver, true, { { direct, octave, track }, { b } } }; };
    static auto throb = [] (float volume, float intensity, float speed, float lamp = 5, bool vibrato = false) { return SlotSetting { pedalThrob, true, { { volume, intensity, speed, lamp }, { vibrato } } }; };
    static const PedalConfig c { "ZURR4 P3D4LS", 5, 0, {
        { "Empty Board",   {} },      // what a new instance opens with
        { "All Three",     { oct (10, 0, 6, 0), hug (5, 6, 5), gold (6, 5, 10, true) }, -1 },
        { "Gold Push",     { gold (7.5f, 6, 10, true) }, 0 },
        { "Hug Into Gold", { hug (4, 7, 5), gold (7, 5.5f, 10, true) }, -2.5f },
        { "Double Gold",   { gold (6.5f, 6, 10, true), gold (8, 5, 9, false) }, 5 },
        { "Sub Riff",      { oct (8, 0, 8, 3), hug (6, 8, 4) }, 1 },
        { "Octave Up",     { oct (7, 7, 0, 0), gold (10, 5, 10, false) }, 4 },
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
        { "Wasp In Orbit", { wasp (7, 10), orbit (4, 10, false) }, -2.5f },
        { "Classic Synth", { synth (6, 7, 0, 0, 6, 0, 5, 9, 2, 5) }, 1.7f },
        { "Backwards Sweep", { synth (6, 4, 2, 0, 8, 0, 6, 1, 9, 4) }, -0.6f },
        { "Bowed Strings", { synth (6, 3, 7, 0, 0, 6, 2, 6.5f, 6.5f, 5) }, 5.7f },
        { "Bass Synth",    { synth (6, 8, 0, 0, 6, 0, 6, 8, 1.5f, 5, true) }, 1 },
        { "Zeus Lead",     { tesla (interrupter, 6, 4, 3, 10) }, -0.6f },
        { "Half Thunder",  { tesla (interrupter, 6, 4, 3, 5, 5, 6.2f, 7, 4) }, 4 },
        { "Burning Plasma", { tesla (plasma, 6, 7, 3, 10, 4.7f, 6.2f, 7, 3, 3) }, -3.4f },
        { "Mains Spark",   { tesla (sparkGap, 7, 4, 5, 10) }, -1.4f },
        { "Synth In A Storm", { synth (6, 6, 3, 0, 5, 0, 5, 8, 3, 5), tesla (interrupter, 6, 4, 3, 5) }, 2.6f },
        { "Sixties Slap",  { oil (7, 3.5f, 6, 5, 3, true, false) }, 3.6f },
        { "Liquid Chamber", { oil (8, 7, 5, 5, 6, true, true) }, 5 },
        { "Hot Oil Vibrato", { oil (10, 1, 0, 3, 10, false, true) }, 5 },
        { "Slow Tide",     { oil (8.5f, 6.5f, 5.5f, 8, 5, true, false) }, 3.6f },
        { "Runaway Can",   { oil (8, 8.6f, 5, 6.5f, 7, true, false) }, -9 },
        { "Rodent In Oil", { rat (4, 4, 4), oil (8, 6, 5, 7, 5, true, false) }, -2.5f },
        { "Stage Center",  { springs (5.5f, 5, 4, 5, 4.5f) }, 7.5f },
        { "Anderton 76",   { springs (5.5f, 7, 5, 5, 6, true) }, 4.5f },
        { "Drip Drop",     { springs (5, 7, 6.5f, 3, 7) }, 0.5f },
        { "Loose Coils",   { springs (3, 8, 5, 0, 8) }, 2 },
        { "Springs Only",  { springs (0, 9, 8, 4, 10) }, -9.5f },
        { "Surf On Oil",   { oil (7, 3, 6, 5, 4, true, false), springs (5.5f, 6, 5, 5, 6) }, 1.5f },
        { "Orange Squeeze", { opto (5, 7.5f) }, -3 },
        { "Endless Note",  { opto (10, 7) }, -3.5f },
        { "Fat Glue",      { opto (9, 10, 3, true) }, 8 },
        { "Parallel Snap", { opto (7, 8, 5) }, -0.5f },
        { "Squeezed Rat",  { opto (7, 7.5f), rat (4, 4, 4) }, 2 },
        { "Chicken Echo",  { opto (6.5f, 7.5f), oil (7, 3, 6, 5, 4, true, false) }, -4.5f },
        { "First Fuzz",    { three (6, 9) }, -3.5f },
        { "Nashville 1961", { three (6, 10, 8) }, -8 },
        { "Cold Morning",  { three (7, 10, 2) }, -4 },
        { "Paper Trumpet", { opto (6, 8), three (6, 8, 4) }, -9.5f },
        { "Three Volt Surf", { three (6, 9, 6), springs (5.5f, 6, 5, 5, 5) }, -10 },
        { "Slap 78",       { slap (0, 5) }, 8.8f },
        { "Rockabilly Chip", { slap (1.5f, 4.5f, 0, 0, false) }, 4.8f },
        { "Tight Doubler", { slap (0, 5, 0, 2, false) }, 7.9f },
        { "Gritty Repeats", { slap (4, 5.5f, 7, 0) }, -3.2f },
        { "Mid Push Slap", { scream (3, 5, 7), slap (0, 4.5f, 1, 0, false) }, -0.1f },
        { "Angry Hornet",  { buzz (10, 5) }, 2.5f },
        { "Warm Nest",     { buzz (2, 7) }, 4.5f },
        { "London 1966",   { buzz (7, 6) }, 5.5f },
        { "Hornet In A Can", { buzz (8, 5), oil (6, 4, 6, 5, 4, true, false) }, 3 },
        { "Pushed Hornet", { opto (7, 8), buzz (9, 5) }, 0.5f },
        { "Bop Bop Bop",   { bop (4, 2, 5, 0, true, true) }, 1 },
        { "Cocked Fuzz",   { bop (6, 2, 5, 0, true, false) }, -7 },
        { "Clean Quack",   { bop (1.5f, 4, 5, 8, false, false) }, 13 },
        { "Talking Fuzz",  { bop (1, 2, 5, 9, true, false) }, 0 },
        { "Machine Gun Wah", { bop (2, 3, 9, 7, true, true) }, 1 },
        { "Bop In Oil",    { bop (3.5f, 2, 4, 3, true, true), oil (8, 5.5f, 6, 5, 4, true, false) }, -6.5f },
        { "Periscope Depth", { sub (5.5f, 6) }, 7 },
        { "Only The Deep", { sub (0, 10) }, 11 },
        { "Lost Sonar",    { sub (3, 9, 0) }, 8 },
        { "Eighties Dive", { opto (6, 7.5f), sub (5, 8) }, -3 },
        { "Torpedo Fuzz",  { sub (4, 8), rat (6, 5, 5) }, -3 },
        { "Slow Throb",    { throb (8, 7, 3) }, 6 },
        { "Church Chorale", { throb (8, 5, 7, 6) }, 6 },
        { "Seasick Bulb",  { throb (8, 10, 6.5f, 5, true) }, 5 },
        { "Dying Filament", { throb (8, 10, 2, 2.5f) }, 6 },
        { "Fuzz On The Moon", { face (5, 9, 9, false), throb (7, 8, 3.5f) }, 9 },
        { "Pulse And Oil", { throb (7, 8, 5), oil (7, 5, 6, 6, 4, true, false) }, 6 } } };
    return c;
}
