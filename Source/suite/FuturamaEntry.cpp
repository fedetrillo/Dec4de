#include "AmpDef.h"
#include "../dsp/FuturamaAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../futurama/FuturamaFace.h"
#include "../futurama/FuturamaParams.h"

namespace
{
class FuturamaVoice : public AmpVoice
{
public:
    FuturamaVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int i = 0; for (auto* id : { "volume1", "volume2", "tone" }) pKnob[i++] = s.getRawParameterValue (pre + id);
        pInput = s.getRawParameterValue (pre + "input");
        supply = 257.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            fall[q] = std::exp (-1.0 / (0.12 * s.circuitRate[q])); turn[q] = 1.0 / (0.005 * s.circuitRate[q]);
            amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]);
        }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = 0.0; gate = 1.0; }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        wanted = juce::roundToInt (pInput->load());
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        knobs(); amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            if (c.input != wanted)      // the lead comes out and goes in again: 5 ms down, 5 ms up
            {
                gate = juce::jmax (0.0, gate - turn[q]);
                if (gate <= 0.0) { c.input = wanted; amp[q].setParams (c); }
            }
            else if (gate < 1.0) gate = juce::jmin (1.0, gate + turn[q]);
            const double v = amp[q].process (in[i] * gate * futuramakit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            out[i] = (float) (v * futuramakit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].supply());
        drive.store ((float) (peak / futuramakit::kFullSwing));
    }
private:
    static constexpr int kKnobs = 3;
    void knobs()
    {
        auto v = [this] (int k) { return (double) sKnob[k].getCurrentValue(); };
        c.volume1 = v (0); c.volume2 = v (1); c.tone = v (2);
    }
    void snap()
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        knobs(); c.input = wanted = juce::roundToInt (pInput->load());
    }
    decade::FuturamaAmp amp[2];           // [quality]
    decade::FuturamaAmp::Params c;
    double peak = 0.0, fall[2] { 0.999, 0.999 }, turn[2] { 0.002, 0.002 }, gate = 1.0;
    int wanted = 0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInput;
};
}

AmpDef futuramaAmp()
{
    return { "fu_", "B4SS1ST", "British 6 W class A head of 1964: one ECC83, one EL84, no feedback", "Selmer Futurama Bassist Minor", tagClean | tagCrunch, decade::SpeakerBank::in12,
             { -5.5f, 5.5f, -6.5f, -5.5f, -9, -9.5f, -10.5f, -11 },
             &futuramakit::presets, &futuramakit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<FuturamaVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<FuturamaFace> (s, p, v); } };
}
