#pragma once

// What the Sportsman amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace sportsmankit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.024;  // about 18 V peak on the 4 ohm secondary flat out -> about -7 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Blue Plate Special", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6.5f},{"tone",4},{"speed",5},{"intensity",0},{"reverb",3.5f},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Standard Crunch", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",8},{"stdtone",3},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Surf Drip", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6},{"tone",6},{"speed",5},{"intensity",0},{"reverb",8},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Slow Throb", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6.5f},{"tone",4},{"speed",1},{"intensity",8},{"reverb",3},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Noir Shimmer", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6},{"tone",3},{"speed",7.5f},{"intensity",6},{"reverb",6},{"tremsw",1},{"revsw",1},{"boost",0},{"output",2},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Both Channels", { {"channel",2},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",6.5f},{"stdtone",2.5f},{"volume",6.5f},{"tone",5},{"speed",5},{"intensity",0},{"reverb",3.5f},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Flat Out", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",10},{"stdtone",4},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",-6},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Boosted Lead", { {"channel",2},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",8},{"stdtone",3},{"volume",8},{"tone",4},{"speed",5},{"intensity",0},{"reverb",3},{"tremsw",1},{"revsw",1},{"boost",12},{"output",-7},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Treble Jack Twang", { {"channel",1},{"stdjack",1},{"fxjack",0},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",8},{"tone",3.5f},{"speed",5},{"intensity",0},{"reverb",4},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Bass Through Standard", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",6.5f},{"stdtone",0.5f},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",2},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        { "Drowned Ship", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",7.5f},{"tone",3},{"speed",0.5f},{"intensity",10},{"reverb",10},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Channel", StringArray { "Standard", "Tremolo-Reverb", "Both" }, 1));
    knob ("stdvolume", "Standard Volume", 5.0f);
    knob ("stdtone", "Standard Tone", 3.0f);
    knob ("volume", "Volume", 6.5f);
    knob ("tone", "Tone", 4.0f);
    knob ("speed", "Tremolo Speed", 5.0f);
    knob ("intensity", "Tremolo Intensity", 0.0f);
    knob ("reverb", "Reverb Intensity", 3.5f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "stdjack", 1 }, label + "Standard Input", StringArray { "HIGH", "LOW" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "fxjack", 1 }, label + "Tremolo-Reverb Input", StringArray { "HIGH", "LOW" }, 1));
    onoff ("phase", "Phase (both channels)", true);
    onoff ("tremsw", "Tremolo Switch", true);
    onoff ("revsw", "Reverb Switch", true);
    onoff ("standby", "Standby", false);
}

} // namespace sportsmankit
