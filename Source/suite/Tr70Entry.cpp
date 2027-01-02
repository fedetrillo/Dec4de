#include "AmpDef.h"
#include "../dsp/Tr70Amp.h"
#include "../dsp/SpeakerBank.h"
#include "../tr70/Tr70Face.h"
#include "../tr70/Tr70Params.h"

namespace
{
class Tr70Voice : public AmpVoice
{
public:
    Tr70Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "vol1", "vol2", "bass1", "bass2", "medium1", "medium2", "treble1", "treble2", "reverb", "speed" }) pKnob[i++] = P (id); }
        pChannel = P ("channel"); pLow = P ("low"); pSend = P ("send"); pSfera = P ("sfera"); pFast = P ("fast");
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
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * tr70kit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());
    }
private:
    static constexpr int kKnobs = 10;
    template <typename F> void setKnobs (F&& v)
    {
        double x[kKnobs]; for (int k = 0; k < kKnobs; ++k) x[k] = v (k);
        for (int i = 0; i < 2; ++i) { c.vol[i] = x[i]; c.bass[i] = x[2 + i]; c.medium[i] = x[4 + i]; c.treble[i] = x[6 + i]; }
        c.reverb = x[8]; c.speed = x[9];
    }
    void switches()
    {
        const int ch = juce::roundToInt (pChannel->load());
        c.in[0] = ch != 1; c.in[1] = ch != 0;
        c.low = pLow->load() > 0.5f; c.send = juce::roundToInt (pSend->load());
        c.sfera = pSfera->load() > 0.5f; c.fast = pFast->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::Tr70Amp amp[2];        // [quality]
    decade::Tr70Amp::Params c;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pChannel, *pLow, *pSend, *pSfera, *pFast;
};
}

AmpDef tr70Amp()
{
    return { "sf_", "C4MER4N0 S3V3N7Y", "70 W Italian solid-state combo of 1979 with an electronic rotating speaker", "Farfisa TR-70 OS", tagClean | tagCrunch, decade::SpeakerBank::open2x12,
             { 3, 3.5f, 4, 1, -2.5f, -2.5f, 0.5f, -4, -14, -10 },
             &tr70kit::presets, &tr70kit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<Tr70Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<Tr70Face> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "channel", "INPUT", juce::StringArray { "1", "2", "1 + 2" }, 200); } };
}
