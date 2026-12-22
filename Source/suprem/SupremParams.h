#pragma once

// What the Suprem amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace supremkit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS[2] { 0.017, 0.024 };  // the 55 W and the 30 W head end up about as loud: -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Super 80 Crunch", { {"model",0},{"volume",3.5f},{"bass",5},{"treble",6},{"master",3},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",0},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Super 80 Clean", { {"model",0},{"volume",2},{"bass",5},{"treble",6},{"master",1},{"hall",2},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",9},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Super 80 Flat Out", { {"model",0},{"volume",6},{"bass",4.5f},{"treble",6.5f},{"master",8},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-10},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Beat Club", { {"model",0},{"volume",2.6f},{"bass",4},{"treble",7.5f},{"master",3},{"hall",4},{"vibon",1},{"vibrato",4},{"tempo",5.5f},{"boost",0},{"output",3},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Bass Head", { {"model",0},{"volume",2.6f},{"bass",7.5f},{"treble",4},{"master",2},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",8},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Luxor 30 Clean", { {"model",1},{"volume",3},{"bass",6},{"treble",6},{"master",5},{"hall",3.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",2},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Luxor 30 Breakup", { {"model",1},{"volume",5.5f},{"bass",6},{"treble",6},{"master",5},{"hall",2.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-4},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Luxor 30 Flat Out", { {"model",1},{"volume",9},{"bass",6},{"treble",6},{"master",5},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-9.5f},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Surf in Swabia", { {"model",1},{"volume",3.5f},{"bass",6},{"treble",7},{"master",5},{"hall",7},{"vibon",1},{"vibrato",5},{"tempo",6},{"boost",0},{"output",1},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Boosted Lead", { {"model",1},{"volume",7},{"bass",6},{"treble",6},{"master",5},{"hall",3.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",12},{"output",-12},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        { "Drowned Hall", { {"model",1},{"volume",3.5f},{"bass",6},{"treble",6},{"master",5},{"hall",9.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",1},{"cabmodel",0},{"lid",10},{"cabon",1} } },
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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "model", 1 }, label + "Model", StringArray { "Super 80", "Luxor 30" }, 0));
    knob ("volume", "Volume", 3.5f);
    knob ("bass", "Bass", 5.0f);
    knob ("treble", "Treble", 6.0f);
    knob ("master", "Master", 3.0f);
    knob ("hall", "Echo-Hall", 0.0f);
    onoff ("vibon", "Vibrato On", false);
    knob ("vibrato", "Vibrato", 5.0f);
    knob ("tempo", "Tempo", 5.0f);
    onoff ("vibsync", "Vibrato Sync", false);
    onoff ("standby", "Standby", false);
}

// TEMPO with SYNC on: its eleven marks are note lengths, slow to fast
constexpr int kDivs = 11;
inline int divIndex (float tempo) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (tempo)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }

} // namespace supremkit
