#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SynthProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Vertical slider with a printed 0-10 scale and its name underneath (the synth's ten sliders).
class SynthFader : public juce::Component
{
public:
    SynthFader (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setAccent (juce::Colour c) { accent = c; slider.getProperties().set ("accent", c.toString()); repaint(); slider.repaint(); }
    juce::Slider slider;
    juce::Rectangle<int> slotArea() const { return slot; }
private:
    juce::String label;
    juce::Colour accent { 0xffa48cff };
    juce::Rectangle<int> slot;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class SynthFaderLnf : public DecadeLookAndFeel
{
public:
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 13; }
};

// S1NT3 editor (provisional, drawn in code): the synth's panel with its ten sliders in four groups,
// a phosphor screen that draws the filter sweep, and the usual strip (model notes | CAB | ROOM | ADVANCED).
class SynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SynthEditor (SynthProcessor&);
    ~SynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    void paintScope (juce::Graphics&);
    void refreshPresetBox();
    bool bass() const { return proc.apvts.getRawParameterValue ("model")->load() > 0.5f; }
    juce::Colour accent() const { return bass() ? juce::Colour (0xff38c08f) : juce::Colour (0xffa48cff); }

    SynthProcessor& proc;
    DecadeLookAndFeel lnf;
    SynthFaderLnf faderLnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    Segmented modelSel;
    SynthFader trigger, sub, guitar, octave, square, attack, resonance, start, stop, rate;
    FaceKnob squelch;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> cCab, irNameRect;

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::Rectangle<int> topBar, stage, panel, logoRect, scope, ledRect, inMeter, outMeter, grRect, cRoom, cInfo, drawer, modelRect;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, ledLv = 0;
    int lastTriggers = 0;
    bool lastBass = false;
    static constexpr int kHist = 220;
    float hist[kHist] {}, vcaHist[kHist] {};
    int histPos = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};
