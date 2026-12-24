#pragma once

// What the TUB3 II is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace tube2kit
{
constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
constexpr double kOutToFS = 0.18;     // CRUNCH flat out at MASTER 5 (about 1.4 V peak) = about -12 dBFS

constexpr const char* kKnobIds[] = { "vol1", "gain2", "vol2", "gain3", "voice3", "vol3", "bass", "mid", "treble", "master" };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Clean Studio",   { {"channel",0},{"vol1",5},{"bass",5},{"mid",5.5f},{"treble",6},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",0} } },
        { "Clean Sparkle",  { {"channel",0},{"vol1",7},{"bass",6},{"mid",3},{"treble",7.5f},{"master",4},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.2f},{"roomsize",0.35f},{"gateon",0} } },
        { "Crunch Rhythm",  { {"channel",1},{"gain2",5},{"vol2",6},{"bass",5.5f},{"mid",6},{"treble",6},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.12f},{"roomsize",0.3f},{"gateon",0} } },
        { "Crunch Hot",     { {"channel",1},{"gain2",9},{"vol2",6},{"bass",5},{"mid",7},{"treble",5.5f},{"master",5},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",1},{"gatethr",-64} } },
        { "Lead Singing",   { {"channel",2},{"gain3",7},{"voice3",4},{"vol3",6},{"bass",5},{"mid",7},{"treble",5.5f},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.22f},{"roomsize",0.45f},{"gateon",1},{"gatethr",-62} } },
        { "Lead Scooped",   { {"channel",2},{"gain3",9},{"voice3",8},{"vol3",6},{"bass",7},{"mid",2.5f},{"treble",6.5f},{"master",5},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.35f},{"gateon",1},{"gatethr",-58} } },
        { "Into Power Amp", { {"channel",1},{"gain2",6},{"vol2",6},{"bass",5},{"mid",5},{"treble",5},{"master",5},{"cabon",0},{"roomon",0},{"gateon",0} } },
    };
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Channel", StringArray { "Clean", "Crunch", "Lead" }, 1));
    knob ("vol1", "Clean Volume", 5.0f);
    knob ("gain2", "Crunch Gain", 5.0f);
    knob ("vol2", "Crunch Volume", 6.0f);
    knob ("gain3", "Lead Gain", 6.0f);
    knob ("voice3", "Lead Voicing", 5.0f);
    knob ("vol3", "Lead Volume", 6.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("mid", "Mid", 5.0f);
    knob ("treble", "Treble", 5.0f);
    knob ("master", "Master", 5.0f);
}

} // namespace tube2kit
