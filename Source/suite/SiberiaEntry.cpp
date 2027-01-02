#include "AmpDef.h"
#include "../dsp/SiberiaAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../siberia/SiberiaFace.h"
#include "../siberia/SiberiaParams.h"

namespace
{
class SiberiaVoice : public AmpVoice
{
public:
    SiberiaVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int i = 0; for (auto* id : { "volume", "bass", "lomid", "himid", "treble" }) pKnob[i++] = s.getRawParameterValue (pre + id);
        pBright = s.getRawParameterValue (pre + "bright"); pStandby = s.getRawParameterValue (pre + "standby");
        supply = 215.0f; lfo = 0.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { fall[q] = std::exp (-1.0 / (0.12 * s.circuitRate[q])); amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = tap = 0.0; }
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
            const double v = amp[q].process (in[i] * siberiakit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            tap = juce::jmax (amp[q].guardVolts(), tap * fall[q]);
            out[i] = (float) (v * siberiakit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].supply());
        drive.store ((float) (peak / siberiakit::kFullSwing));
        lfo.store ((float) juce::jlimit (0.0, 1.0, (tap - 1.5) / 0.3));       // this front shows its two LEDs with it: they start at about 1.6 V
    }
private:
    static constexpr int kKnobs = 5;
    void knobs()
    {
        auto v = [this] (int k) { return (double) sKnob[k].getCurrentValue(); };
        c.volume = v (0); c.bass = v (1); c.lomid = v (2); c.himid = v (3); c.treble = v (4);
    }
    void switches() { c.bright = pBright->load() > 0.5f; c.standby = pStandby->load() > 0.5f; }
    void snap() { for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f); knobs(); switches(); }
    decade::SiberiaAmp amp[2];           // [quality]
    decade::SiberiaAmp::Params c;
    double peak = 0.0, tap = 0.0, fall[2] { 0.999, 0.999 };
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pBright, *pStandby;
};
}

AmpDef siberiaAmp()
{
    return { "sb_", "S1B3R14", "Russian 200 W hybrid: one double triode, four bands, eight transistors on 50 V rails", "M. Semenov's hybrid bass amp", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { 4, 3, 5, 1.5f, -2.5f, 5, -3, -8 },
             &siberiakit::presets, &siberiakit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SiberiaVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<SiberiaFace> (s, p, v); } };
}
