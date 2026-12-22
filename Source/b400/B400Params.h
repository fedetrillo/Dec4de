#pragma once

// What the B4SS 400 is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace b400kit
{
constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
constexpr double kPowerToFS = 0.5;      // full power-amp output = -6 dBFS
constexpr double kDrive = 1.6 / 3.0;   // channels -> power amp: the 10k mixing network, plus 4 dB more gain than the original (Fede)
constexpr double kSagMakeup = 1.6;   // after the valve-style sag: about +2 dB louder at the default settings
constexpr const char* kBandIds[6] = { "eq100", "eq300", "eq600", "eq1k2", "eq2k5", "eq5k" };

inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Normal Clean",   { {"channel",1},{"vol2",2.5f},{"middle",6},{"bass",5.5f},{"treble",4.5f},{"cabon",1},{"cabtype",0},{"gateon",0} } },
        { "Harmonics Grit",    { {"channel",0},{"vol1",4},{"harm",8},{"level",7},{"harmon",1},{"slope",6},
                                 {"eq100",6},{"eq300",5},{"eq600",6},{"eq1k2",5},{"eq2k5",3.5f},{"eq5k",2},{"cabon",1},{"cabtype",2},{"gateon",1},{"gatethr",-62} } },
        { "Six-Band Scoop",    { {"channel",0},{"vol1",2.5f},{"harm",0},{"level",5},{"harmon",0},{"slope",8},
                                 {"eq100",8},{"eq300",4},{"eq600",2},{"eq1k2",3},{"eq2k5",4},{"eq5k",3},{"cabon",1},{"cabtype",2},{"gateon",0} } },
        { "Dub Room",          { {"channel",1},{"vol2",3},{"middle",3},{"bass",8},{"treble",2},{"cabon",1},{"cabtype",0},{"gateon",0} } },
        { "Both Channels",     { {"channel",2},{"vol1",2},{"harm",6},{"level",6},{"harmon",1},{"slope",3},
                                 {"eq100",3},{"eq300",4},{"eq600",6},{"eq1k2",6},{"eq2k5",5},{"eq5k",3},
                                 {"vol2",2.5f},{"middle",5},{"bass",7},{"treble",4},{"cabon",1},{"cabtype",3},{"gateon",1},{"gatethr",-64} } },
    };
    return p;
}

// The id of one of its own parameters. In a suite "level" is taken: every amp has its LEVEL there.
inline juce::String ownId (const juce::String& pre, const juce::String& id) { return pre + (pre.isNotEmpty() && id == "level" ? juce::String ("levelknob") : id); }

inline void addAmpParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre = {}, const juce::String& label = {})
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ownId (pre, id), 1 }, label + name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pre + id, 1 }, label + name, def));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "channel", 1 }, label + "Channel", StringArray { "Distortion", "Normal", "Both" }, 1));

    knob ("vol1", "Distortion Volume", 2.5f);
    knob ("harm", "Harmonics", 0.0f);
    knob ("level", "Levels", 5.0f);
    onoff ("harmon", "Footswitch", true);
    knob ("slope", "Slope", 5.0f);
    const char* bandNames[6] = { "Lo Bass", "Hi Bass", "Lo Mid", "Hi Mid", "Lo Treble", "Hi Treble" };
    for (int k = 0; k < 6; ++k)   // 0..10 with 5 = flat, shown as -12..+12 dB like the panel
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + kBandIds[k], 1 }, label + bandNames[k], NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            {
                const float d = 2.4f * (v - 5.0f);
                return (d > 0.05f ? "+" : "") + String (d, 1) + " dB";
            })));

    knob ("vol2", "Normal Volume", 2.5f);
    knob ("middle", "Middle", 5.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("treble", "Treble", 5.0f);
}

} // namespace b400kit
