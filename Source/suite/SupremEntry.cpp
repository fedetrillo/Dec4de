#include "AmpDef.h"
#include "../dsp/SupremAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../suprem/SupremFace.h"
#include "../suprem/SupremParams.h"

namespace
{
class SupremVoice : public AmpVoice         // same handling as SupremProcessor
{
public:
    SupremVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "volume", "bass", "treble", "master", "hall", "tempo", "vibrato" }) pKnob[i++] = P (id); }
        pModel = P ("model"); pVibOn = P ("vibon"); pVibSync = P ("vibsync"); pStandby = P ("standby");
    }
    void prepare (const Spec& s) override
    {
        const double sampleRate = s.sampleRate;
        sr = sampleRate;
        for (auto& k : sKnob) k.reset (sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setModel (model); amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setModel (model); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport& tr) override
    {
        for (int k = 0; k < 7; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        c.vibOn = pVibOn->load() > 0.5f;
        t = tr;
        sync = pVibSync->load() > 0.5f;
        divQ = supremkit::divQuarters (supremkit::divIndex (pKnob[5]->load()));
    }
    void beginChunk (int q, int offset, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        c.syncHz = sync ? t.bpm / 60.0 / divQ : 0.0;
        if (wanted() != model && gain <= 0.0f) { model = wanted(); amp[q].setModel (model); }
        c.standby = model == 0 && pStandby->load() > 0.5f;      // only the SUPER 80 has the switch
        amp[q].setModel (model);
        amp[q].setParams (c);
        if (sync && t.ppq > -1.0e8)
            amp[q].steerVibrato ((t.ppq + offset / sr * t.bpm / 60.0) / divQ, juce::jmin (1.0, n / (0.03 * sr)));
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * supremkit::kSpeakerToFS[model]);
        supply.store ((float) amp[q].supply());
    }
    void after (float* x, int n) override       // 15 ms out, 15 ms in around a model change
    {
        const float step = (wanted() != model ? -1.0f : 1.0f) / (0.015f * (float) sr);
        if (step > 0.0f && gain >= 1.0f) return;
        for (int i = 0; i < n; ++i) { gain = juce::jlimit (0.0f, 1.0f, gain + step); x[i] *= gain; }
    }
private:
    int wanted() const { return pModel->load() > 0.5f ? 1 : 0; }
    template <typename F> void setKnobs (F&& v)
    {
        c.volume = v (0); c.bass = v (1); c.treble = v (2); c.master = v (3); c.hall = v (4); c.tempo = v (5); c.vibrato = v (6);
    }
    void snap()
    {
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < 7; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        c.vibOn = pVibOn->load() > 0.5f;
        model = wanted(); gain = 1.0f;
        c.standby = model == 0 && pStandby->load() > 0.5f;
    }
    decade::SupremAmp amp[2];           // [quality]
    decade::SupremAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    int model = 0;
    float gain = 1.0f;
    juce::SmoothedValue<float> sKnob[7];
    std::atomic<float> *pKnob[7], *pModel, *pVibOn, *pVibSync, *pStandby;
};
}

AmpDef supremAmp()
{
    return { "su_", "SUPR3M", "Two German EL34 heads, SUPER 80 and LUXOR 30, 2x12\"", "Suprem Super 80 and Luxor 30", tagClean | tagCrunch, decade::SpeakerBank::suprem2x12,
             { -1.5f, 9.5f, -13, 2.5f, 8, 2, -6.5f, -12, -1, -14.5f, -0.5f },
             &supremkit::presets, &supremkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SupremVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<SupremFace> (s, p, v); } };
}
