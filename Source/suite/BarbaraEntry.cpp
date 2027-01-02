#include "AmpDef.h"
#include "../dsp/BarbaraAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../barbara/BarbaraFace.h"
#include "../barbara/BarbaraParams.h"

namespace
{
class BarbaraVoice : public AmpVoice
{
public:
    BarbaraVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        pKnob[0] = s.getRawParameterValue (pre + "volume");
        for (int k = 0; k < 7; ++k) pKnob[k + 1] = s.getRawParameterValue (pre + barbarakit::bands[k].id);
        pKnob[8] = s.getRawParameterValue (pre + "lo"); pKnob[9] = s.getRawParameterValue (pre + "hi");
        supply = 75.0f;
    }
    void prepare (const Spec& s) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].reset (s.sampleRate, k < 8 ? 0.05 : 0.02);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            fall[q] = std::exp (-1.0 / (0.12 * s.circuitRate[q]));
            amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]);
        }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = 0.0; }
    void beginBlock (const Transport&) override { for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (target (k)); }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        knobs(); amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double v = amp[q].process (in[i] * barbarakit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            out[i] = (float) (v * barbarakit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].rails());
        drive.store ((float) (peak / barbarakit::kFullSwing));
    }
private:
    static constexpr int kKnobs = 10;       // the last two are the contours, that close over 20 ms
    float target (int k) const { return pKnob[k]->load() / (k < 8 ? 10.0f : 1.0f); }
    void knobs()
    {
        auto v = [this] (int k) { return (double) sKnob[k].getCurrentValue(); };
        c.volume = v (0); for (int k = 0; k < 7; ++k) c.band[k] = v (k + 1);
        c.lo = v (8); c.hi = v (9);
    }
    void snap() { for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (target (k)); knobs(); }
    decade::BarbaraAmp amp[2];           // [quality]
    decade::BarbaraAmp::Params c;
    double peak = 0.0, fall[2] { 0.999, 0.999 };
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float>* pKnob[kKnobs];
};
}

AmpDef barbaraAmp()
{
    return { "br_", "S4NT4 B4RB4R4", "Californian 400 W solid state of 1985: seven bands, two contours", "Seymour Duncan Bass 400", tagClean, decade::SpeakerBank::bass4x10,
             { 3.5f, 5.5f, 6, 2.5f, -2, -7, -1.5f, -12 },
             &barbarakit::presets, &barbarakit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<BarbaraVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<BarbaraFace> (s, p, v); } };
}
