#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Ps41Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black pointer knob drawn from the Blender filmstrip; legends are on the rendered plate.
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

class Ps41Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Ps41Editor (Ps41Processor&);
    ~Ps41Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    juce::Rectangle<float> lampRect() const;
    void setParam (const char* id, float v);

    Ps41Processor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    std::unique_ptr<Ps41Knob> knobs[Ps41Processor::kNumKnobs];

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, panel, leftArea, brandRect, knobArea, lampArea, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> cRoom;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0, driveLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ps41Editor)
};
