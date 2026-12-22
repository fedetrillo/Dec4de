#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"

// The square SATURATION / FUZZ buttons on the faceplate (click again = off).
class ModeButtons : public juce::Component
{
public:
    ModeButtons (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int mode = 0;
private:
    juce::Rectangle<int> buttonRect (int i) const;
    juce::ParameterAttachment att;
};

// DIC4DE's front: the faceplate rendered in Blender on black tolex, 1440 x 206. `prefix` goes before the
// parameter ids (empty in the plugin).
class DecadeFace : public juce::Component
{
public:
    static constexpr int kWidth = 1440, kHeight = 206;
    DecadeFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    int mode() const { return modeButtons.mode; }
    juce::Rectangle<int> lamp() const { return ledRect; }     // the POWER lamp printed on the plate
private:
    juce::Image tolex, panelImg;   // panelImg: blender/bass-originales/dic4de_front.py, 2x
    FaceKnob pre, post, low, mid, high;
    ModeButtons modeButtons;
    juce::Rectangle<int> panel, secBrand, ledRect;
};
