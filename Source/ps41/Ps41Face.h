#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"
#include "Ps41Params.h"

// A knob of the rendered front: one frame of the film strip, its value under it on hover.
class Ps41Knob : public juce::Component
{
public:
    Ps41Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~Ps41Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    juce::Slider slider;
    int knobDiameter = 96;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    bool hover = false;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The two-unit rack front: eight knobs, the ACTIVE lamp (click it to switch the preamp off) and the DRIVE lamp, on `drive`.
class Ps41Face : public AmpFace
{
public:
    static constexpr int kWidth = 1118;      // with the same margin on both sides
    Ps41Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 320; }
private:
    LampSwitch active;
    std::unique_ptr<Ps41Knob> knobs[ps41kit::kNumKnobs];
    juce::Rectangle<int> panel;
    juce::Rectangle<float> lamp;
    float driveLv = 0;
};
