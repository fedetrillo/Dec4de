#pragma once

// What the C3NTURY is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace centurykit
{
constexpr double kVoltsPerFS_in = 1.0;   // 0 dBFS in = 1 V at the jack

// Circuit output (volts at the EQ input) -> digital level. The saturation stage
// ends in diode clippers, so its level falls as SATURATION goes up; this keeps the
// knob roughly level-matched (it still gets a little louder, like the real one).
// Century power amp: rails reached at ~0.9 FS of preamp output (POST 7-8 played hard)
constexpr double kPowerAmpClip = 0.9;
constexpr double kDiGain = 2.0;        // clean DI level-matched to the amp path
constexpr double kFuzzSeries = 2.0;    // pedal output into the PRE stage
constexpr double kFuzzParallel = 1.3;  // parallel path straight to the output, level-matched to amp + cab

inline double ampScale (double s) { return 0.2 / (0.35 + 4.85 * (1.0 - s)); }

// POST: 0 = off, 5 = -4 dB, 10 = +6 dB
inline double postGain (double p)
{
    if (p <= 0.0) return 0.0;
    const double g = std::pow (10.0, (6.0 - 30.0 * std::pow (1.0 - p, 1.6)) / 20.0);
    return p < 0.03 ? g * p / 0.03 : g;
}

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Growl & Sustain", { {"pre",6},{"sat",4},{"low",6},{"paramid",7},{"freq",5},{"high",5.5f},{"post",5},
                               {"compon",1},{"squeeze",0.45f},{"attack",12},{"fuzzon",0},{"blendon",1},{"blend",0.35f},{"dicut",20000},
                               {"octon",0},{"cabon",1},{"cabtype",2},{"gateon",1},{"gatethr",-66} } },
        { "Clean Century",   { {"pre",4},{"sat",0},{"low",5.5f},{"paramid",5},{"freq",4},{"high",5.5f},{"post",6},
                               {"compon",1},{"squeeze",0.3f},{"attack",20},{"fuzzon",0},{"blendon",0},{"octon",0},{"cabon",1},{"cabtype",0},{"gateon",0} } },
        { "Vintage Thump",   { {"pre",5},{"sat",1.5f},{"low",7},{"paramid",4},{"freq",6},{"high",3},{"post",6},
                               {"compon",1},{"squeeze",0.5f},{"attack",25},{"fuzzon",0},{"blendon",0},{"octon",0},{"cabon",1},{"cabtype",0},{"gateon",0} } },
        { "Grind",           { {"pre",8},{"sat",8},{"low",6},{"paramid",7.5f},{"freq",6.5f},{"high",6.5f},{"post",5},
                               {"compon",1},{"squeeze",0.55f},{"attack",8},{"blendon",1},{"blend",0.5f},{"dicut",4000},
                               {"octon",0},{"fuzzon",1},{"fuzzroute",1},{"fuzzdrive",0.85f},{"fuzzgate",0.2f},{"fuzzstab",0.7f},{"fuzzmix",0.35f},
                               {"cabon",1},{"cabtype",3},{"gateon",1},{"gatethr",-62} } },
        { "Split Fuzz",      { {"pre",5},{"sat",2},{"low",6.5f},{"paramid",6},{"freq",6},{"high",6},{"post",5},
                               {"compon",1},{"squeeze",0.4f},{"attack",15},{"blendon",0},{"octon",0},
                               {"fuzzon",1},{"fuzzroute",1},{"fuzzdrive",1.0f},{"fuzzgate",0.45f},{"fuzzstab",0.55f},{"fuzzmix",0.5f},
                               {"cabon",1},{"cabtype",1},{"gateon",1},{"gatethr",-60} } },
        { "Sub Machine",     { {"pre",6},{"sat",5},{"low",6},{"paramid",6},{"freq",5},{"high",5},{"post",5},
                               {"compon",1},{"squeeze",0.5f},{"attack",10},{"blendon",1},{"blend",0.4f},{"dicut",20000},
                               {"fuzzon",1},{"fuzzroute",0},{"fuzzdrive",0.7f},{"fuzzgate",0.3f},{"fuzzstab",0.8f},{"fuzzmix",0.4f},
                               {"octon",1},{"octpos",0},{"dry",1},{"down1",0.6f},{"up",0.0f},
                               {"cabon",1},{"cabtype",2},{"gateon",1},{"gatethr",-64} } },
    };
    return p;
}

// the front
inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };

    knob ("pre", "Pre Gain", 6.0f);
    knob ("sat", "Saturation", 4.0f);
    knob ("low", "Low", 6.0f);
    knob ("paramid", "Paramid", 7.0f);
    knob ("freq", "Frequency", 5.0f);
    knob ("high", "High", 5.5f);
    knob ("post", "Post Gain", 5.0f);
}

// the deck under it: COMP, OCTAVE, FUZZ and DI BLEND
inline void addDeckParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto pct = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })));
    };
    auto skewed = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        NormalisableRange<float> r (lo, hi, 0.1f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        const String u (unit);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, r, def,
            AudioParameterFloatAttributes().withLabel (u)
                .withStringFromValueFunction ([u] (float v, int) { return String (roundToInt (v)) + " " + u; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };

    onoff ("compon", "Comp", true);
    pct ("squeeze", "Squeeze", 0.45f);
    skewed ("attack", "Attack", 1.0f, 80.0f, 12.0f, "ms");

    onoff ("octon", "Octave", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "octpos", 1 }, label + "Octave Position", StringArray { "Pre", "Post" }, 0));
    pct ("dry", "Octave Dry", 1.0f);
    pct ("down1", "-1 Oct", 0.6f);
    pct ("up", "+1 Oct", 0.0f);

    onoff ("fuzzon", "Fuzz", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "fuzzroute", 1 }, label + "Fuzz Routing", StringArray { "Series", "Parallel" }, 1));
    pct ("fuzzdrive", "Fuzz Drive", 0.8f);
    pct ("fuzzgate", "Fuzz Gate", 0.3f);
    pct ("fuzzstab", "Fuzz Stab", 0.7f);
    pct ("fuzzmix", "Fuzz Mix", 0.4f);

    onoff ("blendon", "DI Blend", true);
    pct ("blend", "Blend", 0.35f);
    {   // DI high cut: FULL at the top = untouched clean signal
        juce::NormalisableRange<float> r (500.0f, 20000.0f, 1.0f);
        r.setSkewForCentre (3000.0f);
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pre + "dicut", 1 }, label + "DI High Cut", r, 20000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            {
                if (v >= 19000.0f) return juce::String ("FULL");
                return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
            })));
    }
}

} // namespace centurykit
