#pragma once

// What the R0CK 4CE is made of besides its circuit: its own parameters, the factory presets, the level match of its
// boards. Shared by the plugin and by the suite, which adds a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace rockacekit
{
constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
constexpr double kOutToFS = 0.25;     // LM386 flat out (about 3.6 V) = -1 dBFS
// Fetman [EDGE, FULL][FAT, TIGHT]
constexpr float kFetDb[2][2] { { 13.7f, 18.9f }, { 10.7f, 13.4f } };
// X100 [CLN, DRIVE][1 / EDGE, 2 / DIST]
constexpr float kX100Db[2][2] { { 31.5f, 28.6f }, { 40.3f, 36.3f } };
// TONE fully up: level change of the distortion modes, taken back out [model]
constexpr float kToneDb[2][3] { { 0.0f, -13.3f, -9.5f }, { 0.0f, -13.8f, -16.1f } };
// level match per board and mode [model][clean, semi, heavy]; the Mockman has no clean mode
constexpr float kMakeupDb[3][3] { { 15.8f, 11.2f, 14.4f }, { 15.8f, 22.0f, 22.0f }, { 0.0f, 8.4f, 8.2f } };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Guitar Ace Clean",      { {"chorus",1},{"model",0},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.22f} } },
        { "Guitar Ace Semi",       { {"chorus",1},{"model",0},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.2f} } },
        { "Guitar Ace Heavy",      { {"chorus",0},{"model",0},{"dist",1},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.2f} } },
        { "Metal Ace Clean",       { {"chorus",0},{"model",1},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.18f} } },
        { "Metal Ace Semi",        { {"chorus",0},{"model",1},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
        { "Metal Ace Heavy",       { {"chorus",0},{"model",1},{"dist",1},{"heavy",1},{"volume",6},{"sustain",6.5f},{"gateon",1},{"gatethr",-60},{"roomon",1},{"roommix",0.15f} } },
        { "Mockman Classic",       { {"chorus",0},{"cabtype",6},{"model",2},{"heavy",0},{"volume",6},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
        { "Mockman Modern",        { {"chorus",0},{"cabtype",6},{"model",2},{"heavy",1},{"volume",6},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.15f} } },
        { "Fetman Edge",           { {"chorus",0},{"cabtype",5},{"model",3},{"dist",0},{"heavy",0},{"volume",6},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
        { "Fetman Full Tight",     { {"chorus",0},{"cabtype",6},{"model",3},{"dist",1},{"heavy",1},{"volume",6},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.15f} } },
        { "X100 Clean 1",          { {"chorus",1},{"chmix",0.5f},{"model",4},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.25f} } },
        { "X100 Clean 2",          { {"chorus",1},{"chmix",0.5f},{"model",4},{"dist",0},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.25f} } },
        { "X100 Edge",             { {"chorus",0},{"model",4},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.2f} } },
        { "X100 Distortion",       { {"chorus",0},{"model",4},{"dist",1},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.2f} } },
        { "Endless Sustain Clean", { {"chorus",1},{"chmix",0.6f},{"model",0},{"dist",0},{"heavy",0},{"volume",6},{"sustain",10},{"gateon",0},{"roomon",1},{"roommix",0.3f},{"roomsize",0.5f} } },
    };
    return p;
}

inline const juce::StringArray& modelNames()
{
    static const juce::StringArray n { "Guitar Ace", "Metal Ace", "Mockman 2.0", "Fetman", "X100" };
    return n;
}

// what the selector and the two switches ask for, turned into gains
struct Match
{
    double makeup = 1.0;      // each board / mode lands at about the same loudness for the same VOLUME (the real units differ by up to 25 dB)
    double toneTrim = 1.0;    // TONE: taken back out in front of the LM386, so it changes the colour and not how hard the power amp is hit
};
inline Match match (int model, bool dist, bool heavy, double tone01)
{
    model = juce::jlimit (0, 4, model);
    // [model][mode]: Ace boards clean / semi / heavy; Mockman - / classic / modern (the Fetman has its own table)
    const int mode = ! dist && model != 2 ? 0 : (heavy ? 2 : 1);
    const float db = model == 4 ? kX100Db[dist ? 1 : 0][heavy ? 1 : 0] : model == 3 ? kFetDb[dist ? 1 : 0][heavy ? 1 : 0] : kMakeupDb[model][mode];
    Match m;
    m.makeup = kOutToFS * juce::Decibels::decibelsToGain (db);
    if (model < 2 && mode > 0) m.toneTrim = juce::Decibels::decibelsToGain (kToneDb[model][mode] * std::sqrt ((float) tone01));
    return m;
}

// the circuit and the chorus, in the order the plugin has always had them (its cab sits in between)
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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "model", 1 }, label + "Model", modelNames(), 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + "dist", 1 }, label + "CLN / DIST", true,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("DIST") : String ("CLN"); })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + "heavy", 1 }, label + "SEMI / HVY", false,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("HVY") : String ("SEMI"); })));
    knob ("volume", "Volume", 6.0f);
    knob ("sustain", "Sustain Trim", 5.75f);   // TP1 11k5 of 20k, as found in a real unit
    onoff ("comp", "Compressor (TJ1)", true);
    knob ("tone", "Tone (mod)", 0.0f);
}
inline void addChorusParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    onoff ("chorus", "Chorus", false);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "chrate", 1 }, label + "Chorus Rate", NormalisableRange<float> (0.1f, 4.0f, 0.01f, 0.5f), 0.7f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    unit ("chdepth", "Chorus Depth", 0.5f);
    unit ("chmix", "Chorus Mix", 0.5f);
    onoff ("chstereo", "Chorus Stereo", true);
}

} // namespace rockacekit
