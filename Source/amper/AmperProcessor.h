#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/AmperAmp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// 4MPER: a 70s transistor office intercom amp + speaker inside an 80s Amper push-button telephone.
// in -> INPUT -> gate -> 2x (guitar through VOLUME, or MICRO: the earpiece as a mic -> tremolo -> intercom amp: step-up transformer, BC548 + TIP115 class A; DES = tired supply)
//    -> RLL (hands-free speaker) or TF (handset earpiece); CAB off = LINE (straight from the amp); or an IR
//    -> ROOM -> ADVANCED (cuts with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
// CON switches the amp in (off = clean bypass), SILENC switches the tremolo, the keypad recalls presets.
class AmperProcessor : public zurra::PluginBase
{
public:
    AmperProcessor();
    ~AmperProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool muted() const override { return tunerFeed.muting.load(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "4MPER"; }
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
    enum Cab { cabOriginal = 0, cabIR };

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    tuner::Feed tunerFeed;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 9.4f }, lfo { 0.5f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    decade::AmperIntercom amp[2];
    decade::AmperTremolo trem[2];
    int lastQ = -1;
    decade::AmperSpeaker speaker;
    decade::AmperEarpiece earpiece;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap, dryBuf;
    juce::File irFile;
    bool irLoaded = false;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 }, dryDelay { 64 };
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

    juce::SmoothedValue<float> sVolume, sGain, sRate, sDepth, sBatt, sInGain, sOutGain, sRoomMix, sRoomGain, sEar, sCabGain, sPower, sMic, sMicLevel;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pVolume, *pGain, *pRate, *pDepth, *pTrem, *pPower, *pDes, *pWear,
                       *pOutSel, *pMic, *pMicLevel, *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;
    double battery() { return pDes->load() > 0.5f ? 1.0 - 0.1 * (double) pWear->load() : 1.0; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmperProcessor)
};
