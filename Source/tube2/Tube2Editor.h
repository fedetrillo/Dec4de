#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Tube2Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

class Tube2Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Tube2Editor (Tube2Processor&);
    ~Tube2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintBody (juce::Graphics&);
    void paintValve (juce::Graphics&, juce::Rectangle<float>);
    void refreshPresetBox();

    Tube2Processor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex;

    // top bar
    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    // body
    FaceKnob vol1, gain2, vol2, gain3, voice3, vol3, bass, mid, treble, master;

    // strip
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, body, controlPlate, brandRect, valveRect, logoSlot, inMeter, outMeter, presetArea, grRect;
    juce::Rectangle<int> groupRect[4], headRect[4], ledRect[3];
    juce::Rectangle<int> cRoom, cCab, irNameRect;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;
    int shownCh = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tube2Editor)
};
