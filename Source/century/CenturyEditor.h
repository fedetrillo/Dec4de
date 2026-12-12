#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CenturyProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// HIGH GAIN / LOW GAIN input jacks (printed on the rendered panel): click a jack to plug into it; the plugged one gets a ring.
class InputJacks : public juce::Component
{
public:
    explicit InputJacks (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> jack (int i) const;
    int selected = 0;
    juce::ParameterAttachment att;
};

// Live response of the LOW / PARAMID / FREQUENCY / HIGH section.
class EqCurve : public juce::Component
{
public:
    explicit EqCurve (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    bool refresh();   // true if the curve changed
private:
    std::atomic<float> *low, *mid, *freq, *high;
    float last[4] { -1, -1, -1, -1 };
};

// Horizontal gain-reduction meter for the compressor card.
class GrMeter : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setDb (float d) { if (std::abs (d - db) > 0.05f) { db = d; repaint(); } }
private:
    float db = 0.0f;
};

class CenturyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CenturyEditor (CenturyProcessor&);
    ~CenturyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    void refreshPresetBox();

    CenturyProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex, panelImg;   // panelImg: the faceplate rendered in Blender (blender/bass-originales/c3ntury_front.py), 2x

    // top bar
    MiniKnob inKnob, thrKnob, outKnob;
    juce::ToggleButton hqToggle, gateToggle, limitToggle, powerToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt, powerAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // faceplate
    InputJacks jacks;
    FaceKnob pre, sat, low, paramid, freq, high, post;
    EqCurve curve;

    // deck
    juce::ToggleButton octToggle, fuzzToggle, compToggle, blendToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment octAtt, fuzzAtt, compAtt, blendAtt, cabAtt;
    Segmented octPos, fuzzRoute, cabType;
    MiniKnob lowCut, highCut, down1, up, dry, fzDrive, fzGate, fzStab, fzMix, squeeze, attack, blend, xover;
    GrMeter grMeter;
    juce::TextButton irButton { "LOAD IR..." };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, panel, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> secInput, secGain, secEq, secPost, secBrand, ledRect, outJacks;
    juce::Rectangle<int> cOct, cFuzz, cComp, cBlend, cCab, irNameRect, grLabel;
    float inLv = 0, outLv = 0, grLv = 0, compLv = 0;

    // advanced drawer (ui/AdvancedPanel.h): vertical ADVANCED tab right of the strip, drawer under the window
    static constexpr int kBaseW = 1230, kBaseH = 530, kDrawerH = 438;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    juce::Rectangle<int> drawer;
    bool advOpen = false;
    void setAdvanced (bool open);

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the faceplate

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CenturyEditor)
};
