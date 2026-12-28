#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/ThunderAmp.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../ui/TunerKit.h"
#include "ThunderParams.h"
#include "../shared/PluginBase.h"

// THUND3R: a 1965 two-knob 35 W 1x15" valve combo (2x 12AX7, 2x 6L6GC, 5U4), whole circuit.
// in -> INPUT -> gate -> 2x / 4x ([BOOST] -> HI or LO jack -> circuit -> 8 ohm secondary)
//    -> CAB (original 15" / 2" / 5" PIG / 6 / 8 / 10 / 12 / IR, + LID) -> POWER (off = dry input) -> ROOM
//    -> ADVANCED (cuts with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
class ThunderProcessor : public zurra::PluginBase
{
public:
    ThunderProcessor();
    ~ThunderProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool muted() const override { return tunerFeed.muting.load(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "THUND3R"; }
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

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;   // ADVANCED drawer (ui/Advanced.h)
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    tuner::Feed tunerFeed;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 434.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;

    decade::ThunderAmp amp[2][2];        // [quality][0 = 1965, 1 = 1966]: both settled in prepare, so switching is instant
    decade::PignoseBoost boost[2];       // [quality]
    bool boostWasOn = false;
    int lastQ = -1, version = 0, qualityPad[2] {};
    decade::ThunderSpeaker speaker;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;

    // both qualities are padded to the same latency; the dry signal (POWER off) waits for them
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> wetDelay { 64 }, dryDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
    int roomTail = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler[2];   // [quality]: 2x / 4x below 80 kHz, 1x / 2x above

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sBoost, sVolume, sTone, sInGain, sOutGain, sRoomMix, sRoomGain, sSwitch, sPower, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pVolume, *pTone, *pJack, *pVersion, *pStandby, *pPower, *pLid,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThunderProcessor)
};
