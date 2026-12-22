#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// The front of the HON3Y: aqua plate over tolex, three knobs, and a lamp that follows the battery.
class HoneyFace : public AmpFace
{
public:
    static constexpr int kWidth = 1230;      // the plugin's own size
    HoneyFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 230; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    juce::Image tolex, panelImg;   // panelImg: the knob front rendered in Blender (blender/bass-originales/hon3y_front.py), 2x
    FaceKnob drive, tone, volume;
    juce::Rectangle<int> body, controlPlate, brandRect, ledRect;
};

// a little 9 V cell with its charge and voltage
void paintBatteryGauge (juce::Graphics&, juce::Rectangle<float>, float volts);
