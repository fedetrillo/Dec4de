#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black skirt with a silver cap; the black arrow on the cap and the white line on the skirt point at the setting.
class ThKnob : public juce::Component
{
public:
    ThKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~ThKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames);   // Blender film strip (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        bool big = false, film = false;
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::Image film;
    int filmFrames = 0;
    juce::String label;
    bool big;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The two input jacks (HI / LO), bound to a choice parameter: click one to plug into it.
class ThJacks : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThJacks (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (empty, plugged), 2x
    juce::Point<float> c[2];
private:
    int selected = 0;
    juce::ParameterAttachment att;
};

// Chrome bat toggle bound to a bool parameter. invert: lever up = parameter off.
class ThToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image film;   // Blender: two square cells (up, down), 2x
private:
    bool on = false, invert;
    juce::ParameterAttachment att;
};

// THUND3R's front: white plate in blue tolex.
class ThunderFace : public AmpFace
{
public:
    ThunderFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 240; }
private:
    void paintPilot (juce::Graphics&);
    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float>& supply;     // the high tension, in volts: the pilot lamp dips with it
    juce::Image panelImg;           // the front rendered in Blender (2x), if present
    ThKnob volume, tone;
    ThJacks jacks;
    ThToggle standby, power;
    const juce::Rectangle<int> plate { 28, 20, 1264, 200 }, brandRect { 44, 28, 262, 58 }, ledRect { 1064, 58, 22, 22 };
};
