#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"
#include "B115Params.h"

// 70s combo knob: knurled black skirt, chrome ring, black cap with machined rings and a white dot.
class B115Knob : public juce::Component
{
public:
    B115Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool eqScale);
    ~B115Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    juce::Slider slider;
    int knobDiameter = 90;
    juce::String freq;     // printed above an EQ knob
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        // film strip rendered in Blender (Resources/b115/knob_strip.jpg): 96 frames of 240 x 240 (2x), edge faded into the panel
        static const juce::Image& strip();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    bool eq = false, hover = false;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The aluminium control panel: GAIN, four-band equalizer, VOLUME, the two ULTRA rockers and the jewel, which switches the preamp off.
class B115Face : public AmpFace
{
public:
    B115Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 290; }
private:
    // rendered in Blender (Resources/b115, 2x): the plate with its print, and the parts that change
    juce::Image panelImg, rockLoOn, rockHiOn, jewelOff;
    LampSwitch active;
    std::unique_ptr<B115Knob> knobs[b115kit::kNumKnobs];
    juce::RangedAudioParameter &ultraLo, &ultraHi;
    juce::Rectangle<float> rockerLo, rockerHi, jewel;
    int shown = -1;
};
