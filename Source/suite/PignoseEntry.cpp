#include "AmpDef.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/BigMuff.h"
#include "../dsp/SpeakerBank.h"
#include "../pignose/PignoseFace.h"
#include "../pignose/PignoseParams.h"

namespace
{
using namespace pignosekit;

// The P1GNO1SE: both circuits (germanium and silicon) and its fuzz, ahead of BOOST; same handling as PignoseProcessor.
class PignoseVoice : public AmpVoice
{
public:
    PignoseVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        pVolume = P ("volume"); pBattery = P ("battery"); pVersion = P ("version");
        pFzOn = P ("fuzzon"); pFzDrive = P ("fuzzdrive"); pFzTone = P ("fuzztone"); pFzGate = P ("fuzzgate"); pFzBlend = P ("fuzzblend"); pFzVol = P ("fuzzvol");
        pCabOn = s.getRawParameterValue ("cabon");      // the shared one: CAB off = PREAMP OUT
        supply = 9.0f;
    }
    void prepare (const Spec& s) override
    {
        sVolume.reset (s.sampleRate, 0.05); sBattery.reset (s.sampleRate, 0.3);
        for (auto* k : { &sFzGain, &sFzBlend, &sFzLevel, &sSpeaker }) k->reset (s.sampleRate, 0.03);
        fadePerSample = 1.0f / (float) (0.04 * s.sampleRate);      // 40 ms version cross-fade
        snap();
        for (int q = 0; q < 2; ++q)
        {
            fuzz[q].setParams (fuzzParams()); fuzz[q].prepare (s.circuitRate[q]);
            for (int v = 0; v < 2; ++v) { amp[q][v].setParams (c); amp[q][v].prepare (s.circuitRate[q], (decade::PignoseAmp::Version) v); rest[q][v] = amp[q][v]; }
        }
    }
    void reset (int q) override
    {
        snap();
        fuzz[q].setParams (fuzzParams()); fuzz[q].reset();
        for (int v = 0; v < 2; ++v) { amp[q][v] = rest[q][v]; amp[q][v].setParams (c); }     // settling again would take longer than a block
    }
    void beginBlock (const Transport&) override
    {
        sVolume.setTargetValue (pVolume->load() / 10.0f);
        sBattery.setTargetValue (pBattery->load() / 10.0f);
        sFzGain.setTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f);
        sFzBlend.setTargetValue (pFzBlend->load());
        sFzLevel.setTargetValue (fuzzLevel());
        sSpeaker.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
        active = pVersion->load() > 0.5f ? 1 : 0;
        peak = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        c.volume = next (sVolume); c.battery = next (sBattery);
        for (int v = 0; v < 2; ++v)
        {
            if (gain[v] > 0.0f || v == active) amp[q][v].setParams (c);
            from[v] = gain[v];
            gain[v] = v == active ? juce::jmin (1.0f, gain[v] + fadePerSample * (float) n) : juce::jmax (0.0f, gain[v] - fadePerSample * (float) n);
        }
        const double on = next (sFzGain);
        fzWet = on * next (sFzBlend); fzLevel = next (sFzLevel);
        fuzzRun = on > 0.0 || sFzGain.isSmoothing();
        if (fuzzRun) fuzz[q].setParams (fuzzParams());
    }
    void pedals (int q, double* v, int n) override
    {
        if (fuzzRun) for (int i = 0; i < n; ++i) v[i] = (1.0 - fzWet) * v[i] + fzWet * fzLevel * fuzz[q].process (v[i]);   // BLEND clean / fuzz
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) / (float) n;
            double y = 0.0;
            for (int v = 0; v < 2; ++v)
                if (from[v] > 0.0f || gain[v] > 0.0f) y += (from[v] + (gain[v] - from[v]) * t) * amp[q][v].process (in[i]);
            out[i] = (float) y;
            peak = juce::jmax (peak, std::abs (out[i]));
        }
        drive.store (peak / 8.0f);     // secondary swing against roughly where the output stage runs out
        supply.store ((float) std::abs (amp[q][active].nodeVoltage ("vcc")));
    }
    void after (float* x, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float s = sSpeaker.getNextValue();
            x[i] = (float) (x[i] * (s * decade::PignoseAmp::kTapRatio * kSpeakerToFS + (1.0f - s) * decade::PignoseAmp::kPreampOut * kPreampToFS));
        }
    }
private:
    decade::BigMuff::Params fuzzParams() const { return { pFzDrive->load(), pFzTone->load(), pFzGate->load() }; }
    float fuzzLevel() const { return (float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())); }
    void snap()
    {
        c.volume = pVolume->load() / 10.0; c.battery = pBattery->load() / 10.0;
        sVolume.setCurrentAndTargetValue (pVolume->load() / 10.0f); sBattery.setCurrentAndTargetValue (pBattery->load() / 10.0f);
        sFzGain.setCurrentAndTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f); sFzBlend.setCurrentAndTargetValue (pFzBlend->load());
        sFzLevel.setCurrentAndTargetValue (fuzzLevel()); sSpeaker.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
        active = pVersion->load() > 0.5f ? 1 : 0;
        for (int v = 0; v < 2; ++v) gain[v] = from[v] = v == active ? 1.0f : 0.0f;
    }
    decade::PignoseAmp amp[2][2], rest[2][2];       // [quality][version]; rest = just switched on
    decade::PignoseAmp::Params c;
    decade::BigMuff fuzz[2];
    juce::SmoothedValue<float> sVolume, sBattery, sFzGain, sFzBlend, sFzLevel, sSpeaker;
    float gain[2] { 1.0f, 0.0f }, from[2] { 1.0f, 0.0f }, fadePerSample = 0.0f, peak = 0.0f;
    double fzWet = 0.0, fzLevel = 1.0;
    bool fuzzRun = false;
    int active = 0;
    std::atomic<float> *pVolume, *pBattery, *pVersion, *pFzOn, *pFzDrive, *pFzTone, *pFzGate, *pFzBlend, *pFzVol, *pCabOn;
};

class PignoseSuiteFace : public AmpFace
{
public:
    PignoseSuiteFace (juce::AudioProcessorValueTreeState& s, const juce::String& pre, std::atomic<float>& v) : face (s, pre, v)
    {
        face.setBounds (0, 0, PignoseFace::kWidth, PignoseFace::kHeight);
        face.setTransform (juce::AffineTransform::scale (1320.0f / (float) PignoseFace::kWidth));
        addAndMakeVisible (face);
    }
    int height() const override { return PignoseFace::kHeight * 1320 / PignoseFace::kWidth; }
    void tick() override { face.tick (drive != nullptr ? drive->load() : 0.0f); }
private:
    PignoseFace face;
};

class PignoseCards : public AmpCards
{
public:
    PignoseCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : att (s, pre + "fuzzon", toggle), sustain (s, pre + "fuzzdrive", "SUSTAIN"), tone (s, pre + "fuzztone", "TONE"), gate (s, pre + "fuzzgate", "GATE"),
          blend (s, pre + "fuzzblend", "BLEND"), volume (s, pre + "fuzzvol", "VOLUME")
    {
        toggle.setButtonText ("FUZZ");
        toggle.setTooltip ("The DIC4DE fuzz as a pedal in front of the amp, before BOOST");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &toggle, &sustain, &tone, &gate, &blend, &volume }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return 340; }
    void tick() override { for (auto* c : { &sustain, &tone, &gate, &blend, &volume }) c->setAlpha (toggle.getToggleState() ? 1.0f : 0.45f); }
    void paint (juce::Graphics& g) override { paintCard (g, getLocalBounds(), {}, true, false); }
    void resized() override { layoutRow (layoutCardHeader (getLocalBounds(), &toggle, 84, nullptr, 0), { &sustain, &tone, &gate, &blend, &volume }, 62, 100); }
private:
    juce::ToggleButton toggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment att;
    MiniKnob sustain, tone, gate, blend, volume;
};
}

AmpDef pignoseAmp()
{
    return { "pg_", "P1GNO1SE", "Battery portable, germanium or silicon, with a fuzz, 5\"", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::pig5,
             { 2, -7, -16, -9.5f, -6.5f, -10, -14, -12, -8.5f },
             &pignosekit::presets, &pignosekit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<PignoseVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<PignoseSuiteFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<PignoseCards> (s, p); } };
}
