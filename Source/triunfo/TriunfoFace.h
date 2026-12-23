#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Pale grey knob with a bronze dome and an arrow on it.
class TfKnob : public juce::Component
{
public:
    TfKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~TfKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// One of the two jacks: the plug shows while the guitar goes there, and a click moves it.
class TfJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    TfJack (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int number);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0; const int number;
    juce::ParameterAttachment att;
};

// TR1UNF0 3D's front: a gold plate let into grey woven vinyl, five knobs, a red jewel that is POWER too.
class TriunfoFace : public AmpFace
{
public:
    TriunfoFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~TriunfoFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    int height() const override { return 320; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the supply, in volts: the jewel follows it
    juce::Image panelImg, litImg;            // the front rendered in Blender (2x), everything off and everything on
    juce::OwnedArray<TfKnob> knobs;          // VOLUME, TONE, REVERB VOLUME, SPEED, DEPTH
    juce::OwnedArray<TfJack> jacks;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    float glow = -1.0f;
    LampSwitch power;
    const juce::Rectangle<int> jewel { 1152, 128, 80, 80 };
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
};
