#pragma once

// What the B4SS K1NG is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace basskingkit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.02;      // 45 W into 8 ohm (27 V peak) = -5 dBFS before the cab
constexpr double kFullSwing = 26.8;        // volts across 8 ohm where the needle enters the red
enum Inputs { inputI = 0, inputII, inputBoth };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Straubing 1966",  { {"inputs",1},{"vol2",6},{"bass2",4.5f},{"treb2",5},{"echo2",0},{"master",5},{"mtreble",4.5f},{"mbass",5},{"limiter",1} } },
        { "Beat Band",       { {"inputs",1},{"vol2",7},{"bass2",5},{"treb2",3.5f},{"echo2",0},{"master",6},{"mtreble",3.5f},{"mbass",5.5f},{"limiter",1} } },
        { "Flatwounds",      { {"inputs",1},{"vol2",5.5f},{"bass2",5.5f},{"treb2",2},{"echo2",0},{"master",5},{"mtreble",3},{"mbass",6},{"limiter",1} } },
        { "Plectrum",        { {"inputs",1},{"vol2",6.5f},{"bass2",3.5f},{"treb2",7},{"echo2",0},{"master",5.5f},{"mtreble",6},{"mbass",5},{"limiter",1} } },
        { "Into the Diodes", { {"inputs",1},{"vol2",8},{"bass2",4},{"treb2",5.5f},{"echo2",0},{"master",8},{"mtreble",4.5f},{"mbass",5},{"limiter",1} } },
        { "Two EL34 Flat Out", { {"inputs",1},{"vol2",8.5f},{"bass2",3.5f},{"treb2",6},{"echo2",0},{"master",8.5f},{"mtreble",4},{"mbass",4.5f},{"limiter",0} } },
        { "Both Inputs",     { {"inputs",2},{"vol1",6.5f},{"bass1",7},{"treb1",1},{"echo1",0},{"vol2",6.5f},{"bass2",1},{"treb2",7},{"echo2",0},{"master",6},{"mtreble",5},{"mbass",5},{"limiter",1} } },
        { "Echo-Hall",       { {"inputs",1},{"vol2",6},{"bass2",4},{"treb2",5.5f},{"echo2",7},{"master",5},{"mtreble",4.5f},{"mbass",5},{"limiter",1},{"echotime",270},{"echorep",5},{"echowear",3} } },
        { "Echo Only on the Highs", { {"inputs",2},{"vol1",6},{"bass1",6},{"treb1",3},{"echo1",0},{"vol2",6},{"bass2",0},{"treb2",7},{"echo2",8.5f},{"master",5},{"mtreble",4.5f},{"mbass",5},{"limiter",1},{"echotime",360},{"echorep",6},{"echowear",4} } },
        { "Guitar Too",      { {"inputs",1},{"vol2",7},{"bass2",3},{"treb2",7},{"echo2",3},{"master",6},{"mtreble",6},{"mbass",3.5f},{"limiter",1},{"echotime",120},{"echorep",2},{"echowear",2},{"cabmodel",10} } },
    };
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto ranged = [&] (const char* id, const char* name, NormalisableRange<float> r, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, r, def));
    };
    auto knob = [&] (const char* id, const char* name, float def) { ranged (id, name, { 0.0f, 10.0f, 0.01f }, def); };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "inputs", 1 }, label + "Input", StringArray { "Input I", "Input II", "I + II" }, 1));
    knob ("vol1", "I Volume", 6.0f);  knob ("bass1", "I Bass", 4.5f);  knob ("treb1", "I Treble", 5.0f);  knob ("echo1", "I Echo", 0.0f);
    knob ("vol2", "II Volume", 6.0f); knob ("bass2", "II Bass", 4.5f); knob ("treb2", "II Treble", 5.0f); knob ("echo2", "II Echo", 0.0f);
    knob ("master", "Master", 5.0f);  knob ("mtreble", "Master Treble", 4.5f); knob ("mbass", "Master Bass", 5.0f);
    onoff ("limiter", "Diode Limiter", true);
    onoff ("standby", "Standby", false);
    ranged ("echotime", "Echo Time", { 60.0f, 900.0f, 0.1f, 0.5f }, 210.0f);
    knob ("echorep", "Echo Repeats", 4.0f);
    knob ("echowear", "Echo Wear", 2.0f);
}
} // namespace basskingkit
