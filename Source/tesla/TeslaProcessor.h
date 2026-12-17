#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/TeslaCoil.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../ui/TunerKit.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/PignosePreamp.h"

// T3SL4: a singing Tesla coil.
// in -> INPUT -> gate -> 4x (the guitar drives the coil: INTERRUPTOR / PLASMA / CHISPERO, see TeslaCoil.h)
//    -> DISTANCE (air between the coil and the mic) -> CAB (optional: a guitar speaker in front of the coil, or an IR) -> MIX with the dry guitar -> ROOM -> ADVANCED -> OUTPUT
class TeslaProcessor : public juce::AudioProcessor
{
public:
    TeslaProcessor();
    ~TeslaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "T3SL4"; }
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
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, spark { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 2; // 4x: the bursts are tens of microseconds long
    static constexpr int kChunk = 32;

    decade::TeslaCoil coil;
    juce::HeapBlock<float> inTap, dryBuf, irBuf;
    decade::MiniSpeaker mini;
    decade::PignoseSpeaker pig;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 256 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole airLp, airLp2;
    double lastDist = -1.0;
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

    juce::SmoothedValue<float> sCabGain, sInGain, sOutGain, sRoomMix, sRoomGain, sMix, sPower, sLevel;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pMode, *pPower, *pOnTime, *pBps, *pTrack, *pDyn, *pArc, *pBias, *pGap,
                       *pMains, *pCabOn, *pCabType, *pDist, *pMix, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TeslaProcessor)
};
