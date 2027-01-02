#include "AmpDef.h"
#include "../dsp/Gold100Amp.h"
#include "../dsp/SpeakerBank.h"
#include "../gold100/Gold100Face.h"
#include "../gold100/Gold100Params.h"

namespace
{
class Gold100Voice : public AmpVoice
{
public:
    Gold100Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const juce::String& id) { return s.getRawParameterValue (pre + id); };
        for (int i = 0; i < kInputs; ++i) { const juce::String n (i + 1); pIn[i] = P ("in" + n); pKnob[i] = P ("volume" + n); pKnob[kInputs + i] = P ("tone" + n); }
        { int i = 2 * kInputs; for (auto* id : { "treble", "bass", "volume" }) pKnob[i++] = P (id); }
        supply = 75.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        jacks();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * gold100kit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].overload());
    }
private:
    static constexpr int kInputs = decade::Gold100Amp::kInputs, kKnobs = 2 * kInputs + 3;
    template <typename F> void setKnobs (F&& v)
    {
        for (int i = 0; i < kInputs; ++i) { c.in[i].volume = v (i); c.in[i].tone = v (kInputs + i); }
        c.treble = v (2 * kInputs); c.bass = v (2 * kInputs + 1); c.volume = v (2 * kInputs + 2);
    }
    void jacks() { for (int i = 0; i < kInputs; ++i) c.in[i].on = pIn[i]->load() > 0.5f; }
    void snap()
    {
        jacks();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::Gold100Amp amp[2];        // [quality]
    decade::Gold100Amp::Params c;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pIn[kInputs];
};
}

AmpDef gold100Amp()
{
    return { "gd_", "G0LD 100", "German mixer head of 1966 in gold: four inputs with a valve each, transistor output stage with a transformer", "Klemt Echolette M100", tagClean | tagCrunch, decade::SpeakerBank::open2x12,
             { -3.5f, -6.5f, -3, -11, -6.5f, -6, 2, -6.5f, -14, -12 },
             &gold100kit::presets, &gold100kit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<Gold100Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<Gold100Face> (s, p, v); } };
}
