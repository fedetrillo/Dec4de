#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// C1TY 120: 70s British 120 W valve head (ECC83 x4, ECC81 long-tail pair, 6 x EL34).
// This first cut defines the panel and its parameters; the valve circuit comes next.
class CityProcessor : public juce::AudioProcessor
{
public:
    CityProcessor();
    ~CityProcessor() override = default;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "C1TY 120"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::String getIrName() const { return {}; }
    void loadImpulseResponse (const juce::File&) {}
    void startAutoInput() {}
    bool isAutoInputRunning() const { return false; }
    bool takeAutoResult (float&) { return false; }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    enum Cab { cab1x12 = 0, cab2x12, cab4x12, cab4x12V30, cab1x15, cab2x10, cab4x10, cab8x10, cabIR };
    enum Jack { jackNormal = 0, jackBrilliant, jackBridged };

private:
    int currentProgram = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CityProcessor)
};
