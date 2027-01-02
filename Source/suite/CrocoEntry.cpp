#include "AmpDef.h"
#include "../dsp/CrocoAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../croco/CrocoFace.h"
#include "../croco/CrocoParams.h"

namespace
{
class CrocoVoice : public AmpVoice
{
public:
    CrocoVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "vol2", "tone", "speed", "depth" }) pKnob[i++] = P (id); }
        pInput = P ("input"); pTrem = P ("trem"); pSync = P ("tremsync");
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
        divQ = crocokit::divQuarters (crocokit::divIndex (pKnob[3]->load()));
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
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * crocokit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());
        lfo.store ((float) amp[q].glow());
    }
private:
    static constexpr int kKnobs = 5;
    template <typename F> void setKnobs (F&& v) { c.vol1 = v (0); c.vol2 = v (1); c.tone = v (2); c.speed = v (3); c.depth = v (4); }
    void switches()
    {
        const int in = juce::roundToInt (pInput->load());
        c.in1 = in != 1; c.in2 = in != 0; c.tremolo = pTrem->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::CrocoAmp amp[2];        // [quality]
    decade::CrocoAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInput, *pTrem, *pSync;
};
}

AmpDef crocoAmp()
{
    return { "cr_", "CR0C0 5", "5 W British transistor practice combo in crocodile vinyl: four transistors, class A, a tremolo that bites", "Selmer Mercury 5 Tremolo", tagClean | tagCrunch, decade::SpeakerBank::in10,
             { 7, 4.5f, -0.5f, -6, 1.5f, 2.5f, -5.5f, -12.5f, 4, 4.5f },
             &crocokit::presets, &crocokit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<CrocoVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<CrocoFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "input", "INPUT", juce::StringArray { "I", "II", "I + II" }, 200); } };
}
