#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// A pointer (VOLUME) or a wide knob with a cushion on top (TREBLE, BASS).
class AgKnob : public juce::Component
{
public:
    AgKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~AgKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// 4GUD0 Y GR4V3's front: a worn black panel in three boxes, BASS and NORMAL channel and the power switch, over the hexagon
// cloth. The jacks are where the guitar goes; with both channels in use a lead joins the second jack of BASS to NORMAL.
class AgudoFace : public AmpFace
{
public:
    AgudoFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 320; }
private:
    // one of the four jacks: the plug shows while it is in use
    class Jack : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> click;
        juce::Image plugged;
        bool in = false;
        void paint (juce::Graphics& g) override { if (in && plugged.isValid()) g.drawImage (plugged, getLocalBounds().toFloat()); }
        void mouseDown (const juce::MouseEvent&) override { if (click) click(); }
    };
    class Power : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> click;
        void mouseDown (const juce::MouseEvent&) override { if (click) click(); }
    };
    std::atomic<float>& supply;              // the supply, in volts: the jewel follows it
    juce::Image panelImg, litImg;            // the front rendered in Blender (2x), everything off and everything on
    juce::OwnedArray<AgKnob> knobs;          // VOLUME, TREBLE, BASS of BASS, the same of NORMAL
    juce::OwnedArray<Jack> jacks;            // 1 and 2 of BASS, 1 and 2 of NORMAL
    Power powerArea;
    int input = 0;                           // agudokit::Inputs
    juce::ParameterAttachment inputAtt;
    float glow = 0.0f;
    bool on = false;
    LampSwitch power;
    const juce::Rectangle<int> lever { 1146, 58, 52, 66 }, jewel { 1218, 54, 72, 72 };
};
