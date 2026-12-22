#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Small chrome knob (a mod drilled into the faceplate), label under it.
class AmKnob : public juce::Component
{
public:
    AmKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~AmKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames) { film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint(); }
    bool hasFilm() const { return filmFrames > 0; }
    void setDim (float d) { if (d != dim) { dim = d; repaint(); } }
    juce::Slider slider;
private:
    juce::Image film;
    int filmFrames = 0;
    float dim = 0.0f;   // darkens the film-strip knob in place (alpha would let the knob baked in the panel show through)
    struct Lnf : juce::LookAndFeel_V4
    {
        bool film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A key of the phone: black cap with a cream legend. Either a preset key (onPress) or a latching
// function key bound to a bool parameter (CON / SILENC / DES), legend printed above it.
class AmKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    AmKey (const juce::String& legend, bool functionKey);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onPress;
    std::function<bool()> isLit;
    void bind (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    bool printed = false;   // the key is on the rendered panel; the editor paints the pressed / lit state
    bool lit() const { return isLit && isLit(); }
private:
    juce::String legend;
    bool fn, down = false;
    std::unique_ptr<juce::ParameterAttachment> att;
    bool state = false;
};

// The little RLL / TF knob: two positions bound to the outsel choice.
class AmSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    AmSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int selected = 0;
    bool printed = false;
private:
    juce::ParameterAttachment att;
};

// The handset in front of the phone: click to lift it (TF, earpiece) or hang it up (RLL, speaker).
class AmHandset : public juce::Component, public juce::SettableTooltipClient
{
public:
    AmHandset (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool hitTest (int x, int y) override;
    int selected = 0;
    bool printed = false;
private:
    juce::Path shape (juce::Rectangle<float>) const;
    juce::ParameterAttachment att;
};

// The phone. Its twelve keys are the presets and the display shows the one that is on, so it needs
// loadPreset, presetIndex and presetName from the editor.
class AmperFace : public AmpFace
{
public:
    AmperFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 500; }
private:
    void paintDisplay (juce::Graphics&);
    void paintLed (juce::Graphics&);
    int preset() const { return presetIndex != nullptr ? presetIndex() : -1; }
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;               // volts
    juce::Image panelImg, panelOn, panelTf;   // Blender renders at 2x (blender/4mper/amper_front.py)
    AmKnob volume, gain, rate, depth;
    juce::OwnedArray<AmKey> keys;
    AmKey conKey, silKey, desKey;
    AmSwitch rllTf;
    AmHandset handset;
    juce::Rectangle<int> brandRect, body, face, display, grille, ledRect;
    int lastTf = -1, lastPreset = -1;
    float driveLv = 0;
};
