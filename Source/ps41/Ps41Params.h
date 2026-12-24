#pragma once

// What the PS4-1 is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace ps41kit
{
constexpr double kVoltsPerFS = 0.25;  // 0 dBFS in = 0.25 V at the jack (matched to the PSA-1 plugin)
constexpr double kOutToFS = 0.23;     // same 1 kHz gain as the PSA-1 plugin at default settings (checked against the plugin in Pro Tools)
constexpr double kDriveSwing = 3.7;   // U4b swing with the TLC2272 stages on their rails: what the DRIVE lamp calls 1

constexpr int kNumKnobs = 8;
constexpr const char* kKnobIds[kNumKnobs] { "preamp", "buzz", "punch", "crunch", "drive", "low", "high", "level" };

// knob order: PRE-AMP BUZZ PUNCH CRUNCH DRIVE LOW HIGH LEVEL (0..10)
inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Clean Studio",    { {"preamp",2},{"buzz",5},{"punch",5.5f},{"crunch",3},{"drive",0},{"low",5.5f},{"high",6},{"level",9.5f},{"gateon",0} } },
        { "Funk Clean",      { {"preamp",3},{"buzz",3.5f},{"punch",6},{"crunch",5},{"drive",1},{"low",4.5f},{"high",7},{"level",8.5f},{"gateon",0} } },
        { "Bluesy Edge",     { {"preamp",5},{"buzz",5},{"punch",6},{"crunch",4},{"drive",3},{"low",5},{"high",5},{"level",6},{"gateon",0} } },
        { "British Crunch",  { {"preamp",6},{"buzz",4},{"punch",7},{"crunch",6},{"drive",4.5f},{"low",5},{"high",5.5f},{"level",4.5f},{"gateon",0} } },
        { "Singing Lead",    { {"preamp",7},{"buzz",5.5f},{"punch",6.5f},{"crunch",5},{"drive",7},{"low",5.5f},{"high",5},{"level",3.8f},{"gateon",1},{"gatethr",-62} } },
        { "Modern Hi-Gain",  { {"preamp",8},{"buzz",6.5f},{"punch",3},{"crunch",7},{"drive",9},{"low",6.5f},{"high",6},{"level",3.5f},{"gateon",1},{"gatethr",-56} } },
        { "Bass DI",         { {"preamp",3},{"buzz",6},{"punch",5},{"crunch",3},{"drive",2},{"low",6},{"high",5},{"level",8},{"gateon",0} } },
        { "Bass Grind",      { {"preamp",6},{"buzz",6},{"punch",6},{"crunch",5},{"drive",6},{"low",5},{"high",5.5f},{"level",2.5f},{"gateon",0} } },
    };
    return p;
}

// The id of one of its own parameters. In a suite "level" is taken: every amp has its LEVEL there.
inline juce::String ownId (const juce::String& pre, const juce::String& id) { return pre + (pre.isNotEmpty() && id == "level" ? juce::String ("levelknob") : id); }

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ownId (pre, id), 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };

    const char* knobNames[kNumKnobs] { "Pre-Amp", "Buzz", "Punch", "Crunch", "Drive", "Low", "High", "Level" };
    for (int i = 0; i < kNumKnobs; ++i) knob (kKnobIds[i], knobNames[i], 5.0f);
}

} // namespace ps41kit
