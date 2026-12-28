#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/BigMuff.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// P1GNO1SE: a 70s battery practice amp, whole circuit (preamp, driver transformer, class B push-pull,
// output transformer, global feedback), in its two versions: GE (germanium PNP) and SI (silicon NPN).
// in -> INPUT -> gate -> 2x ([FUZZ: the DIC4DE muff] -> [BOOST] -> circuit[GE | SI], cross-faded on a switch)
//    -> SPEAKER tap (CAB on) or PREAMP OUT (CAB off) -> CAB (original 5" box + LID / 2" mini / 6 / 8 / 10 / 12 / IR)
//    -> ROOM -> ADVANCED (LOW/HIGH CUT with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
class PignoseProcessor : public zurra::PluginBase
{
public:
    PignoseProcessor();
    ~PignoseProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "P1GNO1SE"; }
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
    enum Cab { cabOriginal = 0, cabMini, cab6, cab8, cab10, cab12, cabIR };

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;   // ADVANCED drawer (ui/Advanced.h)
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 9.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updateAmps (int q, int chunkLen);

    decade::PignoseAmp amp[2][2];   // [quality][version]
    decade::PignoseSpeaker speaker;
    decade::PignoseLid lidFilter;
    decade::PignoseBoost boost[2];   // [quality]
    bool boostWasOn = false;
    decade::BigMuff fuzz[2];         // [quality]
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;
    float verGain[2] { 1.0f, 0.0f };
    int activeVer = 0;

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

    juce::SmoothedValue<float> sBoost, sVolume, sBattery, sInGain, sOutGain, sRoomMix, sRoomGain, sSpeaker, sCabGain, sFzGain, sFzBlend, sFzLevel;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pVolume, *pBattery, *pVersion, *pLid,
                       *pCabOn, *pCabType, *pFzOn, *pFzDrive, *pFzTone, *pFzGate, *pFzBlend, *pFzVol,
                       *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PignoseProcessor)
};
