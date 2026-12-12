#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/MastersPreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/BassTools.h"
#include "../ui/TunerKit.h"

// M4ST3RS: the late-80s German half-rack valve preamps (Crunch Master, Cream Machine, Metal Master,
// Bass Master) with a model selector.
// in -> INPUT -> gate -> 2x (NE5532 input stage -> valves -> power valve and transformer, or the
//    valve line out) -> CAB (ORIG = the unit's own speaker simulator, DIRECT, or the P1GNO1SE
//    speakers: 2", 5" pig box, 6-12", IR) + LID -> ROOM -> LOW / HIGH CUT -> OUTPUT -> ADVANCED EQ -> limiter / clipper
class MastersProcessor : public juce::AudioProcessor
{
public:
    MastersProcessor();
    ~MastersProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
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
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // drive: how hard the power valve (or the last triode) is pushed, 0..1, for the valve glow
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    decade::Advanced adv;   // ADVANCED drawer (ui/Advanced.h)

    static const juce::StringArray& modelNames();
    // guitar models: the unit's own speaker simulator or a speaker; Bass Master: bass cabinets
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };
    enum BassCab { bcab1x15 = 0, bcab2x10, bcab4x10, bcab8x10, bcabIR };
    bool isBassModel() const { return (int) pModel->load() == decade::MastersPreamp::bass; }

    void loadImpulseResponse (const juce::File&);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamp (int q);

    decade::MastersPreamp pre[2];   // [quality]
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
    int roomTail = 0;
    decade::PignoseSpeaker pigBox;
    decade::PignoseLid lidFilter;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    decade::BassCabVoicing bassCab;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sInGain, sOutGain, sRoomMix, sRoomGain, sLevel;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pModel, *pGain, *pBass, *pMid, *pTreble, *pMaster, *pBright,
                       *pTrebBoost, *pMidBoost, *pBassBoost, *pPost,
                       *pCabOn, *pCabType, *pBassCabType, *pLid, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MastersProcessor)
};
