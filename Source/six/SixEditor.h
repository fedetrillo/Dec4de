#pragma once
#include "SeqEditor.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// 2SIX's window: the rendered front and, under it, whatever the dark glass at its right end opens: the keyboard, the arpeggiator, the sequencer, the pedals and ADVANCED.
class SixWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 500;
    enum Drawer { Arp, Seq, Fx, Keys, Advanced, kDrawers }; static constexpr int kTall[] { 52, 378, 0, 104, 480 };      // as they stand in the glass; the pedals know their own height
    explicit SixWindow (SixProcessor&);
    ~SixWindow() override;
    void paint (juce::Graphics&) override; void resized() override;
    void open (Drawer, bool); bool isOpen (int d) const { return d == Fx ? pedals.isOpen() : shownDrawer[(size_t) d]; } void refresh();              // from its timer
    std::function<void()> changedSize; SizeButton sizeBtn;
private:
    // a knob of the rendered front: one picture of its strip for each place
    struct FilmKnob : juce::Slider
    {
        FilmKnob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::Image& strip, const juce::String& tip); void paint (juce::Graphics&) override;
        juce::Image film; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    // a key of the front, and what its lamps show: bit i lights the lamp i
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> press; std::function<int()> lit; int shown = 0; std::vector<juce::Point<int>> lamps;
        void mouseDown (const juce::MouseEvent&) override { repaint(); } void mouseUp (const juce::MouseEvent& e) override { repaint(); if (getLocalBounds().contains (e.getPosition())) press(); }
        void paint (juce::Graphics&) override;
    };
    // a button on the glass or in a drawer: filled while it is on, with a lamp when what it stands for sounds
    struct Pad : juce::Component, juce::SettableTooltipClient
    {
        juce::String text; bool on = false, lamp = false, hasLamp = false, big = false; juce::Colour fill { 0xff45a6ff }; std::function<void()> press, drag; std::function<bool()> isOn, isLit; bool dragged = false;
        void refresh() { const bool a = isOn && isOn(), b = isLit && isLit(); if (std::exchange (on, a) != a || std::exchange (lamp, b) != b) repaint(); lamp = b; }
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); } void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void mouseUp (const juce::MouseEvent& e) override { repaint(); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); } void paint (juce::Graphics&) override;
    };
    // pitch and modulation; the first one goes back to the middle by itself
    struct Wheel : juce::Component, juce::SettableTooltipClient
    {
        bool springs = false; float value = 0.0f, from = 0.0f; std::function<void()> moved;
        void set (float v) { if (! isMouseButtonDown() && std::abs (v - value) > 0.002f) { value = v; repaint(); } }
        void mouseDown (const juce::MouseEvent&) override { from = value; } void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void paint (juce::Graphics&) override;
    };
    void knob (int x, int y, bool small, int half, const char* id, const char* tip); void field (juce::Component& on, juce::Rectangle<int>, const char* id, const char* name, const char* tip); Pad& pad (juce::Component& on, juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()> press, std::function<bool()> isOn = {});
    struct Keyboard : juce::MidiKeyboardComponent
    {
        using MidiKeyboardComponent::MidiKeyboardComponent; void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour) override;
    };
    void buildArp(); void buildSeq(); void lay();
    void key (int x, int y, int w, int lamps, int step, const char* tip, std::function<void()> press, std::function<int()> lit);
    void toggle (int x, int y, int w, const char* id, const char* tip); void choices (int x, int y, int w, int step, const char* id, int first, const char* tip);      // lamps for the choices from the first on
    int choice (const char* id) const { return juce::roundToInt (proc.apvts.getRawParameterValue (id)->load()); } void choose (const char* id, int);
    void timerCallback() override { refresh(); } void showPreset(); void presetMenu(); void light (juce::Graphics&, juce::Point<int> centre, float level) const;

    SixProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 };
    juce::Image face, lit; juce::OwnedArray<FilmKnob> knobs; juce::OwnedArray<Key> keys; juce::OwnedArray<ScreenField> fields; juce::OwnedArray<Pad> pads; SeqEditor roll; juce::Component arpBox, seqBox, keyBox; std::array<bool, kDrawers> shownDrawer {}; std::array<int, decade::SixVoices::kVoices> voices {};
    Keyboard keyboard; Wheel bend, mod; fx::PedalRowView pedals;
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr };
    AdvancedPanel advPanel; float outLv = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SixWindow)
};

class SixEditor : public suite::ScaledEditor
{
public:
    explicit SixEditor (SixProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    SixWindow view;
};
