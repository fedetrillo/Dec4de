#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/SupremAmp.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../ui/TunerKit.h"

// SUPR3M: two German EL34 heads, the SUPER 80 (1965, 55 W) and the LUXOR 30, whole circuits, with a model switch.
// in -> INPUT -> gate -> 2x / 4x ([BOOST] -> circuit of the chosen model, HALL and vibrato inside -> 8 ohm secondary)
//    -> CAB (closed 2x12" / 2" / 5" PIG / 6 / 8 / 10 / 12 / IR, + LID) -> POWER (off = dry input) -> ROOM
//    -> ADVANCED (cuts with slopes, six-band EQ, limiter / clipper, analyser) -> OUTPUT
class SupremProcessor : public juce::AudioProcessor
{
public:
    SupremProcessor();
    ~SupremProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SUPR3M"; }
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
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, supply { 473.0f }, vibLamp { 0.0f };

    // TEMPO with SYNC on: its eleven marks are note lengths, slow to fast
    static constexpr int kDivs = 11;
    static int divIndex (float tempo) { return juce::jlimit (0, kDivs - 1, juce::roundToInt (tempo)); }
    static const char* divName (int i) { static const char* n[kDivs] { "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T" }; return n[i]; }
    static double divQuarters (int i) { static constexpr double q[kDivs] { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0 }; return q[i]; }

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;

    decade::SupremAmp amp[2];          // [quality]
    decade::PignoseBoost boost[2];       // [quality]
    bool boostWasOn = false;
    int lastQ = -1, model = 0;           // the model that is sounding; a change fades out, switches, fades in
    float modelGain = 1.0f;
    double bpm = 120.0;                  // the last tempo the DAW gave
    int qualityPad[2] {};
    decade::SupremSpeaker speaker;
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

    juce::SmoothedValue<float> sBoost, sVolume, sBass, sTreble, sMaster, sHall, sTempo, sVibrato, sInGain, sOutGain, sRoomMix, sRoomGain, sPower, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pModel, *pVolume, *pBass, *pTreble, *pMaster, *pHall, *pTempo, *pVibrato, *pVibOn, *pVibSync, *pStandby, *pPower, *pLid,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SupremProcessor)
};
