#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black fluted skirt with a brushed gold cap and a black pointer line.
class MhKnob : public juce::Component
{
public:
    MhKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool big);
    ~MhKnob() override;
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

// Three-position chicken-head selector (BRITE / FULL / HI) bound to a choice parameter.
class MhSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhSelector (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;   // title and legends are on the rendered panel
    juce::Image film;       // Blender: three square cells stacked vertically (BRITE, FULL, HI), 2x
private:
    juce::StringArray labels;
    juce::String title;
    int selected = 1;
    juce::ParameterAttachment att;
    juce::Point<float> centre() const;
};

// Push button with a red LED (the amp's footswitch), bound to a bool parameter.
class MhFoot : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhFoot (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;
    juce::Image film;   // Blender push button: two square cells (up = off, pressed = on), 2x
private:
    juce::String title;
    bool on = true;
    juce::ParameterAttachment att;
};

// Ivory rocker in a black bezel (two-way choice; top half down = first choice).
class MhRocker : public juce::Component, public juce::SettableTooltipClient
{
public:
    MhRocker (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& title);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool printed = false;
private:
    juce::StringArray labels;
    juce::String title;
    int selected = 0;
    juce::ParameterAttachment att;
};

// M4H4FF4Y's front: its gold plate, the whole width.
class MahaffayFace : public AmpFace
{
public:
    MahaffayFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 240; }
private:
    void paintPilot (juce::Graphics&);
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;
    float driveLv = 0;
    juce::Image panelImg;   // the front rendered in Blender (2x), if present
    MhKnob gain, volume, tone;
    MhSelector gainSw;
    MhFoot foot;
    MhRocker outSel;
    juce::Rectangle<int> brandRect, jackRect, ledRect;
};
