#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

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

// The aluminium front: the four inputs (click a jack to plug in or out), six knobs and the lamp, which switches the amp off.
class CityFace : public AmpFace
{
public:
    static constexpr int kWidth = 1230;      // the plugin's own size
    CityFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 330; }
private:
    juce::Rectangle<float> jackRect (int col, int row) const;
    int jack() const { return (int) apvts.getRawParameterValue (prefix + "jack")->load(); }
    bool atten() const { return apvts.getRawParameterValue (prefix + "atten")->load() > 0.5f; }
    void setParam (const char* id, float v);

    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    LampSwitch active;
    juce::Image panelImg;   // faceplate rendered in Blender (blender/bass-originales/city_front.py), 2x
    CityKnob normal, brilliant, bass, middle, treble, presence;
    juce::Rectangle<int> panel, jackArea;
    juce::Rectangle<float> lamp;
    int shownJacks = -1;
};
