#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Ivory knob with an aluminium cap and a black dot on its shoulder. The same film serves both sizes; the knob drawn in
// the panel under it is only there for its shadow.
class GdKnob : public juce::Component
{
public:
    GdKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int size, bool valueBeside);
    ~GdKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (0, 0, size, size); }
    void placeAt (int cx, int cy);
    std::function<juce::String (double)> valueText;      // what to print next to the knob, instead of the number
    juce::Image film;                                    // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
    void setDimmed (bool d) { if (d != dimmed) { dimmed = d; repaint(); } }      // its input is not in use
private:
    bool dimmed = false;
    const int size; const bool beside;
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// One of the four jacks: a click plugs the guitar in or pulls it out, whatever the others do.
class GdJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    GdJack (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image plugged;
private:
    bool in = false;
    juce::ParameterAttachment att;
};

// G0LD 100's front: a pale gold plate in a hammered case, four channels, three masters in a column, a white rocker and two lamps.
class Gold100Face : public AmpFace
{
public:
    Gold100Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    int height() const override { return 400; }
private:
    static constexpr int kChannels = 4;
    bool overPower (juce::Point<int> p) const { return rocker.contains (p) || pilot.contains (p); }
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;              // the 75 V, which the pilot follows
    juce::Image panelImg, litImg, pilotImg, overImg;      // the front rendered in Blender (2x), everything off and everything on
    juce::OwnedArray<GdKnob> volumes, tones, masters;     // masters: TREBLE, BASS, VOLUME
    juce::OwnedArray<GdJack> jacks;
    float glow = -1.0f, red = 0.0f;
    LampSwitch power;
    const juce::Rectangle<int> rocker { 1098, 90, 64, 128 }, pilot { 1196, 92, 60, 60 }, over { 1196, 162, 60, 60 };
};
