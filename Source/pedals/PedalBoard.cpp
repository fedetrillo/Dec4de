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
    static auto foot = [] (float balance, float expander, float octave = 10, bool full = false) { return SlotSetting { pedalBigFoot, true, { { balance, expander, octave }, { full } } }; };
    enum Pik { volume, attack, pik, repeat };
    static auto pick = [] (Pik m, float pedal, float decay = 5, float sense = 5) { return SlotSetting { pedalPikPercussion, true, { { pedal, sense, decay }, { m == volume, m == attack, m == pik, m == repeat } } }; };
    static auto throb = [] (float volume, float intensity, float speed, float lamp = 5, bool vibrato = false) { return SlotSetting { pedalThrob, true, { { volume, intensity, speed, lamp }, { vibrato } } }; };
    static auto clang = [] (float volume, float pitch, float modulation, bool high, float touch = 0, float squelch = 3.5f) { return SlotSetting { pedalClanger, true, { { volume, pitch, modulation, squelch, touch }, { high, true } } }; };
    static auto bingo = [] (float range, float speed, float random, float center, bool chance) { return SlotSetting { pedalBingo, true, { { range, speed, random, center }, { chance } } }; };
    static auto tromb = [] (float brass, float sens, float bass, bool two = false, bool harm = false, bool full = false) { return SlotSetting { pedalTrombone, true, { { brass, sens, bass }, { two, harm, full } } }; };
    static auto swell = [] (float sens, float attack, float trim = 6) { return SlotSetting { pedalNoPick, true, { { sens, attack, trim }, {} } }; };
    static auto box = [] (float intensity, float normal, float dwell = 10, bool mike = false) { return SlotSetting { pedalSuitcase, true, { { intensity, normal, dwell }, { true, mike } } }; };
    static auto surf = [] (float gain, float blend, float tone) { return SlotSetting { pedalSolidSurf, true, { { gain, blend, tone }, { true } } }; };
    static auto hawk = [] (float punk, float slam, float spikes, float menace) { return SlotSetting { pedalMohawk, true, { { punk, slam, spikes, menace }, {} } }; };
    static auto saw = [] (float level, float low, float high, float dist, bool old = false) { return SlotSetting { pedalChainSaw, true, { { level, low, high, dist }, { old } } }; };
    static auto drive = [] (float level, float hi, float lo, float valve) { return SlotSetting { pedalChauffeur, true, { { level, hi, lo, valve }, {} } }; };
    static auto mosto = [] (float dist, float bass, float middle, float treble, float level) { return SlotSetting { pedalMosto, true, { { dist, bass, middle, treble, level }, {} } }; };
    static auto zip = [] (float master, float res, float freq, float sens, float drive, float gain, bool down = false, bool trill = false, bool quick = false, bool low = false) { return SlotSetting { pedalZip, true, { { res, freq, sens, master, drive, gain }, { down, trill, quick, low } } }; };
    static auto sole = [] (float rate, float bias = 5) { return SlotSetting { pedalBarefoot, true, { { rate, bias }, {} } }; };
    static auto fly = [] (float range, float q, float trim, bool quick = false, bool low = false) { return SlotSetting { pedalFly, true, { { range, q, trim }, { quick, low } } }; };
    static auto storm = [] (float pedal, int mode, float noise, float siren = 3, bool wail = false) { return SlotSetting { pedalTornado, true, { { pedal, mode == 3 ? 10.0f : mode * 3.33f, siren, noise }, { wail } } }; };      // mode: volume, surf, tornado, wah
    static auto sheep = [] (float sustain, float tone, float volume, float boost = 5, bool scoop = false, bool booster = false) { return SlotSetting { pedalBlackSheep, true, { { sustain, tone, volume, boost }, { scoop, booster } } }; };
    enum Key { slow, medium, fast };
    static auto trio = [] (Key key, float speed = 0, float depth = 5, float bias = 5) { return SlotSetting { pedalTriPhase, true, { { speed, depth, bias }, { key == medium, key == fast } } }; };
    static auto toast = [] (float level, float dist, float eq, bool octave = true) { return SlotSetting { pedalFrenchToast, true, { { level, dist, eq }, { octave } } }; };
    static auto lover = [] (float color, float range, float rate, bool matrix = false) { return SlotSetting { pedalMistress, true, { { color, range, rate }, { matrix } } }; };
    static auto fire = [] (float body, float top, int mode = 0, float level = 5) { return SlotSetting { pedalBonfire, true, { { level, body, top, mode == 3 ? 10.0f : mode * 3.33f }, {} } }; };      // mode: standard, jumbo, enhance, piezo
    static auto quack = [] (float peak, float gain, float sweep, float level, int mode = 1, bool high = false, bool down = false) { return SlotSetting { pedalQuack, true, { { peak, gain, sweep, level }, { mode == 0, mode == 2, high, down } } }; };
    static auto beat = [] (float level, float pedal, float sustain, float touch, bool fuzz, bool wah, int tone = 1) { return SlotSetting { pedalDoubleBeat, true, { { pedal, sustain, level, touch }, { fuzz, wah, tone == 0, tone == 2 } } }; };      // tone: round, all, edges
    static auto tide = [] (float intensity, float speed, float trim = 5) { return SlotSetting { pedalTide, true, { { intensity, speed, trim }, {} } }; };
    static auto twins = [] (int way, float speedA, float widthA, float speedB = 5, float widthB = 6, float flange = 3, float time = 5) { return SlotSetting { pedalTwins, true, { { speedA, widthA, speedB, widthB, flange, time }, { way == 0, way == 2 } } }; };      // way: A, A/B, B
    static auto champ = [] (float time, float repeat, float level, bool only = false) { return SlotSetting { pedalChampion, true, { { time, repeat, level }, { only } } }; };
    enum Attack { fastHand, drawnHand, slowHand };
    static auto preach = [] (float vol, float sustain, Attack a = drawnHand, bool tight = false) { return SlotSetting { pedalSermon, true, { { vol, sustain }, { a == fastHand, a == slowHand, tight } } }; };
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
        { "Orange And Blue", { foot (6, 8) }, -5.5f },
        { "Woolly Mammoth", { foot (6, 10, 0) }, -3.5f },
        { "Ring Of The Neck", { foot (7, 3, 7, true) }, -3.5f },
        { "Big Foot Below", { oct (8, 0, 7, 0), foot (6, 6, 3) }, -2.5f },
        { "Foot In The Can", { foot (6, 6, 10, true), oil (7, 4, 6, 5, 4, true, false) }, -10 },
        { "Bowed By Light", { pick (attack, 3.5f) }, 0 },
        { "Slow Tide In",  { pick (attack, 1.5f), oil (8, 6, 5, 7, 5, true, false) }, -4 },
        { "Ice Pick",      { pick (pik, 5, 5) }, -4 },
        { "Marimba Hands", { pick (pik, 8.5f, 6), springs (5.5f, 5, 4, 5, 4) }, -3 },
        { "Woodpecker",    { pick (repeat, 5, 2.5f) }, -3.5f },
        { "Hammered Fuzz", { three (3, 9), pick (repeat, 3.2f, 3) }, -6 },
        { "Slow Throb",    { throb (8, 7, 3) }, 6 },
        { "Church Chorale", { throb (8, 5, 7, 6) }, 6 },
        { "Seasick Bulb",  { throb (8, 10, 6.5f, 5, true) }, 5 },
        { "Dying Filament", { throb (8, 10, 2, 2.5f) }, 6 },
        { "Fuzz On The Moon", { face (5, 9, 9, false), throb (7, 8, 3.5f) }, 9 },
        { "Pulse And Oil", { throb (7, 8, 5), oil (7, 5, 6, 6, 4, true, false) }, 6 },
        { "Broken Bells",  { clang (7, 6, 10, true) }, 6 },
        { "Robot Riff",    { clang (8, 1.5f, 10, false) }, 5 },
        { "Radio Between Stations", { clang (7, 8, 6, true) }, 1 },
        { "Fast Shiver",   { clang (7, 0, 5, false) }, 5 },
        { "Falling Metal", { clang (7, 1, 8, true, 7) }, 2 },
        { "Clang In Oil",  { clang (5, 4, 7, true), oil (8, 5.5f, 6, 5, 4, true, false) }, 2 },
        { "Lucky Numbers", { bingo (6, 6.5f, 5, 3, true) }, 1 },
        { "Robot Raffle",  { rat (5, 4, 5), bingo (6, 8.5f, 6, 3, true) }, -9 },
        { "Slow Draw",     { bingo (6, 1, 5, 3.5f, true), oil (7, 5, 5, 6, 4, true, false) }, 0 },
        { "Follow Me",     { bingo (6, 5, 5, 3, false) }, 3 },
        { "Fuzzy Quack",   { wasp (7, 9), bingo (4, 5, 5, 3, false) }, -9 },
        { "Fixed Honk",    { bingo (6, 5, 0, 2.6f, true), three (6, 8, 6) }, -7 },
        { "Bass Trombone", { tromb (4, 6, 6) }, -1.5f },
        { "Whole Section", { tromb (10, 8, 5, false, true) }, -8.5f },
        { "Scooped Brass", { tromb (5, 7, 6, true) }, 2.5f },
        { "Muted Horn",    { tromb (6, 1.5f, 6) }, -4.5f },
        { "Acid Tuba",     { tromb (7, 10, 10, true, true) }, -5 },
        { "Squeezed Section", { opto (7, 7.5f), tromb (5, 7, 7) }, -6 },
        { "Full Tuba",     { tromb (4, 6, 6, false, false, true) }, -1.5f },
        { "Bowed Guitar",  { swell (8, 5) }, 8 },
        { "Soft Edge",     { swell (8, 2.5f) }, 7 },
        { "Slow Tape Pad", { swell (9, 7.5f, 7), oil (8, 6, 5, 7, 4, true, true) }, 8 },
        { "Violin Fuzz",   { swell (9, 6, 7), face (5, 9, 9, false) }, 8 },
        { "Swell Springs", { swell (8, 6), springs (4, 8, 6, 5, 5) }, 0 },
        { "Sixty Six",     { box (6, 5) }, 6 },
        { "Beach Luggage", { box (8.5f, 4) }, 6 },
        { "Mike Jack",     { box (6.5f, 4, 10, true) }, 2 },
        { "Small Room",    { box (7, 5.5f, 3) }, 5.5f },
        { "Lost Luggage",  { box (10, 0) }, 3 },
        { "Screaming Case", { scream (3, 5, 6), box (6, 4, 7) }, 8 },
        { "Solid Surf",    { surf (6, 5, 6) }, 8.5f },
        { "Silver Room",   { surf (5, 3, 3) }, 7.5f },
        { "Big Wave",      { surf (10, 8, 8) }, 3.5f },
        { "Dark Water",    { surf (10, 10, 0) }, 10 },
        { "Stacked Surf",  { stack (3, 5, 5, 5, 1, 0), surf (6, 5, 5) }, -3 },
        { "Surf Repeats",  { slap (0, 4.5f, 2), surf (7, 6, 6) }, 8 },
        { "Three Chords",  { hawk (6, 7, 6, 6) }, 2 },
        { "Basement Fuzz", { hawk (0, 5, 6, 6) }, -3.5f },
        { "Safety Pins",   { hawk (10, 9, 8.5f, 4) }, 3.5f },
        { "Bass In The Pit", { oct (8, 0, 6, 0), hawk (4, 6, 5, 6) }, 1.5f },
        { "Pogo In The Garage", { hawk (7, 5, 5, 6), springs (8, 5, 5, 5, 5) }, -0.5f },
        { "Angry Chain",   { saw (5, 6, 6, 7) }, 1.8f },
        { "Swedish Saw",   { saw (5, 10, 10, 10, true) }, -10 },
        { "Bay Area Rhythm", { scream (1, 6, 8), saw (5, 7, 5.5f, 4) }, 2 },
        { "Scooped Garage", { saw (6, 9, 2, 6) }, -0.4f },
        { "Rusty Chain",   { saw (6, 4, 7, 2, true) }, -1 },
        { "Saw In The Can", { saw (5, 6, 7, 8), oil (7, 3, 6, 5, 4, true, false) }, -4 },
        { "At Your Service", { drive (6, 5, 6, 5) }, 1.5f },
        { "Sunday Drive",  { drive (7, 5.5f, 5, 2) }, 4.5f },
        { "Night Shift",   { drive (6, 2.5f, 7, 6.5f) }, 0.7f },
        { "Pedal To The Metal", { drive (6, 5, 8, 10) }, -2.2f },
        { "Two Valves, One Road", { drive (5, 5, 6, 4), gold (6, 5, 10, true) }, 2.4f },
        { "Singing In The Tunnel", { opto (6, 7.5f), drive (6, 5, 6, 7), oil (7, 4, 6, 6, 4, true, false) }, -7.9f },
        { "Green Grapes",  { mosto (5, 5, 6, 5, 5) }, 0 },
        { "Nashville Must", { mosto (2.5f, 4, 7, 6, 8.6f) }, 0 },
        { "Harvest Crunch", { mosto (7, 6, 5, 6, 3.5f) }, 0 },
        { "Scooped Barrel", { mosto (9, 8, 1.5f, 7, 2.9f) }, 0 },
        { "Pressed Hard",  { mosto (10, 10, 10, 10, 1.1f) }, 0 },
        { "Cellar Echo",   { mosto (6, 5, 7, 5, 4), oil (7, 3, 6, 5, 4, true, false) }, -5 },
        { "Open Fly",      { zip (4.1f, 6, 7, 6, 2, 2) }, 0 },
        { "Seventy Seven", { zip (5.8f, 7, 5, 7, 0, 0) }, 0 },
        { "Quick Zip",     { zip (3.3f, 7, 7, 8, 0, 3, false, false, true) }, 0 },
        { "Zipped Up",     { zip (3.3f, 3, 4, 7, 2, 2, true) }, 0 },
        { "Low Rider",     { zip (5.6f, 8, 6, 7, 0, 2, false, false, false, true) }, 0 },
        { "Stuck Zipper",  { zip (3.8f, 7, 7, 8, 3, 3, false, true) }, 0 },
        { "Broken Zip",    { rat (5, 4, 5), zip (4, 6, 6, 5, 0, 0) }, -11 },
        { "Button Up",     { fly (7, 7, 5) }, 2.2f },
        { "Half Open",     { fly (3, 3, 6) }, 4 },
        { "Snap Fastener", { fly (8, 5, 6, true) }, 0 },
        { "Low Waist",     { fly (7, 8, 5, false, true) }, 5.7f },
        { "Rubber Band",   { fly (8, 5, 3, true, true) }, 4.6f },
        { "Fuzz In The Pocket", { hug (5, 6, 5), fly (4, 6, 6) }, -7 },
        { "Barefoot",      { sole (3) }, 4 },
        { "Low Tide",      { sole (0) }, 6 },
        { "Hot Sand",      { sole (6.5f, 6) }, 6 },
        { "Mud Between Toes", { sole (4, 2) }, 4 },
        { "Tiptoes",       { sole (2.5f, 9) }, 6 },
        { "Fuzz On The Beach", { face (5, 9, 9, false), sole (2) }, 8 },
        { "Phase One",     { scream (6, 5, 7), sole (1.5f), oil (7, 3, 6, 5, 4, true, false) }, -2.5f },
        { "Eye Of The Storm", { storm (6, 2, 7) }, 7.5f },
        { "Rough Sea",     { storm (5, 1, 5) }, 4.2f },
        { "Weather Wah",   { storm (4, 3, 5) }, 6 },
        { "Swell Pedal",   { storm (10, 0, 5) }, 7 },
        { "Air Raid",      { storm (8, 0, 5, 4, true) }, 3 },
        { "Fuzz In A Gale", { rat (6, 4, 4.5f), storm (3.5f, 3, 5) }, -9.5f },
        { "Lost At Sea",   { storm (4, 1, 4), oil (7, 3, 6, 5, 4, true, false) }, 2.5f },
        { "Black Sheep",   { sheep (7, 6, 5.8f) }, 0 },
        { "Out Of The Flock", { sheep (10, 8, 5.3f, 5, true) }, 0 },
        { "Wool Coat",     { sheep (5, 1, 5.8f) }, 0 },
        { "Counting Sheep", { sheep (0, 6, 6.7f) }, 0 },
        { "Bell On The Neck", { sheep (7, 6, 5.8f, 4, false, true) }, -7 },
        { "Shepherd's Crunch", { sheep (7, 6, 5.8f, 4, false, true), scream (5, 5, 5) }, 3 },
        { "Three Phases",  { trio (slow) }, 4 },
        { "Blue Key",      { trio (slow, 0, 7, 4) }, 3 },
        { "Yellow Key",    { trio (medium) }, 5 },
        { "Red Key",       { trio (fast, 0, 9) }, 5 },
        { "Lunar Orbit",   { trio (slow, 2.5f, 6, 7) }, 5 },
        { "Fuzz Eclipse",  { face (5, 9, 9, false), trio (slow) }, 8 },
        { "Dark Side",     { scream (5, 5, 7), trio (slow, 1, 7, 6), oil (7, 3, 6, 5, 4, true, false) }, -2.5f },
        { "French Toast",  { toast (6.6f, 7, 5) }, 0 },
        { "Burnt Toast",   { toast (5.2f, 10, 8) }, 0 },
        { "Plain Bread",   { toast (6.9f, 7, 5, false) }, 0 },
        { "Cinnamon Lead", { toast (7, 8, 3), slap (5, 4, 3, 0) }, -13 },
        { "Dipped In Oil", { toast (7, 6, 6), oil (7, 3, 6, 5, 4, true, false) }, -7 },
        { "Holy Week",     { toast (7, 7, 5), sole (2) }, -1.5f },
        { "Walking On Ice", { lover (4, 5, 2) }, 3 },
        { "Steel And Silk", { lover (2, 8, 1) }, 4.4f },
        { "Jet Affair",    { lover (8.5f, 10, 1.5f) }, -0.6f },
        { "Quick Goodbye", { lover (3, 6, 8) }, 4 },
        { "Frozen Kiss",   { lover (8, 4, 0, true) }, 0.8f },
        { "Tin Heart",     { lover (10, 0, 0, true) }, -3 },
        { "Lead From Afar", { hug (4, 7, 5), lover (4, 9, 1), oil (7, 3, 6, 5, 4, true, false) }, -0.2f },
        { "Clean Secrets", { opto (6, 7.5f), lover (5, 6, 1.5f) }, -4.8f },
        { "Round The Fire", { fire (5, 5, 0, 6.2f) }, -6 },
        { "Big Box",       { fire (6, 4, 1, 6.4f) }, -4.8f },
        { "Bright Solo",   { fire (4, 5, 2, 4.4f) }, -5.3f },
        { "Under The Saddle", { fire (5, 4, 3, 6.8f) }, -5.5f },
        { "Old Parlour",   { fire (7, 0, 0, 7.6f) }, 4 },
        { "Campfire In A Cave", { opto (4, 6), fire (5, 4), oil (7, 3, 6, 5, 4, true, false) }, -2 },
        { "Duck Walk",     { quack (6, 7, 3, 3.6f) }, 0 },
        { "Low Pond",      { quack (7, 7, 3, 3.1f, 0) }, 0 },
        { "Backwards Bill", { quack (6, 7, 2, 5.5f, 0, false, true) }, 0 },
        { "Thin Feathers", { quack (5, 6.5f, 1, 4.5f, 2) }, 0 },
        { "High Flyer",    { quack (7, 7, 1, 3.1f, 1, true) }, 0 },
        { "Rubber Duck",   { quack (9.5f, 6.5f, 3, 2.8f) }, 0 },
        { "Angry Goose",   { hug (5, 6, 5), quack (6, 5.5f, 4, 3.5f, 0) }, 4 },
        { "Heel And Toe",  { beat (5.1f, 4, 7, 0, true, true) }, 0 },
        { "Flamenco Fuzz", { beat (4.6f, 4, 6, 0, true, false) }, 0 },
        { "Boots On Wood", { beat (6.2f, 4, 8, 0, true, false, 0) }, 0 },
        { "Castanets",     { beat (4.7f, 4, 8, 0, true, false, 2) }, 0 },
        { "Talking Heels", { beat (5.8f, 1, 8, 9, true, true) }, 0 },
        { "Clean Steps",   { beat (5, 1.5f, 5, 8, false, true) }, 6 },
        { "Cocked Heel",   { beat (5.4f, 6.5f, 10, 0, true, true, 2) }, 0 },
        { "Spring Tide",   { tide (7, 3.5f) }, 6 },
        { "Full Moon",     { tide (10, 0.5f) }, 6 },
        { "Undertow",      { tide (8, 2.5f, 2) }, 4 },
        { "Outboard Motor", { tide (10, 10) }, 6 },
        { "Stuck Buoy",    { tide (0, 0, 4) }, 6 },
        { "Fuzz At High Water", { face (5, 9, 9, false), tide (9, 2) }, 6.5f },
        { "Harbour At Night", { scream (6, 5, 7), tide (6, 4, 6), oil (7, 3, 6, 5, 4, true, false) }, -4 },
        { "Identical Twins", { twins (0, 4, 6) }, 8 },
        { "Seasick Twin",  { twins (0, 7.5f, 10) }, 8 },
        { "Long Blue Wave", { twins (2, 4, 6, 5.5f, 5, 2, 7.5f) }, 8 },
        { "Jet Brother",   { twins (2, 4, 6, 3, 10, 9, 5) }, 8 },
        { "Tin Whistle",   { twins (2, 4, 6, 6, 1.5f, 10, 1.5f) }, 8 },
        { "Good Twin, Evil Twin", { twins (1, 4.5f, 6, 3.5f, 10, 9, 5) }, 8 },
        { "Eighty Six",    { opto (6, 7.5f), scream (2, 6, 7), twins (0, 4, 7), oil (7, 3, 6, 5, 4, true, false) }, -8 },
        { "Fuzz From A Jet", { hug (5, 6, 5), twins (2, 4, 6, 2, 10, 8, 5) }, 3.7f },
        { "Red Champion",  { champ (6, 4.5f, 6) }, 7 },
        { "Ringside Slap", { champ (2.6f, 2, 6.5f) }, 7 },
        { "Doubled Corner", { champ (0.3f, 0, 9) }, 6.5f },
        { "Twelve Rounds", { champ (8, 7.8f, 6.5f) }, 6.5f },
        { "Echo Without You", { champ (9, 5.5f, 8, true) }, 12 },
        { "Knock Out",     { champ (10, 9.3f, 5.5f) }, -1 },
        { "Champion Solo", { scream (6, 5, 7), champ (9, 5, 5.5f) }, 3 },
        { "Sunday Sermon", { preach (4.2f, 5) }, 0 },
        { "Funky Pulpit",  { preach (4.1f, 4, slowHand, true) }, 0 },
        { "Long Amen",     { preach (4.1f, 10) }, 0 },
        { "Fire And Brimstone", { preach (6, 8, fastHand), rat (4, 4, 4.5f) }, 0 },
        { "Holy Water",    { preach (4.6f, 6), sole (1.5f), oil (7, 3, 6, 5, 4, true, false) }, 0 },
    } };
    return c;
}
