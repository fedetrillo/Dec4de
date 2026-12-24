#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CityProcessor.h"
#include "CityFace.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

class CityEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CityEditor (CityProcessor&);
    ~CityEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setParam (const char* id, float v);

    CityProcessor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    CityFace face;

    MiniKnob sag, roomMix, roomSize, ratDist, ratFilt, ratVol;
    juce::ToggleButton roomToggle, cabToggle, ratToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt, ratAtt;
    Segmented cabGuitar, cabBass, cabIr, ratMode;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> cRat, cPower, cRoom, cCab, irNameRect, guitarLabel, bassLabel;
    float inLv = 0, outLv = 0, grLv = 0;

    // advanced drawer (ui/AdvancedPanel.h): vertical ADVANCED tab right of the strip, drawer under the window
    static constexpr int kBaseW = 1230, kBaseH = 610, kDrawerH = 438;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    juce::Rectangle<int> drawer;
    bool advOpen = false;
    void setAdvanced (bool open);

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CityEditor)
};
