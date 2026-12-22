#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "B115Processor.h"
#include "B115Face.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class B115Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B115Editor (B115Processor&);
    ~B115Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setParam (const char* id, float v);

    B115Processor& proc;
    DecadeLookAndFeel lnf;
    juce::Image grille;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    B115Face face;

    // compressor (first in the chain)
    MiniKnob cThr, cRatio, cAtt, cRel, cKnee, cHpf, cMakeup, cMix;
    juce::ToggleButton compToggle, autoRelToggle, autoMkToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment compAtt, autoRelAtt, autoMkAtt, cabAtt;
    Segmented compDetect, cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, grilleBand, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> cComp, cCab, irNameRect, compGrRect;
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
