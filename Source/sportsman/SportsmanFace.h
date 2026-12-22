#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black knurled skirt with an aluminium cap and a white pointer.
class SpKnob : public juce::Component
{
public:
    SpKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~SpKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames);   // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        bool film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::Image film;
    int filmFrames = 0;
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The HIGH and LOW jacks of one channel. A plug shows only while the guitar goes to this channel;
// clicking a jack plugs into it (and moves the guitar here from the other channel).
class SpJacks : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpJacks (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& channelId, int channel);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (empty, plugged), 2x
    juce::Point<float> c[2];
private:
    int selected = 0, routed = 0, channel;
    juce::ParameterAttachment att, chAtt;
};

// Black rocker switch bound to a bool parameter.
class SpRocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpRocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (off, on), 2x
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// SP0RTSM4N's front: blue plate over a black strip with the jacks and rockers.
class SportsmanFace : public AmpFace
{
public:
    SportsmanFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 300; }
private:
    void paintLamps (juce::Graphics&);
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;             // the high tension, in volts: the power lamp dips with it
    juce::Image panelImg, lampFilm;         // the front rendered in Blender (2x), if present
    juce::OwnedArray<SpKnob> knobs;
    SpJacks stdJacks, fxJacks;
    SpRocker power, phase, standby, tremSw, revSw;
    const juce::Rectangle<int> brandRect { 531, 94, 274, 76 }, powerLamp { 733, 230, 64, 64 }, standbyLamp { 888, 230, 64, 64 };
};
