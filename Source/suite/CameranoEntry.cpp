#include "AmpDef.h"
#include "../dsp/CameranoAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../camerano/CameranoFace.h"
#include "../camerano/CameranoParams.h"

namespace
{
class CameranoVoice : public AmpVoice
{
public:
    CameranoVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "vol2", "treble", "bass", "reverb", "speed", "depth" }) pKnob[i++] = P (id); }
        pChannel = P ("channel"); pSync = P ("tremsync");
        { int i = 0; for (auto* id : { "low1", "low2", "organ", "tabbass", "tabmedium", "tabtreble", "trem1", "trem2", "trempedal", "revpedal" }) pSwitch[i++] = P (id); }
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
        divQ = cameranokit::divQuarters (cameranokit::divIndex (pKnob[5]->load()));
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
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * cameranokit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());        // for the lamps
    }
private:
    static constexpr int kKnobs = 7, kSwitches = 10;
    template <typename F> void setKnobs (F&& v)
    {
        c.vol1 = v (0); c.vol2 = v (1); c.treble = v (2); c.bass = v (3); c.reverb = v (4); c.speed = v (5); c.depth = v (6);
    }
    void switches()
    {
        const int ch = juce::roundToInt (pChannel->load());
        c.in1 = ch != 1; c.in2 = ch != 0;
        bool* s[] { &c.low1, &c.low2, &c.organ, &c.tabBass, &c.tabMedium, &c.tabTreble, &c.trem1, &c.trem2, &c.tremPedal, &c.reverbPedal };
        for (int i = 0; i < kSwitches; ++i) *s[i] = pSwitch[i]->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::CameranoAmp amp[2];        // [quality]
    decade::CameranoAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pSwitch[kSwitches], *pChannel, *pSync;
};
}

AmpDef cameranoAmp()
{
    return { "ca_", "C4MER4N0", "60 W Italian all-transistor 2x12\" combo of 1967, germanium, reverb, tremolo and organ tabs", "Farfisa TR-60", tagClean | tagCrunch, decade::SpeakerBank::open2x12,
             { -2, 3.5f, -8.5f, -15, -0.5f, 2.5f, 0.5f, -8.5f, 4, -10.5f },
             &cameranokit::presets, &cameranokit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<CameranoVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<CameranoFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "channel", "INPUT", juce::StringArray { "I", "II", "I + II" }, 200); } };
}
