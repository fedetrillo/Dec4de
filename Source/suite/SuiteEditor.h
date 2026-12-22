#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SuiteProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// The row of amps under the top bar: click a name to play through that amp.
class AmpTabs : public juce::Component, public juce::TooltipClient
{
public:
    explicit AmpTabs (const SuiteConfig& c) : config (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void (int)> onSelect;
    void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { if (const int i = tabAt (e.x); i >= 0 && onSelect) onSelect (i); }
    void mouseMove (const juce::MouseEvent& e) override { if (const int i = tabAt (e.x); i != over) { over = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    juce::String getTooltip() override { return over >= 0 ? juce::String (config.amps[(size_t) over].blurb) : juce::String(); }
private:
    int tabWidth() const { return juce::jmin (170, getWidth() / juce::jmax (1, (int) config.amps.size())); }
    int tabAt (int x) const { const int i = x / juce::jmax (1, tabWidth()); return x >= 0 && i < (int) config.amps.size() ? i : -1; }
    const SuiteConfig& config;
    int selected = 0, over = -1;
};

// The CAB menu: the amp's own speaker, every other one of the family by groups, and the user's IR.
class CabBox : public juce::Component
{
public:
    CabBox (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void setOwnSpeaker (int id);      // the amp's
    void resized() override;
private:
    void step (int d);
    std::vector<int> order;           // speaker ids as the menu lists them
    juce::ComboBox box;
    juce::TextButton prev { "<" }, next { ">" };
    int current = 0, ownId = -1;
    juce::ParameterAttachment att;
};

class SuiteEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SuiteEditor (SuiteProcessor&);
    ~SuiteEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showAmp();
    void setAdvanced (bool open);
    void stepPreset (int d);

    SuiteProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 700 };

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    AmpTabs tabs;
    int shown = -1;                                  // the amp on screen
    std::unique_ptr<AmpFace> face;                   // only the one on screen exists
    std::unique_ptr<MiniKnob> level;
    std::unique_ptr<Segmented> extra;

    MiniKnob boostKnob, lid, roomMix, roomSize;
    juce::ToggleButton roomToggle, cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt;
    CabBox cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, tabBar, stage, logoSlot, inMeter, outMeter, grRect, cBoost, cLevel, cExtra, cRoom, cCab, irNameRect;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuiteEditor)
};
