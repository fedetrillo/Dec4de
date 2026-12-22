#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// A knob drawn from a Blender film strip (square cells stacked vertically, 2x). It only answers inside `grab`,
// so the bar in the middle of a double knob leaves the ring round it to the other half.
class BkKnob : public juce::Slider
{
public:
    BkKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& strip, float grabDiameter);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
private:
    juce::Image film;
    float grab;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The keys of the front. `invert`: pressed in = parameter off.
class BkKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    BkKey (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& film, bool invert);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Image film;       // two square cells: out, in
    bool on = false, invert;
    juce::ParameterAttachment att;
};

// B4SS K1NG: the front of a Dynacord Bass-King I. Input I on the left, input II on the right, the master in the middle.
class BassKingFace : public AmpFace
{
public:
    BassKingFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 330; }
private:
    int inputs() const;
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;
    juce::Image panel, ringStrip, barStrip, aluStrip;
    BkKnob echo1, vol1, treb1, bass1, treb2, bass2, echo2, vol2;       // the ring first, then what sits on it
    BkKnob master, mtreble, mbass;
    BkKey power, standby;
    Segmented inputSel;
    float needle = 0.0f;
    int shownInputs = -1;
    const juce::Rectangle<int> meterRect { 600, 57, 120, 37 };
};
