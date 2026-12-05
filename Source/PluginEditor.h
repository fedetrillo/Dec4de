#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Common.h"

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
    void refreshPresetBox();

    DecadeOctProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex;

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
    Segmented octPos, cabType;
    MiniKnob down2, down1, up, dry, fzDrive, fzTone, fzGate, fzBlend, fzVol, roomMix, roomSize, lowCut, highCut;
    juce::TextButton irButton { "LOAD IR..." };
    std::unique_ptr<juce::FileChooser> chooser;

    // layout rects
    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea;
    juce::Rectangle<int> secInput, secGain, secEq, secBrand, jackRect, ledRect;
    juce::Rectangle<int> cOct, cFuzz, cRoom, cCab, irNameRect, cutDivider;
    float inLv = 0, outLv = 0, grLv = 0;
    juce::Rectangle<int> grRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctEditor)
};
