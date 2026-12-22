#pragma once

#include "../coliseum/ColiseumFace.h"      // ClKnob and ClSwitch: parts drawn from a film

// One of the two input jacks. A click plugs or unplugs the lead; the last one in cannot be left out, it moves to the other jack.
class FuJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    FuJack (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& film, int index);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Image film;
    int value = 0; const int index;       // value: 0 input 1, 1 input 2, 2 both
    juce::ParameterAttachment att;
};

// FUTUR4M4's front: a sunk black panel with gold print behind a chrome frame, in black leathercloth with gilt vents.
class FuturamaFace : public AmpFace
{
public:
    FuturamaFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void resized() override;
    int height() const override { return 300; }
private:
    juce::Image panel, knobFilm;
    ClKnob volume1, volume2, tone;
    ClSwitch power;
    FuJack input1, input2;
};
