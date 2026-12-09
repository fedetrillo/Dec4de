#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "MastersProcessor.h"
#include "../ui/Common.h"

// Square black push switch with a red LED above it (latching).
class RackPush : public juce::Button
{
public:
    RackPush() : juce::Button ("push") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// LID slide pot for the CAB card.
class RackSlide : public juce::Component
{
public:
    RackSlide (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~RackSlide() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class MastersEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MastersEditor (MastersProcessor&);
    ~MastersEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintUnit (juce::Graphics&);
    void paintValves (juce::Graphics&);
    void refreshPresetBox();
    void layoutPanel();
    juce::Colour accent() const;

    MastersProcessor& proc;
    DecadeLookAndFeel lnf;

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
    FaceKnob gain, bass, mid, treble, tone, master;
    RackPush bright, trebBoost, midBoost, bassBoost, post;
    juce::AudioProcessorValueTreeState::ButtonAttachment brightAtt, trebAtt, midAtt, bassAtt, postAtt;

    // strip
    MiniKnob roomMix, roomSize;
    RackSlide lid;
    Segmented cabSel;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, rack, unit, labelStrip, panel, cellJack, cellKnobs, cellSw, cellValves, cellPower, valveWin, logoSlot,
                         inMeter, outMeter, presetArea, grRect, cCab, cRoom, cInfo;
    float inLv = 0, outLv = 0, grLv = 0, drvLv = 0;
    int shownModel = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MastersEditor)
};
