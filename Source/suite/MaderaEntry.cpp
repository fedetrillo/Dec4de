#include "AmpDef.h"
#include "../dsp/MaderaAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../madera/MaderaFace.h"
#include "../madera/MaderaParams.h"

namespace
{
class MaderaVoice : public AmpVoice
{
public:
    MaderaVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "bass1", "mid1", "treble1", "presence", "vol2", "treble2", "bass2", "send", "reverb", "speed", "intensity" }) pKnob[i++] = P (id); }
        { int i = 0; for (auto* id : { "low1", "low2", "bright1", "bright2", "standby" }) pSwitch[i++] = P (id); }
        pInput = P ("input"); pFlip = P ("flip"); pSync = P ("tremsync");
        supply = 630.0f;
    }
    void prepare (const Spec& s) override
    {
        sr = s.sampleRate;
        for (auto& k : sKnob) k.reset (sr, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport& tr) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (travel (k));
        switches();
        t = tr;
        sync = pSync->load() > 0.5f;
        divQ = maderakit::divQuarters (maderakit::divIndex (pKnob[10]->load()));
    }
    void beginChunk (int q, int offset, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        c.syncHz = sync ? t.bpm / 60.0 / divQ : 0.0;
        amp[q].setParams (c);
        if (sync && t.ppq > -1.0e8)
            amp[q].steerTremolo ((t.ppq + offset / sr * t.bpm / 60.0) / divQ, juce::jmin (1.0, n / (0.03 * sr)));
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * maderakit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
    }
private:
    static constexpr int kKnobs = 12;
    float travel (int k) const { return pKnob[k]->load() / (k == 0 || k == 5 ? maderakit::kVolumeMax : 10.0f); }
    template <typename F> void setKnobs (F&& v)
    {
        auto &a = c.ch[0], &b = c.ch[1];
        a.volume = v (0); a.bass = v (1); c.middle = v (2); a.treble = v (3); c.presence = v (4);
        b.volume = v (5); b.treble = v (6); b.bass = v (7); c.send = v (8); c.reverb = v (9); c.speed = v (10); c.intensity = v (11);
    }
    void switches()
    {
        const int in = juce::roundToInt (pInput->load());
        c.ch[0].on = in != maderakit::two; c.ch[1].on = in != maderakit::one;
        bool* s[] { &c.ch[0].low, &c.ch[1].low, &c.ch[0].bright, &c.ch[1].bright, &c.standby };
        for (int i = 0; i < 5; ++i) *s[i] = pSwitch[i]->load() > 0.5f;
        c.flip = in == maderakit::both && pFlip->load() > 0.5f;
    }
    void snap()
    {
        switches();
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (travel (k));
        setKnobs ([this] (int k) { return (double) travel (k); });
    }
    decade::MaderaAmp amp[2];        // [quality]
    decade::MaderaAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pSwitch[5], *pInput, *pFlip, *pSync;
};

class MaderaCards : public AmpCards
{
public:
    MaderaCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : apvts (s), inputId (pre + "input"), input (s, pre + "input", { "I", "II", "I + II" }), phase (s, pre + "flip", { "AS WIRED", "IN PHASE" })
    {
        addAndMakeVisible (input); addAndMakeVisible (phase); tick();
    }
    int width() const override { return 200; }
    void tick() override { phase.setAlpha (juce::roundToInt (apvts.getRawParameterValue (inputId)->load()) == maderakit::both ? 1.0f : 0.4f); }      // it only matters with both
    void paint (juce::Graphics& g) override { paintCard (g, getLocalBounds(), "INPUT", true, false); }
    void resized() override
    {
        input.setBounds (getLocalBounds().reduced (12, 0).withY (42).withHeight (28));
        phase.setBounds (getLocalBounds().reduced (12, 0).withY (80).withHeight (28));
    }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String inputId;
    Segmented input, phase;
};
}

AmpDef maderaAmp()
{
    return { "md_", "M4DER4 1000", "100 W Spanish head of the sixties in blond wood: two EL34, two channels, spring reverb and a neon tremolo", "Music-Son Suprem 1000", tagClean | tagCrunch, decade::SpeakerBank::closed4x12,
             { -5.5f, -9.5f, -5.5f, -11.5f, -15, -12.5f, -14.5f, -11.5f, -14.5f, -9 },
             &maderakit::presets, &maderakit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<MaderaVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<MaderaFace> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<MaderaCards> (s, p); } };
}
