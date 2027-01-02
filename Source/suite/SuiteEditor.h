#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SuiteProcessor.h"
#include "AmpGallery.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"
#include "../ui/SuiteKit.h"
#include "../ui/Guide.h"

// The CAB menu: the amp's own speaker, every other one of the family by groups, and the user's IR.
class CabBox : public juce::Component
{
public:
    CabBox (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void setOwnSpeaker (int id);      // the amp's
    void setArrows (bool);             // without them the menu has more room
    void resized() override;
private:
    void step (int d);
    std::vector<int> order;           // speaker ids as the menu lists them
    juce::ComboBox box;
    juce::TextButton prev { "<" }, next { ">" };
    int current = 0, ownId = -1;
    juce::ParameterAttachment att;
};

// Everything in the window, laid out for 1320 points of width; SuiteEditor scales it.
class SuiteView : public juce::Component, private juce::Timer
{
public:
    explicit SuiteView (SuiteProcessor&);
    ~SuiteView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void setGallery (bool open);
    void setGuide (bool open);
    void showAmp();                      // the front, cards and presets of the amp that plays
    std::function<void()> onHeight;      // the ADVANCED drawer opened or closed
    SizeButton sizeBtn;

private:
    void timerCallback() override;
    void setAdvanced (bool open);
    int stageHeight() const;
    void fitHeight();
    void stepPreset (int d);

    SuiteProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 700 };

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    suite::Picker ampBar { "Previous amp", "Next amp", "Click for every amp" };
    suite::Title title;
    suite::CompareBar compare { proc.compare, &proc.match };
    suite::Original original;                        // "Inspired by" and the real amp
    AmpGallery gallery;
    GuideButton guideBtn;
    GuidePanel guide;
    int shown = -1;                                  // the amp on screen
    std::unique_ptr<AmpFace> face;                   // only the one on screen exists
    std::unique_ptr<MiniKnob> level;
    std::unique_ptr<AmpCards> cards;                 // the amp's own, or none

    MiniKnob boostKnob, drive, lid, roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    CabBox cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, ampRow, stage, logoSlot, inMeter, outMeter, grRect, cBoost, cLevel, cRoom, cCab, irNameRect;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuiteView)
};

class SuiteEditor : public suite::ScaledEditor
{
public:
    explicit SuiteEditor (SuiteProcessor& p) : ScaledEditor (p, p.apvts), view (p)
    {
        view.onHeight = [this] { viewResized(); };
        attach (view, &view.sizeBtn);
    }
    SuiteView view;
};
