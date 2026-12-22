#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Invisible slider over the rendered knob film strip: the editor draws the frame, this takes the drags.
class Tube2Knob : public juce::Slider
{
public:
    Tube2Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id)
        : att (s, id, *this)
    {
        setSliderStyle (RotaryHorizontalVerticalDrag);
        setTextBoxStyle (NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        if (auto* prm = s.getParameter (id))
            setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    void paint (juce::Graphics&) override {}
private:
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The front of the TUB3 II: steel panel rendered in Blender (Resources/tube2, 2x) with a knob film strip on
// top, the valve window (it glows with `drive`, the output level) and the channels, switched on their names.
class Tube2Face : public AmpFace
{
public:
    Tube2Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 244; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
private:
    void paintValve (juce::Graphics&, juce::Rectangle<float>);
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    Tube2Knob vol1, gain2, vol2, gain3, voice3, vol3, bass, mid, treble, master;
    juce::Image tolex, panelImg, knobImg;
    juce::Rectangle<float> panelF;
    juce::Rectangle<int> body, controlPlate, valveRect, headRect[4], ledRect[3];
    float outLv = 0;
    int shownCh = -1;
};
