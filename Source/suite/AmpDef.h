#pragma once
// AmpDef.h - what a suite needs to know about an amp. To add one: write its <Name>Entry.cpp (a voice
// around its circuit and a line in the table), and append it to the list of the suite (GuitarSuite.cpp).
// The circuits themselves live in Source/dsp and are the same code the single plugins run.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"
#include "../ui/AmpFace.h"

struct Transport { double bpm = 120.0, ppq = -1.0e9; double sampleRate = 48000.0; };   // ppq < -1e8: stopped or unknown

// One amp's circuit inside the suite. Only the amp that sounds is ever called, so the rest cost no CPU.
class AmpVoice
{
public:
    virtual ~AmpVoice() = default;
    // base rate, and the rate the circuit runs at in normal and HQ quality (both are kept ready)
    virtual void prepare (double sampleRate, const double (&circuitRate)[2]) = 0;
    virtual void reset (int quality) = 0;                         // back at rest, knobs where they are now
    virtual void beginBlock (const Transport&) = 0;               // read the parameters
    virtual void beginChunk (int quality, int offset, int n) = 0; // n samples at the base rate, `offset` into the block
    virtual void process (int quality, const double* in, float* out, int n) = 0;   // volts at the jack -> full scale, circuit rate
    virtual void after (float*, int) {}                           // base rate, right after the circuit (fades of its own switches)
    std::atomic<float> supply { 400.0f };                         // high tension, volts: the lamps follow it
};

struct AmpDef
{
    const char* prefix;       // of its parameter ids, e.g. "td_"
    const char* name;
    const char* blurb;        // tooltip
    int ownSpeaker;           // SpeakerBank::Id
    // LEVEL of each preset inside the suite, in place of its OUTPUT: every one lands on -17 LUFS with the same
    // guitar DI, so changing amps does not jump (the bass presets keep theirs). The first is LEVEL's default.
    std::vector<float> presetLevels;
    const std::vector<decade::FactoryPreset>& (*presets)();
    void (*addParameters) (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&, const juce::String& prefix, const juce::String& label);
    std::unique_ptr<AmpVoice> (*makeVoice) (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    std::unique_ptr<AmpFace> (*makeFace) (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    struct Extra { const char* title = nullptr; const char* param = nullptr; juce::StringArray labels; int width = 0; } extra;   // its own card in the strip
};

struct SuiteConfig { const char* name; std::vector<AmpDef> amps; };    // amps: saved by position, only ever add at the end
const SuiteConfig& suiteConfig();       // one per suite: GuitarSuite.cpp

AmpDef thunderAmp();
AmpDef sportsmanAmp();
AmpDef supremAmp();
