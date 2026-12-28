#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/HoneyPreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/PignosePreamp.h"   // PignoseSpeaker: the 5" cab
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// HON3Y: a 9 V battery practice amp.
// in -> INPUT -> gate -> 2x (TL072 OVERDRIVE -> diodes + TONE -> VOLUME -> TL072 -> TDA7052 on the battery)
//    -> CAB (2" mini / 5" pig / 6 / 8 / 10 / 12 / IR) -> ROOM -> LOW/HIGH CUT -> OUTPUT -> limiter
class HoneyProcessor : public zurra::PluginBase
{
public:
    HoneyProcessor();
    ~HoneyProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HON3Y"; }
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

    // advanced mode (ui/Advanced.h): output filters with slopes, six-band EQ, limiter / clipper, analyser taps
    decade::Advanced adv;

    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, batterySag { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    enum Cab { cabMini = 0, cabPig, cab6, cab8, cab10, cab12, cabIR };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    decade::HoneyPreamp preamps[2];
    decade::Tda7052 powers[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::MiniSpeaker mini;
    decade::PignoseSpeaker pig;
    decade::CabVoicing cab;
    decade::Room room;
    decade::OnePole dcBlock;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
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

    juce::SmoothedValue<float> sDrive, sTone, sVol, sBatt, sInGain, sOutGain, sCabGain, sRoomMix, sRoomGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pDrive, *pTone, *pVol, *pBatt,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoneyProcessor)
};
