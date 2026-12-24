#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SupremProcessor.h"
#include "SupremFace.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class SupremEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SupremEditor (SupremProcessor&);
    ~SupremEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    SupremProcessor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    SupremFace face;
    MiniKnob lid;

    MiniKnob boostKnob;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, grRect,
                         cBoost, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SupremEditor)
};
