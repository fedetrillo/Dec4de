#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SansProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// One switch of the eight-way voicing bank: a lever that sits up when on.
class DipLever : public juce::Button
{
public:
    DipLever() : juce::Button ("dip") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool imageMode = false;   // the editor draws the rendered lever; this only takes the clicks
};

// Invisible slider over a rendered film strip: the editor draws the frame, this takes the drags.
class FilmSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    void paint (juce::Graphics&) override {}
};

class SansEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SansEditor (SansProcessor&);
    ~SansEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintBody (juce::Graphics&);
    void refreshPresetBox();

    SansProcessor& proc;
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

    // body
    Segmented inputSel;
    FilmSlider presence, drive, high, level;
    juce::AudioProcessorValueTreeState::SliderAttachment presAtt, driveAtt, highAtt, levelAtt;
    DipLever dips[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dipAtt[8];

    // strip
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, body, brandRect, selRect, knobL, knobR, dipRect, dipBank[2], ledRect, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cRoom, cGuide;
    // the faceplate rendered in Blender (Resources/sans, 2x): levers off + dim legends, the same with levers on + bright legends,
    // and one 64-frame film strip per knob
    juce::Image panelImg, panelOnImg, knobImg[4];
    juce::Rectangle<float> panelF, knobF[4];
    float lastKnob[4] { -1, -1, -1, -1 };
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, R0CK 4CE, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    juce::Rectangle<int> drawer;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SansEditor)
};
