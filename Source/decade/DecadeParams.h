#pragma once

// What the Decade is made of besides its circuit: its own parameters (amp, octaver and fuzz), the factory
// presets and the levels around the circuit. Shared by the plugin and by the suite, which adds a prefix.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace decadekit
{
enum Mode { modeNormal = 0, modeSaturation, modeFuzz };
// VOICING: MOD = our own voicing (as before); ORIGINAL = matched to captures of a stock amp
// (+0.6 dB into the circuit, the fitted ORIG 8" speaker)
enum Voicing { voicingMod = 0, voicingOriginal };

// circuit conventions (as in LiveSPICE): 0 dBFS in = 1 V, 0 dBFS out = 0.3 V
constexpr double kVoltsPerFS_in = 1.0;
constexpr double kStockInGain = 1.07;    // ORIGINAL voicing: +0.6 dB into the circuit (matched at 1 kHz)
constexpr double kVoltsPerFS_out = 0.3;
// Decade 10 W power amp: rails reached with ~0.11 V peak from the preamp (POST around 7 played hard)
constexpr double kPowerAmpClipV = 0.11;
// Big Muff output level vs SUSTAIN knob (measured on the circuit with a bass/guitar note);
// FUZZ VOLUME 0 dB = level-matched with the clean signal
inline double muffMakeup (double sustain)
{
    static const double db[11] = { -5.0, 0.7, 6.3, 10.1, 12.6, 14.2, 15.2, 15.7, 15.9, 16.0, 16.3 };
    const double x = juce::jlimit (0.0, 1.0, sustain) * 10.0;
    const int i = juce::jmin (9, (int) x);
    const double g = db[i] + (db[i + 1] - db[i]) * (x - i);
    return std::pow (10.0, (3.0 - g) / 20.0);    // +3 dB: sits with the amp's own drive
}


inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Desert Crunch", { {"mode",1},{"pre",6.5f},{"post",5},{"low",5},{"mid",7.5f},{"high",6},{"octon",0},{"fuzzdrive",0.6f},
                             {"cabon",1},{"cabmodel",5},{"roomon",1},{"roommix",0.2f},{"roomsize",0.35f},{"gateon",1},{"gatethr",-62} } },
        { "Clean Decade",  { {"mode",0},{"pre",3},{"post",6},{"low",5},{"mid",5},{"high",6},{"octon",0},
                             {"cabon",1},{"cabmodel",5},{"roomon",1},{"roommix",0.25f},{"roomsize",0.4f},{"gateon",0} } },
        { "Fuzz Riot",     { {"mode",2},{"pre",4},{"post",5},{"low",5.5f},{"mid",6},{"high",5},{"fuzzdrive",0.85f},{"fuzzgate",0.35f},{"fuzztone",0.55f},{"fuzzblend",0.85f},{"fuzzvol",0.0f},
                             {"octon",0},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",1},{"gatethr",-58} } },
        { "Sub Doom",      { {"mode",1},{"pre",7},{"post",5},{"low",6},{"mid",6},{"high",4.5f},{"octon",1},{"octpos",0},{"dry",1},{"down1",0.85f},{"down2",0},{"up",0},
                             {"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.2f},{"roomsize",0.5f},{"gateon",1},{"gatethr",-60} } },
        { "Octave Lead",   { {"mode",2},{"pre",5},{"post",5},{"low",4.5f},{"mid",7},{"high",6},{"fuzzdrive",0.75f},{"fuzzgate",0.0f},{"fuzztone",0.65f},{"fuzzblend",1.0f},{"fuzzvol",-2.0f},
                             {"octon",1},{"octpos",1},{"dry",1},{"up",0.6f},{"down1",0.3f},{"down2",0},
                             {"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.3f},{"roomsize",0.45f},{"gateon",1},{"gatethr",-60} } },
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
    auto pct = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })));
    };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, r, def, AudioParameterFloatAttributes().withLabel ("Hz")));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };

    knob ("pre", "Pre Gain", 6.5f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "mode", 1 }, label + "Mode",
        StringArray { "Normal", "Saturation", "Fuzz" }, 1));
    knob ("post", "Post Gain", 5.0f);
    knob ("low", "Low", 5.0f);
    knob ("mid", "Mid", 7.5f);
    knob ("high", "High", 6.0f);
    onoff ("poweramp", "Power Amp", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "voicing", 1 }, label + "Voicing", StringArray { "Mod", "Original" }, 0));

    onoff ("octon", "Octave", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "octpos", 1 }, label + "Octave Position", StringArray { "Pre", "Post" }, 0));
    pct ("dry", "Octave Dry", 1.0f);
    pct ("down2", "-2 Oct", 0.0f);   // kept for old sessions; no longer on the panel
    pct ("down1", "-1 Oct", 0.7f);
    pct ("up", "+1 Oct", 0.2f);
    hz ("track", "Octave Tracking", 150.0f, 1200.0f, 450.0f);
    hz ("octtone", "Octave Tone", 400.0f, 6000.0f, 1800.0f);

    pct ("fuzzdrive", "Fuzz Sustain", 0.6f);
    pct ("fuzztone", "Fuzz Tone", 0.5f);
    pct ("fuzzgate", "Fuzz Gate", 0.0f);
    pct ("fuzzblend", "Fuzz Blend", 1.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "fuzzvol", 1 }, label + "Fuzz Volume", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
}

} // namespace decadekit
