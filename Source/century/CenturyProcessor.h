#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/CenturyPreamp.h"
#include "../dsp/BassTools.h"
#include "../dsp/Octaver.h"
#include "../dsp/Fuzz.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"
#include "CenturyParams.h"
#include "../shared/PluginBase.h"

// C3NTURY: extended-range bass preamp (after the 1980s Century faceplate).
// in -> INPUT -> gate -> COMP -> [octaves pre] -> 4x ([fuzz series] -> PRE + SATURATION circuit -> EQ -> POST -> POWER AMP [+ fuzz parallel])
//    -> [octaves post] -> CAB -> + parallel FUZZ (skips amp and cab) -> + DI BLEND (clean split taken right after the gate, optional high cut) -> OUTPUT -> limiter
class CenturyProcessor : public zurra::PluginBase
{
public:
    CenturyProcessor();
    ~CenturyProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "C3NTURY"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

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

    enum Cab { cab1x15 = 0, cab2x10, cab4x10, cab8x10, cabIR };

    // advanced mode (ui/Advanced.h): output filters with slopes, six-band EQ, limiter / clipper, analyser taps
    decade::Advanced adv;

    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, compGR { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    // circuits at the plain rate [0] (ECO) and oversampled [1] (HQ / offline render)
    decade::CenturyPreamp preamps[2];
    decade::BassCompressor comp;
    decade::CenturyEq eqs[2];
    decade::DiCrossover xover;
    decade::Octaver octaver;
    decade::Fuzz fuzzes[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::BassCabVoicing cab;
    decade::OnePole dcBlock;
    decade::EnvelopeFollower envClean, envAmp;
    juce::dsp::Oversampling<float> oversampler { 2, kOversampleOrder,   // ch0 amp, ch1 parallel fuzz
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;

    // the DI path skips the oversampled preamp, so it is delayed to stay in time with it
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> diDelay { 4096 };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    juce::HeapBlock<float> postOct, cleanBuf, diBuf, irBuf, fzPar, fzChunk, inTap;
    double sr = 48000.0, matchGain = 0.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sPre, sSat, sLow, sMid, sFreq, sHigh, sPost, sInGain, sOutGain,
                               sDry, sUp, sD1, sFzMix, sFzOn, sOctGain, sCabGain, sBlend;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pInJack, *pOut, *pGateOn, *pGateThr, *pPre, *pSat, *pPost, *pLow, *pMid, *pFreq, *pHigh,
                       *pCompOn, *pSqueeze, *pAttack, *pOctOn, *pOctPos, *pDry, *pUp, *pD1,
                       *pFzOn, *pFzRoute, *pFzDrive, *pFzGate, *pFzStab, *pFzMix,
                       *pBlendOn, *pBlend, *pXover, *pCabOn, *pCabType, *pLimit, *pPowerAmp, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CenturyProcessor)
};
