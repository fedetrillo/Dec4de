#pragma once
#include "StepGrid.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// 2VC0's window: the rendered front, always in view, and under it what the keys of the header open: the keyboard, the steps, the pedals and ADVANCED.
class TwoVcoWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 520;
    enum Drawer { Steps, Fx, Keys, Advanced, kDrawers }; static constexpr int kTall[] { 374, 0, 190, 480 };      // the pedals know their own height
    explicit TwoVcoWindow (TwoVcoProcessor&);
    ~TwoVcoWindow() override;
    void paint (juce::Graphics&) override; void resized() override;
    void open (Drawer, bool); bool isOpen (int d) const { return d == Fx ? pedals.isOpen() : shownDrawer[(size_t) d]; } void refresh();              // from its timer
    std::function<void()> changedSize; SizeButton sizeBtn;
private:
    struct Look : DecadeLookAndFeel { int getSliderThumbRadius (juce::Slider& s) override { return s.getSliderStyle() == juce::Slider::LinearVertical ? 12 : DecadeLookAndFeel::getSliderThumbRadius (s); } };
    // a control of the front: a knob (one picture of its strip for each place) or the cap of a slider
    struct Control : juce::Slider
    {
        Control (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::Image&, bool isKnob, const juce::String& tip); void paint (juce::Graphics&) override;
        juce::Image film; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    // a coloured key of the front, lit by the picture that has them all on
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        std::function<void (bool down)> press; std::function<bool()> lit; bool shown = false; TwoVcoWindow* owner = nullptr;
        void mouseDown (const juce::MouseEvent&) override { press (true); repaint(); } void mouseUp (const juce::MouseEvent&) override { press (false); repaint(); } void paint (juce::Graphics&) override;
    };
    // a button of the header or of a drawer: filled while it is on
    struct Pad : juce::Component, juce::SettableTooltipClient
    {
        juce::String text; bool on = false, big = false, dragged = false; std::function<void()> press, drag; std::function<bool()> isOn;
        void refresh() { if (const bool a = isOn && isOn(); std::exchange (on, a) != a) repaint(); }
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); } void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void mouseUp (const juce::MouseEvent& e) override { repaint(); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); } void paint (juce::Graphics&) override;
    };
    struct Wheel : juce::Component, juce::SettableTooltipClient      // goes back to the middle by itself
    {
        float value = 0.0f; std::function<void()> moved; void set (float v) { if (! isMouseButtonDown() && std::abs (v - value) > 0.002f) { value = v; repaint(); } }
        void mouseDrag (const juce::MouseEvent& e) override { value = juce::jlimit (-1.0f, 1.0f, (float) -e.getDistanceFromDragStartY() / 45.0f); moved(); repaint(); } void mouseUp (const juce::MouseEvent&) override { value = 0.0f; moved(); repaint(); } void paint (juce::Graphics&) override;
    };
    // the rendered keys are in the picture: this only finds them and darkens those that are down
    struct Keyboard : juce::MidiKeyboardComponent
    {
        using MidiKeyboardComponent::MidiKeyboardComponent; juce::Range<float> getKeyPosition (int note, float width) const override;
        void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour, juce::Colour) override; void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour) override;
    };
    struct Deck : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics& g) override { if (draw) draw (g); } };
    // the .mid file that plays in MIDI mode
    struct Roll : juce::Component, juce::FileDragAndDropTarget
    {
        explicit Roll (TwoVcoProcessor& p) : proc (p) {} void paint (juce::Graphics&) override; void refresh(); void step (int by); void load();
        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && f[0].endsWithIgnoreCase (".mid"); } void filesDropped (const juce::StringArray& f, int, int) override { proc.loadPattern (f[0]); }
        TwoVcoProcessor& proc; TwoVcoProcessor::Pattern pat; int version = -1; float pos = -1.0f; std::unique_ptr<juce::FileChooser> chooser;
    };

    void knob (int x, int y, int radius, bool small, const char* id, const char* tip); void slider (int x, int y, int travel, const char* id, const char* tip, bool red = false);
    Key& key (int x, int y, int w, int h, const char* tip, std::function<void (bool)> press, std::function<bool()> lit); void toggle (int x, int y, const char* id, const char* tip, int w = 30, int h = 22); void option (int x, int y, const char* id, int value, const char* tip, int w = 30, int h = 22);
    ScreenField& field (juce::Component& on, juce::Rectangle<int>, const char* id, const char* name, const char* tip); Pad& pad (juce::Component& on, juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()> press, std::function<bool()> isOn = {});
    int choice (const char* id) const { return juce::roundToInt (proc.apvts.getRawParameterValue (id)->load()); } void choose (const char* id, int);
    void buildFront(); void buildSteps(); void buildOldEffects(); bool oldEffectsOn() const; void lay(); void mode(); void showPreset(); void presetMenu(); void timerCallback() override { refresh(); }
    void light (juce::Graphics&, juce::Rectangle<float> to, juce::Point<float> from, float level, bool round) const; void wear();

    TwoVcoProcessor& proc; Look lnf; juce::TooltipWindow tips { this, 700 };
    juce::Image face, deck, lit; int wornAt = -1;      // the front and the keyboard as CONDITION has them
    juce::OwnedArray<Control> controls; juce::OwnedArray<Key> keys; juce::OwnedArray<ScreenField> fields; juce::OwnedArray<Pad> pads;
    std::array<bool, kDrawers> shownDrawer {}; bool oldShown = false; Deck keyBox, stepBox, gridBox, midiBox, oldBox; StepGrid grid; Roll roll; Keyboard keyboard; Wheel bend; fx::PedalRowView pedals; int shownMode = -1;
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr };
    AdvancedPanel advPanel; float outLv = 0.0f, needle = -30.0f; std::array<int, 3> lamps {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwoVcoWindow)
};

class TwoVcoEditor : public suite::ScaledEditor
{
public:
    explicit TwoVcoEditor (TwoVcoProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    TwoVcoWindow view;
};
