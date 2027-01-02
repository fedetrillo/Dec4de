#include "AmpDef.h"
#include "../dsp/ColiseumAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../coliseum/ColiseumFace.h"
#include "../coliseum/ColiseumParams.h"

namespace
{
class ColiseumVoice : public AmpVoice
{
public:
    ColiseumVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int i = 0; for (auto* id : { "volume", "lobass", "hibass", "mid", "treble" }) pKnob[i++] = s.getRawParameterValue (pre + id);
        i = 0; for (auto* id : { "brite", "midhi", "trebhi", "input", "polarity" }) pSwitch[i++] = s.getRawParameterValue (pre + id);
        supply = 50.0f;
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
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = 0.0; sign = wantSign; }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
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
            const double v = amp[q].process (in[i] * coliseumkit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            if (sign != wantSign) sign = juce::jlimit (-1.0, 1.0, sign + (wantSign > sign ? turn[q] : -turn[q]));      // through zero in 10 ms
            out[i] = (float) (v * sign * coliseumkit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].rails());
        drive.store ((float) (peak / coliseumkit::kFullSwing));
    }
private:
    static constexpr int kKnobs = 5;
    void knobs()
    {
        auto v = [this] (int k) { return (double) sKnob[k].getCurrentValue(); };
        c.volume = v (0); c.lobass = v (1); c.hibass = v (2); c.mid = v (3); c.treble = v (4);
    }
    void switches()
    {
        auto on = [this] (int k) { return pSwitch[k]->load() > 0.5f; };
        c.brite = on (0); c.midHi = on (1); c.trebleHi = on (2); c.input2 = on (3); wantSign = on (4) ? -1.0 : 1.0;
    }
    void snap() { for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f); knobs(); switches(); }
    decade::ColiseumAmp amp[2];           // [quality]
    decade::ColiseumAmp::Params c;
    double peak = 0.0, fall[2] { 0.999, 0.999 }, turn[2] { 0.002, 0.002 }, sign = 1.0, wantSign = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pSwitch[5];
};
}

AmpDef coliseumAmp()
{
    return { "cl_", "C0L1S3UM", "American 300 W solid state, a transistor for each band", "Sunn Coliseum Bass", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { -0.5f, 4.5f, 1, 0.5f, -2.5f, -9, -9.5f, -13 },
             &coliseumkit::presets, &coliseumkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<ColiseumVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<ColiseumFace> (s, p, v); } };
}
