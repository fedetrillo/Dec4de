#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "G257Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// The chrome VOLUME scale along the front of the case (0..100), dragged sideways.
class G257Scale : public juce::Component, public juce::SettableTooltipClient
{
public:
    G257Scale (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::Rectangle<float> track() const;
    void setFromX (float x);
    juce::RangedAudioParameter* param;
    float value = 40.0f;
    juce::ParameterAttachment att;
};

// One of the coloured piano keys. mode: 0 = lit when the bool param is off (click: off),
// 1 = lit when on (click: on), 2 = toggles.
class G257Key : public juce::Component, public juce::SettableTooltipClient
{
public:
    G257Key (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int mode, juce::Colour, const juce::String& legend);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isDown() const { return mode == 0 ? ! on : on; }
private:
    int mode;
    bool on = false;
    juce::Colour colour;
    juce::String legend;
    juce::ParameterAttachment att;
};

// Cream bakelite knob for the deck (BOOST), label above, value below.
class G257Knob : public juce::Component
{
public:
    G257Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~G257Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    juce::RangedAudioParameter* param;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class G257Slide : public juce::Component
{
public:
    G257Slide (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~G257Slide() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class G257Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit G257Editor (G257Processor&);
    ~G257Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintCase (juce::Graphics&);
    void paintReel (juce::Graphics&, juce::Rectangle<float>, float angle, float fill);
    void paintEye (juce::Graphics&, juce::Rectangle<float>);
    void refreshPresetBox();

    G257Processor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    G257Scale volume;
    G257Key keyAudio, keyTape, keyEcho;

    MiniKnob tapeRec, tapeWow, tapeHiss;
    juce::ToggleButton tapeToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment tapeAtt;
    MiniKnob echoTime, echoRep, echoMix;
    juce::ToggleButton echoToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment echoAtt;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    G257Slide lid;
    std::unique_ptr<juce::FileChooser> chooser;

    // advanced drawer (ui/AdvancedPanel.h)
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    G257Knob boostKnob;
    juce::Rectangle<int> headRect;

    juce::Rectangle<int> topBar, stage, caseRect, deck, eyeRect, reelL, reelR, badge, grille, scaleRect,
                         logoSlot, inMeter, outMeter, grRect, cTape, cEcho, cCab, cRoom, irNameRect, lidLabel,
                         drawer;
    float inLv = 0, outLv = 0, grLv = 0, eyeLv = 0, reelAngle = 0, reelSpeed = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (G257Editor)
};
