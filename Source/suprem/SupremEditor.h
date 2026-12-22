#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SupremProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Ribbed aluminium knob with a black pointer.
class SuKnob : public juce::Component
{
public:
    SuKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~SuKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;       // what to print under the knob, instead of the number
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
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Chrome bat toggle bound to a bool parameter. invert: lever up = parameter off.
class SuToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    SuToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    juce::Image film;   // Blender: two square cells (up, down), 2x
private:
    bool on = false, invert;
    juce::ParameterAttachment att;
};

class SupremEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SupremEditor (SupremProcessor&);
    ~SupremEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintAmp (juce::Graphics&);
    void paintLamps (juce::Graphics&);
    void refreshPresetBox();

    SupremProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg[2];   // the two fronts rendered in Blender (stage at 2x), if present
    int shownModel = -1;
    void showModel();

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    SuKnob volume, bass, treble, hall, master, vibrato, tempo;
    MiniKnob lid;
    SuToggle vibOn, standby, power;
    Segmented modelSel;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    struct SyncLnf : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } syncLnf;

    MiniKnob boostKnob;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, plate, brandRect, lampRect, logoSlot, inMeter, outMeter, grRect,
                         cBoost, cRoom, cCab, irNameRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0, vA = 473.0f;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SupremEditor)
};
