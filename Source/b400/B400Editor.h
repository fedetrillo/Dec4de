#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "B400Processor.h"
#include "../ui/Common.h"

// One pair of HIGH / LOW input jacks (shared by both channels, like the panel's jack switching).
class B400Jacks : public juce::Component
{
public:
    explicit B400Jacks (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> jack (int i) const;
    int selected = 0;
    juce::ParameterAttachment att;
};

class B400Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B400Editor (B400Processor&);
    ~B400Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    void refreshPresetBox();

    B400Processor& proc;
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
    B400Jacks jacks;
    FaceKnob vol1, harm, level, slope, vol2, middle, bass, treble;
    std::array<std::unique_ptr<FaceKnob>, 6> bands;
    Segmented channel, cabType;
    juce::ToggleButton harmToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment harmAtt, cabAtt;

    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> secInputs, row1, row2, brHarm, brEq, brCh2, secSwitch, secBrand, ledRect, chLabel, cabLabel;
    float inLv = 0, outLv = 0, grLv = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (B400Editor)
};
