// PedalPresets.cpp - every pedal's own presets, for the menu of its slot: knobs in the order of allPedals(), then switches.
// The knob that only says how loud (PedalPresets::loud) is set so that a pedal's presets are equally loud, and is not looked at to tell which preset is on.
// RIFF'S HUG, S1NT3 and T3SL4 bring the ones they had as plugins of their own; those of the board that use one pedal keep their names.
#include "PedalDef.h"

const PedalPresets& pedalPresets (int type)
{
    static const PedalPresets none;
    static const std::vector<PedalPresets> all = []
    {
        std::vector<PedalPresets> v (allPedals().size());
        const auto put = [&v] (PedalId id, int loud, std::vector<PedalPreset> list) { v[(size_t) id - 1] = { loud, std::move (list) }; };
        put (pedalRiffsHug, 0, {
            { "Classic Wall", { { 7.2f, 7, 5 }, { true } } }, { "Singing Lead", { { 5.6f, 10, 6.5f }, { true } } }, { "Doom Hug", { { 7, 8.5f, 2 }, { true } } }, { "Mids Back", { { 1.9f, 6, 5 }, {} } },
            { "Light Fuzz", { { 8.4f, 1.5f, 6 }, { true } } }, { "Tight Riffs", { { 5.9f, 6.5f, 7 }, { true } } }, { "Bass Hug", { { 1.9f, 5, 3.5f }, {} } } });
        put (pedalGold51, -1, {
            { "As Drawn", { { 6, 5, 10 }, { true } } }, { "Gold Push", { { 7.5f, 6, 10 }, { true } } }, { "Hot Machine", { { 8.5f, 5.5f, 10 }, { true } } },
            { "Low Volts", { { 8.5f, 5.5f, 10 }, {} } }, { "Chewy Fuzz", { { 10, 5, 7 }, {} } }, { "Cold Spit", { { 10, 6.5f, 1 }, {} } } });
        put (pedalOctaFuzz, -1, {
            { "Fuzz And The Floor", { { 10, 0, 7, 0, 6, 5, 0, 6 }, { true, true } } }, { "Sub Riff", { { 8, 0, 8, 3, 6, 5, 0, 6 }, { true, false } } }, { "Octave Up", { { 7, 7, 0, 0, 6, 5, 0, 6 }, { true, false } } },
            { "Pipe Organ", { { 4, 6, 6, 4, 6, 5, 0, 6 }, { true, false } } }, { "Only The Fuzz", { { 10, 0, 0, 0, 7, 5, 0, 6 }, { false, true } } }, { "Screaming Octave", { { 6, 8, 0, 0, 8, 6, 0, 6 }, { true, true } } } });
        put (pedalToneBender, 1, {
            { "Bent Tone", { { 7, 3.4f, 5 }, {} } }, { "Low Bender", { { 8, 3.8f, 3 }, {} } }, { "On The Edge", { { 2, 3.4f, 6 }, {} } }, { "Full Bend", { { 10, 3.4f, 5 }, {} } }, { "Bright Bite", { { 6, 2.8f, 8 }, {} } } });
        put (pedalRat, 2, {
            { "Rodent", { { 6, 4, 4.5f }, {} } }, { "Turbo Rodent", { { 4, 3, 3.1f }, { true, false } } }, { "Dirty Rodent", { { 7, 5, 5.9f }, { false, true } } },
            { "Clean Whiskers", { { 1, 3, 6.2f }, {} } }, { "Sewer Lead", { { 9, 6, 4.5f }, {} } }, { "Full Chaos", { { 10, 2, 2.3f }, { true, false } } } });
        put (pedalScreamer, 2, {
            { "Mid Push", { { 3, 5, 8.4f }, {} } }, { "Into The Amp", { { 0.5f, 6, 8.8f }, {} } }, { "Blues Grit", { { 6, 5, 7.8f }, {} } }, { "Lead Scream", { { 9, 6, 7.2f }, {} } }, { "Dark Push", { { 4, 2, 8.8f }, {} } } });
        put (pedalFuzzFace, 0, {
            { "Happy Face", { { 6.2f, 10, 10 }, {} } }, { "Chaos Face", { { 4.8f, 10, 10 }, { true } } }, { "Not Boring", { { 5.2f, 10, 2.5f }, { true } } }, { "Rolled Back", { { 6.6f, 4, 8 }, { true } } }, { "Warm Grin", { { 7, 7, 7 }, {} } } });
        put (pedalRockStack, 1, {
            { "Stack At Seven", { { 3, 4.4f, 5, 7 }, { true, false, true, false, false, false, true } } }, { "Stack Edge", { { 3, 6.1f, 6, 2 }, { false, false, false, false, false, false, true } } },
            { "Stack Deep Solo", { { 1.5f, 3.3f, 5, 8 }, { false, true, false, true, false, true, true } } }, { "Stack Crunch", { { 3, 4.5f, 6, 4 }, { true, false, false, false, false, false, true } } },
            { "Boost Goes First", { { 4, 4.4f, 5, 5 }, { true, false, true, false, true, true, true } } }, { "Only The Boost", { { 2.5f, 5, 5, 5 }, { true, false, false, false, false, true, false } } } });
        put (pedalTrench, 2, {
            { "No Man's Land", { { 8, 5, 4.8f }, {} } }, { "Dark Trench", { { 4, 1.5f, 5.8f }, {} } }, { "Bright Mud", { { 6, 8, 4.5f }, {} } }, { "Over The Top", { { 10, 6, 4.4f }, {} } }, { "Low Ground", { { 10, 2, 5.2f }, {} } } });
        put (pedalOrbit, -1, {
            { "Slow Orbit", { { 3, 10 }, {} } }, { "Fast Orbit", { { 3, 10 }, { true } } }, { "Church Organ", { { 5, 6 }, {} } }, { "Spinning Out", { { 8, 10 }, { true } } }, { "Barely Moving", { { 1, 5 }, {} } } });
        put (pedalWaveCutter, 0, {
            { "Half Cut", { { 8.4f, 6 }, {} } }, { "Cut To Square", { { 5, 9 }, {} } }, { "Rough Edges", { { 10, 3.5f }, {} } }, { "Soft Corners", { { 10, 1.5f }, {} } }, { "Square One", { { 4.2f, 10 }, {} } } });
        put (pedalWasp, -1, {
            { "Dying Battery", { { 7, 9 }, {} } }, { "Wasp Sting", { { 9, 6 }, {} } }, { "Full Sting", { { 7.5f, 10 }, {} } }, { "Old Radio", { { 8, 5.5f }, {} } }, { "Faint Buzz", { { 5.5f, 9 }, {} } } });
        put (pedalSynth, -1, {
            { "Classic Synth", { { 6, 7, 0, 0, 6, 0, 5, 9, 2, 5, 3 }, {} } }, { "Auto Wah", { { 6, 0, 7, 0, 0, 0, 7, 8, 2.5f, 6, 3 }, {} } }, { "Backwards Sweep", { { 6, 4, 2, 0, 8, 0, 6, 1, 9, 4, 3 }, {} } },
            { "Fat Sub", { { 5, 9, 3, 0, 0, 0, 2, 4.5f, 4.5f, 5, 3 }, {} } }, { "Pure Square", { { 6, 0, 0, 0, 9, 0, 6, 7.5f, 3, 5.5f, 3 }, {} } }, { "Octave Above", { { 5, 0, 3, 8, 0, 0, 4, 7, 6, 5, 3 }, {} } },
            { "Bowed Strings", { { 6, 3, 7, 0, 0, 6, 2, 6.5f, 6.5f, 5, 3 }, {} } }, { "All At Once", { { 6, 6, 5, 5, 6, 0, 6, 8.5f, 3, 5, 3 }, {} } }, { "Slow And Resonant", { { 6, 5, 4, 0, 5, 0, 9, 9, 1, 1.5f, 3 }, {} } },
            { "Bass Synth", { { 6, 8, 0, 0, 6, 0, 6, 8, 1.5f, 5, 3 }, { true } } }, { "Funk Bass", { { 7, 3, 6, 0, 0, 0, 8, 9, 2, 7, 3 }, { true } } }, { "Bass Pad", { { 6, 7, 4, 0, 4, 7, 4, 6, 4, 3, 3 }, { true } } } });
        put (pedalTesla, -1, {
            { "Zeus Lead", { { 6, 4, 3, 10, 4.7f, 6.2f, 7, 3, 4, 4 }, {} } }, { "Fat Zeus", { { 8, 5, 4, 10, 7.9f, 5.5f, 8, 2, 4, 4 }, {} } }, { "Unfiltered Chaos", { { 7, 7, 3, 10, 4.2f, 8.8f, 0, 0, 4, 4 }, {} } },
            { "Tired Bridge", { { 7, 5, 4, 10, 6.4f, 2.4f, 6, 4, 4, 4 }, {} } }, { "By Your Hands", { { 6, 3, 3, 10, 6.8f, 6.4f, 7, 10, 4, 4 }, {} } }, { "Half Thunder", { { 6, 4, 3, 5, 5, 6.2f, 7, 4, 4, 4 }, {} } },
            { "Clean Plasma", { { 3, 1, 2, 10, 4.7f, 6.2f, 7, 3, 4, 4 }, { true } } }, { "Burning Plasma", { { 6, 7, 3, 10, 4.7f, 6.2f, 7, 3, 3, 4 }, { true } } }, { "Blown Plasma", { { 10, 6, 3, 10, 4.7f, 6.2f, 7, 3, 2, 4 }, { true } } },
            { "Mains Spark", { { 7, 4, 5, 10, 4.7f, 6.2f, 7, 3, 4, 4 }, { false, true } } }, { "Wide Gap", { { 9, 5, 6, 10, 4.7f, 6.2f, 7, 3, 4, 8 }, { false, true } } }, { "Spark At Sixty", { { 7, 4, 5, 10, 4.7f, 6.2f, 7, 3, 4, 3 }, { false, true, true } } } });
        put (pedalOilCan, -1, {
            { "Sixties Slap", { { 7, 3.5f, 6, 5, 3 }, { true, false } } }, { "Liquid Chamber", { { 8, 7, 5, 5, 6 }, { true, true } } }, { "Hot Oil Vibrato", { { 10, 1, 0, 3, 10 }, { false, true } } },
            { "Slow Tide", { { 8.5f, 6.5f, 5.5f, 8, 5 }, { true, false } } }, { "Short And Tight", { { 6, 1.5f, 6.5f, 2.5f, 3 }, { false, true } } }, { "Runaway Can", { { 4, 8.6f, 2.5f, 6.5f, 7 }, { true, false } } } });
        put (pedalSprings, -1, {
            { "Stage Center", { { 5.5f, 5, 4, 5, 4.5f }, {} } }, { "Anderton 76", { { 5.5f, 7, 5, 5, 6 }, { true } } }, { "Drip Drop", { { 5, 7, 6.5f, 3, 7 }, {} } }, { "Loose Coils", { { 3, 8, 5, 0, 8 }, {} } }, { "Springs Only", { { 0, 5, 8, 4, 10 }, {} } } });
        put (pedalOpto, 1, {
            { "Orange Squeeze", { { 5, 7.5f, 0 }, {} } }, { "Light Touch", { { 2, 9.2f, 0 }, {} } }, { "Endless Note", { { 10, 6.7f, 0 }, {} } }, { "Fat Glue", { { 9, 10, 3 }, { true } } }, { "Parallel Snap", { { 7, 9.2f, 5 }, {} } } });
        put (pedalThreeVolt, 0, {
            { "First Fuzz", { { 5.2f, 9, 5 }, {} } }, { "Nashville 1961", { { 3.6f, 10, 8 }, {} } }, { "Cold Morning", { { 6.4f, 10, 2 }, {} } }, { "Paper Trumpet", { { 8.4f, 8, 4 }, {} } }, { "Hot Afternoon", { { 5.2f, 7, 10 }, {} } } });
        put (pedalSlapBack, -1, {
            { "Slap 78", { { 0, 5, 0 }, { false, false, true } } }, { "Rockabilly Chip", { { 1.5f, 4.5f, 0 }, { true, false, false } } }, { "Tight Doubler", { { 0, 5, 0 }, { false, true, false } } },
            { "Gritty Repeats", { { 4, 5.5f, 7 }, { true, false, true } } }, { "Wet Tiles", { { 1, 7, 5 }, { false, true, true } } } });
        put (pedalBuzzTone, 1, {
            { "Angry Hornet", { { 10, 5.6f }, {} } }, { "London 1966", { { 7, 7.5f }, {} } }, { "Half A Hornet", { { 4.5f, 8.4f }, {} } }, { "Warm Nest", { { 2, 9.1f }, {} } } });
        put (pedalBopWah, -1, {
            { "Bop Bop Bop", { { 4, 2, 5, 0 }, { true, true } } }, { "Cocked Fuzz", { { 6, 1.2f, 5, 0 }, { true, false } } }, { "Clean Quack", { { 1.5f, 4, 5, 8 }, {} } }, { "Talking Fuzz", { { 1, 2, 5, 9 }, { true, false } } },
            { "Clean Chop", { { 5, 4, 5, 0 }, { false, true } } }, { "Machine Gun Wah", { { 2, 3, 9, 7 }, { true, true } } } });
        put (pedalDiver, -1, {
            { "Periscope Depth", { { 5.5f, 6, 6 }, { true } } }, { "Two Of You", { { 5.5f, 8, 6 }, {} } }, { "Only The Deep", { { 0, 10, 6 }, { true } } }, { "Lost Sonar", { { 3, 9, 0 }, { true } } }, { "Shadow Below", { { 6, 4, 9 }, { true } } } });
        put (pedalBigFoot, 0, {
            { "Orange And Blue", { { 2.2f, 8, 10 }, {} } }, { "Woolly Mammoth", { { 3.1f, 10, 0 }, {} } }, { "Ring Of The Neck", { { 4.7f, 3, 7 }, { true } } }, { "Full Stomp", { { 2.7f, 10, 10 }, { true } } }, { "Small Foot", { { 3.9f, 2, 10 }, {} } } });
        put (pedalPikPercussion, -1, {
            { "Bowed By Light", { { 3.5f, 5, 5 }, { false, true } } }, { "Slow Tide In", { { 1.5f, 5, 5 }, { false, true } } }, { "Ice Pick", { { 5, 5, 5 }, { false, false, true } } }, { "Marimba Hands", { { 8.5f, 5, 6 }, { false, false, true } } },
            { "Woodpecker", { { 5, 5, 2.5f }, { false, false, false, true } } }, { "Only A Volume Pedal", { { 8, 5, 5 }, { true } } } });
        put (pedalThrob, 0, {
            { "Slow Throb", { { 8, 7, 3, 5 }, {} } }, { "Church Chorale", { { 8, 5, 7, 6 }, {} } }, { "Seasick Bulb", { { 8, 10, 6.5f, 5 }, { true } } }, { "Dying Filament", { { 8, 10, 2, 2.5f }, {} } }, { "Gentle Vibrato", { { 8, 4, 6.5f, 6 }, { true } } } });
        put (pedalClanger, -1, {
            { "Broken Bells", { { 7, 6, 10, 3.5f, 0 }, { true, true } } }, { "Robot Riff", { { 8, 1.5f, 10, 3.5f, 0 }, { false, true } } }, { "Radio Between Stations", { { 7, 8, 6, 3.5f, 0 }, { true, true } } },
            { "Fast Shiver", { { 7, 0, 5, 3.5f, 0 }, { false, true } } }, { "Falling Metal", { { 7, 1, 8, 3.5f, 7 }, { true, true } } }, { "Cracked Bell", { { 7, 4, 7, 3.5f, 0 }, { true, true } } } });
        put (pedalBingo, -1, {
            { "Lucky Numbers", { { 6, 6.5f, 5, 3 }, { true } } }, { "Follow Me", { { 6, 5, 5, 3 }, {} } }, { "Robot Raffle", { { 6, 8.5f, 6, 3 }, { true } } }, { "Slow Draw", { { 6, 1, 5, 3.5f }, { true } } },
            { "Short Leash", { { 4, 5, 5, 3 }, {} } }, { "Fixed Honk", { { 6, 5, 0, 2.6f }, { true } } } });
        put (pedalTrombone, -1, {
            { "Bass Trombone", { { 4, 6, 6 }, {} } }, { "Whole Section", { { 5, 8, 2.5f }, { false, true, false } } }, { "Scooped Brass", { { 5, 7, 6 }, { true } } }, { "Muted Horn", { { 6, 1.5f, 6 }, {} } },
            { "Acid Tuba", { { 4.5f, 10, 6 }, { true, true, false } } }, { "Full Tuba", { { 4, 6, 6 }, { false, false, true } } } });
        put (pedalNoPick, -1, {
            { "Bowed Guitar", { { 8, 5, 6 }, {} } }, { "Soft Edge", { { 8, 2.5f, 6 }, {} } }, { "Slow Pad", { { 9, 7.5f, 7 }, {} } }, { "Long Breath", { { 9, 10, 7 }, {} } } });
        put (pedalSuitcase, -1, {
            { "Sixty Six", { { 6, 5, 10 }, { true, false } } }, { "Beach Luggage", { { 8.5f, 4, 10 }, { true, false } } }, { "Mike Jack", { { 6.5f, 4, 10 }, { true, true } } }, { "Small Room", { { 7, 5.5f, 3 }, { true, false } } }, { "Lost Luggage", { { 10, 0, 10 }, { true, false } } } });
        put (pedalSolidSurf, -1, {
            { "Solid Surf", { { 6, 5, 6 }, { true } } }, { "Silver Room", { { 5, 3, 3 }, { true } } }, { "Big Wave", { { 10, 8, 8 }, { true } } }, { "Dark Water", { { 10, 10, 0 }, { true } } }, { "Garage Splash", { { 8, 6, 10 }, { true } } } });
        put (pedalMohawk, 3, {
            { "Three Chords", { { 6, 7, 6, 6.6f }, {} } }, { "Basement Fuzz", { { 0, 5, 6, 5.2f }, {} } }, { "Safety Pins", { { 10, 9, 8.5f, 4.7f }, {} } }, { "Half And Half", { { 5, 6, 5, 6.9f }, {} } }, { "Low Budget", { { 3, 8, 2, 7.2f }, {} } } });
        put (pedalChainSaw, 0, {
            { "Angry Chain", { { 5.5f, 6, 6, 7 }, {} } }, { "Swedish Saw", { { 2.8f, 10, 10, 10 }, { true } } }, { "Scooped Garage", { { 5.9f, 9, 2, 6 }, {} } }, { "Rusty Chain", { { 5.6f, 4, 7, 2 }, { true } } }, { "Bay Area Rhythm", { { 5.9f, 7, 5.5f, 4 }, {} } } });
        put (pedalChauffeur, 0, {
            { "At Your Service", { { 6.4f, 5, 6, 5 }, {} } }, { "Sunday Drive", { { 8.2f, 5.5f, 5, 2 }, {} } }, { "Night Shift", { { 6.2f, 2.5f, 7, 6.5f }, {} } }, { "Fast Lane", { { 5.3f, 7, 6, 7.5f }, {} } },
            { "Pedal To The Metal", { { 5.4f, 5, 8, 10 }, {} } } });
        put (pedalMosto, 4, {
            { "Green Grapes", { { 5, 5, 6, 5, 5 }, {} } }, { "Nashville Must", { { 2.5f, 4, 7, 6, 8.6f }, {} } }, { "Harvest Crunch", { { 7, 6, 5, 6, 3.5f }, {} } }, { "Scooped Barrel", { { 9, 8, 1.5f, 7, 2.9f }, {} } },
            { "Pressed Hard", { { 10, 10, 10, 10, 1.1f }, {} } }, { "Clean Skin", { { 2, 5, 7, 5, 9.7f }, {} } } });
        put (pedalZip, 3, {
            { "Open Fly", { { 6, 7, 6, 4.1f, 2, 2 }, {} } }, { "Seventy Seven", { { 7, 5, 7, 5.8f, 0, 0 }, {} } }, { "Quick Zip", { { 7, 7, 8, 3.3f, 0, 3 }, { false, false, true, false } } }, { "Zipped Up", { { 3, 4, 7, 3.3f, 2, 2 }, { true } } },
            { "Low Rider", { { 8, 6, 7, 5.6f, 0, 2 }, { false, false, false, true } } }, { "Stuck Zipper", { { 7, 7, 8, 3.8f, 3, 3 }, { false, true } } }, { "Burst Seam", { { 6, 6, 7, 3, 8, 7 }, {} } } });
        put (pedalBarefoot, -1, {
            { "Barefoot", { { 3, 5 }, {} } }, { "Low Tide", { { 0, 5 }, {} } }, { "Hot Sand", { { 6.5f, 6 }, {} } }, { "Mud Between Toes", { { 4, 2 }, {} } }, { "Tiptoes", { { 2.5f, 9 }, {} } }, { "Running On Gravel", { { 10, 5.5f }, {} } } });
        put (pedalFly, -1, {
            { "Button Up", { { 7, 7, 5 }, {} } }, { "Half Open", { { 3, 3, 6 }, {} } }, { "Snap Fastener", { { 8, 5, 6 }, { true, false } } }, { "Low Waist", { { 7, 8, 5 }, { false, true } } }, { "Rubber Band", { { 8, 5, 3 }, { true, true } } } });
        put (pedalTornado, -1, {
            { "Eye Of The Storm", { { 6, 6.66f, 3, 7 }, {} } }, { "Rough Sea", { { 5, 3.33f, 3, 5 }, {} } }, { "Weather Wah", { { 4, 10, 3, 5 }, {} } }, { "Swell Pedal", { { 10, 0, 3, 5 }, {} } }, { "Air Raid", { { 8, 0, 4, 5 }, { true } } }, { "Hurricane", { { 10, 6.66f, 3, 10 }, {} } } });
        put (pedalBlackSheep, 2, {
            { "Black Sheep", { { 7, 6, 5.8f, 5 }, {} } }, { "Out Of The Flock", { { 10, 8, 5.3f, 5 }, { true } } }, { "Wool Coat", { { 5, 1, 5.8f, 5 }, {} } }, { "Counting Sheep", { { 0, 6, 6.7f, 5 }, {} } },
            { "Shorn", { { 3, 10, 5.6f, 5 }, { true } } }, { "Bell On The Neck", { { 7, 6, 5.8f, 0 }, { false, true } } } });
        put (pedalTriPhase, -1, {
            { "Slow Key", { { 0, 5, 5 }, {} } }, { "Medium Key", { { 0, 5, 5 }, { true } } }, { "Fast Key", { { 0, 9, 5 }, { false, true } } }, { "Between Two Keys", { { 4, 6, 5 }, {} } }, { "Deep Water", { { 0, 8, 2.5f }, {} } }, { "Parked", { { 0, 0, 4 }, {} } } });
        put (pedalFrenchToast, 0, {
            { "French Toast", { { 6.6f, 7, 5 }, { true } } }, { "Burnt Toast", { { 5.2f, 10, 8 }, { true } } }, { "Plain Bread", { { 6.9f, 7, 5 }, {} } }, { "Soaked In Milk", { { 7.3f, 5, 0 }, { true } } }, { "Crumbs", { { 7, 2, 7 }, { true } } }, { "Thick Slice", { { 7, 10, 2 }, {} } } });
        put (pedalMistress, -1, {
            { "Walking On Ice", { { 4, 5, 2 }, {} } }, { "Steel And Silk", { { 2, 8, 1 }, {} } }, { "Jet Affair", { { 8.5f, 10, 1.5f }, {} } }, { "Quick Goodbye", { { 3, 6, 8 }, {} } },
            { "Frozen Kiss", { { 8, 4, 0 }, { true } } }, { "Tin Heart", { { 10, 0, 0 }, { true } } } });
        put (pedalBonfire, 0, {
            { "Round The Fire", { { 6.2f, 5, 5, 0 }, {} } }, { "Big Box", { { 6.4f, 6, 4, 3.33f }, {} } }, { "Bright Solo", { { 4.4f, 4, 5, 6.66f }, {} } }, { "Under The Saddle", { { 6.8f, 5, 4, 10 }, {} } },
            { "All Strings", { { 5, 1, 7, 0 }, {} } }, { "Old Parlour", { { 7.6f, 7, 0, 0 }, {} } } });
        put (pedalQuack, 3, {
            { "Duck Walk", { { 6, 7, 3, 3.6f }, {} } }, { "Low Pond", { { 7, 7, 3, 3.1f }, { true } } }, { "Backwards Bill", { { 6, 7, 2, 5.5f }, { true, false, false, true } } }, { "Thin Feathers", { { 5, 6.5f, 1, 4.5f }, { false, true } } },
            { "High Flyer", { { 7, 7, 1, 3.1f }, { false, false, true } } }, { "Rubber Duck", { { 9.5f, 6.5f, 3, 2.8f }, {} } }, { "Barely A Quack", { { 3, 5.5f, 5, 6.1f }, { true } } } });
        put (pedalDoubleBeat, 2, {
            { "Heel And Toe", { { 4, 7, 5.1f, 0 }, { true, true } } }, { "Flamenco Fuzz", { { 4, 6, 4.6f, 0 }, { true, false } } }, { "Boots On Wood", { { 4, 8, 6.2f, 0 }, { true, false, true, false } } }, { "Castanets", { { 4, 8, 4.7f, 0 }, { true, false, false, true } } },
            { "Talking Heels", { { 1, 8, 5.8f, 9 }, { true, true } } }, { "Clean Steps", { { 1.5f, 5, 5, 8 }, { false, true } } }, { "Cocked Heel", { { 6.5f, 10, 5.4f, 0 }, { true, true, false, true } } } });
        put (pedalTide, -1, {
            { "Spring Tide", { { 7, 3.5f, 5 }, {} } }, { "Full Moon", { { 10, 0.5f, 5 }, {} } }, { "Ripples", { { 4, 6.5f, 6 }, {} } }, { "Undertow", { { 8, 2.5f, 2 }, {} } }, { "Harbour Lights", { { 5, 2, 8 }, {} } },
            { "Outboard Motor", { { 10, 10, 5 }, {} } }, { "Stuck Buoy", { { 0, 0, 4 }, {} } } });
        put (pedalTwins, -1, {
            { "Identical Twins", { { 4, 6, 5, 6, 3, 5 }, { true } } }, { "Blue Shimmer", { { 6.5f, 4, 5, 6, 3, 5 }, { true } } }, { "Seasick Twin", { { 7.5f, 10, 5, 6, 3, 5 }, { true } } }, { "Long Blue Wave", { { 4, 6, 5.5f, 5, 2, 7.5f }, { false, true } } },
            { "Jet Brother", { { 4, 6, 3, 10, 9, 5 }, { false, true } } }, { "Tin Whistle", { { 4, 6, 6, 1.5f, 10, 1.5f }, { false, true } } }, { "Good Twin, Evil Twin", { { 4.5f, 6, 3.5f, 10, 9, 5 }, {} } }, { "Verse And Chorus", { { 2, 4, 7, 6, 2, 6.5f }, {} } } });
        put (pedalChampion, -1, {
            { "Red Champion", { { 6, 4.5f, 6 }, {} } }, { "Ringside Slap", { { 2.6f, 2, 6.5f }, {} } }, { "Doubled Corner", { { 0.3f, 0, 9 }, {} } }, { "Twelve Rounds", { { 8, 7.8f, 6.5f }, {} } },
            { "Echo Without You", { { 9, 5.5f, 8 }, { true } } }, { "Knock Out", { { 10, 9.3f, 5.5f }, {} } } });
        put (pedalSermon, 0, {
            { "Sunday Sermon", { { 4.2f, 5 }, {} } }, { "Whispered Prayer", { { 4.1f, 1.5f }, {} } }, { "Funky Pulpit", { { 4.1f, 4 }, { false, true, true } } }, { "Long Amen", { { 4.1f, 10 }, {} } }, { "Fire And Brimstone", { { 4.1f, 8 }, { true } } }, { "Choir Boy", { { 4.2f, 6 }, { false, false, true } } } });
        for (size_t t = 0; t < v.size(); ++t)      // a pedal as it is put on the board has a name too, unless one of these is just that
        {
            const auto& d = allPedals()[t]; const auto same = [&] (const PedalPreset& p)
            {
                for (int k = 0; k < kKnobs; ++k) if (k != v[t].loud && std::abs (p.controls.knob[k] - d.defaults.knob[k]) > 0.01f) return false;
                return std::equal (p.controls.sw, p.controls.sw + kSwitches, d.defaults.sw);
            };
            if (std::none_of (v[t].list.begin(), v[t].list.end(), same)) v[t].list.insert (v[t].list.begin(), { "As It Comes", d.defaults });
        }
        return v;
    }();
    return juce::isPositiveAndBelow (type - 1, (int) all.size()) ? all[(size_t) type - 1] : none;
}
