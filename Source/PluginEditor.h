#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class DecadeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DecadeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

class DecadeOctEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DecadeOctEditor (DecadeOctProcessor&);
    ~DecadeOctEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    Knob& addKnob (const juce::String& paramId, const juce::String& text);

    DecadeOctProcessor& proc;
    DecadeLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;

    juce::ToggleButton satButton { "SATURATION" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> satAtt;
    juce::ComboBox posBox, cabBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> posAtt, cabAtt;
    juce::Label posLabel, cabLabel, irLabel;
    juce::TextButton irButton { "Cargar IR..." };
    std::unique_ptr<juce::FileChooser> chooser;

    float meter = 0.0f, octMeter = 0.0f;
    juce::Rectangle<int> ampArea, octArea, roomArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctEditor)
};
