#pragma once

// What the S4NS CL4SSIC is made of besides its circuit: its own parameters, the factory presets and the output scale.
// Shared by the plugin and by the suites, which add a prefix to the ids and names.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"

namespace sanskit
{
constexpr double kVoltsPerFS = 0.25;  // 0 dBFS in = 0.25 V at the jack (the reference the PSA-1 plugin uses: drive starts to bite around -18 dBFS)
constexpr float kLeadBoostDb = 6.0f;  // LEAD: the 470p only cuts lows, so on its own it reads as less gain than NORM;
                                      // the manual's "Marshall-style, mids and highs emphasized" needs it hotter too
constexpr double kOutToFS = 2.0;      // full clip (about 2 V at IC2d) at LEVEL 4 = about -10 dBFS; LEVEL 10 leaves the clean voicings room

constexpr double kDriveSwing = 2.05;  // IC2d swing at full clip: what the DRIVE lamp calls 1

constexpr const char* kDipIds[8] { "dip1", "dip2", "dip3", "dip4", "dip5", "dip6", "dip7", "dip8" };

// DIP order: 1 mid boost 1, 2 mid boost 2, 3 low drive, 4 clean amp, 5 bright, 6 vintage tubes, 7 speaker edge, 8 close miking
inline const std::vector<decade::FactoryPreset>& presets()
{
    static const std::vector<decade::FactoryPreset> p {
        { "Studio Clean",   { {"inputsel",1},{"presence",4},{"drive",9},{"high",6},{"level",9.8f},{"dip1",0},{"dip2",0},{"dip3",0},{"dip4",1},{"dip5",0},{"dip6",1},{"dip7",0},{"dip8",1},{"gateon",0} } },
        { "Glass Clean",    { {"inputsel",1},{"presence",6},{"drive",6.5f},{"high",7},{"level",8.1f},{"dip1",0},{"dip2",0},{"dip3",0},{"dip4",1},{"dip5",1},{"dip6",0},{"dip7",1},{"dip8",0},{"gateon",0} } },
        { "Plexi Crunch",   { {"inputsel",1},{"presence",6},{"drive",5},{"high",5},{"level",5.3f},{"dip1",1},{"dip2",0},{"dip3",0},{"dip4",0},{"dip5",1},{"dip6",0},{"dip7",0},{"dip8",0},{"gateon",0} } },
        { "Tweed Blues",    { {"inputsel",1},{"presence",4},{"drive",6},{"high",4},{"level",5.5f},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",0},{"dip5",0},{"dip6",1},{"dip7",0},{"dip8",0},{"gateon",0} } },
        { "Singing Lead",   { {"inputsel",0},{"presence",5},{"drive",8},{"high",5},{"level",3.5f},{"dip1",0},{"dip2",1},{"dip3",1},{"dip4",0},{"dip5",0},{"dip6",1},{"dip7",1},{"dip8",0},{"gateon",1},{"gatethr",-62} } },
        { "Scooped Hi-Gain",{ {"inputsel",0},{"presence",8},{"drive",10},{"high",7},{"level",3.3f},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",0},{"dip5",1},{"dip6",0},{"dip7",1},{"dip8",0},{"gateon",1},{"gatethr",-58} } },
        { "Bass DI",        { {"inputsel",2},{"presence",3},{"drive",9.5f},{"high",5},{"level",10},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",1},{"dip5",0},{"dip6",0},{"dip7",0},{"dip8",1},{"gateon",0} } },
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
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ownId (pre, id), 1 }, label + name, def));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "inputsel", 1 }, label + "Input Voicing", StringArray { "Lead", "Normal", "Bass" }, 1));
    knob ("presence", "Presence Drive", 5.0f);
    knob ("drive", "Amp Drive", 5.0f);
    knob ("high", "High", 5.0f);
    knob ("level", "Level", 6.0f);
    const char* dipNames[8] { "Mid Boost 1", "Mid Boost 2", "Low Drive", "Clean Amp", "Bright", "Vintage Tubes", "Speaker Edge", "Close Miking" };
    for (int i = 0; i < 8; ++i) onoff (kDipIds[i], dipNames[i], false);
}

} // namespace sanskit
