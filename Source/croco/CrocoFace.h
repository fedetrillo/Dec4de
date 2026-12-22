#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black knob with a domed metal cap.
class CrKnob : public juce::Component
{
public:
    CrKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~CrKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A bat switch. It shows the piece of the "all on" render under it while its parameter is on.
class CrToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    CrToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// One of the two jacks: the plug shows while the guitar goes there, and a click moves it.
class CrJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    CrJack (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int number);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0; const int number;
    juce::ParameterAttachment att;
};

// CR0C0 5's front: a gold tray sunk into crocodile vinyl, square scales, a red jewel.
class CrocoFace : public AmpFace
{
public:
    CrocoFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~CrocoFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the supply, in volts: the jewel follows it
    juce::Image panelImg, litImg;            // the front rendered in Blender (2x), everything off and everything on
    juce::OwnedArray<CrKnob> knobs;          // VOLUME I, VOLUME II, TONE, SPEED, DEPTH
    juce::OwnedArray<CrToggle> toggles;      // TREMOLO, POWER
    juce::OwnedArray<CrJack> jacks;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    float glow = -1.0f;
    const juce::Rectangle<int> jewel { 1070, 80, 64, 64 };
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
};
