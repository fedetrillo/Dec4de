#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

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

// The front of the P1GNO1SE: leatherette case, control plate and round grille. LID and BOOST are ids
// without prefix: in the suite they are the ones every amp shares.
class PignoseFace : public AmpFace
{
public:
    static constexpr int kWidth = 1440;      // the plugin's own size
    int height() const override { return 444; }
    PignoseFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
private:
    void paintPilot (juce::Graphics&);
    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float>& supply;             // the battery, in volts
    float driveLv = 0, lidShown = -1;
    juce::Image leather, panelImg;          // panelImg: the amp front rendered in Blender (blender/p1gno1se/pig_front.py), at 2x
    PigKnob volume, battery, lid, boostKnob;
    PigToggle version;
    juce::Rectangle<int> caseRect, panel, grille, brandRect, ledRect;
};
