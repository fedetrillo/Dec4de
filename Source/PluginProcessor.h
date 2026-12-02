#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/DecadePreamp.h"
#include "dsp/Octaver.h"
#include "dsp/Room.h"

class DecadeOctProcessor : public juce::AudioProcessor
{
public:
    DecadeOctProcessor();
    ~DecadeOctProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Decade Oct"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // metering for the UI
    std::atomic<float> outLevel { 0.0f }, octEnv { 0.0f };

private:
    static constexpr int kOversampleOrder = 2; // 2^2 = 4x
    static constexpr int kChunk = 32;          // parameter update granularity

    void updateSpeaker();

    decade::DecadePreamp preamp;
    decade::Octaver octaver;
    decade::Room room;
    decade::Biquad spkHP, spkBell, spkNotch, spkLP;
    decade::EnvelopeFollower envClean, envAmp;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;

    juce::AudioBuffer<float> mono, wetL, wetR;
    juce::HeapBlock<float> postUp, postD1, postD2, cleanBuf;
    double sr = 48000.0;
    double matchGain = 0.0;
    float lastSpeakerSr = 0;

    juce::SmoothedValue<float> sPre, sLow, sMid, sHigh, sPost, sInGain, sOutGain, sDry, sUp, sD1, sD2, sRoomMix;

    std::atomic<float>* pPre = nullptr; std::atomic<float>* pLow = nullptr; std::atomic<float>* pMid = nullptr;
    std::atomic<float>* pHigh = nullptr; std::atomic<float>* pPost = nullptr; std::atomic<float>* pSat = nullptr;
    std::atomic<float>* pIn = nullptr; std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pPos = nullptr; std::atomic<float>* pDry = nullptr; std::atomic<float>* pUp = nullptr;
    std::atomic<float>* pD1 = nullptr; std::atomic<float>* pD2 = nullptr; std::atomic<float>* pTrack = nullptr;
    std::atomic<float>* pTone = nullptr; std::atomic<float>* pCab = nullptr; std::atomic<float>* pRoomMix = nullptr;
    std::atomic<float>* pRoomSize = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctProcessor)
};
