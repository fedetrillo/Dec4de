#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/MahaffayAmp.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// M4H4FF4Y: a quarter-watt "plexi" valve amp (ECC83 + ECC82, single-ended), whole circuit.
// in -> INPUT -> gate -> 2x ([BOOST] -> circuit) -> SPEAKER (8 ohm secondary) or LINE OUT (plate, TONE)
//    -> CAB (original 6.5" pine box / 2" / 5" PIG / 6 / 8 / 10 / 12 / IR, + LID) -> ROOM
//    -> ADVANCED (cuts with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
class MahaffayProcessor : public zurra::PluginBase
{
public:
    MahaffayProcessor();
    ~MahaffayProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "M4H4FF4Y"; }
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
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 134.8f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    decade::MahaffayAmp amp[2];          // [quality]
    decade::PignoseBoost boost[2];       // [quality]
    bool boostWasOn = false;
    int lastQ = -1;
    decade::MahaffaySpeaker speaker;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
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

    juce::SmoothedValue<float> sBoost, sGain, sVolume, sTone, sInGain, sOutGain, sRoomMix, sRoomGain, sLine, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pGain, *pVolume, *pTone, *pPad, *pFoot, *pOutSel, *pLid,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MahaffayProcessor)
};
