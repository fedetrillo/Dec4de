#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "B115Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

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

class B115Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B115Editor (B115Processor&);
    ~B115Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintFront (juce::Graphics&);
    void paintRocker (juce::Graphics&, juce::Rectangle<float>, bool on, const juce::String& label);
    void setParam (const char* id, float v);
    bool isOn (const char* id) const { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; }

    B115Processor& proc;
    DecadeLookAndFeel lnf;
    juce::Image brushed, grille;
    // front panel rendered in Blender (Resources/b115, 2x): the plate with its print, and the parts that change
    juce::Image panelImg, rockLoOn, rockHiOn, jewelOff;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    std::unique_ptr<B115Knob> knobs[B115Processor::kNumKnobs];

    // compressor (first in the chain)
    MiniKnob cThr, cRatio, cAtt, cRel, cKnee, cHpf, cMakeup, cMix;
    juce::ToggleButton compToggle, autoRelToggle, autoMkToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment compAtt, autoRelAtt, autoMkAtt, cabAtt;
    Segmented compDetect, cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, panel, grilleBand, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> jackBox, ultraBox, mainBox, eqBox, nameBox, cComp, cCab, irNameRect, compGrRect;
    juce::Rectangle<float> rockerLo, rockerHi, jewel;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, R0CK 4CE...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    juce::Rectangle<int> drawer;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0, compLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (B115Editor)
};
