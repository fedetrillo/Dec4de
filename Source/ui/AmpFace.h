#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

// The front of an amp: its panel with the knobs and switches that belong to the amp itself. The plugin's
// editor and the suite show the same one; `prefix` goes before the ids of the amp's own parameters
// (empty in the plugin). POWER is shared by every amp and never takes a prefix.
class AmpFace : public juce::Component
{
public:
    virtual void tick() {}          // from the editor's timer: lamps, dimmed controls
    virtual int pictureHeight() const { return height(); }   // how much of it goes in the gallery of a suite
    virtual int height() const = 0; // the front is always 1320 wide

    // what some fronts show or do besides their knobs; the editor fills these in, and any may be missing
    const std::atomic<float>* drive = nullptr;     // how hard the output stage works, 1 = clipping
    const std::atomic<float>* lfo = nullptr;       // where the tremolo is, 0 to 1
    const std::atomic<float>* gainReduction = nullptr;     // of its compressor, dB
    std::function<void (int)> loadPreset;
    std::function<int()> presetIndex;
    std::function<juce::String (int)> presetName;
};

// A front drawn at another width (F::kWidth), brought to the 1320 of the suites.
template <class F> class FittedFace : public AmpFace
{
public:
    template <typename... Args> explicit FittedFace (Args&&... args) : face (std::forward<Args> (args)...)
    {
        face.setBounds (0, 0, F::kWidth, face.height());
        face.setTransform (juce::AffineTransform::scale (1320.0f / (float) F::kWidth));
        addAndMakeVisible (face);
    }
    int height() const override { return face.height() * 1320 / F::kWidth; }
    void tick() override { AmpFace& f = face; f.drive = drive; f.lfo = lfo; f.tick(); }
    F face;
};

// The lamp that also switches the amp: POWER in the suites, BYPASS (dark = bypassed) in the plugins that have it,
// always lit in the ones with neither.
class LampSwitch
{
public:
    explicit LampSwitch (juce::AudioProcessorValueTreeState& s)
        : bypass (s.getParameter ("power") == nullptr), prm (s.getParameter (bypass ? "bypass" : "power")) {}
    bool isOn() const { return prm == nullptr || (prm->getValue() > 0.5f) != bypass; }
    void toggle()
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    }
private:
    const bool bypass;
    juce::RangedAudioParameter* const prm;
};

// Over the rendered pilot of a black faceplate while the amp is off.
inline void paintDarkLamp (juce::Graphics& g, juce::Rectangle<float> lamp)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xe05a1c14), lamp.getX() + 4, lamp.getY() + 4, juce::Colour (0xf0200605), lamp.getRight(), lamp.getBottom(), true));
    g.fillEllipse (lamp);
}
