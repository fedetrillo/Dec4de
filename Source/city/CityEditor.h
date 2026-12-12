#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CityProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black bakelite pointer knob, as on the 70s head: no printed scale, just a dot at zero.
class CityKnob : public juce::Component
{
public:
    CityKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~CityKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void setFilmStrip (juce::Image strip, int frames);   // rendered knob (vertical strip, 2x cells)
    juce::Slider slider;
    int knobDiameter = 96;
private:
    juce::Image film;
    int filmFrames = 0;
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::String label;
    bool hover = false;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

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
    juce::Rectangle<float> toggleRect() const;
    void setParam (const char* id, float v);

    CityProcessor& proc;
    DecadeLookAndFeel lnf;
    juce::Image tolex, cloth, panelImg;   // panelImg: faceplate rendered in Blender (blender/bass-originales/city_front.py), 2x

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    CityKnob normal, brilliant, bass, middle, treble, presence;

    MiniKnob sag, roomMix, roomSize, ratDist, ratFilt, ratVol;
    juce::ToggleButton roomToggle, cabToggle, ratToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt, cabAtt, ratAtt;
    Segmented cabGuitar, cabBass, cabIr, ratMode;
    juce::TextButton irButton { "LOAD IR" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, stage, clothRect, panel, jackArea, brandRect, knobArea, bypassArea, logoSlot, inMeter, outMeter, grRect;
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
