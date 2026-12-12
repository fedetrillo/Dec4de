#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "RockAceProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Square latching push switch of the Ace's front panel (in = pressed).
class AcePush : public juce::Button
{
public:
    AcePush() : juce::Button ("push") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool imageMode = false;   // the editor draws the rendered cap; this only takes the clicks
};

// Invisible slider over a rendered film strip: the editor draws the frame, this takes the drags.
class FilmSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    void paint (juce::Graphics&) override {}
};

class RockAceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RockAceEditor (RockAceProcessor&);
    ~RockAceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintUnit (juce::Graphics&);
    void refreshPresetBox();
    juce::Colour panelColour() const;

    RockAceProcessor& proc;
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

    // the unit
    Segmented modelSel;
    AcePush distBtn, heavyBtn;
    juce::AudioProcessorValueTreeState::ButtonAttachment distAtt, heavyAtt;
    FilmSlider volume, lid;
    juce::AudioProcessorValueTreeState::SliderAttachment volAtt, lidAtt;

    // front panel rendered in Blender (Resources/rockace, 2x): panel, VOLUME and LID strips, push caps, LED
    juce::Image panelImg, volImg, lidImg, upImg, downImg, ledImg;
    int imgModel = -1;
    void loadImages (int model);
    juce::Rectangle<float> panelF, volF, lidF, btnLF, btnRF, ledF;
    float lastVol = -1.0f, lastLid = -1.0f, lastLed = -1.0f;
    bool lastDist = false, lastHeavy = false;

    // strip
    MiniKnob sustain, tone, roomMix, roomSize, chRate, chDepth, chMix;
    juce::ToggleButton chorusToggle, stereoToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment chorusAtt, stereoAtt;
    Segmented cabSel;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;
    juce::ToggleButton compToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment compAtt;

    juce::Rectangle<int> topBar, stage, unit, lidArea, panel, cellInput, cellSw, cellVol, cellLed, cellLid, ledRect, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cComp, cCab, cRoom, cGuide, compMeter, drawer;

    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE and G2S7
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0, compLv = 0, ledLv = 0;
    int shownModel = -1;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockAceEditor)
};
