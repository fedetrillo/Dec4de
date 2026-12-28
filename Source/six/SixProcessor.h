#pragma once
// 2SIX: two of the Italian six voice polysynth of 1983, an instrument (MIDI in, stereo out).
//   keys -> arpeggiator or sequencer -> SixVoices -> the row of pedals (all of it oversampled) -> ADVANCED -> VOLUME
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/SixVoices.h"
#include "SixSeq.h"
#include "../synthfx/PedalRow.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

class SixProcessor : public zurra::PluginBase
{
public:
    SixProcessor();

    void prepareDsp (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "2SIX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    suite::Compare compare { apvts };
    juce::MidiKeyboardState keyboard;
    fx::PedalRow row;                                            // left, or both when the voices are in the middle; the window's

    // ---- the sequencer's patterns: any thread but the audio one
    seq::Pattern pattern (int i) const { const juce::SpinLock::ScopedLockType l (seqLock); return patterns[(size_t) i]; }
    void setPattern (int i, const seq::Pattern& p) { const juce::SpinLock::ScopedLockType l (seqLock); patterns[(size_t) i] = p; ++seqVersion; }
    int chosen() const { return juce::jlimit (0, seq::kPatterns - 1, (int) apvts.getRawParameterValue ("seqpat")->load()); }
    juce::File exportMidi (int) const; bool importMidi (int, const juce::File&);
    std::atomic<int> nowStep { -1 }, seqVersion { 0 };           // the step that sounds, or -1
    std::atomic<bool> recording { false }; bool nextKey (int& note, int& vel);      // what the hands do while a pattern is recorded; vel 0: let go

    // ---- for the window
    std::array<std::atomic<float>, decade::SixVoices::kVoices> lamps {};
    std::array<std::atomic<float>, 3> lfoLamps {};
    void handWheels (float bend, float mod) { handBend.store (bend); handMod.store (mod); handMoved.store (true); }      // the two wheels of the window
    float bendNow() const { return shownBend.load(); } float modNow() const { return shownMod.load(); }
    std::atomic<float> outLevel { 0.0f }, limitGR { 0.0f };

private:
    std::atomic<float> handBend { 0.0f }, handMod { 0.0f }, shownBend { 0.0f }, shownMod { 0.0f }; std::atomic<bool> handMoved { false };
    static constexpr int kChunk = 32, kOrder = 1;               // 2x
    struct Held { int note; float vel; };
    void handle (const juce::MidiMessage&);
    void keyOn (int note, float vel); void keyOff (int note); void type (int note, int vel);
    void arpStep(); void arpStop(); void readKnobs(); void seqStep (int step, int shift); void seqStop();
    juce::String seqText() const; void seqFrom (const juce::String&);

    decade::SixVoices synth; decade::SixVoices::Params want, now; bool fresh = true;
    fx::PedalRow right;                                          // the same pedals for the other side, once SPREAD opens the voices
    std::unique_ptr<juce::dsp::Oversampling<float>> os; double osRate = 96000.0;
    juce::AudioBuffer<float> wide; juce::SmoothedValue<float> sVol, sBend, sWheel; float wideFade = 0.0f;
    double sr = 48000.0; int program = 0;

    std::vector<Held> keys, latched; bool taken = false, arping = false, pedalDown = false, startOver = true; int arpAt = 0, arpDir = 1, sounding = -1;
    mutable juce::SpinLock seqLock; std::array<seq::Pattern, seq::kPatterns> patterns; seq::Pattern playing; int playingIndex = -1, playingVersion = -1;
    struct Ringing { int note = -1; double left = 0.0; }; std::array<Ringing, 48> ringing; juce::int64 seqCount = -1; double seqBeat = 0.0, seqSamples = 6000.0; bool seqRuns = false;
    juce::AbstractFifo typed { 256 }; std::array<std::pair<int, int>, 256> typedKeys;
    juce::int64 lastCount = -1; double freeBeat = 0.0, offIn = -1.0, stepSamples = 6000.0; juce::Random rng;

    std::atomic<float>* P (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; }
    struct OscP { std::atomic<float> *wave, *foot, *width, *level, *pwm, *lfo, *bend; } pA, pB;
    struct EnvP { std::atomic<float> *a, *d, *s, *r; } pE1, pE2;
    std::atomic<float> *pTune, *pCoarse, *pFine, *pNoise, *pCut, *pRes, *pTrack, *pAmt, *pLfo3Vcf, *pSpeed12, *pDepth12, *pSpeed3, *pDepth3, *pShape3, *pWheel12, *pWheel3,
        *pEnvTo, *pVelLev, *pVelAtt, *pBendRange, *pSecond, *pUnison, *pVoices, *pDetune, *pSpread, *pVintage, *pArp, *pArpRate, *pArpOct, *pArpGate, *pHold, *pTempo, *pSync, *pSeq, *pSeqMode, *pSeqRate, *pSeqGate, *pSeqSwing, *pSeqRun, *pVol, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SixProcessor)
};
