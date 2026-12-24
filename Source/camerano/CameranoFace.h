#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black knob with a silver ring and a white mark.
class CaKnob : public juce::Component
{
public:
    CaKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~CaKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A slide switch, a tab or a footswitch. It shows the piece of the "all on" render under it while its parameter is on.
class CaSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    CaSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// One of the four jacks: the plug shows while the guitar goes there, and a click moves it.
class CaJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    CaJack (juce::AudioProcessorValueTreeState&, const juce::String& prefix, int channel, bool low);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    int routed = 0, channel; bool lowNow = false, low;
    juce::ParameterAttachment att, lowAtt;
};

// C4MER4N0's front: purple plate, white print, two green lamps, organ tabs and the footswitch.
class CameranoFace : public AmpFace
{
public:
    CameranoFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~CameranoFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the supply, in volts: the lamps dip a little with it
    juce::Image panelImg, litImg;            // the front rendered in Blender (2x), everything off and everything on
    juce::OwnedArray<CaKnob> knobs;
    juce::OwnedArray<CaSwitch> switches;
    juce::OwnedArray<CaJack> jacks;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    float glow = -1.0f;
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
};
