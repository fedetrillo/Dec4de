#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "B400Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Input jacks in the brand box (printed on the rendered panel): DISTORTION 1 / 2, NORMAL 1 / 2, FOOTSWITCH.
// Click a jack to plug into it (that channel, HIGH = 1 / LOW = 2); shift-click the other
// channel's jack to use both. The FOOTSWITCH jack engages the harmonics circuit. Plugged jacks get a ring.
class B400Strip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit B400Strip (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> jack (int ch, int idx) const;   // ch 0 = distortion, 1 = normal, 2 = footswitch
    int channel = 1, jackSel = 0;
    bool foot = true;
    juce::ParameterAttachment chAtt, jackAtt, footAtt;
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
    juce::Image tolex, panelImg;   // panelImg: the faceplate rendered in Blender (blender/bass-originales/b4ss_front.py), 2x

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    FaceKnob vol1, slope, level, harm, vol2, treble, middle, bass;
    std::array<std::unique_ptr<FaceKnob>, 6> bands;
    Segmented cabType;
    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    B400Strip strip;

    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> boxLeft, boxDist, boxEq, boxNorm, boxBrand;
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
