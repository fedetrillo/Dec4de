#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/RiffsHug.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"

// RIFF'S HUG OP-4MP: the '77 op-amp muff as a pedal, nothing else.
// in -> INPUT -> GATE -> circuit (2x, 4x when rendering) -> OUTPUT, footswitch bypass with a short crossfade.
// A tuner listens to the input (before the gate); its big view can mute the output.
class RiffsHugProcessor : public juce::AudioProcessor
{
public:
    RiffsHugProcessor();
    ~RiffsHugProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "RIFF'S HUG"; }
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

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, drive { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    // tuner: the input, decimated by tunerDecim, in a ring the editor reads (a torn read only costs one estimate)
    static constexpr int kTunerLen = 4096;
    float tunerRing[kTunerLen] {};
    std::atomic<int> tunerWrite { 0 };
    double tunerRate() const { return sr / (double) tunerDecim; }
    std::atomic<bool> tunerMuting { false };   // set by the editor while the big tuner is open with MUTE on

private:
    void updateCircuit (int q, int chunkLen);
    static constexpr int kChunk = 32;

    decade::RiffsHug fuzz[2];   // [0] 2x while playing, [1] 4x for offline renders
    juce::dsp::Oversampling<float> os2 { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> os4 { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 256 }, padDelay { 256 };
    int lat2 = 0, lat4 = 0;
    decade::NoiseGate gate;
    decade::OnePole dcBlock;

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono, dry;
    double sr = 48000.0;
    int tunerDecim = 1, tunerPhase = 0;
    float tunerAcc = 0.0f;
    int currentProgram = 0;

    juce::SmoothedValue<float> sVol, sSus, sTone, sInGain, sOutGain, sWet, sMute;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pVol, *pSus, *pTone, *pToneOn, *pOn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RiffsHugProcessor)
};
