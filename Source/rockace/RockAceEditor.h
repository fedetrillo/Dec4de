#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "RockAceProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// Square latching push switch of the Ace's front panel (in = pressed).
class AcePush : public juce::Button
{
public:
    AcePush() : juce::Button ("push") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Slide pot (LID), drawn like a panel slider.
class LidSlide : public juce::Component
{
public:
    LidSlide (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~LidSlide() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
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
    FaceKnob volume;
    LidSlide lid;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockAceEditor)
};
