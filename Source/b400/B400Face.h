#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Input jacks in the brand box (printed on the rendered panel): DISTORTION 1 / 2, NORMAL 1 / 2, FOOTSWITCH.
// Click a jack to plug into it (that channel, HIGH = 1 / LOW = 2); shift-click the other
// channel's jack to use both. The FOOTSWITCH jack engages the harmonics circuit. Plugged jacks get a ring.
class B400Strip : public juce::Component, public juce::SettableTooltipClient
{
public:
    B400Strip (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> jack (int ch, int idx) const;   // ch 0 = distortion, 1 = normal, 2 = footswitch
    int channel = 1, jackSel = 0;
    bool foot = true;
    juce::ParameterAttachment chAtt, jackAtt, footAtt;
};

// The black faceplate: two channels, the six-band equalizer, the input jacks, and the lamp, which switches the amp off in the suites.
class B400Face : public AmpFace
{
public:
    static constexpr int kWidth = 1230;      // the plugin's own size
    B400Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 450; }
private:
    juce::Image tolex, panelImg;   // panelImg: the faceplate rendered in Blender (blender/bass-originales/b4ss_front.py), 2x
    LampSwitch active;
    FaceKnob vol1, slope, level, harm, vol2, treble, middle, bass;
    std::array<std::unique_ptr<FaceKnob>, 6> bands;
    B400Strip strip;
    std::atomic<float> *pChannel, *pFoot;
    juce::Rectangle<int> panel, boxBrand;
    juce::Rectangle<float> lamp;
    bool lit = true;
};
