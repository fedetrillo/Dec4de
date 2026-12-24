#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Small ribbed black knob with a white line.
class MvKnob : public juce::Component
{
public:
    MvKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~MvKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A rocker. It shows the piece of the "all on" render under it while its parameter is on.
class MvRocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    MvRocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image on3d;                                    // the whole "all on" render
    bool on = false;
private:
    juce::ParameterAttachment att;
};

// MV4LV3's front: a black plate with a valve channel, a clean one, MIX and the reverb.
class MvalveFace : public AmpFace
{
public:
    MvalveFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    std::atomic<float>& supply;              // one half of the high tension, in volts: the green lamp follows it
    juce::Image panelImg, onImg;             // the front rendered in Blender (2x), with everything off and on
    juce::OwnedArray<MvKnob> knobs;
    juce::OwnedArray<MvRocker> rockers;      // TUBE / CLEAN, MIX, POWER
    float green = 0.0f, red = 0.0f;
    const juce::Rectangle<int> redLamp { 606, 56, 20, 20 }, greenLamp { 1230, 56, 20, 20 };
};
