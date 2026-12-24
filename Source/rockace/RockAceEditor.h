#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "RockAceProcessor.h"
#include "RockAceFace.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class RockAceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RockAceEditor (RockAceProcessor&);
    ~RockAceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();

    RockAceProcessor& proc;
    DecadeLookAndFeel lnf;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    RockAceFace face;

    // strip
    MiniKnob sustain, tone, roomMix, roomSize, chRate, chDepth, chMix;
    juce::ToggleButton chorusToggle, stereoToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment chorusAtt, stereoAtt;
    Segmented cabSel;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;
    juce::ToggleButton compToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment compAtt;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> cComp, cCab, cRoom, cGuide, compMeter, drawer;

    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE and G2S7
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0, compLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockAceEditor)
};
