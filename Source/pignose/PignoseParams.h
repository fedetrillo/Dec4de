#pragma once

// What the P1GNO1SE is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace pignosekit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kSpeakerToFS = 0.11;   // about 6 V peak on the 8 ohm tap flat out -> -3.5 dBFS before the box
constexpr double kPreampToFS = 0.08;    // PREAMP OUT: the 16 ohm tap through 33k, about 9 V peak flat out
// the DIC4DE muff's output level vs SUSTAIN (measured on the circuit); FUZZ VOLUME 0 dB = level-matched with the clean signal
inline double muffMakeup (double sustain)
{
    static const double db[11] = { -5.0, 0.7, 6.3, 10.1, 12.6, 14.2, 15.2, 15.7, 15.9, 16.0, 16.3 };
    const double x = juce::jlimit (0.0, 1.0, sustain) * 10.0;
    const int i = juce::jmin (9, (int) x);
    const double g = db[i] + (db[i + 1] - db[i]) * (x - i);
    return std::pow (10.0, -g / 20.0);
}

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Fresh Batteries Clean",   { {"version",0},{"volume",3.5f},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Germanium Edge",          { {"version",0},{"volume",5.5f},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Germanium Flat Out",      { {"version",0},{"volume",10},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Dying Batteries",         { {"version",0},{"volume",8},{"battery",2.5f},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Lid Shut Practice",       { {"version",0},{"volume",6},{"battery",10},{"lid",1},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Silicon Bark",            { {"version",1},{"volume",4},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Silicon Flat Out",        { {"version",1},{"volume",10},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
        { "Preamp Out Fuzz (GE)",    { {"version",0},{"volume",9},{"battery",8},{"lid",10},{"cabon",0},{"cabtype",0},{"eqon",0} } },
        { "Preamp Out Fuzz (SI)",    { {"version",1},{"volume",7},{"battery",6},{"lid",10},{"cabon",0},{"cabtype",0},{"eqon",0} } },
    };
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    knob ("volume", "Volume", 5.0f);
    knob ("battery", "Battery", 10.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "version", 1 }, label + "Version", StringArray { "GE", "SI" }, 0));
    onoff ("fuzzon", "Fuzz", false);
    unit ("fuzzdrive", "Fuzz Sustain", 0.6f);
    unit ("fuzztone", "Fuzz Tone", 0.5f);
    unit ("fuzzgate", "Fuzz Gate", 0.0f);
    unit ("fuzzblend", "Fuzz Blend", 1.0f);
    db ("fuzzvol", "Fuzz Volume", -24.0f, 12.0f, 0.0f);
}

} // namespace pignosekit
