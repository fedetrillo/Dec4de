#pragma once

// What the Camerano amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace cameranokit
{
constexpr double kSpeakerToFS = 0.022;   // about 25 V peak on 4 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "channel", 1 }, { "low1", 0 }, { "low2", 0 }, { "vol1", 7 }, { "organ", 0 }, { "tabbass", 1 }, { "tabmedium", 1 }, { "tabtreble", 1 }, { "reverb", 0 },
        { "vol2", 4 }, { "treble", 5 }, { "bass", 5 }, { "trem1", 0 }, { "trem2", 0 }, { "speed", 5 }, { "depth", 6 }, { "tremsync", 0 }, { "trempedal", 1 }, { "revpedal", 1 },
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
        add ("Purple Clean", { { "low2", 1 }, { "vol2", 1 }, { "treble", 5.5f } });
        add ("Riverbero", { { "channel", 0 }, { "low1", 1 }, { "vol1", 6.5f }, { "reverb", 5 } });
        add ("Germanium Edge", { { "low2", 1 }, { "vol2", 2.2f }, { "treble", 6 }, { "bass", 4 } });
        add ("Transistor Fuzz", { { "vol2", 7 }, { "treble", 5 }, { "bass", 2 } });
        add ("Tremolo Italiano", { { "low2", 1 }, { "vol2", 1.2f }, { "trem2", 1 }, { "speed", 4 }, { "depth", 7 }, { "bass", 7 } });
        add ("Camerano 1967", { { "channel", 0 }, { "low1", 1 }, { "vol1", 7 }, { "reverb", 6 }, { "trem1", 1 }, { "speed", 5.5f }, { "depth", 6.5f } });
        add ("Organ Tabs", { { "channel", 0 }, { "low1", 1 }, { "vol1", 8 }, { "organ", 1 }, { "tabtreble", 0 }, { "reverb", 5 } });
        add ("Only Treble", { { "channel", 0 }, { "low1", 1 }, { "vol1", 7.5f }, { "organ", 1 }, { "tabbass", 0 }, { "tabmedium", 0 }, { "reverb", 5 } });
        add ("Two Channels", { { "channel", 2 }, { "low1", 1 }, { "low2", 1 }, { "vol1", 6.5f }, { "vol2", 1 }, { "bass", 7 }, { "trem2", 1 }, { "depth", 8 }, { "speed", 3 }, { "reverb", 6 } });
        add ("Chopped Fuzz", { { "low2", 1 }, { "vol2", 6 }, { "trem2", 1 }, { "speed", 7 }, { "depth", 9 }, { "bass", 6 } });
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
    onoff ("low1", "Low Jack I", false);
    onoff ("low2", "Low Jack II", true);
    knob ("vol1", "Volume I", 7.0f);
    onoff ("organ", "Organ Voicing", false);
    onoff ("tabbass", "Bass Tab", true);
    onoff ("tabmedium", "Medium Tab", true);
    onoff ("tabtreble", "Treble Tab", true);
    knob ("reverb", "Reverb", 0.0f);
    knob ("vol2", "Volume II", 1.0f);
    knob ("treble", "Treble II", 5.5f);
    knob ("bass", "Bass II", 5.0f);
    onoff ("trem1", "Tremolo I", false);
    onoff ("trem2", "Tremolo II", false);
    knob ("speed", "Tremolo Speed", 5.0f);
    knob ("depth", "Tremolo Depth", 6.0f);
    onoff ("tremsync", "Tremolo Sync", false);
    onoff ("trempedal", "Tremolo Pedal", true);
    onoff ("revpedal", "Reverb Pedal", true);
}

// SPEED with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }

} // namespace cameranokit
