#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black bakelite knob: a Blender film strip (square cells stacked vertically, 2x) with its value under it.
class SbKnob : public juce::Component
{
public:
    SbKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& strip);
    ~SbKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::Image film;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Steel bat toggle. `invert`: lever up = parameter off.
class SbToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    SbToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& film, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Image film;       // two square cells: down, up
    bool on = false, invert;
    juce::ParameterAttachment att;
};

// S1B3R14's front: olive hammered paint, white stencil, and the valve behind its window.
class SiberiaFace : public AmpFace
{
public:
    SiberiaFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::Image panel, lit, knobFilm, toggleFilm;       // the whole front with the mains off, and on
    SbKnob volume, bass, lomid, himid, treble;
    SbToggle bright, standby, power;
    float warm = -1.0f, green = 0.0f;                   // the heater, 0 to 1; the two LEDs
};
