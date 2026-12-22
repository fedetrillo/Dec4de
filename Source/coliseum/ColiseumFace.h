#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Dial knob: a Blender film strip (square cells stacked vertically, 2x). The number under the mark is the setting.
class ClKnob : public juce::Component
{
public:
    ClKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& strip);
    ~ClKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::Image film;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A part with two positions, from a film of two square cells: a slide switch, a rocker, or a jack that is in use or not.
class ClSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    // fixed: -1 a click turns it over; 0 or 1 a click sets that value (the jacks), and it shows "in" while the parameter is there
    ClSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& film, int fixed = -1);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Image film;
    bool on = false; const int fixed;
    juce::ParameterAttachment att;
};

// C0L1S3UM's front: black panel with a white band across, five dials, three slide switches under them, two rockers.
class ColiseumFace : public AmpFace
{
public:
    ColiseumFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    int height() const override { return 284; }
private:
    juce::Image panel, knobFilm, slideFilm;
    ClKnob volume, lobass, hibass, mid, treble;
    ClSwitch brite, midhi, trebhi, input1, input2, polarity, power;
};
