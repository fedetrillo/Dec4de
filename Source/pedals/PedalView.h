#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PedalDef.h"

// One rendered pedal bound to a slot's parameters, drawn from the 560 x 700 stage at any scale.
class PedalView : public juce::Component
{
public:
    PedalView (juce::AudioProcessorValueTreeState&, int slot, const PedalDef&, juce::Rectangle<float> part);
    void setTurn (float t);              // where its light is, or how much it sparks, from the window's timer
    static int widthFor (const PedalDef& d, int height) { return juce::roundToInt ((float) height * d.look.part.getWidth() / d.look.part.getHeight()); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    struct Film : juce::Slider { std::function<void()> moved; void paint (juce::Graphics&) override {} void valueChanged() override { if (moved) moved(); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (std::abs (w.deltaX) > std::abs (w.deltaY)) Component::mouseWheelMove (e, w); else juce::Slider::mouseWheelMove (e, w); } };      // sideways is for the board
    struct Hit : juce::Button { Hit() : juce::Button ("hit") { setClickingTogglesState (true); } std::function<void()> changed; void paintButton (juce::Graphics&, bool, bool) override {} void buttonStateChanged() override { if (changed) changed(); } };
    juce::Rectangle<float> place (juce::Rectangle<float> stage) const { return stage.translated (-part.getX(), -part.getY()) * scale; }
    const PedalDef& def; juce::Rectangle<float> part; float scale = 1.0f;     // part: what is seen of the stage
    juce::Image panel; std::vector<juce::Image> strips, pieces; juce::Image led, led2, spin, otherCap; float turned = 0.0f; juce::Random dice;
    bool between() const { const auto& l = def.look; return l.turns.second >= 0 && ! switches[l.levers[0].first]->getToggleState() && ! switches[l.levers[0].first + 1]->getToggleState(); }      // its two sounds take turns
    juce::Rectangle<float> knobArea (size_t) const;    // of the stage: where it is drawn, all its way if it is a slider
    juce::OwnedArray<Film> knobs; juce::OwnedArray<Hit> switches; Hit foot; juce::OwnedArray<Hit> places;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt; juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
};
