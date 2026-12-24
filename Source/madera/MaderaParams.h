#pragma once

// What the M4DER4 1000 is made of besides its circuit: its own parameters, the factory presets and the output
// scale. Written for the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace maderakit
{
constexpr double kSpeakerToFS = 0.0125;   // about 45 V peak flat out -> about -5 dBFS before the cab
constexpr float kVolumeMax = 6.0f;        // the scale printed along the slides
enum Inputs { one = 0, two, both };

inline const std::vector<decade::FactoryPreset>& presets()
{
    // one line per preset: what differs from this
    static const std::vector<std::pair<const char*, float>> base {
        { "input", 0 }, { "low1", 0 }, { "low2", 0 }, { "flip", 1 },
        { "vol1", 1.5f }, { "bass1", 5 }, { "mid1", 5 }, { "treble1", 5 }, { "bright1", 0 }, { "presence", 3 },
        { "vol2", 1.5f }, { "treble2", 4 }, { "bass2", 6 }, { "bright2", 0 },
        { "send", 5 }, { "reverb", 0 }, { "speed", 3 }, { "intensity", 0 }, { "tremsync", 0 }, { "standby", 0 },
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
        add ("Blond Wood", { { "vol1", 1.4f }, { "mid1", 6 } });
        add ("Verbena Reverb", { { "input", 1 }, { "vol2", 1 }, { "treble2", 3 }, { "bass2", 8 }, { "reverb", 5 } });
        add ("Slow Neon", { { "input", 1 }, { "vol2", 1.1f }, { "treble2", 3 }, { "bass2", 7 }, { "reverb", 3.5f }, { "speed", 0 }, { "intensity", 6.5f } });
        add ("Two EL34 Edge", { { "vol1", 2.6f }, { "mid1", 7 }, { "bass1", 4 } });
        add ("Slide All The Way", { { "vol1", 6 }, { "bass1", 2.5f }, { "mid1", 8 }, { "treble1", 4 }, { "presence", 4 } });
        add ("Surf At Cullera", { { "input", 1 }, { "vol2", 1.3f }, { "treble2", 5 }, { "bass2", 6 }, { "send", 7.5f }, { "reverb", 7.5f } });
        add ("Dirty Springs", { { "input", 1 }, { "vol2", 3 }, { "treble2", 2 }, { "bass2", 5 }, { "send", 3.5f }, { "reverb", 4 } });
        add ("Both Channels", { { "input", 2 }, { "vol1", 1.8f }, { "mid1", 7 }, { "vol2", 0.9f }, { "treble2", 3 }, { "reverb", 4.5f } });
        add ("Boosted Lead", { { "vol1", 4 }, { "bass1", 3 }, { "mid1", 9 }, { "treble1", 4 }, { "boost", 7 } });
        add ("Eighths On The Lamp", { { "input", 1 }, { "vol2", 1.6f }, { "treble2", 3 }, { "bass2", 6 }, { "tremsync", 1 }, { "speed", 6 }, { "intensity", 10 } });
        return out;
    }();
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def, float top = 10.0f)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, top, 0.01f), def));
    };
    auto choice = [&] (const char* id, const char* name, StringArray s, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + id, 1 }, label + name, s, def)); };
    auto onoff = [&] (const char* id, const char* name) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, false)); };

    choice ("input", "Channel", { "I", "II", "I + II" }, one);
    choice ("low1", "Channel I Jack", { "1", "2" }, 0); choice ("low2", "Channel II Jack", { "1", "2" }, 0);
    choice ("flip", "Channel Phase", { "As Wired", "In Phase" }, 1);
    knob ("vol1", "Volumen I", 1.4f, kVolumeMax); knob ("bass1", "Graves I", 5.0f); knob ("mid1", "Medios I", 6.0f); knob ("treble1", "Agudos I", 5.0f); onoff ("bright1", "Brillante I");
    knob ("presence", "Presencia", 3.0f);
    knob ("vol2", "Volumen II", 1.5f, kVolumeMax); knob ("treble2", "Agudos II", 4.0f); knob ("bass2", "Graves II", 6.0f); onoff ("bright2", "Brillante II");
    knob ("send", "Reverb Envio", 5.0f); knob ("reverb", "Reverb Nivel", 0.0f);
    knob ("speed", "Tremolo Velocidad", 3.0f); knob ("intensity", "Tremolo Intensidad", 0.0f); onoff ("tremsync", "Tremolo Sync");
    onoff ("standby", "Standby");
}

// VELOCIDAD with SYNC on: its eleven marks are note lengths, slow to fast (the same ones as the SUPR3M)
constexpr int kDivs = 11;
inline int divIndex (float speed) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (speed)); }
inline const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
inline double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }
} // namespace maderakit
