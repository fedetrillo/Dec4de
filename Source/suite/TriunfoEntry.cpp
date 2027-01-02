#include "AmpDef.h"
#include "../dsp/TriunfoAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../triunfo/TriunfoFace.h"
#include "../triunfo/TriunfoParams.h"

namespace
{
class TriunfoVoice : public AmpVoice
{
public:
    TriunfoVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "volume", "tone", "reverb", "speed", "depth" }) pKnob[i++] = P (id); }
        pInput = P ("input"); pTrem = P ("trem"); pSync = P ("tremsync");
        supply = 306.0f;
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
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
        t = tr;
        sync = pSync->load() > 0.5f;
        divQ = triunfokit::divQuarters (triunfokit::divIndex (pKnob[3]->load()));
    }
    void beginChunk (int q, int offset, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        c.syncHz = sync ? t.bpm / 60.0 / divQ : 0.0;
        amp[q].setParams (c);
        if (sync && t.ppq > -1.0e8) amp[q].steerTremolo ((t.ppq + offset / sr * t.bpm / 60.0) / divQ);
        else amp[q].freeTremolo();
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * triunfokit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level01());
        lfo.store ((float) amp[q].glow());
    }
private:
    static constexpr int kKnobs = 5;
    template <typename F> void setKnobs (F&& v) { c.volume = v (0); c.tone = v (1); c.reverb = v (2); c.speed = v (3); c.depth = v (4); }
    void switches()
    {
        c.low = pInput->load() > 0.5f; c.tremolo = pTrem->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::TriunfoAmp amp[2];        // [quality]
    decade::TriunfoAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInput, *pTrem, *pSync;
};
}

AmpDef triunfoAmp()
{
    return { "tf_", "TR1UNF0 3D", "10 W British combo of 1962 with three oval speakers: two EL84 without feedback, spring reverb and a bias tremolo", "Selmer Triumph Reverb", tagClean | tagCrunch, decade::SpeakerBank::triunfo3x10,
             { -4, -10, -14.5f, -7, -7, -10.5f, -16.5f, -16, -8, -9 },
             &triunfokit::presets, &triunfokit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<TriunfoVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<TriunfoFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "trem", "TREMOLO PEDAL", juce::StringArray { "OFF", "ON" }, 180); } };
}
