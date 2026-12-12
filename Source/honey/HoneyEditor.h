#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "HoneyProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class HoneyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HoneyEditor (HoneyProcessor&);
    ~HoneyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintBody (juce::Graphics&);
    void paintBattery (juce::Graphics&);
    void refreshPresetBox();

    HoneyProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex, panelImg;   // panelImg: the knob front rendered in Blender (blender/bass-originales/hon3y_front.py), 2x

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // body
    FaceKnob drive, tone, volume;

    // strip
    MiniKnob battery, roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, body, controlPlate, brandRect, ledRect, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cBatt, cRoom, cCab, gaugeRect, irNameRect;
    float inLv = 0, outLv = 0, grLv = 0, sagLv = 0;

    // advanced drawer (ui/AdvancedPanel.h): vertical ADVANCED tab right of the strip, drawer under the window
    static constexpr int kBaseW = 1230, kBaseH = 470, kDrawerH = 438;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    juce::Rectangle<int> drawer;
    bool advOpen = false;
    void setAdvanced (bool open);

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoneyEditor)
};
