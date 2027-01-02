#include "AmpDef.h"
#include "../dsp/ThunderAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../thunder/ThunderFace.h"
#include "../thunder/ThunderParams.h"

namespace
{
// Same handling as ThunderProcessor: both circuits (1965 / 1966) settled in prepare, a short fade between them.
class ThunderVoice : public AmpVoice
{
public:
    ThunderVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        pVolume = P ("volume"); pTone = P ("tone"); pJack = P ("jack"); pVersion = P ("version"); pStandby = P ("standby");
    }
    void prepare (const Spec& s) override
    {
        const double sampleRate = s.sampleRate;
        sVolume.reset (sampleRate, 0.05); sTone.reset (sampleRate, 0.05); sSwitch.reset (sampleRate, 0.008);
        snap();
        for (int q = 0; q < 2; ++q)
            for (int y = 0; y < 2; ++y) { c.y66 = y == 1; amp[q][y].setParams (c); amp[q][y].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q][version].reset(); }
    void beginBlock (const Transport&) override
    {
        sVolume.setTargetValue (pVolume->load() / 10.0f); sTone.setTargetValue (pTone->load() / 10.0f);
        c.lo = pJack->load() > 0.5f; c.standby = pStandby->load() > 0.5f;
    }
    void beginChunk (int q, int, int n) override
    {
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        c.volume = next (sVolume); c.tone = next (sTone);
        const int wanted = pVersion->load() > 0.5f ? 1 : 0;
        if (wanted == version) sSwitch.setTargetValue (1.0f);
        else if (sSwitch.getCurrentValue() > 1.0e-4f) sSwitch.setTargetValue (0.0f);
        else { version = wanted; amp[q][version].reset(); sSwitch.setTargetValue (1.0f); }
        c.y66 = version == 1;
        amp[q][version].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        auto& circuit = amp[q][version];
        for (int i = 0; i < n; ++i) out[i] = (float) (circuit.process (in[i]) * thunderkit::kSpeakerToFS);
        supply.store ((float) (circuit.supply() * thunderkit::kLampVolts / circuit.idleSupply()));
    }
    void after (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] *= sSwitch.getNextValue(); }
private:
    void snap()
    {
        c.volume = pVolume->load() / 10.0; c.tone = pTone->load() / 10.0;
        c.lo = pJack->load() > 0.5f; c.standby = pStandby->load() > 0.5f;
        sVolume.setCurrentAndTargetValue (pVolume->load() / 10.0f); sTone.setCurrentAndTargetValue (pTone->load() / 10.0f);
        version = pVersion->load() > 0.5f ? 1 : 0; sSwitch.setCurrentAndTargetValue (1.0f);
    }
    decade::ThunderAmp amp[2][2];       // [quality][0 = 1965, 1 = 1966]
    decade::ThunderAmp::Params c;
    int version = 0;
    juce::SmoothedValue<float> sVolume, sTone, sSwitch;
    std::atomic<float> *pVolume, *pTone, *pJack, *pVersion, *pStandby;
};
}

AmpDef thunderAmp()
{
    return { "td_", "THUND3R", "1965 two-knob 35 W combo, 1x15\"", "Supro Thunderbolt S6420", tagClean | tagCrunch, decade::SpeakerBank::thunder15,
             { 4.5f, 9.5f, -10.5f, -10.5f, -0.5f, 9, 3, -17, 2, -1, 4, -14 },
             &thunderkit::presets, &thunderkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<ThunderVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<ThunderFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "version", "CIRCUIT", juce::StringArray { "1965", "1966" }, 136); } };
}
