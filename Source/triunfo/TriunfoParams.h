#pragma once

// What the TR1UNF0 3D is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace triunfokit
{
constexpr double kSpeakerToFS = 0.04;   // about 14 V peak on 8 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "input", 0 }, { "volume", 4 }, { "tone", 4 }, { "reverb", 0 }, { "speed", 5 }, { "depth", 0 }, { "trem", 1 }, { "tremsync", 0 },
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
        add ("Three Ellipses", { { "volume", 1.5f }, { "tone", 3 }, { "reverb", 4 } });
        add ("Charing Cross 1962", { { "volume", 1.8f }, { "tone", 4.5f }, { "reverb", 6 }, { "depth", 3 }, { "speed", 4 } });
        add ("Ten Watts Out", { { "volume", 5 }, { "tone", 3 } });
        add ("Bias Sway", { { "volume", 2 }, { "tone", 3 }, { "speed", 2 }, { "depth", 5.5f }, { "reverb", 3.5f } });
        add ("Deep Water", { { "volume", 1.5f }, { "tone", 3 }, { "reverb", 8 } });
        add ("Shut And Open", { { "volume", 3 }, { "tone", 3 }, { "speed", 8 }, { "depth", 9 } });
        add ("Flat Out Beat", { { "volume", 10 }, { "tone", 2 } });
        add ("Drowned Lead", { { "volume", 5 }, { "tone", 3 }, { "boost", 6 }, { "reverb", 5 } });
        add ("Eighths", { { "volume", 2 }, { "tone", 3.5f }, { "tremsync", 1 }, { "speed", 6 }, { "depth", 7 }, { "reverb", 3 } });
        add ("Dark Room", { { "volume", 4 }, { "tone", 0.5f }, { "reverb", 4 } });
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "input", 1 }, label + "Jack", StringArray { "1", "2" }, 0));
    knob ("volume", "Volume", 1.5f);
    knob ("tone", "Tone", 3.0f);
    knob ("reverb", "Reverb Volume", 4.0f);
    knob ("speed", "Tremolo Speed", 5.0f);
    knob ("depth", "Tremolo Depth", 0.0f);
    onoff ("trem", "Tremolo Footswitch", true);
    onoff ("tremsync", "Tremolo Sync", false);
}

// SPEED with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }
} // namespace triunfokit
