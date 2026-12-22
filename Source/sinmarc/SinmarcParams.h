#pragma once

// What the S1N M4RC4 is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace sinmarckit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.0162;    // 75 W into 8 ohm (34.6 V peak) = -5 dBFS before the cab
constexpr double kFullSwing = 34.6;        // volts across 8 ohm where the two halves of the magic eye meet
enum Inputs { contrabajo = 0, guitarraBaja, both };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Barcelona 1968",     { {"inputs",1},{"low2",0},{"vol2",4.5f},{"treb2",4},{"bass2",5},{"flip",0} } },
        { "Double Bass",        { {"inputs",0},{"low1",0},{"vol1",6},{"treb1",4},{"bass1",3.5f},{"flip",0} } },
        { "Flatwounds",         { {"inputs",1},{"low2",0},{"vol2",4.5f},{"treb2",1},{"bass2",6},{"flip",0} } },
        { "Plectrum",           { {"inputs",1},{"low2",0},{"vol2",4.5f},{"treb2",6.5f},{"bass2",4},{"flip",0} } },
        { "Closing the Eye",    { {"inputs",1},{"low2",0},{"vol2",6.5f},{"treb2",4.5f},{"bass2",4.5f},{"flip",0} } },
        { "Two EL34 at 545 V",  { {"inputs",1},{"low2",0},{"vol2",9},{"treb2",5},{"bass2",3},{"flip",0} } },
        { "Three Stages",       { {"inputs",0},{"low1",0},{"vol1",7.5f},{"treb1",7},{"bass1",2},{"flip",0} } },
        { "Both as Wired",     { {"inputs",2},{"low1",0},{"vol1",5},{"treb1",3},{"bass1",5},{"low2",0},{"vol2",5},{"treb2",5.5f},{"bass2",3},{"flip",0} } },
        { "Both in Phase",     { {"inputs",2},{"low1",0},{"vol1",5},{"treb1",3},{"bass1",5},{"low2",0},{"vol2",5},{"treb2",5.5f},{"bass2",3},{"flip",1} } },
        { "Guitar Too",         { {"inputs",1},{"low2",0},{"vol2",6},{"treb2",5},{"bass2",2},{"flip",0},{"cabmodel",18} } },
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
    auto choice = [&] (const char* id, const char* name, StringArray s, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + id, 1 }, label + name, s, def)); };

    choice ("inputs", "Channel", { "Contrabajo", "Guitarra Baja", "Both" }, 1);
    choice ("low1", "Contrabajo Jack", { "1", "2" }, 0);
    knob ("vol1", "Contrabajo Volume", 6.0f); knob ("treb1", "Contrabajo Treble", 4.0f); knob ("bass1", "Contrabajo Bass", 3.5f);
    choice ("low2", "Guitarra Baja Jack", { "1", "2" }, 0);
    knob ("vol2", "Guitarra Baja Volume", 4.5f); knob ("treb2", "Guitarra Baja Treble", 4.0f); knob ("bass2", "Guitarra Baja Bass", 5.0f);
    choice ("flip", "Channel Phase", { "As Wired", "In Phase" }, 0);
}
} // namespace sinmarckit
