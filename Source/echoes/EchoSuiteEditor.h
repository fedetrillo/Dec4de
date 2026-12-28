#pragma once
#include "EchoFaces.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/SuiteKit.h"

// Everything in the window, laid out for 1320 points of width; EchoSuiteEditor scales it.
class EchoSuiteView : public juce::Component, private juce::Timer
{
public:
    explicit EchoSuiteView (EchoSuiteProcessor&);
    ~EchoSuiteView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onHeight;      // the ADVANCED drawer opened or closed
    SizeButton sizeBtn;

private:
    void timerCallback() override;
    void showMachine();
    void machineMenu();
    void setAdvanced (bool open);

    EchoSuiteProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 700 };
    MiniKnob inKnob, outKnob, lowCut, highCut;
    juce::ToggleButton limitToggle, syncToggle, sendToggle, motorToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment limitAtt, syncAtt, sendAtt, motorAtt;
    juce::TextButton autoBtn { "AUTO" }, prevBtn { "<" }, nextBtn { ">" };
    juce::ComboBox presetBox; std::vector<int> presetOrder;
    suite::CompareBar compare { proc.compare, &proc.match };
    suite::Title title { "3CH0" };
    suite::Picker machineBar { "Previous machine", "Next machine", "Click for every machine" };
    std::array<std::unique_ptr<EchoFace>, echoes::kModels> faces;       // made when first shown
    int shown = -1;
    EmSegmented division, length, dry, outMini, outMode, in2, tapeModel;
    MiniKnob wow, wear, hiss;
    juce::Rectangle<int> topBar, row, stage, inMeter, outMeter, grRect, cTime, cTape, cOut, cIn2;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    float inLv = 0, outLv = 0, grLv = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoSuiteView)
};

class EchoSuiteEditor : public suite::ScaledEditor
{
public:
    explicit EchoSuiteEditor (EchoSuiteProcessor& p) : ScaledEditor (p, p.apvts), view (p)
    {
        view.onHeight = [this] { viewResized(); };
        attach (view, &view.sizeBtn);
    }
    EchoSuiteView view;
};
