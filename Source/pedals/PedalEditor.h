#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PedalProcessor.h"
#include "PedalView.h"
#include "../ui/Common.h"
#include "../ui/SuiteKit.h"
#include "../ui/Guide.h"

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
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void setGuide (bool open);
    void openMenu (int slot, bool ofPresets = false) { if (ofPresets) slots[slot]->presetMenu(); else slots[slot]->menu(); }      // the pedals to choose from, or the presets of the one there
private:
    struct SlotView : juce::Component, juce::TooltipClient
    {
        SlotView (PedalWindow&, int); void paint (juce::Graphics&) override; void resized() override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
        void menu(); void presetMenu(); void showPreset(); void show (int type); void follow(); juce::String getTooltip() override;
        PedalWindow& ed; int index, type = -1, downX = 0, atX = 0; bool dragging = false; std::unique_ptr<PedalView> view; juce::TextButton remove { "x" };
        suite::Picker presets { "This pedal's previous preset", "This pedal's next preset", "This pedal's own presets: the rest of the board stays as it is" }; int shown = -2; juce::String last;
    };
    void timerCallback() override; void showPreset(); void presetMenu(); void layBoard();
    PedalProcessor& proc; DecadeLookAndFeel lnf;
    juce::TooltipWindow tips { this, 600 };
    MiniKnob inKnob, thrKnob, outKnob; juce::ToggleButton gateToggle; juce::AudioProcessorValueTreeState::ButtonAttachment gateAtt;
    juce::TextButton autoBtn { "AUTO" }; suite::Title title; suite::CompareBar compare { proc.compare, proc.config.fixed > 0 ? nullptr : &proc.match }; suite::Picker presets { "Previous preset", "Next preset", "Click for every preset" }; int shownPreset = -1;
    juce::Viewport board; juce::Component rail; juce::OwnedArray<SlotView> slots; int reveal = -1; std::unique_ptr<PedalView> single; GuideButton guideBtn; GuidePanel guide;
    juce::Rectangle<int> topBar, stage, bottomBar, inMeter, outMeter; float inLv = 0, outLv = 0; int dropAt = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalWindow)
};

class PedalEditor : public suite::ScaledEditor
{
public:
    explicit PedalEditor (PedalProcessor& p) : ScaledEditor (p, p.apvts), view (p) { attach (view, &view.sizeBtn); }
    PedalWindow view;
};
