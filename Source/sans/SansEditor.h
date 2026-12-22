#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SansProcessor.h"
#include "SansFace.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class SansEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SansEditor (SansProcessor&);
    ~SansEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    SansProcessor& proc;
    DecadeLookAndFeel lnf;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // body
    SansFace face;

    // strip
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cRoom, cGuide;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, R0CK 4CE, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    juce::Rectangle<int> drawer;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SansEditor)
};
