#pragma once

// What the HON3Y is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace honeykit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.045;  // a fresh battery flat out (about 8 V peak) = about -9 dBFS after the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Bedroom Clean",   { {"drive",1},{"tone",6},{"volume",5},{"battery",10},{"cabon",1},{"cabtype",0},{"roomon",1},{"roommix",0.15f},{"roomsize",0.25f},{"gateon",0} } },
        { "Honey Crunch",    { {"drive",6.5f},{"tone",5},{"volume",6},{"battery",10},{"cabon",1},{"cabtype",0},{"roomon",1},{"roommix",0.2f},{"roomsize",0.3f},{"gateon",0} } },
        { "Dying Battery",   { {"drive",7.5f},{"tone",4},{"volume",8},{"battery",2},{"cabon",1},{"cabtype",0},{"roomon",1},{"roommix",0.2f},{"roomsize",0.3f},{"gateon",1},{"gatethr",-62} } },
        { "Full Fuzz",       { {"drive",10},{"tone",6.5f},{"volume",7},{"battery",8},{"cabon",1},{"cabtype",0},{"roomon",1},{"roommix",0.25f},{"roomsize",0.4f},{"gateon",1},{"gatethr",-60} } },
        { "Big Box 12",      { {"drive",7.5f},{"tone",5.5f},{"volume",6},{"battery",10},{"cabon",1},{"cabtype",5},{"roomon",1},{"roommix",0.2f},{"roomsize",0.45f},{"gateon",1},{"gatethr",-62} } },
        { "Lo-Fi 8",         { {"drive",5},{"tone",3},{"volume",7},{"battery",5},{"cabon",1},{"cabtype",3},{"roomon",0},{"gateon",0} } },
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

    knob ("drive", "Overdrive", 5.0f);
    knob ("tone", "Tone", 5.0f);
    knob ("volume", "Volume", 5.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "battery", 1 }, label + "Battery", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 10.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (6.8f + 0.24f * v, 1) + " V"; })));
}

} // namespace honeykit
