#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "VrEngine.h"
#include "../ui/Advanced.h"
#include "../shared/PluginBase.h"

// V1NT4GE R00M: an electro-acoustic room. The track goes out through a speaker into a room, two
// microphones pick it up, the Grundig TK46 microphone preamp (EF86 -> record level -> ECC81) and a
// FET compressor in the 1176 manner shape the return, which is mixed back with the dry signal.
//
//   in -> INPUT -> mono feed -> [FET COMP if POSITION = SALA] -> SPEAKER -> ROOM + MICS (stereo)
//      -> level normalisation -> TK46 PREAMP and FET COMP (order selectable; preamp oversampled)
//      -> WIDTH -> WET / DRY (dry delayed to match) -> OUTPUT -> ADVANCED (cuts, EQ, limiter)
class VrProcessor : public zurra::PluginBase
{
public:
    VrProcessor();
    ~VrProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    VrEngine engine;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    decade::Advanced adv;

private:
    int currentProgram = 0;
    juce::AudioBuffer<float> work;
    juce::SmoothedValue<float> sInGain, sOutGain;
    std::atomic<float> *pIn, *pOut, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrProcessor)
};
