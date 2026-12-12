#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/CityAmp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../dsp/BassTools.h"
#include "../dsp/Rat.h"
#include "../ui/TunerKit.h"

// C1TY 120: 70s British 120 W valve head (ECC83 x4, ECC81 long-tail pair, 6 x EL34).
class CityProcessor : public juce::AudioProcessor
{
public:
    CityProcessor();
    ~CityProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "C1TY 120"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }
    void loadImpulseResponse (const juce::File&);
    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    // advanced mode (ui/Advanced.h): output filters with slopes, six-band EQ, limiter / clipper, analyser taps
    decade::Advanced adv;

    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    enum Cab { cab1x12 = 0, cab2x12, cab4x12, cab4x12V30, cab1x15, cab2x10, cab4x10, cab8x10, cabIR };
    enum Jack { jackNormal = 0, jackBrilliant, jackBridged };

private:
    static constexpr int kChunk = 32;
    decade::CityPreamp preamps[2];
    decade::CityPowerAmp powers[2];
    decade::Rat rats[2];
    juce::dsp::Oversampling<float> oversampler { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 }, dryDelay { 8192 };
    decade::NoiseGate gate;
    decade::GuitarCab12 gcab;
    decade::BassCabVoicing bcab;
    decade::Room room;
    decade::OnePole dcBlock;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, dryBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;
    int roomTail = 0;
    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    juce::SmoothedValue<float> sRatMix, sRatDist, sRatFilt, sRatVol, sNorm, sBrill, sBass, sMid, sTreb, sPres, sInGain, sOutGain, sCabGain, sRoomMix, sRoomGain, sWet;
    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };
    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pJack, *pAtten, *pNorm, *pBrill, *pBass, *pMid, *pTreb, *pPres, *pBypass, *pSag,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut, *pRatOn, *pRatDist, *pRatFilt, *pRatVol, *pRatMode;
    int currentProgram = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CityProcessor)
};
