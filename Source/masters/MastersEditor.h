#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "MastersProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Red square push switch (latching), as on the units.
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

// Invisible rotary over a rendered film strip: the editor draws the frame, this takes the drags.
class MastersFilm : public juce::Slider
{
public:
    MastersFilm()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (220);
    }
    void paint (juce::Graphics&) override {}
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
    void setAdvanced (bool open);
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
    MastersFilm gain, bass, mid, treble, tone, master;
    juce::AudioProcessorValueTreeState::SliderAttachment gainSA, bassSA, midSA, trebleSA, toneSA, masterSA;
    RackPush bright, trebBoost, midBoost, bassBoost, post;
    juce::AudioProcessorValueTreeState::ButtonAttachment brightAtt, trebAtt, midAtt, bassAtt, postAtt;

    // strip
    MiniKnob roomMix, roomSize;
    RackSlide lid;
    Segmented cabSel, bassCabSel;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;

    juce::Rectangle<int> topBar, stage, unit, lidArea, panel, logoArea, powerArea, ledRect, logoSlot;
    juce::Rectangle<int> inMeter, outMeter, presetArea, grRect, cCab, cRoom, cInfo;
    float inLv = 0, outLv = 0, grLv = 0, drvLv = 0;
    int shownModel = -1;

    // front panel rendered in Blender (Resources/masters, 2x): one plate per model, a film strip per knob
    juce::Image panelImg;
    juce::Image knobImg[5];
    MastersFilm* knobOf[5] {};
    int nKnobs = 0, imgModel = -1;
    void loadImages (int model);

    // ADVANCED drawer (ui/AdvancedPanel.h)
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    juce::Rectangle<int> drawer;
    static constexpr int kClosedH = 640, kDrawerH = 438;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MastersEditor)
};
