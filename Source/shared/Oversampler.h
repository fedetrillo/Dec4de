// Oversampler.h - 4x at 44.1 / 48 kHz and 2x from 88.2 kHz up, so a hard clipper always folds back at about the same distance.
// Both are kept ready: the rate is only known in prepareToPlay. Same calls as juce::dsp::Oversampling.
#pragma once
#include <juce_dsp/juce_dsp.h>

namespace zurra
{
class Oversampler
{
public:
    explicit Oversampler (size_t channels = 1) : two (channels, 1, kFilter, true, true), four (channels, 2, kFilter, true, true) {}

    void prepare (double sampleRate, size_t maxBlock)
    {
        now = sampleRate < 80000.0 ? &four : &two;
        two.reset(); four.reset();
        now->initProcessing (maxBlock);
    }
    size_t getOversamplingFactor() const { return now->getOversamplingFactor(); }
    float getLatencyInSamples() const { return now->getLatencyInSamples(); }
    juce::dsp::AudioBlock<float> processSamplesUp (const juce::dsp::AudioBlock<const float>& block) { return now->processSamplesUp (block); }
    void processSamplesDown (juce::dsp::AudioBlock<float>& block) { now->processSamplesDown (block); }

private:
    static constexpr auto kFilter = juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR;
    juce::dsp::Oversampling<float> two, four;
    juce::dsp::Oversampling<float>* now = &four;
    JUCE_DECLARE_NON_COPYABLE (Oversampler)
};
}
