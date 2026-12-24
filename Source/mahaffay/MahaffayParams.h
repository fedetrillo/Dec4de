#pragma once

// What the M4H4FF4Y is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace mahaffaykit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.5;    // about 1.3 V peak on the 8 ohm secondary flat out -> about -4 dBFS
constexpr double kLineToFS = 0.022;     // LINE OUT: the plate through 22n, about 30 V peak flat out

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Quarter Watt Crunch",  { {"gain",6},{"volume",6},{"gainmode",1},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Edge of Breakup",      { {"gain",4},{"volume",4},{"gainmode",1},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Cranked Plexi",        { {"gain",10},{"volume",10},{"gainmode",1},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",6},{"lid",10} } },
        { "Brite Pad Rhythm",     { {"gain",8},{"volume",8},{"gainmode",0},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Hi Pad Clean",         { {"gain",5},{"volume",7},{"gainmode",2},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",5},{"lid",10} } },
        { "Boosted Lead",         { {"gain",8},{"volume",9},{"gainmode",1},{"foot",1},{"boost",14},{"outsel",0},{"cabon",1},{"cabmodel",6},{"lid",10} } },
        { "Line Out Direct",      { {"gain",7},{"volume",6},{"gainmode",1},{"foot",1},{"boost",0},{"tone",4},{"outsel",1},{"cabon",1},{"cabmodel",6},{"lid",10} } },
        { "Desk Practice",        { {"gain",6},{"volume",5},{"gainmode",1},{"foot",1},{"boost",0},{"outsel",0},{"cabon",1},{"cabmodel",0},{"lid",3} } },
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

    knob ("gain", "Gain", 6.0f);
    knob ("volume", "Volume", 6.0f);
    knob ("tone", "Tone", 5.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "gainmode", 1 }, label + "Gain Switch", StringArray { "BRITE", "FULL", "HI" }, 1));
    onoff ("foot", "Footswitch", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "outsel", 1 }, label + "Output", StringArray { "SPEAKER", "LINE" }, 0));
}

} // namespace mahaffaykit
