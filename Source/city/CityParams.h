#pragma once

// What the C1TY 120B is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace citykit
{
constexpr double kVoltsPerFS = 1.0;      // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.0085;  // full power (44 V at the speaker) = about -8 dBFS before the cab

enum Jack { jackNormal = 0, jackBrilliant, jackBridged };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        // the owner's own amp, read off the tape marks: channels bridged
        { "Fede's Tape",     { {"jack",2},{"atten",0},{"normal",5},{"brilliant",2},{"bass",5.5f},{"middle",1.5f},{"treble",3.5f},{"presence",5},{"cabtype",3} } },
        { "Fede's Tape + RAT", { {"jack",2},{"atten",0},{"normal",5},{"brilliant",2},{"bass",5.5f},{"middle",1.5f},{"treble",3.5f},{"presence",5},{"cabtype",3},{"raton",1},{"ratdist",5},{"ratfilter",4},{"ratvol",5} } },
        { "Clean Headroom",  { {"jack",0},{"atten",0},{"normal",3},{"brilliant",0},{"bass",5},{"middle",5},{"treble",5},{"presence",4},{"cabtype",2} } },
        { "Brilliant Chime", { {"jack",1},{"atten",0},{"normal",0},{"brilliant",4},{"bass",4},{"middle",6},{"treble",6},{"presence",5},{"cabtype",1} } },
        { "Bridged Roar",    { {"jack",2},{"atten",0},{"normal",9},{"brilliant",6},{"bass",6},{"middle",7},{"treble",6},{"presence",6},{"cabtype",3} } },
        { "Scooped Wall",    { {"jack",2},{"atten",0},{"normal",8},{"brilliant",3},{"bass",8},{"middle",1},{"treble",7},{"presence",7},{"cabtype",2} } },
        { "Attenuated Bass", { {"jack",0},{"atten",1},{"normal",6},{"brilliant",0},{"bass",7},{"middle",5},{"treble",3},{"presence",3},{"cabtype",7} } },
    };
    return p;
}

// the front: which jacks are in use and the six knobs
inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto onoff = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def)); };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "jack", 1 }, label + "Input", StringArray { "Normal", "Brilliant", "Bridged" }, 2));
    onoff ("atten", "Attenuated Input", false);
    knob ("normal", "Normal Volume", 5.0f);
    knob ("brilliant", "Brilliant Volume", 2.0f);
    knob ("bass", "Bass", 5.5f);
    knob ("middle", "Middle", 1.5f);
    knob ("treble", "Treble", 3.5f);
    knob ("presence", "Presence", 5.0f);
}

// the RAT in front of the amp, and how much its supply sags
inline void addRatAndSag (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto onoff = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def)); };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    onoff ("raton", "RAT", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "ratmode", 1 }, label + "RAT Clipping", StringArray { "RAT2", "Turbo", "Dirty" }, 0));
    knob ("ratdist", "RAT Distortion", 5.0f);
    knob ("ratfilter", "RAT Filter", 4.0f);
    knob ("ratvol", "RAT Volume", 5.0f);
    unit ("sag", "Sag", 0.3f);
}

} // namespace citykit
