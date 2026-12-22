#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SportsmanProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black knurled skirt with an aluminium cap and a white pointer.
class SpKnob : public juce::Component
{
public:
    SpKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~SpKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames);   // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        bool film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::Image film;
    int filmFrames = 0;
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The HIGH and LOW jacks of one channel. A plug shows only while the guitar goes to this channel;
// clicking a jack plugs into it (and moves the guitar here from the other channel).
class SpJacks : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpJacks (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int channel);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (empty, plugged), 2x
    juce::Point<float> c[2];
private:
    int selected = 0, routed = 0, channel;
    juce::ParameterAttachment att, chAtt;
};

// Black rocker switch bound to a bool parameter.
class SpRocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpRocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (off, on), 2x
private:
    bool on = false;
    juce::ParameterAttachment att;
};

class SportsmanEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SportsmanEditor (SportsmanProcessor&);
    ~SportsmanEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintAmp (juce::Graphics&);
    void paintLamps (juce::Graphics&);
    void refreshPresetBox();

    SportsmanProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg, lampFilm;   // panelImg: the amp front rendered in Blender (stage at 2x), if present

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    juce::OwnedArray<SpKnob> knobs;
    MiniKnob lid;
    SpJacks stdJacks, fxJacks;
    SpRocker power, phase, standby, tremSw, revSw;
    Segmented channel;

    MiniKnob boostKnob;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, brandRect, powerLamp, standbyLamp, logoSlot, inMeter, outMeter, grRect,
                         cBoost, cInput, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vA = 370.0f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SportsmanEditor)
};
