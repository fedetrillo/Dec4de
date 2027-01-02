#include "AmpDef.h"
#include "../dsp/BassKingAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../bassking/BassKingFace.h"
#include "../bassking/BassKingParams.h"

namespace
{
class BassKingVoice : public AmpVoice
{
public:
    BassKingVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        int i = 0;
        for (auto* id : { "vol1", "bass1", "treb1", "echo1", "vol2", "bass2", "treb2", "echo2", "master", "mtreble", "mbass", "echorep", "echowear" }) pKnob[i++] = P (id);
        pInputs = P ("inputs"); pLimiter = P ("limiter"); pStandby = P ("standby"); pTime = P ("echotime");
        supply = 410.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { fall[q] = std::exp (-1.0 / (0.12 * s.circuitRate[q])); amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); peak = 0.0; }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        knobs();
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double v = amp[q].process (in[i] * basskingkit::kVoltsPerFS);
            peak = juce::jmax (std::abs (v), peak * fall[q]);
            out[i] = (float) (v * basskingkit::kSpeakerToFS);
        }
        supply.store ((float) amp[q].supply());
        drive.store ((float) (peak / basskingkit::kFullSwing));
    }
private:
    static constexpr int kKnobs = 13;
    void knobs()
    {
        auto v = [this] (int k) { return (double) sKnob[k].getCurrentValue(); };
        for (int i = 0; i < 2; ++i) { auto& h = c.ch[i]; h.volume = v (4 * i); h.bass = v (4 * i + 1); h.treble = v (4 * i + 2); h.echo = v (4 * i + 3); }
        c.master = v (8); c.mtreble = v (9); c.mbass = v (10); c.echoRepeats = v (11); c.echoWear = v (12);
    }
    void switches()
    {
        const int in = juce::roundToInt (pInputs->load());
        c.ch[0].on = in != basskingkit::inputII; c.ch[1].on = in != basskingkit::inputI;
        c.limiter = pLimiter->load() > 0.5f; c.standby = pStandby->load() > 0.5f; c.echoMs = pTime->load();
    }
    void snap()
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        knobs(); switches();
    }
    decade::BassKingAmp amp[2];           // [quality]
    decade::BassKingAmp::Params c;
    double peak = 0.0, fall[2] { 0.999, 0.999 };
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pInputs, *pLimiter, *pStandby, *pTime;
};

class BassKingCards : public AmpCards
{
public:
    BassKingCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : diodes (s, pre + "limiter", { "CUT", "IN" }), time (s, pre + "echotime", "TIME ms"), repeats (s, pre + "echorep", "REPEATS"), wear (s, pre + "echowear", "WEAR")
    {
        time.slider.setTooltip ("Time of the tape echo, 60 to 900 ms (the Echocord Mini reaches 360). Moving it bends the pitch, like sliding its head along the tape");
        repeats.slider.setTooltip ("Repeats: how much of the echo is recorded again");
        wear.slider.setTooltip ("Wear: age of the tape and of the transport. Duller repeats, more wow");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &diodes, &time, &repeats, &wear }) addAndMakeVisible (c);
    }
    int width() const override { return kLim + 10 + kEcho; }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, cLim, "DIODES", true, false); paintCard (g, cEcho, "ECHO-HALL", true, false);
        g.setColour (ui::textFaint); g.setFont (ui::Fonts::get().interMed (10.5f));
        g.drawFittedText ("Limiter ahead\nof the EL34s", cLim.reduced (10, 0).withTop (92).withHeight (32), juce::Justification::centred, 2, 1.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        cLim = r.removeFromLeft (kLim); r.removeFromLeft (10); cEcho = r;
        diodes.setBounds (cLim.reduced (12, 0).withY (54).withHeight (28));
        layoutRow (layoutCardHeader (cEcho, nullptr, 0, nullptr, 0), { &time, &repeats, &wear }, 76, 100);
    }
private:
    static constexpr int kLim = 118, kEcho = 270;
    Segmented diodes;
    MiniKnob time, repeats, wear;
    juce::Rectangle<int> cLim, cEcho;
};
}

AmpDef bassKingAmp()
{
    return { "bk_", "B4SS K1NG", "German 45 W bass head of 1966 with two EL34, two inputs and a tape echo", "Dynacord Bass-King I", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { 6.5f, 0, 12, 0, -11.5f, -12.5f, -5, 5.5f, 0.5f, -8 },
             &basskingkit::presets, &basskingkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<BassKingVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<BassKingFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<BassKingCards> (s, p); } };
}
