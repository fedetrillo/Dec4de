#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Ribbed aluminium knob with a black pointer.
class SuKnob : public juce::Component
{
public:
    SuKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~SuKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;       // what to print under the knob, instead of the number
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
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Chrome bat toggle bound to a bool parameter. invert: lever up = parameter off.
class SuToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    SuToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    juce::Image film;   // Blender: two square cells (up, down), 2x
private:
    bool on = false, invert;
    juce::ParameterAttachment att;
};

// SUPR3M's front: the aluminium panels of the SUPER 80 and the LUXOR 30, with the switch between them.
class SupremFace : public AmpFace
{
public:
    SupremFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    ~SupremFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 240; }
private:
    void paintLamps (juce::Graphics&);
    void showModel();
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;     // the high tension, in volts: the green lamp dips with it
    juce::Image panelImg[2];        // the two fronts rendered in Blender (2x), if present
    int shownModel = -1;
    SuKnob volume, bass, treble, hall, master, vibrato, tempo;
    SuToggle vibOn, standby, power;
    Segmented modelSel;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    struct SyncLnf : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } syncLnf;
    const juce::Rectangle<int> plate { 24, 14, 1272, 166 }, brandRect { 560, 192, 200, 30 }, lampRect { 994, 26, 132, 66 };
};
