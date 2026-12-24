#pragma once

// What the 4MPER is made of besides its circuit: its own parameters and the factory presets.
// Shared by the plugin and by the suite, which adds a prefix to the ids and has its names in English.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace amperkit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack

constexpr const char* kKeys = "123456789*0#";      // one preset per key of the keypad
inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Manos Libres", { {"micro",0},{"volume",6},{"gain",4},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
        { "Crunch", { {"micro",0},{"volume",8},{"gain",7},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
        { "A Tope", { {"micro",0},{"volume",10},{"gain",10},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
        { "Tremolo Lento", { {"micro",0},{"volume",6},{"gain",4},{"trem",1},{"rate",3},{"depth",6},{"des",0},{"outsel",0},{"cabon",1} } },
        { "Tremolo Rapido", { {"micro",0},{"volume",7},{"gain",6},{"trem",1},{"rate",7},{"depth",8},{"des",0},{"outsel",0},{"cabon",1} } },
        { "Fuente Cansada", { {"micro",0},{"volume",8},{"gain",8},{"trem",0},{"des",1},{"wear",7},{"outsel",0},{"cabon",1} } },
        { "Fuente Muerta", { {"micro",0},{"volume",9},{"gain",10},{"trem",0},{"des",1},{"wear",10},{"outsel",0},{"cabon",1} } },
        { "Auricular", { {"micro",0},{"volume",6},{"gain",5},{"trem",0},{"des",0},{"outsel",1},{"cabon",1} } },
        { "Auricular Micro", { {"volume",7},{"gain",6},{"trem",0},{"des",0},{"micro",1},{"miclevel",6},{"outsel",0},{"cabon",1} } },
        { "Linea Directa", { {"micro",0},{"volume",7},{"gain",6},{"trem",0},{"des",0},{"cabon",0} } },
        { "Limpio", { {"micro",0},{"volume",6},{"gain",0},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
        { "Comunicando", { {"micro",0},{"volume",9},{"gain",9},{"trem",1},{"rate",8},{"depth",10},{"des",1},{"wear",8},{"outsel",0},{"cabon",1} } },
    };
    return p;
}
inline const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const std::vector<decade::FactoryPreset> p = []
    {
        static const char* names[] { "1  Hands Free", "2  Crunch", "3  Flat Out", "4  Slow Tremolo", "5  Fast Tremolo", "6  Tired Supply", "7  Dead Supply", "8  Earpiece", "9  Earpiece Mic", "*  Direct Line", "0  Clean", "#  Engaged Tone" };
        auto v = presets();
        for (size_t i = 0; i < v.size(); ++i) v[i].name = names[i];
        return v;
    }();
    return p;
}

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    const bool suite = pre.isNotEmpty();
    auto knob = [&] (const char* id, const char* es, const char* en, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + id, 1 }, label + (suite ? en : es), NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto onoff = [&] (const char* id, const char* es, const char* en, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + (suite ? en : es), def));
    };

    knob ("volume", "Volumen", "Volume", 6.0f);
    knob ("gain", "Ganancia", "Gain", 4.0f);
    onoff ("trem", "SILENC (Tremolo)", "Tremolo", false);
    knob ("rate", "Velocidad", "Tremolo Speed", 4.0f);
    knob ("depth", "Profundidad", "Tremolo Depth", 6.0f);
    onoff ("des", "DES (Fuente gastada)", "Worn Supply", false);
    knob ("wear", "Desgaste", "Wear", 6.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "outsel", 1 }, label + (suite ? "Speaker" : "RLL/TF"),
        suite ? StringArray { "Hands-free", "Earpiece" } : StringArray { "RLL Altavoz", "TF Auricular" }, 0));
    onoff ("micro", "Micro", "Mic", false);
    knob ("miclevel", "Micro Nivel", "Mic Level", 5.0f);
}

} // namespace amperkit
