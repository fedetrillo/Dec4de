#pragma once

// What the G0LD 100 is made of besides its circuit: its own parameters, the factory presets and the
// output scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace gold100kit
{
constexpr double kSpeakerToFS = 0.017;   // about 33 V peak on 8 ohm flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "in1", 1 }, { "in2", 0 }, { "in3", 0 }, { "in4", 0 }, { "volume1", 1 }, { "volume2", 1 }, { "volume3", 1 }, { "volume4", 1 },
        { "tone1", 5 }, { "tone2", 5 }, { "tone3", 5 }, { "tone4", 5 }, { "treble", 5 }, { "bass", 5 }, { "volume", 3.5f },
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
        add ("Four Inputs, One Guitar", {});
        add ("Schwabing 1966", { { "volume1", 1.2f }, { "tone1", 6 }, { "treble", 6 } });
        add ("Valves First", { { "volume1", 8 }, { "volume", 2 }, { "bass", 4 } });
        add ("Transistors Last", { { "volume1", 0.8f }, { "volume", 6 }, { "bass", 4.5f } });
        add ("Dark And Thin", { { "in2", 1 }, { "volume1", 1 }, { "tone1", 1 }, { "volume2", 2 }, { "tone2", 9 } });
        add ("Singer's Channel", { { "volume1", 1.5f }, { "tone1", 8 }, { "treble", 4 }, { "volume", 4 } });
        add ("Beat Bass Line", { { "volume1", 1.5f }, { "tone1", 2 }, { "bass", 7 }, { "volume", 3 } });
        add ("All Jacks Taken", { { "in2", 1 }, { "in3", 1 }, { "in4", 1 }, { "volume1", 2.5f }, { "volume2", 2.5f }, { "volume3", 2.5f }, { "volume4", 2.5f }, { "tone2", 2 }, { "tone3", 8 }, { "bass", 3.5f }, { "volume", 2.5f } });
        add ("Red Lamp", { { "volume1", 3 }, { "volume", 5.5f }, { "bass", 3 }, { "treble", 4 } });
        add ("Gold Fuzz", { { "volume1", 10 }, { "boost", 9 }, { "tone1", 7 }, { "bass", 3 }, { "treble", 3.5f }, { "volume", 3.5f } });
        return out;
    }();
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const String& id, const String& name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    for (int i = 1; i <= 4; ++i)
    {
        const String n (i);
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + "in" + n, 1 }, label + "Input " + n, i == 1));
        knob ("volume" + n, "Volume " + n, 1.0f);
        knob ("tone" + n, "Tone " + n, 5.0f);
    }
    knob ("treble", "Treble", 5.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("volume", "Master Volume", 3.5f);
}
} // namespace gold100kit
