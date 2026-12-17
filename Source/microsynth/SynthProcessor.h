#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/MicroSynth.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../ui/TunerKit.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/PignosePreamp.h"

// S1NT3: a late-70s analog guitar synthesizer (guitar / bass boards).
// in -> INPUT -> gate -> 4x (four voices, swept 3-pole VCF, squelch VCA: see MicroSynth.h)
//    -> CAB (optional: an amp speaker after the synth, or an IR) -> ROOM -> ADVANCED -> OUTPUT
class SynthProcessor : public juce::AudioProcessor
{
public:
    SynthProcessor();
    ~SynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "S1NT3"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }
    enum Cab { cabMini = 0, cabPig, cab6, cab8, cab10, cab12, cabIR };

    tuner::Feed tunerFeed;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, cutoff { 0.0f }, vcaLevel { 0.0f };
    std::atomic<int> triggers { 0 };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 2; // 4x: comparator edges, flip-flop and the OTA tanh
    static constexpr int kChunk = 32;

    decade::MicroSynth synth;
    juce::HeapBlock<float> inTap, irBuf;
    decade::MiniSpeaker mini;
    decade::PignoseSpeaker pig;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;
    decade::NoiseGate gate;
    decade::Room room;
    int roomTail = 0;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sCabGain, sInGain, sOutGain, sRoomMix, sRoomGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pModel, *pGuitar, *pOctave, *pSub, *pSquare, *pRes, *pStart, *pStop,
                       *pRate, *pTrigger, *pAttack, *pSquelch, *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthProcessor)
};
