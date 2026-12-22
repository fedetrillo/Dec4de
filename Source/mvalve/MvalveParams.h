#pragma once

// What the MV4LV3 amp is made of besides its circuit: its own parameters, the factory presets and the output
// scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace mvalvekit
{
constexpr double kSpeakerToFS = 0.012;   // about 47 V peak flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "tube", 1 }, { "mix", 0 }, { "drive", 5 }, { "master", 5 }, { "hi1", 4 }, { "mid1", 6 }, { "lo1", 8 }, { "vol", 5 }, { "hi2", 2.5f }, { "mid2", 7 }, { "lo2", 8 },
        { "reverb", 0 }, { "boost", 0 }, { "cabmodel", 0 }, { "lid", 10 }, { "cabon", 1 } };
    static const std::vector<decade::FactoryPreset> p = []
    {
        std::vector<decade::FactoryPreset> out;
        auto add = [&out] (const char* name, std::vector<std::pair<const char*, float>> changes)
        {
            decade::FactoryPreset f { name, {} };
            for (auto kv : base)
            {
                for (const auto& c : changes) if (juce::String (c.first) == kv.first) kv.second = c.second;
                f.values.push_back ({ kv.first, kv.second });
            }
            out.push_back (std::move (f));
        };
        add ("Colorado Clean", { { "tube", 0 }, { "vol", 4 }, { "reverb", 2.5f } });
        add ("Forty Volt Crunch", { { "drive", 3 }, { "master", 7.5f } });
        add ("Starved Lead", { { "drive", 7 }, { "master", 7 }, { "hi1", 4.5f }, { "mid1", 7 }, { "reverb", 2.5f } });
        add ("Desert Low", { { "drive", 6 }, { "master", 8.5f }, { "hi1", 2.5f }, { "mid1", 8 }, { "lo1", 9 } });
        add ("Both At Once", { { "mix", 1 }, { "drive", 6 }, { "master", 7.5f }, { "vol", 3.5f }, { "reverb", 2 } });
        add ("Edge Of The FETs", { { "tube", 0 }, { "vol", 6.5f }, { "lo2", 7 } });
        add ("Scooped Nineties", { { "drive", 8 }, { "master", 7.5f }, { "hi1", 7 }, { "mid1", 1 }, { "lo1", 9 } });
        add ("Glass Front", { { "tube", 0 }, { "vol", 3.5f }, { "hi2", 6 }, { "mid2", 5 }, { "lo2", 9 }, { "reverb", 4 } });
        add ("Everything Up", { { "drive", 10 }, { "master", 10 }, { "hi1", 5 }, { "mid1", 10 }, { "lo1", 5 } });
        add ("Three Springs", { { "tube", 0 }, { "vol", 3.5f }, { "hi2", 3.5f }, { "reverb", 8.5f } });
        return out;
    }();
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
    onoff ("tube", "Tube Channel", false);
    onoff ("mix", "Mix", false);
    knob ("drive", "Tube Drive", 5.0f);
    knob ("master", "Tube Master", 7.0f);
    knob ("hi1", "Tube Hi", 4.0f);
    knob ("mid1", "Tube Mid", 6.0f);
    knob ("lo1", "Tube Lo", 8.0f);
    knob ("vol", "Clean Volume", 4.0f);
    knob ("hi2", "Clean Hi", 2.5f);
    knob ("mid2", "Clean Mid", 7.0f);
    knob ("lo2", "Clean Lo", 8.0f);
    knob ("reverb", "Reverb", 2.5f);
}
} // namespace mvalvekit
