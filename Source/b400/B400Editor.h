#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "B400Processor.h"
#include "B400Face.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class B400Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B400Editor (B400Processor&);
    ~B400Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    B400Processor& proc;
    DecadeLookAndFeel lnf;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    B400Face face;
    Segmented cabType;
    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, presetArea, grRect;
    float inLv = 0, outLv = 0, grLv = 0;

    // advanced drawer (ui/AdvancedPanel.h): flat ADVANCED button in the bottom strip, drawer under the window
    static constexpr int kBaseW = 1230, kBaseH = 536, kDrawerH = 438;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    juce::Rectangle<int> drawer;
    bool advOpen = false;
    void setAdvanced (bool open);

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (B400Editor)
};
