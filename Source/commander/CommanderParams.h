#pragma once

// What the Commander amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace commanderkit
{
constexpr double kSpeakerToFS = 0.011;   // about 50 V peak on 8 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "channel", 1 }, { "phase", 1 }, { "vol1", 6 }, { "treble1", 5 }, { "bass1", 5 }, { "bright1", 0 }, { "vol2", 5.5f }, { "treble2", 5 }, { "bass2", 5 }, { "bright2", 0 },
        { "vibrato", 0 }, { "speed", 5 }, { "vibsync", 0 }, { "reverb", 0 }, { "master", 6 }, { "beat", 0 }, { "standby", 0 }, { "boost", 0 }, { "cabmodel", 0 }, { "lid", 10 }, { "cabon", 1 } };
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
        add ("Straubing Clean", { { "vol2", 5.5f }, { "master", 6 }, { "bass2", 6 }, { "treble2", 6 }, { "reverb", 2.5f } });
        add ("120 Watt Edge", { { "channel", 0 }, { "vol1", 7.5f }, { "master", 7.5f }, { "treble1", 5.5f } });
        add ("Four Bottles", { { "channel", 0 }, { "vol1", 8.5f }, { "master", 9 }, { "bass1", 4 }, { "treble1", 6 } });
        add ("Beat Key", { { "channel", 0 }, { "vol1", 8 }, { "master", 9 }, { "beat", 1 }, { "treble1", 6 } });
        add ("Bright Jangle", { { "channel", 0 }, { "vol1", 5.5f }, { "master", 6.5f }, { "bright1", 1 }, { "bass1", 7 }, { "treble1", 3.5f } });
        add ("FET Vibrato", { { "vol2", 5.5f }, { "master", 6 }, { "vibrato", 6.5f }, { "speed", 4 }, { "bass2", 6 }, { "reverb", 2 } });
        add ("Organ Loft", { { "vol2", 5.5f }, { "master", 6 }, { "vibrato", 5 }, { "speed", 9 }, { "bass2", 6.5f }, { "treble2", 4 }, { "reverb", 5 } });
        add ("Both Channels", { { "channel", 2 }, { "vol1", 7 }, { "treble1", 7 }, { "bass1", 3 }, { "vol2", 6.5f }, { "treble2", 4 }, { "bass2", 7 }, { "reverb", 2 }, { "master", 7 } });
        add ("Silicon Fuzz", { { "channel", 0 }, { "vol1", 10 }, { "treble1", 4.5f }, { "bass1", 3 }, { "bright1", 1 }, { "master", 7 } });
        add ("Drowned Beat", { { "vol2", 7 }, { "master", 7 }, { "beat", 1 }, { "vibrato", 8 }, { "speed", 1 }, { "reverb", 8 } });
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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Input", StringArray { "I", "II", "I + II" }, 1));
    onoff ("phase", "Phase (both inputs)", true);
    knob ("vol1", "Volume I", 6.0f);
    knob ("treble1", "Treble I", 5.0f);
    knob ("bass1", "Bass I", 5.0f);
    onoff ("bright1", "Bright I", false);
    knob ("vol2", "Volume II", 5.5f);
    knob ("treble2", "Treble II", 6.0f);
    knob ("bass2", "Bass II", 6.0f);
    onoff ("bright2", "Bright II", false);
    knob ("vibrato", "Vibrato", 0.0f);
    knob ("speed", "Vibrato Speed", 5.0f);
    onoff ("vibsync", "Vibrato Sync", false);
    knob ("reverb", "Reverb", 2.5f);
    knob ("master", "Master", 6.0f);
    onoff ("beat", "Beat", false);
    onoff ("standby", "Standby", false);
}

// SPEED with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }

} // namespace commanderkit
