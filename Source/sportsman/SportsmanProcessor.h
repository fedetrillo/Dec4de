#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/SportsmanAmp.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../ui/TunerKit.h"
#include "SportsmanParams.h"
#include "../shared/PluginBase.h"

// SP0RTSM4N: a two-channel 2x 6L6, 2x12" valve amp with tremolo and spring reverb (S6698), whole circuit.
// in -> INPUT -> gate -> 2x / 4x ([BOOST] -> STANDARD, TREMOLO-REVERB or both channels -> circuit -> 4 ohm secondary)
//    -> CAB (original 2x12" / 2" / 5" PIG / 6 / 8 / 10 / 12 / IR, + LID) -> POWER (off = dry input) -> ROOM
//    -> ADVANCED (cuts with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
class SportsmanProcessor : public zurra::PluginBase
{
public:
    SportsmanProcessor();
    ~SportsmanProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool muted() const override { return tunerFeed.muting.load(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SP0RTSM4N"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;   // ADVANCED drawer (ui/Advanced.h)
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    tuner::Feed tunerFeed;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 370.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;

    decade::SportsmanAmp::Params switches() const;      // everything but the knobs
    template <typename F> static void setKnobs (decade::SportsmanAmp::Params& c, F&& v)
    {
        c.stdVolume = v (0); c.stdTone = v (1); c.volume = v (2); c.tone = v (3); c.speed = v (4); c.intensity = v (5); c.reverb = v (6);
    }

    decade::SportsmanAmp amp[2];          // [quality]
    decade::PignoseBoost boost[2];       // [quality]
    bool boostWasOn = false;
    int lastQ = -1, qualityPad[2] {};
    decade::SportsmanSpeaker speaker;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;

    // both qualities are padded to the same latency; the dry signal (POWER off) waits for them
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> wetDelay { 64 }, dryDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
    int roomTail = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler[2];   // [quality]: 2x / 4x below 80 kHz, 1x / 2x above

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sBoost, sKnob[7], sInGain, sOutGain, sRoomMix, sRoomGain, sPower, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pKnob[7], *pChannel, *pStdJack, *pFxJack, *pPhase, *pTremSw, *pRevSw, *pStandby, *pPower, *pLid,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SportsmanProcessor)
};
