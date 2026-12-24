#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// One switch of the eight-way voicing bank: a lever that sits up when on.
class DipLever : public juce::Button
{
public:
    DipLever() : juce::Button ("dip") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override {}      // the front draws the rendered lever; this only takes the clicks
};

// Invisible slider over a rendered film strip: the front draws the frame, this takes the drags.
class FilmSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    void paint (juce::Graphics&) override {}
};

// The faceplate: four knobs, the input voicing, the eight voicing switches and the DRIVE lamp, on `drive`.
class SansFace : public AmpFace
{
public:
    SansFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 444; }
    std::function<void()> onSwitch;      // one of the eight moved
private:
    juce::Image tolex;
    Segmented inputSel;
    FilmSlider level, high, presence, drv;
    FilmSlider* const knobs[4] { &level, &high, &presence, &drv };
    juce::AudioProcessorValueTreeState::SliderAttachment levelAtt, highAtt, presAtt, driveAtt;
    DipLever dips[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dipAtt[8];
    // the faceplate rendered in Blender (Resources/sans, 2x): levers off + dim legends, the same with levers on + bright legends,
    // and one 64-frame film strip per knob
    juce::Image panelImg, panelOnImg, knobImg[4];
    juce::Rectangle<int> body, dipRect, ledRect;
    juce::Rectangle<float> panelF, knobF[4];
    float lastKnob[4] { -1, -1, -1, -1 };
    float driveLv = 0;
};
