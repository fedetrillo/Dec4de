#include "AmpDef.h"
#include "../dsp/SinmarcAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../sinmarc/SinmarcFace.h"
#include "../sinmarc/SinmarcParams.h"

namespace
{
class SinmarcVoice : public AmpVoice
{
public:
    SinmarcVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        int i = 0;
        for (auto* id : { "vol1", "treb1", "bass1", "vol2", "treb2", "bass2" }) pKnob[i++] = P (id);
        pInputs = P ("inputs"); pLow[0] = P ("low1"); pLow[1] = P ("low2"); pFlip = P ("flip");
        supply = 545.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { fall[q] = std::exp (-1.0 / (0.12 * s.circuitRate[q])); amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = 0.0; }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        knobs();
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double v = amp[q].process (in[i] * sinmarckit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            out[i] = (float) (v * sinmarckit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].supply());
        drive.store ((float) (peak / sinmarckit::kFullSwing));
    }
private:
    static constexpr int kKnobs = 6;
    void knobs()
    {
        for (int i = 0; i < 2; ++i) { auto& h = c.ch[i]; h.volume = sKnob[3 * i].getCurrentValue(); h.treble = sKnob[3 * i + 1].getCurrentValue(); h.bass = sKnob[3 * i + 2].getCurrentValue(); }
    }
    void switches()
    {
        const int in = juce::roundToInt (pInputs->load());
        c.ch[0].on = in != sinmarckit::guitarraBaja; c.ch[1].on = in != sinmarckit::contrabajo;
        for (int i = 0; i < 2; ++i) c.ch[i].low = pLow[i]->load() > 0.5f;
        c.flip = in == sinmarckit::both && pFlip->load() > 0.5f;
    }
    void snap()
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        knobs(); switches();
    }
    decade::SinmarcAmp amp[2];           // [quality]
    decade::SinmarcAmp::Params c;
    double peak = 0.0, fall[2] { 0.999, 0.999 };
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInputs, *pLow[2], *pFlip;
};

class SinmarcCards : public AmpCards
{
public:
    SinmarcCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre) : phase (s, pre + "flip", { "AS WIRED", "IN PHASE" })
    {
        addAndMakeVisible (phase);
    }
    int width() const override { return 178; }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, getLocalBounds(), "PHASE", true, false);
        g.setColour (ui::textFaint); g.setFont (ui::Fonts::get().interMed (10.5f));
        g.drawFittedText ("With BOTH on, the real amp\ncancels part of the sound", getLocalBounds().reduced (10, 0).withTop (92).withHeight (32), juce::Justification::centred, 2, 1.0f);
    }
    void resized() override { phase.setBounds (getLocalBounds().reduced (12, 0).withY (54).withHeight (28)); }
private:
    Segmented phase;
};
}

AmpDef sinmarcAmp()
{
    return { "sm_", "S1N M4RC4", "Barcelona-made 75 W bass head of the sixties: two EL34, a double bass channel and a magic eye", "Sinmarc B 2160 C", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { -5.5f, -0.5f, -4.5f, -8.5f, -11, -13, -12, -9, -9, -16 },
             &sinmarckit::presets, &sinmarckit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SinmarcVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<SinmarcFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SinmarcCards> (s, p); } };
}
