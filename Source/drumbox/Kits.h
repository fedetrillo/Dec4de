#pragma once
// Kits.h - the factory kits: which waves each pad has and what is not at rest. "a_" and "b_" go before what belongs to one wave.
#include <vector>
#include <array>
namespace drum
{
struct PadSet { const char* a; const char* b; std::vector<std::pair<const char*, float>> values {}; };
struct Kit { const char* name; std::array<PadSet, 12> pads; float converter = 0, trim = 0; };      // trim: dB for all of it
inline const std::vector<Kit>& kits()
{
    // filter: 1 LP12, 2 LP24, 3 HP12, 4 HP24
    static const std::vector<Kit> k {
        { "Dry Room", { {
            { "Kick Dry", "" }, { "Rim", "" }, { "Snare Dry", "" }, { "Clap", "" }, { "Snare Tight", "" }, { "Tom Dry", "", { { "a_tune", -5 }, { "a_pan", -4 } } }, { "Hat Closed", "", { { "group", 1 }, { "a_pan", 2 }, { "level", -1.5f } } }, { "Tom Dry", "" },
            { "Ride", "", { { "a_pan", 4 }, { "level", -2.5f } } }, { "Tom Dry", "", { { "a_tune", 6 }, { "a_pan", 4 } } }, { "Hat Open", "", { { "group", 1 }, { "a_pan", 2 }, { "level", -2.5f } } }, { "Crash", "", { { "a_pan", -4 }, { "level", -1.5f } } } } } },
        { "Power Station", { {
            { "Kick Power", "Kick Room", { { "b_level", 6 } } }, { "Rim", "Snap" }, { "Snare Gate", "Snare Crack", { { "b_level", 5 } } }, { "Clap Hall", "" }, { "Snare Room", "", { { "a_tune", 3 } } }, { "Tom Gate", "", { { "a_tune", -5 }, { "a_pan", -5 } } }, { "Hat Closed", "Hat Tin", { { "group", 1 }, { "b_level", 5 }, { "level", -1.5f } } }, { "Tom Gate", "" },
            { "Ride Bell", "", { { "level", -2.5f }, { "a_pan", 4 } } }, { "Tom Gate", "", { { "a_tune", 6 }, { "a_pan", 5 } } }, { "Hat Open", "", { { "group", 1 }, { "level", -2.5f } } }, { "Crash", "China", { { "b_level", 5 }, { "level", -1.5f } } } } }, 0, -5 },
        { "Analogue", { {
            { "Kick Deep", "" }, { "Claves", "" }, { "Snare Wire", "" }, { "Clap", "" }, { "Rim", "" }, { "Tom Synth", "", { { "a_tune", -7 }, { "a_pan", -4 } } }, { "Hat Tin", "", { { "group", 1 }, { "level", -1.5f } } }, { "Tom Synth", "" },
            { "Cowbell", "", { { "level", -2.5f } } }, { "Tom Synth", "", { { "a_tune", 7 }, { "a_pan", 4 } } }, { "Hat Tin Open", "", { { "group", 1 }, { "level", -2.5f } } }, { "Splash", "", { { "level", -2.5f } } } } } },
        { "Warehouse", { {
            { "Kick Hard", "Kick Deep", { { "b_level", 6 } } }, { "Wood Block", "" , { { "a_filter", 1 }, { "a_cutoff", 5 }, { "a_reso", 6 }, { "scut", 7 } } }, { "Snare Crack", "Clap", { { "b_level", 6 } } }, { "Clap Hall", "", { { "a_decay", 6 } } }, { "Snare Wire", "", { { "a_filter", 2 }, { "a_cutoff", 5 }, { "a_reso", 7 }, { "a_env", 5 }, { "a_rate", 6 } } },
            { "Saw", "", { { "a_tune", -24 }, { "a_decay", 5 }, { "a_filter", 2 }, { "a_cutoff", 3 }, { "a_reso", 7 }, { "a_env", 6 }, { "a_rate", 5 }, { "scut", 5 } } }, { "Hat Tin", "Hat Closed", { { "group", 1 }, { "b_level", 6 }, { "level", -1.5f } } }, { "Zap", "", { { "level", -1.5f } } },
            { "Ride", "", { { "a_filter", 4 }, { "a_cutoff", 8 }, { "level", -3 } } }, { "Zap", "", { { "a_tune", 7 }, { "level", -1.5f } } }, { "Hat Tin Open", "Hat Open", { { "group", 1 }, { "b_level", 5 }, { "level", -2.5f } } }, { "Crash", "", { { "a_reverse", 1 }, { "level", -2.5f } } } } }, 0, -2 },
        { "Scrap Yard", { {
            { "Kick Iron", "Thunder Box", { { "b_level", 6 } } }, { "Anvil", "", { { "level", -1.5f }, { "a_decay", 6 } } }, { "Snare Gate", "Anvil", { { "b_level", 4 } } }, { "Pipe", "", { { "level", -3 } } }, { "Snare Fat", "Steam", { { "b_level", 6 } } }, { "Thunder Box", "", { { "a_decay", 7 } } }, { "Spark", "Hat Tin", { { "group", 1 }, { "a_level", 5 }, { "level", -1.5f } } }, { "Pipe", "", { { "a_tune", -12 } } },
            { "Steam", "", { { "level", -2.5f } } }, { "Pipe", "", { { "a_tune", 7 }, { "level", -3 } } }, { "Steam", "Hat Open", { { "group", 1 }, { "a_reverse", 1 }, { "a_decay", 6 }, { "level", -1.5f } } }, { "China", "" } } }, 2, -4 },
        { "Calle Sol", { {
            { "Kick Dry", "Conga Open", { { "b_level", 4 }, { "b_tune", -12 } } }, { "Claves", "", { { "level", -3 } } }, { "Timbale", "" }, { "Conga Slap", "" }, { "Bongo", "", { { "a_pan", 4 } } }, { "Conga Open", "", { { "a_tune", -4 }, { "a_pan", -4 } } }, { "Shaker", "", { { "level", -3 } } }, { "Conga Open", "", { { "a_pan", -2 } } },
            { "Agogo", "", { { "level", -2.5f }, { "a_pan", 5 } } }, { "Conga Mute", "", { { "a_pan", -2 } } }, { "Cabasa", "", { { "level", -1.5f } } }, { "Cowbell", "", { { "level", -2.5f } } } } }, 0, -1 },
        { "Low Memory", { {
            { "Kick Click", "Kick Deep", { { "b_level", 7 }, { "b_decay", 7 } } }, { "Snap", "" }, { "Snare Fat", "Snare Tight", { { "b_level", 6 }, { "a_tune", -2 } } }, { "Clap", "Snap" }, { "Scratch", "" }, { "Square", "", { { "a_tune", -12 }, { "a_decay", 5 }, { "a_filter", 1 }, { "a_cutoff", 5 } } }, { "Hat Closed", "", { { "a_tune", -5 }, { "group", 1 }, { "level", -3 } } }, { "Triangle Wave", "", { { "a_decay", 5 } } },
            { "Orchestra", "", { { "level", -3 } } }, { "Triangle Wave", "", { { "a_tune", 7 }, { "a_decay", 5 } } }, { "Hat Half", "", { { "a_tune", -5 }, { "group", 1 }, { "level", -1.5f } } }, { "Splash", "", { { "a_tune", -7 }, { "level", -1.5f } } } } }, 3, -1 },
        { "Rubber Band", { {
            { "Kick Deep", "Sine", { { "b_level", 6 }, { "b_tune", -12 }, { "b_decay", 5 }, { "penv", 4 }, { "prate", 7 } } }, { "Glass", "", { { "a_tune", 12 }, { "a_decay", 3 }, { "penv", 2 } } }, { "Snare Wire", "Pulse", { { "b_level", 5 }, { "b_decay", 3 }, { "penv", 5 }, { "prate", 6 } } }, { "Clap", "", { { "a_filter", 1 }, { "a_cutoff", 7 }, { "a_reso", 8 }, { "a_env", -5 }, { "a_rate", 6 } } }, { "Whistle", "", { { "level", -6 } } },
            { "Saw", "Sine", { { "a_tune", -24 }, { "a_level", 6 }, { "a_filter", 2 }, { "a_cutoff", 4 }, { "a_reso", 8 }, { "a_env", 7 }, { "a_rate", 4 }, { "a_decay", 6 }, { "b_tune", -24 }, { "b_decay", 6 }, { "scut", 6 } } }, { "Hat Tin", "", { { "a_filter", 4 }, { "a_cutoff", 9 }, { "group", 1 }, { "sdec", 5 }, { "level", -3 } } }, { "Glass", "", { { "a_decay", 6 }, { "a_filter", 2 }, { "a_cutoff", 5 }, { "a_reso", 7 }, { "a_env", 6 }, { "a_rate", 3 }, { "level", -3 } } },
            { "Triangle", "", { { "a_reverse", 1 }, { "level", -2.5f } } }, { "Zap", "Spark", { { "b_level", 5 }, { "level", -3 } } }, { "Shaker", "Hat Tin Open", { { "group", 1 }, { "b_decay", 5 }, { "level", -1.5f } } }, { "Crash", "", { { "a_filter", 2 }, { "a_cutoff", 4 }, { "a_reso", 6 }, { "a_env", 6 }, { "a_rate", 1.5f }, { "level", -3 } } } } } },
        // "~": SYNTH. All of it, and then half and half with the others
        { "Bare Wires", { {
            { "~Kick Punch", "" }, { "~Block", "", { { "level", -3 } } }, { "~Snare Twin", "" }, { "~Snare Dust", "", { { "level", -3 } } }, { "~Snare Iron", "", { { "level", -2 } } }, { "~Tom Round", "", { { "a_pan", -4 } } }, { "~Hat Tin Can", "", { { "group", 1 }, { "level", -4 } } }, { "~Tom Round", "", { { "a_tune", 5 } } },
            { "~Cowbell", "", { { "level", -6 }, { "a_pan", 4 } } }, { "~Tom Round", "", { { "a_tune", 10 }, { "a_pan", 4 } } }, { "~Hat Long", "", { { "group", 1 }, { "level", -5 } } }, { "~Storm", "", { { "level", -5 } } } } } },
        { "Flesh And Wire", { {
            { "Kick Dry", "~Kick Sub", { { "a_level", 6 } } }, { "Rim", "~Block", { { "b_level", 5 }, { "level", -2 } } }, { "Snare Tight", "~Snare Iron", { { "b_level", 6 } } }, { "Clap", "~Snare Dust", { { "b_level", 5 }, { "level", -1 } } }, { "Timbale", "~Robot", { { "b_level", 4 }, { "level", -2 } } }, { "Tom Dry", "~Tom Zap", { { "a_tune", -5 }, { "b_level", 6 }, { "a_pan", -3 }, { "b_pan", -3 } } }, { "Hat Closed", "~Hat Tin Can", { { "group", 1 }, { "b_level", 5 }, { "level", -2 } } }, { "Conga Open", "~Conga", { { "b_level", 6 } } },
            { "Ride", "~Bell", { { "b_level", 4 }, { "level", -4 } } }, { "Tom Dry", "~Laser", { { "a_tune", 5 }, { "b_level", 4 }, { "a_pan", 3 }, { "b_pan", 3 } } }, { "Hat Open", "~Shaker", { { "group", 1 }, { "b_level", 5 }, { "level", -3 } } }, { "Crash", "~Storm", { { "b_level", 5 }, { "level", -3 } } } } }, 0, -2 },
    };
    return k;
}
}
