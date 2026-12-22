#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Square latching push switch of the Ace's front panel (in = pressed).
class AcePush : public juce::Button
{
public:
    AcePush() : juce::Button ("push") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool imageMode = false;   // the editor draws the rendered cap; this only takes the clicks
};

// Invisible slider over a rendered film strip: the editor draws the frame, this takes the drags.
class FilmSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    void paint (juce::Graphics&) override {}
};

// The R0CK 4CE: black box with the logo and the model selector on its lid, and the front panel of each model, rendered
// in Blender (Resources/rockace, 2x): panel, VOLUME and LID strips, push caps, LED. The LED follows `drive`, the
// detector of the compressor. LID and the cab it works on are the shared ones.
class RockAceFace : public AmpFace
{
public:
    RockAceFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 400; }
private:
    juce::Colour panelColour() const;
    void loadImages (int model);
    int model() const { return (int) apvts.getRawParameterValue (prefix + "model")->load(); }

    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    Segmented modelSel;
    AcePush distBtn, heavyBtn;
    juce::AudioProcessorValueTreeState::ButtonAttachment distAtt, heavyAtt;
    FilmSlider volume, lid;
    juce::AudioProcessorValueTreeState::SliderAttachment volAtt, lidAtt;
    juce::Image panelImg, volImg, lidImg, upImg, downImg, ledImg;
    int imgModel = -1, shownModel = -1;
    juce::Rectangle<int> unit, lidArea, ledRect;
    juce::Rectangle<float> panelF, volF, lidF, btnLF, btnRF, ledF;
    float lastVol = -1.0f, lastLid = -1.0f, lastLed = -1.0f, ledLv = 0;
    bool lastDist = false, lastHeavy = false;
};
