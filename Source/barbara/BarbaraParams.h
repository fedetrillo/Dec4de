#pragma once

// What the S4NT4 B4RB4R4 is made of besides its circuit: its own parameters and the factory presets. The ids
// get a prefix in the suite.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace barbarakit
{
constexpr double kVoltsPerFS = 1.0;        // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.0099;    // 400 W into 4 ohm (57 V peak) = -5 dBFS before the cab
constexpr double kFullSwing = 57.0;        // volts across the speaker at full power

struct Knob { const char *id, *name; };
inline constexpr Knob bands[7] { { "eq50", "EQ 50 Hz" }, { "eq100", "EQ 100 Hz" }, { "eq250", "EQ 250 Hz" }, { "eq500", "EQ 500 Hz" },
                                 { "eq1k", "EQ 1 kHz" }, { "eq2k", "EQ 2 kHz" }, { "eq5k", "EQ 5 kHz" } };

inline const std::vector<decade::FactoryPreset>& presets()
{
    auto make = [] (const char* name, float volume, std::initializer_list<float> eq, int lo, int hi)
    {
        decade::FactoryPreset p { name, { { "volume", volume }, { "lo", (float) lo }, { "hi", (float) hi } } };
        int k = 0; for (float v : eq) p.values.push_back ({ bands[k++].id, v });
        return p;
    };
    //                               50    100   250   500   1k    2k    5k      LO HI
    static const std::vector<decade::FactoryPreset> p {
        make ("Flat And Clean", 6,   { 5,    5,    5,    5,    5,    5,    5    }, 0, 0),
        make ("Warm Contour",   5,   { 4.5f, 5,    5,    5,    4.5f, 4,    3    }, 1, 0),
        make ("Slap 1985",      5,   { 7,    6.5f, 4,    2.5f, 4,    6,    7.5f }, 0, 0),
        make ("Fingers Up",     6,   { 4.5f, 6,    6.5f, 6.5f, 6,    4.5f, 3    }, 0, 0),
        make ("Both Contours",  4,   { 5,    5,    5,    5,    5,    5,    4    }, 1, 1),
        make ("Pick Edge",      4.5f, { 5,   6,    5,    5,    6.5f, 6.5f, 4    }, 0, 1),
        make ("Tight Low",      7,   { 3,    6,    6.5f, 5,    5.5f, 5,    4.5f }, 0, 0),
        make ("Out Of Watts",   10,  { 5,    6.5f, 6.5f, 7,    6.5f, 5,    3    }, 0, 0),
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
    knob ("volume", "Volume", 6.0f);
    for (const auto& b : bands) knob (b.id, b.name, 5.0f);
    for (auto* id : { "lo", "hi" })
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + id, 1 }, label + (id[0] == 'l' ? "Contour Lo" : "Contour Hi"), StringArray { "Off", "On" }, 0));
}
} // namespace barbarakit
