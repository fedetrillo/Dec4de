#pragma once

// What the FUTUR4M4 is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace futuramakit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.02;      // 6 W into 15 ohm (13.4 V peak) = -11 dBFS before the cab: the peaks go to twice that
constexpr double kFullSwing = 13.4;        // volts across the speaker at full power

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Six Watts",       { {"volume1",3.5f},{"volume2",5},{"tone",5},{"input",0} } },
        { "Round Thump",     { {"volume1",2.5f},{"volume2",5},{"tone",0.5f},{"input",0} } },
        { "Beat Club",       { {"volume1",4.5f},{"volume2",5},{"tone",3},{"input",0} } },
        { "Pick And Neon",   { {"volume1",3},{"volume2",5},{"tone",10},{"input",0} } },
        { "Class A Growl",   { {"volume1",6},{"volume2",5},{"tone",4},{"input",0} } },
        { "Loaded Input",    { {"volume1",10},{"volume2",0},{"tone",3},{"input",0} } },
        { "Both Jacks",      { {"volume1",7},{"volume2",7},{"tone",6},{"input",2} } },
        { "Flat Out",        { {"volume1",10},{"volume2",10},{"tone",7},{"input",2} } },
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
    knob ("volume1", "Volume 1", 3.5f); knob ("volume2", "Volume 2", 5.0f); knob ("tone", "Tone", 5.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "input", 1 }, label + "Input", StringArray { "1", "2", "1 + 2" }, 0));
}
} // namespace futuramakit
