#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SpectralDenoiser.h"
#include "../shared/PluginBase.h"

class DenoiseProcessor : public zurra::PluginBase
{
public:
    DenoiseProcessor();
    ~DenoiseProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Denoise"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    casa::SpectralDenoiser denoiser;

    // Estado para la interfaz
    std::atomic<bool>  uiHasProfile { false };
    std::atomic<int>   uiNumTones { 0 };
    std::atomic<float> uiLearnedSeconds { 0.0f };
    std::atomic<double> uiSampleRate { 48000.0 };

    void requestClearProfile() { clearRequested.store (true); }

private:
    juce::SpinLock profileLock;
    std::vector<float> savedProfile;     // copia para guardar en la sesión
    std::vector<float> pendingProfile;   // perfil cargado desde la sesión, pendiente de aplicar
    std::atomic<bool> pendingValid { false };
    std::atomic<bool> clearRequested { false };
    bool lastLearning = false, profileToSave = false;
    int  numCh = 2;

    std::atomic<float>* pReduction = nullptr;
    std::atomic<float>* pThreshold = nullptr;
    std::atomic<float>* pSmoothing = nullptr;
    std::atomic<float>* pTones     = nullptr;
    std::atomic<float>* pDelta     = nullptr;
    std::atomic<float>* pLearn     = nullptr;
    std::atomic<float>* pOutput    = nullptr;
    float lastOutGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DenoiseProcessor)
};
