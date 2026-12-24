#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PedalProcessor.h"
#include "../ui/Common.h"
#include "../ui/SuiteKit.h"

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

// The board: five slots in series, left to right, each as wide as its pedal; when they do not fit the board scrolls sideways.
// Drag a pedal by its name bar, or by any part of it that is not a control, to move it; an empty slot offers the list.
// Laid out at one size; PedalEditor scales it.
class PedalWindow : public juce::Component, private juce::Timer
{
public:
    explicit PedalWindow (PedalProcessor&);
    ~PedalWindow() override { setLookAndFeel (nullptr); }
    SizeButton sizeBtn;
    void paint (juce::Graphics&) override;
    void resized() override;
    void openMenu (int slot, bool ofPresets = false) { if (ofPresets) slots[slot]->presetMenu(); else slots[slot]->menu(); }      // the pedals to choose from, or the presets of the one there
private:
    struct SlotView : juce::Component
    {
        SlotView (PedalWindow&, int); void paint (juce::Graphics&) override; void resized() override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
        void menu(); void presetMenu(); void showPreset(); void show (int type); void follow();
        PedalWindow& ed; int index, type = -1, downX = 0, atX = 0; bool dragging = false; std::unique_ptr<PedalView> view; juce::TextButton remove { "x" };
        suite::Picker presets { "This pedal's previous preset", "This pedal's next preset", "This pedal's own presets: the rest of the board stays as it is" }; int shown = -2; juce::String last;
    };
    void timerCallback() override; void showPreset(); void presetMenu(); void layBoard();
    PedalProcessor& proc; DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 600 };
    MiniKnob inKnob, thrKnob, outKnob; juce::ToggleButton gateToggle; juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt;
    juce::TextButton autoBtn { "AUTO" }; suite::Title title; suite::CompareBar compare { proc.compare, proc.config.fixed > 0 ? nullptr : &proc.match }; suite::Picker presets { "Previous preset", "Next preset", "Click for every preset" }; int shownPreset = -1;
    juce::Viewport board; juce::Component rail; juce::OwnedArray<SlotView> slots; int reveal = -1; std::unique_ptr<PedalView> single;
    juce::Rectangle<int> topBar, stage, bottomBar, inMeter, outMeter; float inLv = 0, outLv = 0; int dropAt = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalWindow)
};

class PedalEditor : public suite::ScaledEditor
{
public:
    explicit PedalEditor (PedalProcessor& p) : ScaledEditor (p, p.apvts), view (p) { attach (view, &view.sizeBtn); }
    PedalWindow view;
};
