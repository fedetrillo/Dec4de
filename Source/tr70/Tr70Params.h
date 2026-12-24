#pragma once

// What the C4MER4N0 S3V3N7Y amp is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace tr70kit
{
constexpr double kSpeakerToFS = 0.022;   // about 25 V peak flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "channel", 1 }, { "low", 0 }, { "vol1", 5 }, { "bass1", 5 }, { "medium1", 7 }, { "treble1", 5 }, { "vol2", 6 }, { "bass2", 6 }, { "medium2", 7 }, { "treble2", 5 },
        { "reverb", 0 }, { "send", 2 }, { "speed", 1 }, { "sfera", 0 }, { "fast", 0 }, { "boost", 0 }, { "cabmodel", 0 }, { "lid", 10 }, { "cabon", 1 } };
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
        add ("Adriatic Clean", { { "vol2", 5 }, { "bass2", 7 }, { "reverb", 4 } });
        add ("Slow Rotor", { { "channel", 0 }, { "vol1", 4 }, { "bass1", 6 }, { "sfera", 1 } });
        add ("Fast Rotor", { { "channel", 0 }, { "vol1", 4 }, { "bass1", 6 }, { "sfera", 1 }, { "fast", 1 } });
        add ("Lazy Wobble", { { "channel", 0 }, { "vol1", 4.5f }, { "sfera", 1 }, { "speed", 2.5f }, { "reverb", 4 }, { "send", 0 } });
        add ("Half And Half", { { "channel", 2 }, { "vol1", 4 }, { "vol2", 6 }, { "sfera", 1 }, { "reverb", 3 }, { "send", 1 } });
        add ("Organ Channel", { { "channel", 0 }, { "vol1", 5 }, { "bass1", 7 }, { "treble1", 6 } });
        add ("Scooped Silver", { { "vol2", 6.5f }, { "bass2", 8 }, { "medium2", 2.5f }, { "treble2", 6 }, { "reverb", 5 } });
        add ("Transistor Edge", { { "vol2", 8 }, { "bass2", 5 }, { "medium2", 9 }, { "treble2", 3.5f } });
        add ("Flat Out", { { "vol2", 10 }, { "bass2", 4 }, { "medium2", 10 }, { "treble2", 2.5f } });
        add ("Broken Horn", { { "channel", 0 }, { "vol1", 9.5f }, { "bass1", 4 }, { "medium1", 10 }, { "treble1", 4 }, { "sfera", 1 }, { "fast", 1 } });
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
    auto choice = [&] (const char* id, const char* name, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + id, 1 }, label + name, StringArray { "1", "1 + 2", "2" }, def));
    };
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Input", StringArray { "1", "2", "1 + 2" }, 1));
    onoff ("low", "Low Input", false);
    knob ("vol1", "Volume 1", 5.0f);
    knob ("bass1", "Bass 1", 5.0f);
    knob ("medium1", "Medium 1", 7.0f);
    knob ("treble1", "Treble 1", 5.0f);
    knob ("vol2", "Volume 2", 5.0f);
    knob ("bass2", "Bass 2", 7.0f);
    knob ("medium2", "Medium 2", 7.0f);
    knob ("treble2", "Treble 2", 5.0f);
    knob ("reverb", "Reverb", 4.0f);
    choice ("send", "Reverb From", 2);
    knob ("speed", "Sferasound Speed", 1.0f);
    onoff ("sfera", "Sferasound", false);
    onoff ("fast", "Sferasound Fast", false);
}
} // namespace tr70kit
