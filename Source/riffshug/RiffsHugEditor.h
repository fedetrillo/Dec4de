#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "RiffsHugProcessor.h"
#include "../ui/Common.h"
#include "../ui/Tuner.h"

// RIFF'S HUG: the pedal format. Top bar: GATE + THRESHOLD and presets. Stage: the pedal rendered in
// Blender (Resources/riffshug), knobs as film strips, tone switch, footswitch and LED. Bottom bar:
// INPUT + AUTO, a mini tuner that opens a big one over the pedal, OUTPUT and the window size.
class RiffsHugEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RiffsHugEditor (RiffsHugProcessor&);
    ~RiffsHugEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // invisible controls over the rendered pedal: the editor draws them, these take the mouse
    struct FilmSlider : juce::Slider { using juce::Slider::Slider; void paint (juce::Graphics&) override {} };
    struct HitButton : juce::Button
    {
        HitButton() : juce::Button ("hit") { setClickingTogglesState (true); }
        void paintButton (juce::Graphics&, bool, bool) override {}
    };

private:
    void timerCallback() override;
    void refreshPresetBox();
    void setTunerOpen (bool open);

    RiffsHugProcessor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob;
    juce::ToggleButton gateToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    FilmSlider vol, sustain, tone;
    juce::AudioProcessorValueTreeState::SliderAttachment volAtt, susAtt, toneAtt;
    HitButton toneSwitch, footswitch;
    juce::AudioProcessorValueTreeState::ButtonAttachment toneSwAtt, footAtt;

    tuner::MiniTuner miniTuner;
    tuner::BigTuner bigTuner;
    tuner::Estimator estimator;
    double aRef = 440.0;

    juce::Image panelImg, toggleOffImg, ledOnImg, knobImg[3];
    juce::Rectangle<int> topBar, stage, bottomBar, inMeter, outMeter;
    juce::Rectangle<float> knobF[3];
    float lastKnob[3] { -1, -1, -1 };
    float inLv = 0, outLv = 0;
    int tunerTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RiffsHugEditor)
};
