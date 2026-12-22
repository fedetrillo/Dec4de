#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Glossy black knob with an aluminium cap and a white line.
class S2Knob : public juce::Component
{
public:
    S2Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~S2Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A rocker. It shows the piece of the "all on" render under it while its parameter is on.
class S2Rocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    S2Rocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image on3d;                                    // the whole "all on" render
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// SP3CTR4's front: a silver plate with four knobs and three rockers under a silver cloth.
class SpectraFace : public AmpFace
{
public:
    SpectraFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    int height() const override { return 300; }
private:
    juce::Image panelImg;                                // the front rendered in Blender (2x), with everything off
    juce::OwnedArray<S2Knob> knobs;
    juce::OwnedArray<S2Rocker> rockers;                  // STANDBY, POLARITY, POWER
};
