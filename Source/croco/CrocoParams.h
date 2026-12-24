#pragma once

// What the CR0C0 5 amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace crocokit
{
constexpr double kSpeakerToFS = 0.08;   // about 7 V peak on 3 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "input", 0 }, { "vol1", 5 }, { "vol2", 0 }, { "tone", 5 }, { "speed", 4 }, { "depth", 6 }, { "trem", 0 }, { "tremsync", 0 },
        { "boost", 0 }, { "cabmodel", 0 }, { "lid", 10 }, { "cabon", 1 } };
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
        add ("Croc Clean", { { "vol1", 3 } });
        add ("Mercury Tremolo", { { "vol1", 4 }, { "trem", 1 }, { "speed", 3 }, { "depth", 7 } });
        add ("Five Watts Out", { { "vol1", 6.5f } });
        add ("Bitten", { { "vol1", 9 }, { "tone", 4 } });
        add ("Swamp", { { "vol1", 6 }, { "tone", 2 }, { "trem", 1 }, { "speed", 0 }, { "depth", 8 } });
        add ("Snapping Jaws", { { "vol1", 5.5f }, { "trem", 1 }, { "speed", 8 }, { "depth", 10 } });
        add ("Both Jacks", { { "input", 2 }, { "vol1", 7 }, { "vol2", 4 }, { "tone", 6 } });
        add ("Fuzzy Reptile", { { "vol1", 10 }, { "tone", 3 }, { "boost", 4 } });
        add ("Eighths", { { "vol1", 4.5f }, { "trem", 1 }, { "tremsync", 1 }, { "speed", 6 }, { "depth", 9 } });
        add ("Glass Scales", { { "vol1", 2.5f }, { "tone", 9.5f } });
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "input", 1 }, label + "Input", StringArray { "I", "II", "I + II" }, 0));
    knob ("vol1", "Volume I", 3.0f);
    knob ("vol2", "Volume II", 0.0f);
    knob ("tone", "Tone", 5.0f);
    knob ("speed", "Tremolo Speed", 4.0f);
    knob ("depth", "Tremolo Depth", 6.0f);
    onoff ("trem", "Tremolo", false);
    onoff ("tremsync", "Tremolo Sync", false);
}

// SPEED with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }
} // namespace crocokit
