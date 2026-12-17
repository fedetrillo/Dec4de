#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "AmperProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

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

class AmperEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AmperEditor (AmperProcessor&);
    ~AmperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintPhone (juce::Graphics&);
    void paintDisplay (juce::Graphics&);
    void paintLed (juce::Graphics&);
    void refreshPresetBox();

    AmperProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg, panelOn, panelTf;   // Blender renders of the stage at 2x (blender/4mper/amper_front.py)

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    AmKnob volume, gain, rate, depth;
    juce::OwnedArray<AmKey> keys;
    AmKey conKey, silKey, desKey;
    AmSwitch rllTf;
    AmHandset handset;

    MiniKnob wear, micLevel;
    juce::ToggleButton micToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment micAtt;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;
    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, brandRect, body, face, display, grille, ledRect, jackRect, logoSlot, inMeter, outMeter, grRect,
                         cPila, cMic, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    int lastTf = -1;
    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vBat = 9.4f, lfoLv = 0.5f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmperEditor)
};
