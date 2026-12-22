#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "EchoMiniProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// Knob drawn from a Blender film strip (square cells stacked vertically, 2x).
class EmKnob : public juce::Component
{
public:
    EmKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~EmKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Push key bound to a bool parameter: out = on, pressed in = off, as on the machine. film: two cells (in, out).
class EmKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    EmKey (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    juce::Image film;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// The record head's slider. Free: 60 .. 360 ms (x4 with the long tape). In SYNC it steps through the divisions.
class EmTape : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EmTape (EchoMiniProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool hitTest (int x, int y) override;
    void refresh();                     // follows host tempo and automation
    static constexpr int kTravel = 460, kMargin = 40;
    juce::Image handle;
private:
    bool synced() const;
    float wanted() const;               // 0..1 along the slot
    void moveTo (float pos01);
    EchoMiniProcessor& proc;
    juce::ParameterAttachment time, div;
    float shown = 0.5f, grab = 0.0f;
    bool dragging = false;
};

// the family's button row, with a tooltip
struct EmSegmented : Segmented, juce::SettableTooltipClient { using Segmented::Segmented; };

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
