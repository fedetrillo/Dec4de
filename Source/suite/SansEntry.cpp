#include "AmpDef.h"
#include "../dsp/SansPreamp.h"
#include "../dsp/SpeakerBank.h"
#include "../sans/SansFace.h"
#include "../sans/SansParams.h"

namespace
{
class SansVoice : public AmpVoice      // same handling as SansProcessor
{
public:
    SansVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int k = 0;
        for (auto* id : { "presence", "drive", "high" }) pKnob[k++] = s.getRawParameterValue (pre + id);
        pLevel = s.getRawParameterValue (sanskit::ownId (pre, "level")); pInput = s.getRawParameterValue (pre + "inputsel");
        for (int i = 0; i < 8; ++i) pDip[i] = s.getRawParameterValue (pre + sanskit::kDipIds[i]);
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        sLevel.reset (s.sampleRate, 0.03); sLead.reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q) { preamp[q].prepare (s.circuitRate[q]); preamp[q].setParams (params()); rest[q] = preamp[q]; }
    }
    void reset (int q) override { snap(); preamp[q] = rest[q]; preamp[q].setParams (params()); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 3; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        sLevel.setTargetValue (level()); sLead.setTargetValue (lead());
        clipPeak = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        preamp[q].setParams (params());
    }
    void before (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] *= sLead.getNextValue(); }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double y = preamp[q].process (in[i] * sanskit::kVoltsPerFS);
            clipPeak = juce::jmax (clipPeak, (float) std::abs (y));
            out[i] = (float) (sanskit::kOutToFS * y);
        }
        drive.store (clipPeak / (float) sanskit::kDriveSwing);
    }
    void after (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] *= sLevel.getNextValue(); }
private:
    decade::SansPreamp::Params params() const
    {
        decade::SansPreamp::Params c;
        c.presence = sKnob[0].getCurrentValue(); c.drive = sKnob[1].getCurrentValue(); c.high = sKnob[2].getCurrentValue();
        c.input = juce::jlimit (0, 2, (int) pInput->load());
        for (int i = 0; i < 8; ++i) c.dip[i] = pDip[i]->load() > 0.5f;
        return c;
    }
    float level() const { return (float) decade::SansPreamp::audioTaper (pLevel->load() / 10.0f); }
    float lead() const { return (int) pInput->load() == 0 ? juce::Decibels::decibelsToGain (sanskit::kLeadBoostDb) : 1.0f; }
    void snap()
    {
        for (int k = 0; k < 3; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        sLevel.setCurrentAndTargetValue (level()); sLead.setCurrentAndTargetValue (lead());
    }
    decade::SansPreamp preamp[2], rest[2];       // [quality]; rest = just switched on
    juce::SmoothedValue<float> sKnob[3], sLevel, sLead;
    std::atomic<float> *pKnob[3], *pDip[8], *pLevel, *pInput;
    float clipPeak = 0.0f;
};

// its LEVEL under the id it has here, and the room the plugin starts with
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        auto list = sanskit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 1.0f }, { "roommix", 0.15f }, { "roomsize", 0.3f } };
            for (auto& x : preset.values) v.push_back ({ juce::String (x.first) == "level" ? "levelknob" : x.first, x.second });
            preset.values = v;
        }
        return list;
    }();
    return p;
}
}

AmpDef sansAmp()
{
    return { "sn_", "S4NS CL4SSIC", "Amp in a pedal, speaker voicing included, with eight voicing switches. Bass too", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::direct,
             { 2, 1.5f, 2.5f, 3, 2, 0, 2 },
             &suitePresets, &sanskit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SansVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<SansFace> (s, p); },
             nullptr, true };
}
