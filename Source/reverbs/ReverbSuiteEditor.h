#pragma once
#include "RoomFace.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/SuiteKit.h"

// Everything in the window, laid out for 1320 points of width; ReverbSuiteEditor scales it.
class ReverbSuiteView : public juce::Component, private juce::Timer
{
public:
    explicit ReverbSuiteView (ReverbSuiteProcessor&);
    ~ReverbSuiteView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onHeight;      // the ADVANCED drawer opened or closed
    SizeButton sizeBtn;

private:
    void timerCallback() override;
    void showMachine();
    void placeSprings();
    void machineMenu();
    void setAdvanced (bool open);

    ReverbSuiteProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 700 };
    MiniKnob inKnob, outKnob, lowCut, highCut, size, tailTone, wobble, clock, swirl, backLow, backHigh, backComp;
    MiniKnob weSize, weTone, weDrift, weHiss;
    MiniKnob modSize, drift, lows;
    MiniKnob tiles, ripple;
    juce::ToggleButton limitToggle, powerToggle, sendToggle, holdToggle, coilsToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment limitAtt, powerAtt, sendAtt, holdAtt, coilsAtt;
    juce::TextButton autoBtn { "AUTO" }, prevBtn { "<" }, nextBtn { ">" };
    juce::ComboBox presetBox; std::vector<int> presetOrder;
    suite::CompareBar compare { proc.compare, &proc.match };
    suite::Title title { "R3V3RB" };
    suite::Picker machineBar { "Previous machine", "Next machine", "Click for every machine" };
    std::array<std::unique_ptr<ReverbFace>, reverbs::kModels> faces;       // made when first shown
    int shown = -1;
    MiniKnob preDelay, tension, decay, kickAmt, width;
    EmSegmented dry, outMode;
    SpringWindow springs;
    juce::Rectangle<int> topBar, row, stage, inMeter, outMeter, grRect, cSprings, cKick, cTail, cChip, cBack, reduceRect, cDry, cOut;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    float inLv = 0, outLv = 0, grLv = 0, reduced = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbSuiteView)
};

class ReverbSuiteEditor : public suite::ScaledEditor
{
public:
    explicit ReverbSuiteEditor (ReverbSuiteProcessor& p) : ScaledEditor (p, p.apvts), view (p)
    {
        view.onHeight = [this] { viewResized(); };
        attach (view, &view.sizeBtn);
    }
    ReverbSuiteView view;
};
