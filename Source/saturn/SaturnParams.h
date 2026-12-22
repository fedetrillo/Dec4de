#pragma once

// What the Saturn amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace saturnkit
{
constexpr double kSpeakerToFS = 0.0155;   // about 36 V peak on 7.5 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "channel", 0 }, { "low1", 0 }, { "low2", 0 },
        { "vol1", 5 }, { "treble1", 6 }, { "bass1", 5 }, { "reverb1", 0 }, { "depth1", 0 },
        { "vol2", 5 }, { "treble2", 5 }, { "bass2", 6 }, { "reverb2", 0 }, { "depth2", 0 },
        { "speed", 6 }, { "tremsync", 0 }, { "trempedal", 0 }, { "revpedal", 1 },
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
        add ("Hexagon Clean", { { "vol1", 5 }, { "treble1", 7 }, { "bass1", 7 }, { "reverb1", 3 } });
        add ("Glass Rings", { { "channel", 1 }, { "vol2", 4 }, { "bass2", 10 }, { "treble2", 4 }, { "reverb2", 4 } });
        add ("Photocell", { { "vol1", 5.5f }, { "treble1", 6.5f }, { "bass1", 7 }, { "reverb1", 4 }, { "depth1", 8 }, { "speed", 9 }, { "trempedal", 1 } });
        add ("Germanium Crunch", { { "vol1", 7.5f }, { "treble1", 6.5f }, { "bass1", 6 } });
        add ("Bright Sixties", { { "channel", 1 }, { "vol2", 6 }, { "treble2", 4 }, { "bass2", 9.5f }, { "reverb2", 2 } });
        add ("Flat Out", { { "vol1", 10 }, { "treble1", 6.5f }, { "bass1", 5 } });
        add ("Two Orbits", { { "channel", 2 }, { "vol1", 5 }, { "treble1", 4 }, { "bass1", 7 }, { "reverb1", 5 }, { "vol2", 4 }, { "treble2", 5 }, { "bass2", 4 }, { "depth2", 9 }, { "speed", 7 }, { "trempedal", 1 } });
        add ("Dark Side", { { "vol1", 6 }, { "treble1", 2 }, { "bass1", 7 }, { "reverb1", 5 } });
        add ("Deep Space Surf", { { "vol1", 5 }, { "treble1", 6 }, { "bass1", 8 }, { "reverb1", 8 }, { "depth1", 6 }, { "speed", 8 }, { "trempedal", 1 } });
        add ("Burnt Transistor", { { "channel", 2 }, { "vol1", 9 }, { "treble1", 5 }, { "bass1", 3 }, { "vol2", 9 }, { "treble2", 3 }, { "bass2", 4 }, { "boost", 12 } });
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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Input", StringArray { "1", "2", "1 + 2" }, 0));
    onoff ("low1", "Input 2, Ch 1", false);
    onoff ("low2", "Input 2, Ch 2", false);
    knob ("vol1", "Volume 1", 5.0f);
    knob ("treble1", "Treble 1", 7.0f);
    knob ("bass1", "Bass 1", 7.0f);
    knob ("reverb1", "Reverb 1", 3.0f);
    knob ("depth1", "Tremolo Depth 1", 0.0f);
    knob ("speed", "Tremolo Speed", 6.0f);
    knob ("depth2", "Tremolo Depth 2", 0.0f);
    knob ("reverb2", "Reverb 2", 0.0f);
    knob ("bass2", "Bass 2", 6.0f);
    knob ("treble2", "Treble 2", 5.0f);
    knob ("vol2", "Volume 2", 5.0f);
    onoff ("tremsync", "Tremolo Sync", false);
    onoff ("trempedal", "Tremolo Pedal", false);
    onoff ("revpedal", "Reverb Pedal", true);
}

// SPEED with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }

} // namespace saturnkit
