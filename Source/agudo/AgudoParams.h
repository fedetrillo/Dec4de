#pragma once

// What the 4GUD0 Y GR4V3 is made of besides its circuit: its own parameters, the factory presets (one set for the guitar
// suite, another for the bass suite) and the output scale. Written for the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace agudokit
{
constexpr double kSpeakerToFS = 0.018;    // about 31 V peak flat out -> about -5 dBFS before the cab
enum Inputs { bass = 0, normal, both };

using Changes = std::vector<std::pair<const char*, float>>;
inline std::vector<decade::FactoryPreset> build (std::initializer_list<std::pair<const char*, Changes>> list)
{
    // what the presets do not mention
    static const Changes base {
        { "input", 0 }, { "vol1", 3 }, { "treble1", 4 }, { "bass1", 5 }, { "vol2", 3 }, { "treble2", 3 }, { "bass2", 7 },
        { "boost", 0 }, { "cabmodel", 0 }, { "lid", 10 }, { "cabon", 1 } };
    std::vector<decade::FactoryPreset> out;
    for (const auto& p : list)
    {
        decade::FactoryPreset f { p.first, {} };
        for (auto kv : base)
        {
            for (const auto& c : p.second) if (juce::String (c.first) == kv.first) kv.second = c.second;
            f.values.push_back ({ kv.first, kv.second });
        }
        out.push_back (std::move (f));
    }
    return out;
}

inline const std::vector<decade::FactoryPreset>& guitarPresets()
{
    static const auto p = build ({
        { "Hexagon Cloth",        { { "vol1", 3 }, { "treble1", 1.8f }, { "bass1", 5 } } },
        { "Normal Is The Bright One", { { "input", 1 }, { "vol2", 3.5f }, { "treble2", 1 }, { "bass2", 10 } } },
        { "Lead Across",          { { "input", 2 }, { "vol1", 3.6f }, { "treble1", 1 }, { "bass1", 6 }, { "vol2", 2.6f }, { "treble2", 1 } } },
        { "Between Two Rivals",   { { "vol1", 5 }, { "treble1", 2 }, { "bass1", 4 } } },
        { "Fifty On The Dial",    { { "vol1", 7 }, { "treble1", 2 }, { "bass1", 3 } } },
        { "Charing Cross Riff",   { { "input", 2 }, { "vol1", 5.5f }, { "treble1", 1 }, { "bass1", 3 }, { "vol2", 4.5f }, { "treble2", 1 }, { "bass2", 4 } } },
        { "Middle Comes Back",    { { "vol1", 7 }, { "treble1", 0 }, { "bass1", 0 } } },
        { "Tight And Rude",       { { "input", 1 }, { "vol2", 8 }, { "treble2", 0.5f }, { "bass2", 7 } } },
        { "Pushed Head",          { { "vol1", 6 }, { "treble1", 1.5f }, { "bass1", 2.5f }, { "boost", 8 } } },
        { "Jangle On Tour",       { { "input", 1 }, { "vol2", 2.2f }, { "treble2", 3.5f }, { "bass2", 10 } } } });
    return p;
}
inline const std::vector<decade::FactoryPreset>& bassPresets()
{
    static const auto p = build ({
        { "Bass Channel",         { { "vol1", 3 }, { "treble1", 2 }, { "bass1", 5 } } },
        { "Flatwound Ballroom",   { { "vol1", 2.6f }, { "treble1", 0 }, { "bass1", 6 } } },
        { "Beat Group",           { { "vol1", 4.2f }, { "treble1", 2 }, { "bass1", 3 } } },
        { "Pick And EL34",        { { "vol1", 5.5f }, { "treble1", 3 }, { "bass1", 3 } } },
        { "Lead Across",          { { "input", 2 }, { "vol1", 3.6f }, { "treble1", 1 }, { "bass1", 5 }, { "vol2", 3.5f }, { "treble2", 2 } } },
        { "All The Way",          { { "vol1", 9 }, { "treble1", 2 }, { "bass1", 2.5f } } },
        { "Middle Comes Back",    { { "vol1", 5 }, { "treble1", 1 }, { "bass1", 0 } } },
        { "Growl On Top",         { { "input", 2 }, { "vol1", 3.5f }, { "treble1", 0 }, { "bass1", 5 }, { "vol2", 7 }, { "treble2", 1.5f }, { "bass2", 5 } } },
        { "Fuzz Without A Fuzz",  { { "vol1", 8 }, { "treble1", 2.5f }, { "bass1", 1.5f }, { "boost", 10 } } },
        { "Chords On Normal",   { { "input", 1 }, { "vol2", 4 }, { "treble2", 0.8f }, { "bass2", 10 } } } });
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "input", 1 }, label + "Channel", StringArray { "Bass", "Normal", "Both" }, bass));
    knob ("vol1", "Bass Ch Volume", 3.0f); knob ("treble1", "Bass Ch Treble", 2.0f); knob ("bass1", "Bass Ch Bass", 5.0f);
    knob ("vol2", "Normal Ch Volume", 3.0f); knob ("treble2", "Normal Ch Treble", 1.5f); knob ("bass2", "Normal Ch Bass", 7.0f);
}
} // namespace agudokit
