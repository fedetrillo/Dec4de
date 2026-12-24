#pragma once
#include "StepEditor.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// CH1CL3's window: the rendered front, the screen with the pattern, the row of pedals and the ADVANCED drawer. All but the front can be hidden.
// The keys of the front do what MODE says: PLAY, they choose a pattern; WRITE, they write notes one step after another; KEYS, they play.
class AcidWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 580, kScreen = 360, kDrawer = 480;
    enum Mode { play = 0, write, live };
    explicit AcidWindow (AcidProcessor&);
    ~AcidWindow() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override; void resized() override;
    void setAdvanced (bool); void setSteps (bool); void setMode (int); int mode() const; void refresh();              // from its timer
    void press (int key, bool down); juce::Component* keyAt (int k) const { return notes[(size_t) k]; }      // 0..12, C to C
    std::function<void()> changedSize; SizeButton sizeBtn; StepEditor steps; fx::PedalRowView pedals;
private:
    // a knob of the rendered front: one picture of its strip for each place
    struct FilmKnob : juce::Slider
    {
        FilmKnob (juce::AudioProcessorValueTreeState&, const juce::String& id, const char* strip, const juce::String& tip); void paint (juce::Graphics&) override;
        juce::Image film; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    // one of a few places: drag or roll it, or click for the next one
    struct Selector : juce::Component, juce::SettableTooltipClient
    {
        juce::Image film; std::function<int()> get; std::function<void (int)> set; int start = 0, shown = -1; bool rolled = false; int places() const { return film.getHeight() / film.getWidth(); }
        void paint (juce::Graphics&) override; void refresh() { if (std::exchange (shown, get()) != get()) repaint(); }
        void mouseDown (const juce::MouseEvent&) override { start = get(); rolled = false; } void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent& e) override { if (! rolled && e.mouseWasClicked()) { set ((get() + 1) % places()); refresh(); } }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (std::abs (w.deltaY) > 0.01f) { set (juce::jlimit (0, places() - 1, get() + (w.deltaY > 0 ? 1 : -1))); refresh(); } }
    };
    // the serial number
    struct Serial : juce::Component, juce::SettableTooltipClient
    {
        explicit Serial (juce::AudioProcessorValueTreeState&); juce::RangedAudioParameter& param; int start = 0, shown = 0; int value() const { return juce::roundToInt (param.convertFrom0to1 (param.getValue())); }
        void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { start = value(); param.beginChangeGesture(); } void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { param.endChangeGesture(); } void mouseDoubleClick (const juce::MouseEvent&) override;
    };
    // a place of the front that is pressed; its cap goes dark while it is down
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> press, drag; std::function<void (bool)> hold; juce::Rectangle<int> cap; bool dragged = false; float round = 2.5f;
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); if (hold) hold (true); }
        void mouseUp (const juce::MouseEvent& e) override { repaint(); if (hold) hold (false); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); }
        void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void paint (juce::Graphics&) override;
    };
    // a pink key on the screen
    struct Soft : Key { juce::String text; bool big = false; void paint (juce::Graphics&) override; };
    Key& key (juce::Rectangle<int> cap, const juce::String& tip, std::function<void()> press, juce::Rectangle<int> hit = {}); Soft& soft (juce::Rectangle<int> r, const juce::String& text, const juce::String& tip, std::function<void()> press);
    void toggle (const char* id); void choose (const char* id, int index); int value (const char* id) const { return (int) proc.apvts.getRawParameterValue (id)->load(); } void field (juce::Rectangle<int> r, const char* id, const char* name, const char* tip);
    void act (int which); void silence(); void lay(); void timerCallback() override { refresh(); } void showPreset(); void presetMenu(); bool on (const char* id) const { return value (id) > 0; }

    enum Lamp { run = 0, writing, normal, firstNote, down = firstNote + 13, up, accent, slide, kLamps }; static juce::Point<float> lampAt (int); std::array<bool, kLamps> lit {};
    AcidProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 }; juce::Component board;      // board: all that is on the screen
    Serial serial; juce::Image face, screen, square, neg2, hostOff; juce::OwnedArray<FilmKnob> knobs; juce::OwnedArray<Selector> selectors; juce::OwnedArray<Key> keys; juce::OwnedArray<Soft> softs; juce::OwnedArray<ScreenField> fields; std::array<Key*, 13> notes {};
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound. The patterns stay as they are" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr };
    juce::TextButton stepsButton { "STEPS" }, advButton { "ADVANCED" }; AdvancedPanel advPanel; bool advOpen = false, stepsOpen = true; float outLv = 0.0f; int shownSwitches = -1;
    int liveOctave = 0, liveNote = -1; bool liveAccent = false, liveSlide = false;                                 // of the keys in KEYS
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidWindow)
};

class AcidEditor : public suite::ScaledEditor
{
public:
    explicit AcidEditor (AcidProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    AcidWindow view;
};
