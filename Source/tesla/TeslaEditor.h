#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "TeslaProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// T3SL4 editor (provisional, drawn in code): the coil on the left with arcs that follow the signal,
// the interrupter's front panel on the right.
class TeslaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TeslaEditor (TeslaProcessor&);
    ~TeslaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintCoil (juce::Graphics&);
    void paintPanel (juce::Graphics&);
    void refreshPresetBox();
    int mode() const { return juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("mode")->load()); }

    TeslaProcessor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    Segmented modeSel, mainsSel;
    FaceKnob power, onTime, bps, track, dyn, arc, bias, gap, distance, mix;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> cCab, irNameRect;

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, coilArea, panel, logoSlot, inMeter, outMeter, grRect, cRoom, cInfo, drawer, modeRect, ledRect;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, sparkLv = 0;
    int lastMode = -1;
    juce::Random rng;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TeslaEditor)
};
