#pragma once
// AmpDef.h - what a suite needs to know about an amp. To add one: write its <Name>Entry.cpp (a voice
// around its circuit and a line in the table), and append it to the list of the suite (GuitarSuite.cpp).
// The circuits themselves live in Source/dsp and are the same code the single plugins run.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/FactoryPreset.h"
#include "../ui/AmpFace.h"
#include "AmpCards.h"

struct Transport { double bpm = 120.0, ppq = -1.0e9; double sampleRate = 48000.0; };   // ppq < -1e8: stopped or unknown

// One amp's circuit inside the suite. Only the amp that sounds is ever called, so the rest cost no CPU.
class AmpVoice
{
public:
    struct Spec
    {
        double sampleRate;       // of the session
        double circuitRate[2];   // what the circuit runs at in normal and HQ quality (both are kept ready)
        int latency[2], total;   // samples each quality takes to come back, and what both are padded to before after()
    };
    virtual ~AmpVoice() = default;
    virtual void prepare (const Spec&) = 0;
    virtual void reset (int quality) = 0;                         // back at rest, knobs where they are now
    virtual void beginBlock (const Transport&) = 0;               // read the parameters
    virtual void beginChunk (int quality, int offset, int n) = 0; // n samples at the base rate, `offset` into the block
    virtual void before (float*, int) {}                          // base rate, full scale: pedals of its own, ahead of BOOST
    virtual void pedals (int, double*, int) {}                    // circuit rate, volts: pedals that need it, ahead of BOOST too
    virtual void process (int quality, const double* in, float* out, int n) = 0;   // volts at the jack -> full scale, circuit rate
    virtual void after (float*, int) {}                           // base rate, right after the circuit (fades of its own switches)
    virtual bool stereo() const { return false; }                 // true: split() makes a left and a right, each gets its own cab
    virtual void split (float*, float*, int) {}                   // base rate, last of the circuit: both sides come in alike
    // an effect of its own after the speaker, ahead of ROOM (the tape echo of the G2S7). It fades out when the amp changes
    virtual bool hasEffect() const { return false; }
    virtual void resetEffect() {}
    virtual void effect (float*, int) {}
    // what leaves the amp without going through the speaker (the DI BLEND and the parallel fuzz of the C3NTURY): after each
    // chunk, `add` = that signal and `keep` = how much of the speaker's own sound stays. LEVEL works on both
    virtual bool hasDirect() const { return false; }
    virtual void direct (float* /*add*/, float* /*keep*/, int) {}
    virtual int speaker (int own) const { return own; }           // for the amps whose own speaker follows a switch
    std::atomic<float> supply { 400.0f };                         // high tension, volts: the lamps follow it
    std::atomic<float> drive { 0.0f }, lfo { 0.5f };              // for the fronts that show them (see AmpFace)
    std::atomic<float> gainReduction { 0.0f };                    // dB, for the amps with a compressor (see AmpCards)
};

enum AmpTag { tagClean = 1, tagCrunch = 2, tagHighGain = 4 };       // the filters of the gallery

struct AmpDef
{
    const char* prefix;       // of its parameter ids, e.g. "td_"
    const char* name;
    const char* blurb;        // one line for the gallery
    const char* original;     // the real amp it is inspired by, for "Inspired by ..." (next to its name and in the gallery)
    int tags;                 // AmpTag, any of them
    int ownSpeaker;           // SpeakerBank::Id
    // LEVEL of each preset inside the suite, in place of its OUTPUT: every one lands on -17 LUFS with the same
    // guitar DI, so changing amps does not jump (the bass presets keep theirs). The first is LEVEL's default.
    std::vector<float> presetLevels;
    const std::vector<decade::FactoryPreset>& (*presets)();
    void (*addParameters) (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&, const juce::String& prefix, const juce::String& label);
    std::unique_ptr<AmpVoice> (*makeVoice) (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    std::unique_ptr<AmpFace> (*makeFace) (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    // its own cards in the strip under the front, if it has any
    std::unique_ptr<AmpCards> (*makeCards) (juce::AudioProcessorValueTreeState&, const juce::String& prefix) = nullptr;
    // true: the circuit runs at the session rate, 2x in HQ, as its plugin does. false: 2x and 4x (1x and 2x from 88.2 kHz up)
    bool plainRate = false;
    bool dcBlock = true;      // 10 Hz high-pass after the circuit
};

struct SuiteConfig { const char* name; std::vector<AmpDef> amps; };    // amps: saved by position, only ever add at the end
const SuiteConfig& suiteConfig();       // one per suite: GuitarSuite.cpp

AmpDef thunderAmp();
AmpDef sportsmanAmp();
AmpDef supremAmp();
AmpDef decadeAmp();
AmpDef mahaffayAmp();
AmpDef pignoseAmp();
AmpDef amperAmp();
AmpDef honeyAmp();
AmpDef tube2Amp();
AmpDef rockAceAmp();
AmpDef g257Amp();
AmpDef ps41Amp();
AmpDef cityAmp();
AmpDef sansAmp();
AmpDef tr70Amp();
AmpDef mvalveAmp();
AmpDef spectraAmp();
AmpDef saturnAmp();
AmpDef crocoAmp();
AmpDef maderaAmp();
AmpDef triunfoAmp();
AmpDef gold100Amp();
AmpDef b400Amp();
AmpDef centuryAmp();
AmpDef b115Amp();
AmpDef commanderAmp();
AmpDef cameranoAmp();
AmpDef bassKingAmp();
AmpDef sinmarcAmp();
AmpDef siberiaAmp();
AmpDef coliseumAmp();
AmpDef futuramaAmp();
AmpDef barbaraAmp();
AmpDef agudoAmp();          // in both suites:
AmpDef agudoBassAmp();      // the same amp with bass presets and a bass speaker
