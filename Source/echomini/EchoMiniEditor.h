#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "EchoMiniProcessor.h"
#include "EchoWidgets.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

class EchoMiniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EchoMiniEditor (EchoMiniProcessor&);
    ~EchoMiniEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintFront (juce::Graphics&);
    void refreshPresetBox();
    void setAdvanced (bool open);

    EchoMiniProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg;

    MiniKnob inKnob, outKnob, lowCut, highCut;
    juce::ToggleButton limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    EmKnob vol1, tone, strength, duration, echoTone, vol2;
    EmKey tape, power;
    EmTape slider;

    juce::ToggleButton syncToggle, hallToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt, hallAtt;
    EmSegmented division, length, dry, outMode, in2;
    MiniKnob wow, wear, hiss;

    juce::Rectangle<int> topBar, stage, brandRect, readout, recMeter, inMeter, outMeter, grRect, cTime, cTape, cOut, cIn2, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false, powerOn = true;

    float inLv = 0, outLv = 0, grLv = 0, recLv = 0;
    juce::String readoutText;

    juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoMiniEditor)
};
