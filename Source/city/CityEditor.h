#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CityProcessor.h"
#include "../ui/Common.h"

class CityEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CityEditor (CityProcessor&);
    ~CityEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    juce::Rectangle<float> jackRect (int col, int row) const;
    juce::Rectangle<float> toggleRect (int i) const;
    void setParam (const char* id, float v);

    CityProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex, cloth, brushed;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    FaceKnob normal, brilliant, bass, middle, treble, presence;

    MiniKnob sag, roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };

    juce::Rectangle<int> topBar, stage, clothRect, panel, jackArea, brandRect, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> cPower, cRoom, cCab, irNameRect;
    float inLv = 0, outLv = 0, grLv = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CityEditor)
};
