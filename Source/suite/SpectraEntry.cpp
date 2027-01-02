#include "AmpDef.h"
#include "../dsp/SpectraAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../spectra/SpectraFace.h"
#include "../spectra/SpectraParams.h"

namespace
{
class SpectraVoice : public AmpVoice
{
public:
    SpectraVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "volume", "treble", "bass", "contour" }) pKnob[i++] = P (id); }
        pStandby = P ("standby"); pPolarity = P ("polarity");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        sign.reset (s.sampleRate, 0.01);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * spectrakit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
    }
    void after (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] *= sign.getNextValue(); }
private:
    static constexpr int kKnobs = 4;
    template <typename F> void setKnobs (F&& v)
    {
        c.volume = v (0); c.treble = v (1); c.bass = v (2); c.contour = v (3);
    }
    void switches()
    {
        c.standby = pStandby->load() > 0.5f;
        sign.setTargetValue (pPolarity->load() > 0.5f ? -1.0f : 1.0f);
    }
    void snap()
    {
        switches(); sign.setCurrentAndTargetValue (sign.getTargetValue());
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::SpectraAmp amp[2];        // [quality]
    decade::SpectraAmp::Params c;
    juce::SmoothedValue<float> sKnob[kKnobs], sign { 1.0f };
    std::atomic<float> *pKnob[kKnobs], *pStandby, *pPolarity;
};
}

AmpDef spectraAmp()
{
    return { "s2_", "SP3CTR4", "60 W American head of 1967: two KT88, one volume, bright and loud", "Sunn Spectrum II", tagClean | tagCrunch, decade::SpeakerBank::spectra2x15,
             { -6.5f, -9.5f, -10.5f, -10.5f, -9, -6, -3.5f, -7.5f, -11.5f, -8.5f },
             &spectrakit::presets, &spectrakit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SpectraVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<SpectraFace> (s, p); } };
}
