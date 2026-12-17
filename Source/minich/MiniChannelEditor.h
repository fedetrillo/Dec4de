#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "MiniChannelProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// A knob of the faceplate: an invisible slider over a Blender film strip (blender/minich.py, MODE=parts).
class McKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    McKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    void setFilmStrip (juce::Image strip, int frames) { film = std::move (strip); filmFrames = frames; repaint(); }
    juce::Slider slider;
private:
    juce::Image film;
    int filmFrames = 0;
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// The channel fader: a vertical slider over a film strip of the cap along its slot.
class McFader : public juce::Component, public juce::SettableTooltipClient
{
public:
    McFader (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFilmStrip (juce::Image strip, int frames) { film = std::move (strip); filmFrames = frames; repaint(); }
    juce::Slider slider;
private:
    juce::Image film;
    int filmFrames = 0;
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override {}
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A slide switch with 2 or 3 positions (choice / bool parameter): click a position to move the lever.
class McSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    McSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int positions, bool invert = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setFilmStrip (juce::Image strip) { film = std::move (strip); repaint(); }
    int selected = 0;
private:
    int n;
    bool inv;
    juce::Image film;
    juce::ParameterAttachment att;
};

class MiniChannelEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MiniChannelEditor (MiniChannelProcessor&);
    ~MiniChannelEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintDeck (juce::Graphics&);
    void refreshPresetBox();
    void setTransport (int t);
    juce::Rectangle<int> P (int x1, int y1, int x2, int y2) const;   // render px (2x) -> editor
    int transport() const;

    MiniChannelProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image panelImg, keysDown, ledOn, hubImg[2];

    MiniKnob inKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    McKnob trim, pan, high, low, pitch, wow, flutter, hiss, age;
    McFader fader;
    McSwitch inSel, dbx, monitor;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, grRect, drawer;
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);

    float inLv = 0, outLv = 0, grLv = 0, vuPos = 0, vuVel = 0;
    double reelAngle[2] { 0, 0 }, counter = 127.0;
    double lastTick = 0;
    juce::String shownName;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MiniChannelEditor)
};
