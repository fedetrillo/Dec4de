#pragma once

// What the B1-15R is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace b115kit
{
constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
constexpr double kOutToFS = 0.05;     // line out: a 0.3 V bass at GAIN / VOLUME 5 gives about 3.3 V = -15 dBFS

constexpr int kNumKnobs = 6;
constexpr const char* kKnobIds[kNumKnobs] { "gain", "bass", "lomid", "himid", "treble", "volume" };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Studio Flat",      { {"gain",5},{"bass",5},{"lomid",5},{"himid",5},{"treble",5},{"volume",5},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",0},{"compon",0} } },
        { "Motown Thump",     { {"gain",4},{"bass",7},{"lomid",6},{"himid",3},{"treble",2},{"volume",6},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",0},{"compon",1},{"compthr",-22},{"compratio",3},{"compatt",20},{"comprel",250},{"compknee",10},{"compmakeup",3},{"compmix",1},{"comphpf",20},{"compdetect",1},{"compautorel",1},{"compautomk",0} } },
        { "Ultra Lo Scoop",   { {"gain",5},{"bass",6},{"lomid",4},{"himid",5},{"treble",6},{"volume",6},{"ultralo",1},{"ultrahi",0},{"cabon",1},{"cabtype",1},{"compon",1},{"compthr",-20},{"compratio",4},{"compatt",10},{"comprel",150},{"compknee",6},{"compmakeup",4},{"compmix",1},{"comphpf",60},{"compdetect",0},{"compautorel",0},{"compautomk",0} } },
        { "Pick Clank",       { {"gain",5},{"bass",5},{"lomid",4},{"himid",7},{"treble",7},{"volume",5},{"ultralo",0},{"ultrahi",1},{"cabon",1},{"cabtype",1},{"compon",1},{"compthr",-26},{"compratio",6},{"compatt",2},{"comprel",120},{"compknee",3},{"compmakeup",6},{"compmix",0.7f},{"comphpf",20},{"compdetect",0},{"compautorel",0},{"compautomk",0} } },
        { "Growl",            { {"gain",8},{"bass",6},{"lomid",7},{"himid",6},{"treble",5},{"volume",4},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",2},{"compon",1},{"compthr",-18},{"compratio",3},{"compatt",15},{"comprel",200},{"compknee",8},{"compmakeup",2},{"compmix",1},{"comphpf",20},{"compdetect",1},{"compautorel",1},{"compautomk",0} } },
        { "Full Grind",       { {"gain",10},{"bass",5},{"lomid",6},{"himid",7},{"treble",4},{"volume",4},{"ultralo",1},{"ultrahi",1},{"cabon",1},{"cabtype",2},{"compon",1},{"compthr",-30},{"compratio",8},{"compatt",5},{"comprel",100},{"compknee",4},{"compmakeup",8},{"compmix",0.6f},{"comphpf",80},{"compdetect",0},{"compautorel",0},{"compautomk",0} } },
        { "DI Line Out",      { {"gain",5},{"bass",5},{"lomid",5},{"himid",5},{"treble",5},{"volume",5},{"ultralo",0},{"ultrahi",0},{"cabon",0},{"compon",0} } },
    };
    return p;
}

// the front: six knobs and the two ULTRA rockers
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

    const char* knobNames[kNumKnobs] { "Gain", "Bass", "Low Mid", "High Mid", "Treble", "Volume" };
    for (int i = 0; i < kNumKnobs; ++i) knob (kKnobIds[i], knobNames[i], 5.0f);
    onoff ("ultralo", "Ultra Lo", false);
    onoff ("ultrahi", "Ultra Hi", false);
}

// the compressor, first in the chain
inline void addCompParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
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

    onoff ("compon", "Comp", false);
    db ("compthr", "Comp Threshold", -60.0f, 0.0f, -24.0f);
    {
        NormalisableRange<float> r (1.0f, 20.0f, 0.1f); r.setSkewForCentre (4.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "compratio", 1 }, label + "Comp Ratio", r, 4.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + ":1"; })));
        NormalisableRange<float> a (0.1f, 100.0f, 0.1f); a.setSkewForCentre (10.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "compatt", 1 }, label + "Comp Attack", a, 10.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; })));
        NormalisableRange<float> rl (10.0f, 2000.0f, 1.0f); rl.setSkewForCentre (200.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "comprel", 1 }, label + "Comp Release", rl, 150.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
        NormalisableRange<float> h (20.0f, 300.0f, 1.0f); h.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "comphpf", 1 }, label + "Comp SC HPF", h, 20.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    }
    db ("compknee", "Comp Knee", 0.0f, 24.0f, 6.0f);
    db ("compmakeup", "Comp Makeup", -12.0f, 24.0f, 0.0f);
    unit ("compmix", "Comp Mix", 1.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "compdetect", 1 }, label + "Comp Detector", StringArray { "Peak", "RMS" }, 0));
    onoff ("compautorel", "Comp Auto Release", false);
    onoff ("compautomk", "Comp Auto Makeup", false);
}

} // namespace b115kit
