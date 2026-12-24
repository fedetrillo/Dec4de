#pragma once
#include "StepEditor.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// CH1CL3's window: the rendered front, the screen with the pattern, the row of pedals and the ADVANCED drawer.
class AcidWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 660, kRow = 322, kDrawer = 480;
    explicit AcidWindow (AcidProcessor&);
    ~AcidWindow() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override; void resized() override;
    void setAdvanced (bool); void refresh();              // from its timer
    std::function<void()> changedSize; SizeButton sizeBtn; StepEditor steps;
private:
    // a knob of the rendered front: one picture of its strip for each place
    struct FilmKnob : juce::Slider
    {
        FilmKnob (juce::AudioProcessorValueTreeState&, const juce::String& id, const char* strip, const juce::String& tip); void paint (juce::Graphics&) override;
        juce::Image film; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    // a place of the front that is pressed; dark while it is down
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> press, drag; bool dragged = false; float round = 2.5f;
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); } void mouseUp (const juce::MouseEvent& e) override { repaint(); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); }
        void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void paint (juce::Graphics&) override;
    };
    // a pink key on the screen
    struct Soft : Key { juce::String text; bool big = false; void paint (juce::Graphics&) override; };
    Key& key (juce::Rectangle<int> r, const juce::String& tip, std::function<void()> press); Soft& soft (juce::Rectangle<int> r, const juce::String& text, const juce::String& tip, std::function<void()> press);
    void toggle (const char* id); void field (juce::Rectangle<int> r, const char* id, const char* name, const char* tip);
    void timerCallback() override { refresh(); } void showPreset(); void presetMenu(); bool on (const char* id) const { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; }
    juce::Rectangle<int> lamp (int pattern) const;       // -1: RUN

    AcidProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 };
    juce::Image face, lit, square, neg2; juce::OwnedArray<FilmKnob> knobs; juce::OwnedArray<Key> keys; juce::OwnedArray<Soft> softs; juce::OwnedArray<ScreenField> fields;
    juce::MidiKeyboardComponent keyboard; fx::PedalRowView pedals;
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound. The patterns stay as they are" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr };
    juce::TextButton advButton { "ADVANCED" }; AdvancedPanel advPanel; bool advOpen = false; float outLv = 0.0f; std::array<int, 4> shown { -1, -1, -1, -1 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidWindow)
};

class AcidEditor : public suite::ScaledEditor
{
public:
    explicit AcidEditor (AcidProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    AcidWindow view;
};
