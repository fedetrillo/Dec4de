#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CenturyProcessor.h"
#include "CenturyFace.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class CenturyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CenturyEditor (CenturyProcessor&);
    ~CenturyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    CenturyProcessor& proc;
    DecadeLookAndFeel lnf;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob;
    juce::ToggleButton hqToggle, gateToggle, limitToggle, powerToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt, powerAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    CenturyFace face;

    // deck
    juce::ToggleButton octToggle, fuzzToggle, compToggle, blendToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment octAtt, fuzzAtt, compAtt, blendAtt, cabAtt;
    Segmented octPos, fuzzRoute, cabType;
    MiniKnob lowCut, highCut, down1, up, dry, fzDrive, fzGate, fzStab, fzMix, squeeze, attack, blend, xover;
    GrMeter grMeter;
    juce::TextButton irButton { "LOAD IR..." };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cOct, cFuzz, cComp, cBlend, cCab, irNameRect, grLabel;
    float inLv = 0, outLv = 0, grLv = 0, compLv = 0;

    // advanced drawer (ui/AdvancedPanel.h): vertical ADVANCED tab right of the strip, drawer under the window
    static constexpr int kBaseW = 1230, kBaseH = 530, kDrawerH = 438;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    juce::Rectangle<int> drawer;
    bool advOpen = false;
    void setAdvanced (bool open);

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the faceplate

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CenturyEditor)
};
