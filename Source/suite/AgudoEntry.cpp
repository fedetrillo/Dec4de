#include "AmpDef.h"
#include "../dsp/AgudoAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../agudo/AgudoFace.h"
#include "../agudo/AgudoParams.h"

namespace
{
class AgudoVoice : public AmpVoice
{
public:
    AgudoVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        { int i = 0; for (auto* id : { "vol1", "treble1", "bass1", "vol2", "treble2", "bass2" }) pKnob[i++] = s.getRawParameterValue (pre + id); }
        pInput = s.getRawParameterValue (pre + "input");
        supply = 458.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        jacks();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * agudokit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
    }
private:
    static constexpr int kKnobs = 6;
    template <typename F> void setKnobs (F&& v) { for (int i = 0; i < 2; ++i) { auto& h = c.ch[i]; h.volume = v (3 * i); h.treble = v (3 * i + 1); h.bass = v (3 * i + 2); } }
    void jacks()
    {
        const int in = juce::roundToInt (pInput->load());
        c.ch[0].on = in != agudokit::normal; c.ch[1].on = in != agudokit::bass;
    }
    void snap()
    {
        jacks();
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
    }
    decade::AgudoAmp amp[2];        // [quality]
    decade::AgudoAmp::Params c;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInput;
};

AmpDef make (int speaker, std::vector<float> levels, const std::vector<decade::FactoryPreset>& (*presets)())
{
    return { "ag_", "TR3B\xc3\x98L 50", "50 W British head of 1965 with two EL34: a full bass channel, a bright normal one, and a lead to play both", "Selmer Treble N' Bass 50", tagClean | tagCrunch, speaker,
             std::move (levels), presets, &agudokit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<AgudoVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<AgudoFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "input", "CHANNEL", juce::StringArray { "BASS", "NORMAL", "BOTH" }, 230); } };
}
}

// the same amp in both suites, each with its own presets and speaker
AmpDef agudoAmp()     { return make (decade::SpeakerBank::closed4x12, { -7.5f, -12, -11.5f, -12.5f, -14, -14, -13.5f, -15.5f, -14.5f, -10.5f }, &agudokit::guitarPresets); }
AmpDef agudoBassAmp() { return make (decade::SpeakerBank::bass1x15, { -2, 0.5f, -6.5f, -10, -8, -11.5f, -7.5f, -11.5f, -11.5f, -7 }, &agudokit::bassPresets); }
