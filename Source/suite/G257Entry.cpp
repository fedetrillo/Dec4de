#include "AmpDef.h"
#include "../dsp/G257Amp.h"
#include "../dsp/Tape.h"
#include "../dsp/SpeakerBank.h"
#include "../g257/G257Face.h"
#include "../g257/G257Params.h"
#include "../echomini/EchoWidgets.h"

namespace
{
class G257Voice : public AmpVoice      // same handling as G257Processor: preamp -> (tape) -> EL95, and its tape echo after the speaker
{
public:
    G257Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        pVolume = P ("volume"); pTape = P ("tape"); pTapeRec = P ("taperec"); pTapeWow = P ("tapewow"); pTapeHiss = P ("tapehiss"); pTapeModel = P ("tapemodel");
        pEchoOn = P ("echoon"); pEchoTime = P ("echotime"); pEchoRep = P ("echorep"); pEchoMix = P ("echomix");
        supply = 183.0f;
    }
    void prepare (const Spec& s) override
    {
        sr = s.sampleRate;
        sVolume.reset (sr, 0.05); sEcho.reset (sr, 0.03);
        snap(); resetEffect();
        for (int q = 0; q < 2; ++q) { amp[q].pre.prepare (s.circuitRate[q]); amp[q].tape.prepare (s.circuitRate[q]); amp[q].power.prepare (s.circuitRate[q]); }
        echo.prepare (sr);
    }
    void reset (int q) override { snap(); amp[q].pre.reset(); amp[q].tape.reset(); amp[q].power.reset(); }
    void beginBlock (const Transport&) override
    {
        sVolume.setTargetValue (pVolume->load() / 100.0f);
        sEcho.setTargetValue (echoOn());
        tapeOn = pTape->load() > 0.5f;
        decade::TapeMachine::Params t;
        t.rec = pTapeRec->load() / 10.0; t.wow = pTapeWow->load() / 10.0; t.hiss = pTapeHiss->load() / 10.0; t.magnetic = pTapeModel->load() > 0.5f;
        for (auto& a : amp) a.tape.set (t);
        setEcho();
        eye = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        sVolume.skip (juce::jmax (0, n - 1));
        amp[q].pre.setVolume (sVolume.getNextValue());
        const float step = 32.0f / (float) (0.04 * sr);      // 40 ms between the amp alone and the tape
        tapeFrom = tapeGain;
        tapeGain = tapeOn ? juce::jmin (1.0f, tapeGain + step) : juce::jmax (0.0f, tapeGain - step);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        auto& a = amp[q];
        for (int i = 0; i < n; ++i)
        {
            const float g = tapeFrom + (tapeGain - tapeFrom) * (float) (i + 1) / (float) n;
            double v = a.pre.process (in[i] * g257kit::kVoltsPerFS);
            if (g > 0.0f) v = g * a.tape.process (v / g257kit::kTapeRef) * g257kit::kTapeRef + (1.0f - g) * v;
            eye = juce::jmax (eye, (float) std::abs (v));
            out[i] = (float) (a.power.process (v) * g257kit::kSpeakerToFS);
        }
        drive.store (juce::jlimit (0.0f, 1.0f, eye / 14.0f));      // the eye closes about where the EL95 grid reaches its bias
        supply.store ((float) a.power.supply());
    }
    bool hasEffect() const override { return true; }
    void resetEffect() override { sEcho.setCurrentAndTargetValue (echoOn()); setEcho(); echo.reset(); echoTail = 0; }
    void effect (float* x, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float e = sEcho.getNextValue();
            if (e <= 0.0f && echoTail <= 0) continue;
            const double y = echo.process (x[i]);
            x[i] = (float) (e * y + (1.0f - e) * x[i]);
            if (e > 0.0f) echoTail = (int) (6.0 * sr); else --echoTail;
        }
    }
private:
    float echoOn() const { return pEchoOn->load() > 0.5f ? 1.0f : 0.0f; }
    void setEcho()
    {
        decade::TapeEcho::Params p;
        p.timeMs = pEchoTime->load(); p.repeats = pEchoRep->load() / 10.0; p.mix = pEchoMix->load(); p.wow = 0.3; p.magnetic = pTapeModel->load() > 0.5f;
        echo.set (p);
    }
    void snap()
    {
        sVolume.setCurrentAndTargetValue (pVolume->load() / 100.0f);
        tapeOn = pTape->load() > 0.5f; tapeGain = tapeFrom = tapeOn ? 1.0f : 0.0f;
    }
    struct { decade::G257Preamp pre; decade::TapeMachine tape; decade::g257::PowerStage power; } amp[2];   // [quality]
    decade::TapeEcho echo;
    juce::SmoothedValue<float> sVolume, sEcho;
    double sr = 48000.0;
    float tapeGain = 0.0f, tapeFrom = 0.0f, eye = 0.0f;
    int echoTail = 0;
    bool tapeOn = false;
    std::atomic<float> *pVolume, *pTape, *pTapeRec, *pTapeWow, *pTapeHiss, *pTapeModel, *pEchoOn, *pEchoTime, *pEchoRep, *pEchoMix;
};

class G257Cards : public AmpCards
{
public:
    G257Cards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : tapeAtt (s, pre + "tape", tape), echoAtt (s, pre + "echoon", echo),
          rec (s, pre + "taperec", "REC"), wow (s, pre + "tapewow", "WOW"), hiss (s, pre + "tapehiss", "HISS"), model (s, pre + "tapemodel", { "CLASSIC", "MAGNET" }),
          time (s, pre + "echotime", "TIME"), repeats (s, pre + "echorep", "REPEATS"), mix (s, pre + "echomix", "MIX")
    {
        tape.setButtonText ("TAPE"); echo.setButtonText ("ECHO");
        tape.setTooltip ("Record the guitar onto the G257's tape between the two halves of the amp and play it back: oxide saturation, slow-speed treble loss, head bump, wow and flutter, hiss");
        echo.setTooltip ("Tape echo after the speaker, ahead of the room");
        rec.slider.setTooltip ("Record level into the tape: more = more oxide saturation and squash");
        wow.slider.setTooltip ("Wow and flutter of the transport");
        hiss.slider.setTooltip ("Tape hiss");
        model.setTooltip ("Which tape. CLASSIC: the one this plugin always had. MAGNET: the oxide holds on to its magnetism (hysteresis), so soft notes also take some of the tape's colour");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &tape, &echo, &rec, &wow, &hiss, &model, &time, &repeats, &mix }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return 2 * kCard + 10; }
    void tick() override
    {
        for (auto* c : { &rec, &wow, &hiss }) c->setAlpha (tape.getToggleState() ? 1.0f : 0.45f);
        for (auto* c : { &time, &repeats, &mix }) c->setAlpha (echo.getToggleState() ? 1.0f : 0.45f);
    }
    void paint (juce::Graphics& g) override { paintCard (g, cTape, {}, true, false); paintCard (g, cEcho, {}, true, false); }
    void resized() override
    {
        auto r = getLocalBounds();
        cTape = r.removeFromLeft (kCard); r.removeFromLeft (10); cEcho = r;
        layoutRow (layoutCardHeader (cTape, &tape, 78, &model, 124), { &rec, &wow, &hiss }, 68, 100);
        layoutRow (layoutCardHeader (cEcho, &echo, 90, nullptr, 0), { &time, &repeats, &mix }, 68, 100);
    }
private:
    static constexpr int kCard = 232;
    juce::ToggleButton tape, echo;
    juce::AudioProcessorValueTreeState::ButtonAttachment tapeAtt, echoAtt;
    MiniKnob rec, wow, hiss;
    EmSegmented model;
    MiniKnob time, repeats, mix;
    juce::Rectangle<int> cTape, cEcho;
};

// "cabtype" of the plugin -> "cabmodel" (same order), and its room, a bit bigger than where the suite starts
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        auto list = g257kit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 1.0f }, { "roommix", 0.2f }, { "roomsize", 0.5f } };
            for (auto& x : preset.values) v.push_back ({ juce::String (x.first) == "cabtype" ? "cabmodel" : x.first, x.second });
            preset.values = v;
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    g257kit::addVolume (p, pre, label);
    g257kit::addTapeParameters (p, pre, label);
}
}

AmpDef g257Amp()
{
    return { "g2_", "G2S7", "Italian valve tape recorder as an amp, with its tape and a tape echo", "Geloso G257 tape recorder", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::g257oval,
             { -0.5f, -3.5f, -3.5f, -5.5f, -3.5f, -1.5f, -3.5f, -4, -4.5f, -6 },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<G257Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<FittedFace<G257Face>> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<G257Cards> (s, p); } };
}
