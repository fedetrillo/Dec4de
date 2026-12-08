#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PignoseProcessor.h"
#include "../ui/Common.h"

// Round cream knob with a recessed centre (big: VOLUME) or a small cream skirt knob; value under the label.
class PigKnob : public juce::Component
{
public:
    PigKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~PigKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
    juce::StringArray ends;   // texts printed at the two ends of the travel
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        bool big = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    bool big;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Chrome bat-handle toggle bound to a two-way choice parameter (lever up = first choice).
class PigToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    PigToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int index() const { return selected; }
private:
    juce::StringArray labels;
    juce::String title;
    int selected = 0;
    juce::ParameterAttachment att;
};

class PignoseEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PignoseEditor (PignoseProcessor&);
    ~PignoseEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintCase (juce::Graphics&);
    void refreshPresetBox();

    PignoseProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image leather;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    PigKnob volume, battery, lid;
    PigToggle version, outSel;

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, caseRect, panel, grille, brandRect, ledRect, logoSlot, inMeter, outMeter, grRect, cRoom, cInfo;
    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vcc = 9.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PignoseEditor)
};
