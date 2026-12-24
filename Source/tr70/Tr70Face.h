#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Knurled black body with a turned aluminium cap and a black line. With `steps` it is the three-way REVERB selector.
class TrKnob : public juce::Component
{
public:
    TrKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool selector = false);
    ~TrKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    const bool steps;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A bat-handle switch. It shows the piece of the "all on" render under it while its parameter is on.
class TrToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    TrToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;
    juce::Image on3d;                                    // the whole "all on" render
    bool on = false;
private:
    juce::Image up;
    juce::ParameterAttachment att;
};

// One of the four jacks: the plug shows while the guitar goes there, and a click moves it.
class TrJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    TrJack (juce::AudioProcessorValueTreeState&, const juce::String& channelId, const juce::String& lowId, int channel, bool low);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0;
    bool lowOn = false;
    const int channel;
    const bool low;
    juce::ParameterAttachment chAtt, lowAtt;
};

// C4MER4N0 S3V3N7Y's front: brushed aluminium in black vinyl, two channels, the reverb and the Sferasound.
class Tr70Face : public AmpFace
{
public:
    Tr70Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the high side of the supply, in volts: the pilot fades with it
    juce::Image panelImg, onImg;             // the front rendered in Blender (2x), with everything off and on
    juce::OwnedArray<TrKnob> knobs;
    juce::OwnedArray<TrToggle> toggles;
    juce::OwnedArray<TrJack> jacks;
    float glow = 0.0f;
    static constexpr int kSend = 9;          // the selector, among the knobs
    const juce::Rectangle<int> lamp { 1144, 176, 32, 32 };
};
