#pragma once

// What the Thunder amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace thunderkit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.022;  // about 26 V peak on the 8 ohm secondary flat out -> about -5 dBFS before the cab
constexpr double kLampVolts = 434.0;    // the pilot lamp reads both circuits on the 1965 scale

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Blue Tolex Crunch", { {"version",0},{"volume",6.5f},{"tone",7},{"boost",0},{"jack",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Edge of Breakup", { {"version",0},{"volume",4},{"tone",7.5f},{"boost",0},{"jack",0},{"output",5},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Flat Out", { {"version",0},{"volume",10},{"tone",7},{"boost",0},{"jack",0},{"output",-8},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Boosted Lead", { {"version",0},{"volume",8},{"tone",7.5f},{"boost",12},{"jack",0},{"output",-8},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Slide Growl", { {"version",0},{"volume",7.5f},{"tone",5.5f},{"boost",6},{"jack",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Clean Jangle", { {"version",0},{"volume",3.5f},{"tone",9.5f},{"boost",0},{"jack",1},{"output",6},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Bass Combo", { {"version",0},{"volume",6.5f},{"tone",4},{"boost",0},{"jack",1},{"output",3},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Fuzzy Collapse", { {"version",0},{"volume",10},{"tone",9},{"boost",20},{"jack",0},{"output",-14},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "12\" Session", { {"version",0},{"volume",6.5f},{"tone",7.5f},{"boost",0},{"jack",0},{"output",3},{"cabon",1},{"cabmodel",6},{"lid",10} } },
        { "Next Room", { {"version",0},{"volume",9},{"tone",7},{"boost",0},{"jack",0},{"output",1},{"cabon",1},{"cabmodel",0},{"lid",3} } },
        { "1966 Growl", { {"version",1},{"volume",8.5f},{"tone",6.5f},{"boost",0},{"jack",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "1966 Pushed", { {"version",1},{"volume",10},{"tone",8},{"boost",10},{"jack",0},{"output",-7},{"cabon",1},{"cabmodel",0},{"lid",10} } },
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
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };

    knob ("volume", "Volume", 6.5f);
    knob ("tone", "Tone", 7.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "jack", 1 }, label + "Input Jack", StringArray { "HI", "LO" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "version", 1 }, label + "Circuit", StringArray { "1965", "1966" }, 0));
    onoff ("standby", "Standby", false);
}

} // namespace thunderkit
