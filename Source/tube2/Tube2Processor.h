#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/Tube2Preamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/PignosePreamp.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// TUB3 II: a three-channel desktop valve preamp.
// in -> INPUT -> gate -> 2x (CLEAN / CRUNCH / LEAD op-amp channel -> 12AX7 x2 on 280 V -> TMB tone stack
//    -> LEAD voicing -> channel volume -> MASTER)
//    -> OUT: POWER AMP (dry line out) or MIXER (SIM: the built-in speaker emulation, 8/10/12 voicings, IR)
//    -> ROOM -> LOW/HIGH CUT -> OUTPUT -> ADVANCED (EQ, limiter / clipper)
class Tube2Processor : public zurra::PluginBase
{
public:
    Tube2Processor();
    ~Tube2Processor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TUB3 II"; }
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

    decade::Advanced adv;   // ADVANCED drawer: cut slopes, six-band EQ, limiter / clipper, analyser (ui/Advanced.h)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    // "cabmodel" (same speakers as DIC4DE: SIM is the TUB3 II's own speaker emulation); the old "cabtype" is mapped on load
    enum Cab { cabSim = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamps (int q, int chunkLen);

    // [quality][channel]
    decade::Tube2Preamp pre[2][3] {
        { decade::Tube2Preamp (0), decade::Tube2Preamp (1), decade::Tube2Preamp (2) },
        { decade::Tube2Preamp (0), decade::Tube2Preamp (1), decade::Tube2Preamp (2) } };
    int activeCh = 1, fadeFrom = -1;
    float fadePos = 1.0f, fadeStep = 0.01f;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::Tube2SpeakerSim sim;
    decade::CabVoicing cab;
    decade::MiniSpeaker mini;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;   // LID (from P1GNO1SE): a lid in front of every speaker and the IR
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

    enum K { kVol1, kGain2, kVol2, kGain3, kVoice3, kVol3, kBass, kMid, kTreble, kMaster, kNumKnobs };
    juce::SmoothedValue<float> sKnob[kNumKnobs];
    juce::SmoothedValue<float> sInGain, sOutGain, sCabGain, sRoomMix, sRoomGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float>* pKnob[kNumKnobs] {};
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pChannel,
                       *pCabOn, *pCabType, *pLid, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tube2Processor)
};
