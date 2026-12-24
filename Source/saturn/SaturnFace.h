#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Fluted black knob with a spun aluminium cap.
class SaKnob : public juce::Component
{
public:
    SaKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~SaKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The power toggle or a footswitch. It shows the piece of the "all on" render under it while its parameter is on.
class SaSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    SaSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// One of the four jacks: the plug shows while the guitar goes there, and a click moves it.
class SaJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    SaJack (juce::AudioProcessorValueTreeState&, const juce::String& prefix, int channel, bool low);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0, channel; bool lowNow = false, low;
    juce::ParameterAttachment att, lowAtt;
};

// S4TURN 60's front: black panel with eleven knobs over the hexagon cloth, and the footswitch lying on it.
class SaturnFace : public AmpFace
{
public:
    SaturnFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~SaturnFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 320; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the supply, in volts: the pilot dips a little with it
    juce::Image panelImg, litImg;            // the front rendered in Blender (2x), everything off, and the lit pilot
    juce::OwnedArray<SaKnob> knobs;
    juce::OwnedArray<SaSwitch> switches;
    juce::OwnedArray<SaJack> jacks;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    const juce::Rectangle<int> pilot { 1236, 58, 52, 52 };
    float glow = -1.0f;
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
};
