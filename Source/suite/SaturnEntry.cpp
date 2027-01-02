#include "AmpDef.h"
#include "../dsp/SaturnAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../saturn/SaturnFace.h"
#include "../saturn/SaturnParams.h"

namespace
{
class SaturnVoice : public AmpVoice
{
public:
    SaturnVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "treble1", "bass1", "reverb1", "depth1", "vol2", "treble2", "bass2", "reverb2", "depth2", "speed" }) pKnob[i++] = P (id); }
        pChannel = P ("channel"); pSync = P ("tremsync");
        { int i = 0; for (auto* id : { "low1", "low2", "trempedal", "revpedal" }) pSwitch[i++] = P (id); }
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
        divQ = saturnkit::divQuarters (saturnkit::divIndex (pKnob[10]->load()));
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
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * saturnkit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());
    }
private:
    static constexpr int kKnobs = 11, kSwitches = 4;
    template <typename F> void setKnobs (F&& v)
    {
        for (int i = 0; i < 2; ++i)
        {
            auto& h = c.ch[i]; const int k = 5 * i;
            h.volume = v (k); h.treble = v (k + 1); h.bass = v (k + 2); h.reverb = v (k + 3); h.depth = v (k + 4);
        }
        c.speed = v (10);
    }
    void switches()
    {
        const int ch = juce::roundToInt (pChannel->load());
        c.ch[0].in = ch != 1; c.ch[1].in = ch != 0;
        bool* s[] { &c.ch[0].low, &c.ch[1].low, &c.tremPedal, &c.reverbPedal };
        for (int i = 0; i < kSwitches; ++i) *s[i] = pSwitch[i]->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::SaturnAmp amp[2];        // [quality]
    decade::SaturnAmp::Params c;
    Transport t;
    bool sync = false;
    double sr = 48000.0, divQ = 1.0;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pSwitch[kSwitches], *pChannel, *pSync;
};
}

AmpDef saturnAmp()
{
    return { "sa_", "S4TURN 60", "60 W British all-germanium 2x12\" combo of the late sixties, two channels, reverb, photocell tremolo", "Selmer Saturn 60", tagClean | tagCrunch, decade::SpeakerBank::open2x12,
             { -2, -3.5f, 0.5f, -8.5f, -10.5f, -13.5f, -2.5f, -3, -2, -15.5f },
             &saturnkit::presets, &saturnkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SaturnVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<SaturnFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "channel", "INPUT", juce::StringArray { "1", "2", "1 + 2" }, 200); } };
}
