#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Tube2Processor.h"
#include "Tube2Face.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// LID (from P1GNO1SE, as in DIC4DE): a horizontal slider, left = a lid shut in front of the speaker, right = open.
class Tube2LidSlider : public juce::Component
{
public:
    Tube2LidSlider (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~Tube2LidSlider() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class Tube2Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Tube2Editor (Tube2Processor&);
    ~Tube2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    Tube2Processor& proc;
    DecadeLookAndFeel lnf;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    Tube2Face face;

    // strip
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    Segmented cabType;
    Tube2LidSlider lid;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cRoom, cCab, irNameRect, lidLabel;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tube2Editor)
};
