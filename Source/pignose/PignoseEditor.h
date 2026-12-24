#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PignoseProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Knurled black skirt, chrome ring, black cap with machined rings and a white dot (the B1-15R knob).
class PigKnob : public juce::Component
{
public:
    PigKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~PigKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
    juce::StringArray ends;   // texts printed at the two ends of the travel
    // rendered knob (Blender film strip: square cells stacked vertically, 2x). The label, the dots and the end
    // legends are then printed on the rendered panel, so only the frame and the value are painted
    void setFilmStrip (juce::Image strip, int frames);
private:
    juce::Image film;
    int filmFrames = 0;
    struct Lnf : juce::LookAndFeel_V4
    {
        bool big = false, film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    bool big;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Ivory rocker in a black bezel bound to a two-way choice parameter (top half down = first choice).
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
    void paintPilot (juce::Graphics&);
    void refreshPresetBox();

    PignoseProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image leather, panelImg;   // panelImg: the amp front rendered in Blender (blender/p1gno1se/pig_front.py), stage at 2x

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    PigKnob volume, battery, lid, boostKnob;
    PigToggle version;

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    // FUZZ: the DIC4DE muff in front of the amp
    MiniKnob fzDrive, fzTone, fzGate, fzBlend, fzVol;
    juce::ToggleButton fzToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment fzAtt;

    // cabinet
    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, caseRect, panel, grille, brandRect, ledRect, logoSlot, inMeter, outMeter, grRect, cRoom, cFuzz, cCab, irNameRect, drawer;
    // advanced drawer (ui/AdvancedPanel.h)
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vcc = 9.0f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PignoseEditor)
};
