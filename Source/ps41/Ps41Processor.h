#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/Ps41Preamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"

// PS4-1: two-rack-unit all-op-amp programmable preamp with its own speaker emulation.
// in -> INPUT -> gate -> 2x (buffer -> PRE-AMP -> BUZZ -> PUNCH -> CRUNCH -> DRIVE -> speaker filters
//    -> LOW / HIGH -> LEVEL -> bridged-T + U4b, MIX 50/50 with the dry, BYPASS)
//    -> ROOM -> LOW/HIGH CUT -> OUTPUT -> ADVANCED (EQ, limiter / clipper)
class Ps41Processor : public juce::AudioProcessor
{
public:
    Ps41Processor();
    ~Ps41Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PS4-1"; }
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

    decade::Advanced adv;   // ADVANCED drawer: cut slopes, six-band EQ, limiter / clipper, analyser (ui/Advanced.h)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    static constexpr int kNumKnobs = 8;
    static constexpr const char* kKnobIds[kNumKnobs] { "preamp", "buzz", "punch", "crunch", "drive", "low", "high", "level" };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamp (int q, int chunkLen);

    decade::Ps41Preamp pre[2];   // [quality]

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
    juce::HeapBlock<float> inTap;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sKnob[kNumKnobs], sInGain, sOutGain, sRoomMix, sRoomGain, sBypass, sMixDry;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float>* pKnob[kNumKnobs] {};
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pMix, *pBypass,
                       *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ps41Processor)
};
