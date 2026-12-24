#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// A setting on the screen: its name and its value. Drag it up and down, double click for its default; a list opens with a click.
class ScreenField : public juce::Component, public juce::SettableTooltipClient
{
public:
    ScreenField (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name, const juce::String& tip);
    ScreenField (const juce::String& name, const juce::String& tip, std::function<int()> get, std::function<void (int)> set, int lo, int hi);      // a number that is not a parameter
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void refresh();                                      // from the window's timer
private:
    bool isList() const { return dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr; }
    juce::RangedAudioParameter* param = nullptr; juce::String name, shown; std::function<int()> get; std::function<void (int)> set; int lo = 0, hi = 0; float start = 0.0f; bool dragged = false;
};

