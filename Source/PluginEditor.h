#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Common.h"
#include "ui/AdvancedPanel.h"
#include "ui/TunerKit.h"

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

// LID: a horizontal slider, left = a lid shut in front of the speaker, right = open.
class LidSlider : public juce::Component
{
public:
    LidSlider (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~LidSlider() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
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
    void refreshPresetBox();

    DecadeOctProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex, panelImg;   // panelImg: the faceplate rendered in Blender (blender/bass-originales/dic4de_front.py), 2x

    // top bar
    MiniKnob inKnob, thrKnob, outKnob;
    juce::ToggleButton hqToggle, gateToggle, limitToggle, powerToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt, powerAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    FaceKnob pre, post, low, mid, high;
    ModeButtons modeButtons;

    // strip
    juce::ToggleButton octToggle, roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment octAtt, roomAtt, cabAtt;
    Segmented octPos, cabType, voicing;
    MiniKnob down2, down1, up, dry, fzDrive, fzTone, fzGate, fzBlend, fzVol, roomMix, roomSize, lowCut, highCut;
    juce::TextButton irButton { "LOAD IR" };
    LidSlider lid;
    std::unique_ptr<juce::FileChooser> chooser;

    // layout rects
    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea;
    juce::Rectangle<int> secInput, secGain, secEq, secBrand, jackRect, ledRect;
    juce::Rectangle<int> cOct, cFuzz, cRoom, cCab, irNameRect, lidLabel, cutDivider, drawer;

    // advanced drawer (ui/AdvancedPanel.h)
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;
    juce::Rectangle<int> grRect;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctEditor)
};
