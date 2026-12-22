#pragma once

// What the C0L1S3UM is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace coliseumkit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.0135;    // 210 W into 4 ohm (41 V peak) = -5 dBFS before the cab
constexpr double kFullSwing = 41.0;        // volts across the speaker where the rails begin

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Main Stage",      { {"volume",5.5f},{"lobass",6},{"hibass",6},{"mid",5},{"treble",4},{"brite",0},{"midhi",0},{"trebhi",0} } },
        { "Lo Tide",         { {"volume",5.5f},{"lobass",9.5f},{"hibass",6.5f},{"mid",2},{"treble",0.5f},{"brite",0},{"midhi",0},{"trebhi",0} } },
        { "Fingers",         { {"volume",5.5f},{"lobass",4.5f},{"hibass",7.5f},{"mid",6},{"treble",2},{"brite",0},{"midhi",0},{"trebhi",0} } },
        { "Scooped Arena",   { {"volume",5.5f},{"lobass",8},{"hibass",7},{"mid",1},{"treble",5.5f},{"brite",0},{"midhi",0},{"trebhi",1} } },
        { "Pick And Brite",  { {"volume",6},{"lobass",9},{"hibass",8},{"mid",5},{"treble",5},{"brite",1},{"midhi",1},{"trebhi",1} } },
        { "Mid Hi Growl",    { {"volume",6.5f},{"lobass",5},{"hibass",6},{"mid",8.5f},{"treble",3},{"brite",0},{"midhi",1},{"trebhi",0} } },
        { "Hot Transistors", { {"volume",7.5f},{"lobass",5},{"hibass",7},{"mid",7},{"treble",4},{"brite",0},{"midhi",0},{"trebhi",0} } },
        { "Doom Slab",       { {"volume",10},{"lobass",8},{"hibass",9},{"mid",7},{"treble",2.5f},{"brite",0},{"midhi",0},{"trebhi",0} } },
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
    auto choice = [&] (const char* id, const char* name, StringArray c) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + id, 1 }, label + name, c, 0)); };
    knob ("volume", "Volume", 5.5f); choice ("brite", "Brite", { "Norm", "Brite" });
    knob ("lobass", "Lo Bass", 6.0f); knob ("hibass", "Hi Bass", 6.0f);
    knob ("mid", "Mid", 5.0f); choice ("midhi", "Mid Range", { "Lo", "Hi" });
    knob ("treble", "Treble", 4.0f); choice ("trebhi", "Treble Range", { "Lo", "Hi" });
    choice ("input", "Input", { "1", "2 (-6 dB)" });
    choice ("polarity", "Polarity", { "Normal", "Inverted" });
}
} // namespace coliseumkit
