#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace zurra
{
// Paleta de la serie ZURR4
namespace col
{
    const juce::Colour bar     (0xff17191d);
    const juce::Colour barLine (0xff26292e);
    const juce::Colour panel   (0xff1b1d21);
    const juce::Colour panelBd (0xff2c2f35);
    const juce::Colour plate   (0xff181818);
    const juce::Colour plateBd (0xffd6d8dc);
    const juce::Colour screen  (0xff202125);
    const juce::Colour grid    (0xff2d2f34);
    const juce::Colour text    (0xffeceef2);
    const juce::Colour label   (0xffc9ccd2);
    const juce::Colour dim     (0xff868a93);
    const juce::Colour blue    (0xff4ea4f2);
    const juce::Colour amber   (0xffe9a43b);
    const juce::Colour red     (0xffff4b4b);
    const juce::Colour track   (0xff33363c);
}

struct Fonts
{
    Fonts();
    juce::Typeface::Ptr anton, medium, semibold;
    juce::Font logo (float h) const;
    juce::Font label (float h, float kerning = 0.18f) const;
    juce::Font value (float h) const;
};

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::SharedResourcePointer<Fonts> fonts;
};

class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (DenoiseProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    float freqToX (float f, float w) const;
    DenoiseProcessor& proc;
    juce::SharedResourcePointer<Fonts> fonts;
};

// Toda la interfaz se dibuja a tamaño fijo y el editor la escala
class Content : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1280, H = 680;
    explicit Content (DenoiseProcessor&);
    ~Content() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupSlider (juce::Slider&, const juce::String& id, bool big,
                      std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>&);
    void drawKnobCaption (juce::Graphics&, const juce::Slider&, const juce::String& name,
                          const juce::String& value, bool big);
    float averageReductionDb() const;

    DenoiseProcessor& proc;
    LookAndFeel lnf;
    juce::SharedResourcePointer<Fonts> fonts;
    SpectrumView spectrum;
    juce::Image tolex;
    std::unique_ptr<juce::Drawable> logo;

    juce::Slider reduction, threshold, smoothing, tones, output;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aRed, aThr, aSmo, aTon, aOut;
    juce::TextButton learnButton, clearButton;
    juce::ToggleButton deltaToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aLearn, aDelta;

    float pulse = 0.0f, pulsePhase = 0.0f;
};
} // namespace zurra

class DenoiseEditor : public juce::AudioProcessorEditor
{
public:
    explicit DenoiseEditor (DenoiseProcessor&);
    void resized() override;
private:
    zurra::Content content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DenoiseEditor)
};
