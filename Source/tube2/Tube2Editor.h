#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Tube2Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Invisible slider over the rendered knob film strip: the editor draws the frame, this takes the drags.
class Tube2Knob : public juce::Slider
{
public:
    Tube2Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id)
        : att (s, id, *this)
    {
        setSliderStyle (RotaryHorizontalVerticalDrag);
        setTextBoxStyle (NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        if (auto* prm = s.getParameter (id))
            setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    void paint (juce::Graphics&) override {}
private:
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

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
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintBody (juce::Graphics&);
    void paintValve (juce::Graphics&, juce::Rectangle<float>);
    void refreshPresetBox();

    Tube2Processor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // body: front panel rendered in Blender (Resources/tube2, 2x) with a knob film strip on top
    Tube2Knob vol1, gain2, vol2, gain3, voice3, vol3, bass, mid, treble, master;
    juce::Image panelImg, knobImg;
    juce::Rectangle<float> panelF;

    // strip
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    Segmented cabType;
    Tube2LidSlider lid;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, body, controlPlate, brandRect, valveRect, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> groupRect[4], headRect[4], ledRect[3];
    juce::Rectangle<int> cRoom, cCab, irNameRect, lidLabel;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;
    int shownCh = -1;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tube2Editor)
};
