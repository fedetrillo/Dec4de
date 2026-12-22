#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Flat silver cap with a black line, on a black body.
class CmKnob : public juce::Component
{
public:
    CmKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::Colour ink);
    ~CmKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::Colour ink;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// One of the lit keys. It shows the piece of the "all lit" render under it while its parameter is on.
class CmKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    CmKey (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// The jack of one input: the plug shows while the guitar goes there, and a click moves it.
class CmJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    CmJack (juce::AudioProcessorValueTreeState&, const juce::String& channelId, int channel);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0, channel;
    juce::ParameterAttachment att;
};

// C0MM4NDER's front: light upper half, black strip, red frame, lit keys and the magic band.
class CommanderFace : public AmpFace
{
public:
    CommanderFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~CommanderFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the high tension, in volts: the magic band fades with it
    juce::Image panelImg;                    // the front rendered in Blender (2x)
    juce::OwnedArray<CmKnob> knobs;
    juce::OwnedArray<CmKey> keys;
    CmJack jackI, jackII;
    juce::TextButton syncBtn { "SYNC" }, phaseBtn { "PHASE" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt, phaseAtt;
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
    static juce::Rectangle<int> jackRect (int i) { return { 100 - 30, (i == 0 ? 99 : 211) - 28, 60, 60 }; }     // a little low, for the plug's shadow
    const juce::Rectangle<int> eye { 606, 88, 138, 20 };
};
