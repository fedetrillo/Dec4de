#pragma once

// What the SP3CTR4 amp is made of besides its circuit: its own parameters, the factory presets and the output
// scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace spectrakit
{
constexpr double kSpeakerToFS = 0.012;   // about 47 V peak flat out -> about -5 dBFS before the cab

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "volume", 4 }, { "treble", 5 }, { "bass", 5 }, { "contour", 5 }, { "standby", 0 }, { "polarity", 0 },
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
        add ("Tualatin Clean", { { "volume", 1.5f }, { "treble", 2 }, { "bass", 7 }, { "contour", 8 } });
        add ("Sixty Watt Edge", { { "volume", 3.5f }, { "treble", 2.5f }, { "bass", 6 }, { "contour", 8.5f } });
        add ("Full Spectrum", { { "volume", 5.5f }, { "treble", 3 }, { "bass", 6 }, { "contour", 9 } });
        add ("Mount Hood", { { "volume", 10 }, { "treble", 2 }, { "bass", 6 }, { "contour", 10 } });
        add ("Slow And Low", { { "volume", 8 }, { "treble", 0.5f }, { "bass", 9 }, { "contour", 10 } });
        add ("Hollowed Out", { { "volume", 2 }, { "treble", 5 }, { "bass", 9 }, { "contour", 0 } });
        add ("Bright Cap", { { "volume", 0.8f }, { "treble", 5 }, { "bass", 6 }, { "contour", 5 } });
        add ("Warm Fifteens", { { "volume", 2 }, { "treble", 0 }, { "bass", 8 }, { "contour", 10 } });
        add ("Boosted Lead", { { "volume", 6.5f }, { "treble", 2.5f }, { "bass", 4 }, { "contour", 10 }, { "boost", 8 } });
        add ("Bass Rig", { { "volume", 3 }, { "treble", 1 }, { "bass", 10 }, { "contour", 8 } });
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
    knob ("volume", "Volume", 1.5f);
    knob ("treble", "Treble", 2.0f);
    knob ("bass", "Bass", 7.0f);
    knob ("contour", "Contour", 8.0f);
    onoff ("standby", "Standby", false);
    onoff ("polarity", "Polarity", false);
}

} // namespace spectrakit
