#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/SansPreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"

// S4NS CL4SSIC: an all-op-amp "amp in a box" with its own speaker emulation.
// in -> INPUT -> gate -> 2x (buffer -> LEAD / NORM / BASS -> PRESENCE DRIVE stage -> AMP DRIVE
//    -> op-amp clipper -> speaker filters -> HIGH -> LEVEL, eight voicing DIP switches)
//    -> optional IR -> ROOM -> LOW/HIGH CUT -> OUTPUT -> limiter
class SansProcessor : public juce::AudioProcessor
{
public:
    SansProcessor();
    ~SansProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "S4NS CL4SSIC"; }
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
    bool hasIr() const { return irLoaded; }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    static constexpr const char* kDipIds[8] { "dip1", "dip2", "dip3", "dip4", "dip5", "dip6", "dip7", "dip8" };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamp (int q, int chunkLen);

    decade::SansPreamp pre[2];   // [quality]

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OutputFilter outFilter;
    decade::Limiter limiter;
    decade::OnePole dcBlock;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf;
    juce::File irFile;
    bool irLoaded = false;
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

    juce::SmoothedValue<float> sPres, sDrive, sHigh, sLevel, sInGain, sOutGain, sIrGain, sRoomMix, sRoomGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float>* pDip[8] {};
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pSel, *pPres, *pDrive, *pHigh, *pLevel,
                       *pIrOn, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SansProcessor)
};
