#pragma once

// What the G2S7 is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace g257kit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the Micro jack
constexpr double kSpeakerToFS = 0.05;   // about 3.5 V peak on the 4 ohm speaker flat out (1.4 W)
constexpr double kTapeRef = 20.0;       // volts on the second plate = 0 VU into the tape

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Audizione Clean",      { {"volume",25},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
        { "Edge of Breakup",      { {"volume",50},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
        { "Crunch",               { {"volume",72},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
        { "Fuzz Flat Out",        { {"volume",100},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
        { "Tape Warm",            { {"volume",45},{"tape",1},{"taperec",5},{"tapewow",2},{"tapehiss",2},{"echoon",0},{"cabtype",0} } },
        { "Tape Saturated",       { {"volume",60},{"tape",1},{"taperec",8.5f},{"tapewow",3},{"tapehiss",3},{"echoon",0},{"cabtype",0} } },
        { "Tired Old Reel",       { {"volume",50},{"tape",1},{"taperec",6},{"tapewow",8},{"tapehiss",6},{"echoon",0},{"cabtype",0} } },
        { "Slapback",             { {"volume",55},{"tape",0},{"echoon",1},{"echotime",110},{"echorep",1},{"echomix",0.35f},{"cabtype",0} } },
        { "Tape Echo Fuzz",       { {"volume",100},{"tape",1},{"taperec",6},{"echoon",1},{"echotime",380},{"echorep",5},{"echomix",0.3f},{"cabtype",0} } },
        { "Fuzz into a 12\"",     { {"volume",100},{"tape",0},{"echoon",0},{"cabtype",6},{"roomon",1},{"roommix",0.2f} } },
    };
    return p;
}

inline void addVolume (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "volume", 1 }, label + "Volume", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)); })));
}

// the tape in the amp and the echo after the speaker
inline void addTapeParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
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
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    onoff ("tape", "Tape", false);
    knob ("taperec", "Tape Rec Level", 5.0f);
    knob ("tapewow", "Tape Wow", 3.0f);
    knob ("tapehiss", "Tape Hiss", 3.0f);
    onoff ("echoon", "Echo", false);
    {
        NormalisableRange<float> t (60.0f, 900.0f, 1.0f); t.setSkewForCentre (300.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "echotime", 1 }, label + "Echo Time", t, 320.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    }
    knob ("echorep", "Echo Repeats", 4.0f);
    unit ("echomix", "Echo Mix", 0.3f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "tapemodel", 1 }, label + "Tape Model", StringArray { "Classic", "Magnetic" }, 0));      // of the tape and of the echo: tape::Oxide
}

} // namespace g257kit
