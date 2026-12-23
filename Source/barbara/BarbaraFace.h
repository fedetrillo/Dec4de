#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Grip knob: a Blender film strip (square cells stacked vertically, 2x).
class BrKnob : public juce::Component
{
public:
    BrKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& strip);
    ~BrKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::Image film;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A part with two positions, from a film of two square cells: a rocker, or the lamp that switches the amp.
class BrSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    BrSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& film);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Image film;
    bool on = false;
    juce::ParameterAttachment att;
};

// The POWER LEVEL ladder: ten lights, 3 dB each, the last one where the power amp clips.
class BrLadder : public juce::Component, public juce::SettableTooltipClient
{
public:
    void show (float drive);        // 1 = clipping
    void paint (juce::Graphics&) override;
private:
    int lit = 0;
};

// S4NT4 B4RB4R4's front: black rack panel with a white line, volume, seven EQ knobs, two contour rockers.
class BarbaraFace : public AmpFace
{
public:
    BarbaraFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override { ladder.show (drive != nullptr ? drive->load() : 0.0f); }
    int height() const override { return 340; }
private:
    juce::Image panel, knobFilm, rockerFilm;
    BrKnob volume;
    std::unique_ptr<BrKnob> band[7];
    BrSwitch lo, hi, power;
    BrLadder ladder;
};
