#include "AmpDef.h"
#include "../dsp/CommanderAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../commander/CommanderFace.h"
#include "../commander/CommanderParams.h"

namespace
{
class CommanderVoice : public AmpVoice
{
public:
    CommanderVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "treble1", "bass1", "vol2", "treble2", "bass2", "vibrato", "speed", "reverb", "master" }) pKnob[i++] = P (id); }
        pChannel = P ("channel"); pPhase = P ("phase"); pBright1 = P ("bright1"); pBright2 = P ("bright2"); pBeat = P ("beat"); pStandby = P ("standby"); pSync = P ("vibsync");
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
        divQ = commanderkit::divQuarters (commanderkit::divIndex (pKnob[7]->load()));
    }
    void beginChunk (int q, int offset, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        c.syncHz = sync ? t.bpm / 60.0 / divQ : 0.0;
        amp[q].setParams (c);
        if (sync && t.ppq > -1.0e8)
            amp[q].steerVibrato ((t.ppq + offset / sr * t.bpm / 60.0) / divQ, juce::jmin (1.0, n / (0.03 * sr)));
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * commanderkit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());        // the magic band
    }
private:
    static constexpr int kKnobs = 10;
    template <typename F> void setKnobs (F&& v)
    {
        c.vol1 = v (0); c.treble1 = v (1); c.bass1 = v (2); c.vol2 = v (3); c.treble2 = v (4); c.bass2 = v (5);
        c.vibrato = v (6); c.speed = v (7); c.reverb = v (8); c.master = v (9);
    }
    void switches()
    {
        const int ch = juce::roundToInt (pChannel->load());
        c.in1 = ch != 1; c.in2 = ch != 0;
        c.flip = ch == 2 && pPhase->load() > 0.5f;
        c.bright1 = pBright1->load() > 0.5f; c.bright2 = pBright2->load() > 0.5f;
        c.beat = pBeat->load() > 0.5f; c.standby = pStandby->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::CommanderAmp amp[2];        // [quality]
    decade::CommanderAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pChannel, *pPhase, *pBright1, *pBright2, *pBeat, *pStandby, *pSync;
};
}

AmpDef commanderAmp()
{
    return { "cm_", "C0MM4NDER", "120 W German hybrid head of 1970, four EL34, two channels, vibrato", "Dynacord Commander", tagClean | tagCrunch, decade::SpeakerBank::closed4x12,
             { 12, 4, -5.5f, -2, 2.5f, 11.5f, 11.5f, 0.5f, -14, 0.5f },
             &commanderkit::presets, &commanderkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<CommanderVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<CommanderFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "channel", "INPUT", juce::StringArray { "I", "II", "I + II" }, 200); } };
}
