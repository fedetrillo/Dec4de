#pragma once

// What the S1B3R14 is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace siberiakit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.0135;    // 200 W into 4 ohm (40 V peak) = -5 dBFS before the cab
constexpr double kFullSwing = 40.0;        // volts across the speaker where the rails begin

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Trans-Siberian",   { {"volume",7},{"bass",7},{"lomid",6},{"himid",6},{"treble",6},{"bright",0} } },
        { "Permafrost",       { {"volume",7},{"bass",9},{"lomid",4},{"himid",2},{"treble",1},{"bright",0} } },
        { "Fingers",          { {"volume",7},{"bass",6},{"lomid",8},{"himid",5},{"treble",3},{"bright",0} } },
        { "Slap, No Middle",  { {"volume",7},{"bass",8.5f},{"lomid",2},{"himid",5.5f},{"treble",9},{"bright",1} } },
        { "Plectrum Clank",   { {"volume",7},{"bass",6.5f},{"lomid",6},{"himid",8.5f},{"treble",8},{"bright",1} } },
        { "Warm Valve",       { {"volume",6},{"bass",8},{"lomid",8},{"himid",7},{"treble",5},{"bright",0} } },
        { "Fifty Volt Rails", { {"volume",9},{"bass",7.5f},{"lomid",8.5f},{"himid",8},{"treble",6},{"bright",0} } },
        { "Tank Column",      { {"volume",10},{"bass",10},{"lomid",9},{"himid",9.5f},{"treble",7},{"bright",0} } },
    };
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> { 0.0f, 10.0f, 0.01f }, def));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };
    knob ("volume", "Volume", 7.0f);
    onoff ("bright", "Bright", false);
    knob ("bass", "Bass", 7.0f); knob ("lomid", "Lo Mid", 6.0f); knob ("himid", "Hi Mid", 6.0f); knob ("treble", "Treble", 6.0f);
    onoff ("standby", "Standby", false);
}
} // namespace siberiakit
