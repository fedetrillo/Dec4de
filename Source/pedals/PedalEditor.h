#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PedalProcessor.h"
#include "../ui/Common.h"

// One rendered pedal bound to a slot's parameters, drawn from the 560 x 700 stage at any scale.
class PedalView : public juce::Component
{
public:
    PedalView (juce::AudioProcessorValueTreeState&, int slot, const PedalDef&, juce::Rectangle<float> part);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    struct Film : juce::Slider { std::function<void()> moved; void paint (juce::Graphics&) override {} void valueChanged() override { if (moved) moved(); } };
    struct Hit : juce::Button { Hit() : juce::Button ("hit") { setClickingTogglesState (true); } std::function<void()> changed; void paintButton (juce::Graphics&, bool, bool) override {} void buttonStateChanged() override { if (changed) changed(); } };
    juce::Rectangle<float> place (juce::Rectangle<float> stage) const { return stage.translated (-part.getX(), -part.getY()) * scale; }
    const PedalDef& def; juce::Rectangle<float> part; float scale = 1.0f;     // part: what is seen of the stage
    juce::Image panel; std::vector<juce::Image> strips, pieces; juce::Image led;
    juce::OwnedArray<Film> knobs; juce::OwnedArray<Hit> switches; Hit foot;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt; juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
};

// The board: five slots in series, left to right. Drag a pedal by its name bar to move it; an empty slot offers the list.
class PedalEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PedalEditor (PedalProcessor&);
    ~PedalEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    struct SlotView : juce::Component
    {
        SlotView (PedalEditor&, int); void paint (juce::Graphics&) override; void resized() override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
        void menu(); void show (int type);
        PedalEditor& ed; int index, type = -1; bool dragging = false; std::unique_ptr<PedalView> view; juce::TextButton remove { "x" };
    };
    void timerCallback() override;
    PedalProcessor& proc; DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 600 };
    MiniKnob inKnob, thrKnob, outKnob; juce::ToggleButton gateToggle; juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt;
    juce::TextButton autoBtn { "AUTO" }, prevBtn { "<" }, nextBtn { ">" }; SizeButton sizeBtn; juce::ComboBox presetBox;
    juce::OwnedArray<SlotView> slots; std::unique_ptr<PedalView> single;
    juce::Rectangle<int> topBar, stage, bottomBar, inMeter, outMeter; float inLv = 0, outLv = 0; int dropAt = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalEditor)
};
