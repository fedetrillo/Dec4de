#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui
{
    // palette
    const juce::Colour bg        (0xff141517);
    const juce::Colour bar       (0xff17181a);
    const juce::Colour card      (0xff18191c);
    const juce::Colour cardEdge  (0xff26282c);
    const juce::Colour hair      (0xff2a2b2e);
    const juce::Colour text      (0xffeeeeee);
    const juce::Colour textDim   (0xff9a9da2);
    const juce::Colour textFaint (0xff6d7075);
    const juce::Colour accent    (0xff5aa9e6);
    const juce::Colour led       (0xffff4a2e);
    const juce::Colour silver    (0xffd4d7da);

    struct Fonts
    {
        static Fonts& get();
        juce::Font anton (float h) const;
        juce::Font narrow (float h) const;    // Archivo Narrow SemiBold: panel silkscreen
        juce::Font interBold (float h) const;
        juce::Font interMed (float h) const;
        juce::Typeface::Ptr tAnton, tNarrow, tInterBold, tInterMed;
    private:
        Fonts();
    };
}

class DecadeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DecadeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Small control-strip knob: label above, value below.
class MiniKnob : public juce::Component
{
public:
    MiniKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String label;
    juce::RangedAudioParameter* param = nullptr;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Big faceplate knob with the 0-10 scale printed around it.
class FaceKnob : public juce::Component
{
public:
    FaceKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, juce::Colour cap);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Row of exclusive buttons bound to a choice parameter.
class Segmented : public juce::Component
{
public:
    Segmented (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::StringArray labels;
    int selected = 0;
    juce::ParameterAttachment att;
};

// The square SATURATION / FUZZ buttons on the faceplate (click again = off).
class ModeButtons : public juce::Component
{
public:
    explicit ModeButtons (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int mode = 0;
private:
    juce::Rectangle<int> buttonRect (int i) const;
    juce::ParameterAttachment att;
};

class DecadeOctEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DecadeOctEditor (DecadeOctProcessor&);
    ~DecadeOctEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    void paintCard (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, bool active, bool accentEdge);
    void paintMeter (juce::Graphics&, juce::Rectangle<int>, float level);
    void refreshPresetBox();

    DecadeOctProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob;
    juce::ToggleButton gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    FaceKnob pre, post, low, mid, high;
    ModeButtons modeButtons;

    // strip
    juce::ToggleButton octToggle, roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment octAtt, roomAtt, cabAtt;
    Segmented octPos, cabType;
    MiniKnob down2, down1, up, dry, fzDrive, fzGate, fzStab, roomMix, roomSize;
    juce::TextButton irButton { "LOAD IR..." };
    std::unique_ptr<juce::FileChooser> chooser;

    // layout rects
    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea;
    juce::Rectangle<int> secInput, secGain, secEq, secBrand, jackRect, ledRect;
    juce::Rectangle<int> cOct, cFuzz, cRoom, cCab, irNameRect;
    float inLv = 0, outLv = 0, grLv = 0;
    juce::Rectangle<int> grRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctEditor)
};
