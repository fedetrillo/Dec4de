#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/Bass400Preamp.h"
#include "../dsp/BassTools.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"
#include "B400Params.h"
#include "../shared/PluginBase.h"

// B4SS 400: the 1970s Peavey Bass 400 head, nothing added.
// in -> INPUT -> gate -> 4x (CHANNEL 1 and/or CHANNEL 2 circuits -> passive mix -> valve-style sag -> power amp) -> [cab] -> OUTPUT -> limiter
class B400Processor : public zurra::PluginBase
{
public:
    B400Processor();
    ~B400Processor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "B4SS 400"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // advanced mode (ui/Advanced.h): output filters with slopes, six-band EQ, limiter / clipper, analyser taps
    decade::Advanced adv;

    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    // circuits at the plain rate [0] (ECO) and oversampled [1] (HQ / offline render)
    decade::Bass400Ch1 ch1s[2];
    decade::Bass400Ch2 ch2s[2];
    decade::Bass400Sag sags[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::BassCabVoicing cab;
    decade::OnePole dcBlock;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    juce::HeapBlock<float> inTap;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sVol1, sHarm, sLevel, sSlope, sVol2, sMid, sBass, sTreble, sG1, sG2,
                               sInGain, sOutGain, sCabGain;
    juce::SmoothedValue<float> sBand[6];

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pInJack, *pOut, *pGateOn, *pGateThr, *pChannel, *pVol1, *pHarm, *pLevel, *pHarmOn, *pSlope,
                       *pVol2, *pMid, *pBass, *pTreble, *pCabOn, *pCabType, *pLimit, *pHQ;
    std::atomic<float>* pBand[6];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (B400Processor)
};
