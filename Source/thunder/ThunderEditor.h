#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "ThunderProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black skirt with a silver cap; the black arrow on the cap and the white line on the skirt point at the setting.
class ThKnob : public juce::Component
{
public:
    ThKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~ThKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames);   // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        bool big = false, film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::Image film;
    int filmFrames = 0;
    juce::String label;
    bool big;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The two input jacks (HI / LO), bound to a choice parameter: click one to plug into it.
class ThJacks : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThJacks (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (empty, plugged), 2x
    juce::Point<float> c[2];
private:
    int selected = 0;
    juce::ParameterAttachment att;
};

// Chrome bat toggle bound to a bool parameter. invert: lever up = parameter off.
class ThToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (up, down), 2x
private:
    bool on = false, invert;
    juce::ParameterAttachment att;
};

class ThunderEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ThunderEditor (ThunderProcessor&);
    ~ThunderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintAmp (juce::Graphics&);
    void paintPilot (juce::Graphics&);
    void refreshPresetBox();

    ThunderProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg;   // panelImg: the amp front rendered in Blender (stage at 2x), if present

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    ThKnob volume, tone;
    MiniKnob lid;
    ThJacks jacks;
    ThToggle standby, power;

    Segmented version;
    MiniKnob boostKnob;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, plate, brandRect, ledRect, logoSlot, inMeter, outMeter, grRect,
                         cYear, cBoost, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vA = 434.0f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThunderEditor)
};
