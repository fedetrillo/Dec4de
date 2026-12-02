#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/DecadePreamp.h"
#include "dsp/Fuzz.h"
#include "dsp/Octaver.h"
#include "dsp/Room.h"
#include "dsp/Dynamics.h"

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

    const juce::String getName() const override { return "DIC4DE"; }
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

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    enum Mode { modeNormal = 0, modeSaturation, modeFuzz };
    enum Cab { cab8 = 0, cab10, cab12, cab15, cabIR };

    // metering for the UI (peak, linear)
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, gateOpen { 0.0f };

private:
    static constexpr int kOversampleOrder = 2; // 4x
    static constexpr int kChunk = 32;          // parameter update granularity

    decade::DecadePreamp preamp;
    decade::Fuzz fuzz;
    decade::Octaver octaver;
    decade::Room room;
    decade::NoiseGate gate;
    decade::CabVoicing cab;
    decade::EnvelopeFollower envClean, envAmp;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;

    juce::AudioBuffer<float> mono;
    juce::HeapBlock<float> postOct, cleanBuf, irBuf;
    double sr = 48000.0, matchGain = 0.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sPre, sLow, sMid, sHigh, sPost, sInGain, sOutGain, sDry, sUp, sD1, sD2,
                               sRoomMix, sOctGain, sRoomGain, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pPre, *pMode, *pPost, *pLow, *pMid, *pHigh,
                       *pOctOn, *pOctPos, *pDry, *pUp, *pD1, *pD2, *pTrack, *pOctTone,
                       *pFzDrive, *pFzGate, *pFzStab, *pRoomOn, *pRoomMix, *pRoomSize, *pCabOn, *pCabType;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctProcessor)
};
