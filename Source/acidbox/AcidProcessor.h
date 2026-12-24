#pragma once
// CH1CL3: the silver bass line box in fuchsia, an instrument (MIDI in, stereo out).
//   sequencer or keys -> AcidBox -> its own DRIVE -> the row of pedals (all of it oversampled) -> ADVANCED -> VOLUME
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/AcidBox.h"
#include "../dsp/SynthFx.h"
#include "../synthfx/PedalRow.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "Sequencer.h"

class AcidProcessor : public juce::AudioProcessor
{
public:
    AcidProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CH1CL3"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;                       // the sound: patterns stay as they are
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    suite::Compare compare { apvts };                            // A / B: the patterns are part of each side
    juce::MidiKeyboardState keyboard;

    // ---- the pattern memory (message thread)
    acid::Pattern pattern (int i) const { const juce::SpinLock::ScopedLockType l (bankLock); return bank[(size_t) i]; }
    void setPattern (int i, const acid::Pattern&);
    int chosen() const { return (int) apvts.getRawParameterValue ("pattern")->load(); }
    void randomise(); void mutate();
    acid::Dice dice() const;
    std::atomic<int> bankVersion { 0 };
    juce::File exportMidi (int i) const;                         // the pattern as a .mid in the temporary folder, to drag out

    fx::PedalRow row;                                            // the pedals, and the order they go in

    // ---- for the window
    std::atomic<int> nowStep { -1 }, nowPattern { 0 };
    std::atomic<float> envMeter { 0.0f }, cutMeter { 500.0f }, outLevel { 0.0f }, limitGR { 0.0f };
    std::atomic<bool> running { false };

private:
    static constexpr int kChunk = 32, kOrder = 1;               // 2x
    void handle (const juce::MidiMessage&);
    void keyOn (int note, float vel); void keyOff (int note);
    void tick (juce::int64 count); void hit(); acid::Step stepAt (juce::int64 count, int& pat, int& index) const; int chainLength() const;
    void drivePart (float*, int n);
    juce::String bankText() const; void bankFrom (const juce::String&);

    decade::AcidBox box; decade::AcidBox::Params smooth = [] { decade::AcidBox::Params q; for (double* v : { &q.tune, &q.cutoff, &q.reso, &q.envMod, &q.accent, &q.sub, &q.push, &q.scream, &q.range, &q.fm }) *v = -1000.0; return q; }();     // knobs on their way
    decade::SynthDrive own; float driveGain = 0.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> os; double osRate = 192000.0;
    juce::AudioBuffer<float> mono; juce::SmoothedValue<float> sVol;
    double sr = 48000.0; int program = 0;

    std::array<acid::Pattern, acid::kPatterns> bank, live; mutable juce::SpinLock bankLock; int liveVersion = -1;
    std::vector<int> held; bool wasSeq = true, wasRunning = false, prevSlide = false;
    juce::int64 lastCount = -1; double freeBeat = 0.0, stepSamples = 6000.0, offIn = -1.0, hitIn = -1.0, hitGap = 0.0; int hitsLeft = 0, playing = 0, root = 36; acid::Step current;
    juce::int64 cycleStart = 0; juce::Random rng;

    std::atomic<float>* P (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; }
    std::atomic<float> *pWave, *pTune, *pCut, *pRes, *pEnv, *pDec, *pAcc, *pVol, *pSub, *pSubOct, *pPush, *pScream, *pRange, *pFm, *pAtt, *pTrack, *pAccDec, *pSlide,
        *pMode, *pRun, *pTempo, *pRate, *pSwing, *pGate, *pPattern, *pChain, *pSync, *pDrive, *pDrvTone, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidProcessor)
};
