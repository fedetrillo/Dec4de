#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "MahaffayProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black fluted skirt with a brushed gold cap and a black pointer line.
class MhKnob : public juce::Component
{
public:
    MhKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~MhKnob() override;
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

// Three-position chicken-head selector (BRITE / FULL / HI) bound to a choice parameter.
class MhSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhSelector (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;   // title and legends are on the rendered panel
    juce::Image film;       // Blender: three square cells stacked vertically (BRITE, FULL, HI), 2x
private:
    juce::StringArray labels;
    juce::String title;
    int selected = 1;
    juce::ParameterAttachment att;
    juce::Point<float> centre() const;
};

// Push button with a red LED (the amp's footswitch), bound to a bool parameter.
class MhFoot : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhFoot (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;
    juce::Image film;   // Blender push button: two square cells (up = off, pressed = on), 2x
private:
    juce::String title;
    bool on = true;
    juce::ParameterAttachment att;
};

// Ivory rocker in a black bezel (two-way choice; top half down = first choice).
class MhRocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhRocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;
private:
    juce::StringArray labels;
    juce::String title;
    int selected = 0;
    juce::ParameterAttachment att;
};

class MahaffayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MahaffayEditor (MahaffayProcessor&);
    ~MahaffayEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintAmp (juce::Graphics&);
    void paintPilot (juce::Graphics&);
    void refreshPresetBox();

    MahaffayProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg;   // panelImg: the amp front rendered in Blender (stage at 2x), if present

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    MhKnob gain, volume, tone;
    MiniKnob lid;
    MhSelector gainSw;
    MhFoot foot;
    MhRocker outSel;

    MiniKnob boostKnob;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, plate, brandRect, ledRect, jackRect, logoSlot, inMeter, outMeter, grRect,
                         cBoost, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vA = 134.8f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MahaffayEditor)
};
