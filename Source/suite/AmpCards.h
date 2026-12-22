#pragma once
#include "../ui/Common.h"

// The cards an amp adds to the strip under the fronts, between BOOST and AMP LEVEL.
class AmpCards : public juce::Component
{
public:
    virtual int width() const = 0;
    virtual void tick() {}          // from the editor's timer: dimmed controls
    const std::atomic<float>* supply = nullptr;    // the amp's supply, in volts; the editor fills these in
    const std::atomic<float>* gainReduction = nullptr;  // its compressor, dB
};

// The simplest one: a card with a title and one selector.
class SwitchCard : public AmpCards
{
public:
    SwitchCard (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, juce::String cardTitle, juce::StringArray labels, int cardWidth)
        : title (std::move (cardTitle)), w (cardWidth), selector (s, paramId, std::move (labels)) { addAndMakeVisible (selector); }
    int width() const override { return w; }
    void paint (juce::Graphics& g) override { paintCard (g, getLocalBounds(), title, true, false); }
    void resized() override { selector.setBounds (12, 58, getWidth() - 24, 30); }
private:
    juce::String title;
    int w;
    Segmented selector;
};
