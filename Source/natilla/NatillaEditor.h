#pragma once
#include "NatillaProcessor.h"
#include "../steps/StepGrid.h"
#include "../steps/BeatGrid.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// CU4SIT0N3's window: the rendered keyboard, always in view, and under it what the keys of the header open.
class NatillaWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 372;
    enum Drawer { Steps, Drums, Sound, Fx, Advanced, kDrawers }; static constexpr int kTall[] { 374, 340, 200, 0, 480 };      // the pedals know their own height
    explicit NatillaWindow (NatillaProcessor&); ~NatillaWindow() override;
    void paint (juce::Graphics&) override; void resized() override;
    void open (Drawer, bool); bool isOpen (int d) const { return d == Fx ? pedals.isOpen() : shownDrawer[(size_t) d]; } void refresh();
    std::function<void()> changedSize; SizeButton sizeBtn;

    // CAL: the keys are a calculator, and its number can become a sound: move the slide of sounds to ADSR
    struct Calculator
    {
        juce::String shown = "0"; double stored = 0.0, memory = 0.0; juce::juce_wchar op = 0; bool fresh = true; void press (juce::juce_wchar); void put (double);
    } calc;
    bool picking = false, calculating = false;
private:
    // one of the five slides. How many places it has, or 0: it goes anywhere
    struct Slide : juce::Component, juce::SettableTooltipClient
    {
        int places = 0; float from = 0, to = 0, grab = 0, shown = -1, was = 0; std::function<float()> get; std::function<void (float)> set; std::function<void (bool)> gesture; std::function<void()> home; juce::Image cap;
        float x() const { return from + (to - from) * juce::jlimit (0.0f, 1.0f, get()); } void refresh() { if (const float v = get(); std::abs (v - shown) > 0.0005f) { shown = v; repaint(); } }
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override { if (home) home(); refresh(); } void paint (juce::Graphics&) override;
    };
    struct Key : juce::Component, juce::SettableTooltipClient      // a button of the front
    {
        std::function<void (bool down)> press; void mouseDown (const juce::MouseEvent&) override { press (true); repaint(); } void mouseUp (const juce::MouseEvent&) override { press (false); repaint(); } void paint (juce::Graphics&) override;
    };
    struct Pad : juce::Component, juce::SettableTooltipClient      // a button of the header or of a drawer: filled while it is on
    {
        juce::String text; bool on = false, big = false, dragged = false; std::function<void()> press, drag; std::function<bool()> isOn;
        void refresh() { if (const bool a = isOn && isOn(); std::exchange (on, a) != a) repaint(); }
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); } void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void mouseUp (const juce::MouseEvent& e) override { repaint(); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); } void paint (juce::Graphics&) override;
    };
    struct Keys : juce::Component      // its 29 keys, from G to B. They are in the picture: this finds them and presses them
    {
        explicit Keys (NatillaWindow& w) : owner (w) { setRepaintsOnMouseActivity (false); setMouseCursor (juce::MouseCursor::PointingHandCursor); } static constexpr int kKeys = 29, kLow = 55; NatillaWindow& owner; int down = -1; std::array<bool, kKeys> lit {};
        static juce::Rectangle<int> cap (int key); static bool black (int key); static juce::juce_wchar sign (int key); int at (juce::Point<int>) const; bool hitTest (int x, int y) override { return at ({ x, y }) >= 0; } void go (int key, float vel); void refresh();
        void mouseDown (const juce::MouseEvent& e) override { go (at (e.getPosition()), vel (e)); } void mouseDrag (const juce::MouseEvent& e) override { if (! owner.calculating) go (at (e.getPosition()), vel (e)); } void mouseUp (const juce::MouseEvent&) override { go (-1, 0); } float vel (const juce::MouseEvent&) const; void paint (juce::Graphics&) override;
    };
    struct Lcd : juce::Component, juce::TooltipClient      // the eight digits: drag one up or down
    {
        explicit Lcd (NatillaWindow& w) : owner (w) {} NatillaWindow& owner; juce::String big, small, right, note; int noteLeft = 0; void say (const juce::String& s) { note = s; noteLeft = 45; refresh(); } int over = -1, held = -1, start = 0; void refresh(); void paint (juce::Graphics&) override; static void digit (juce::Graphics&, juce::Rectangle<float>, juce::juce_wchar);
        int at (int x) const { const int i = juce::roundToInt (((float) x - 21.0f) / 26.5f); return juce::isPositiveAndBelow (i, 8) ? i : -1; } void move (int digit, int to);
        void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); } void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; juce::String getTooltip() override;
    };
    struct Wave : juce::Component, juce::SettableTooltipClient      // one's own: sixteen places, up or down
    {
        explicit Wave (NatillaWindow& w) : owner (w) {} NatillaWindow& owner; int last = -1, shown = -1; bool held = false; void put (const juce::MouseEvent&); void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent& e) override { put (e); } void mouseUp (const juce::MouseEvent&) override; void refresh() { if (const int v = owner.choice ("own"); std::exchange (shown, v) != v) repaint(); } void paint (juce::Graphics&) override;
    };
    struct Deck : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics& g) override { if (draw) draw (g); } };

    Slide& slide (int a, int b, int places, const char* tip, std::function<float()> get, std::function<void (float)> set, std::function<void (bool)> gesture = {}, std::function<void()> home = {}); Slide& slide (int a, int b, int places, const char* id, const char* tip); Key& key (int x, int y, int w, int h, const char* tip, std::function<void (bool)> press);
    int soundPlace() const; int modePlace() const; void setMode (int); void pickRhythm (int);
    ScreenField& field (juce::Component& on, juce::Rectangle<int>, const char* id, const char* name, const char* tip); Pad& pad (juce::Component& on, juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()> press, std::function<bool()> isOn = {});
    int choice (const char* id) const { return juce::roundToInt (proc.apvts.getRawParameterValue (id)->load()); } void choose (const char* id, int, bool gesture = true);
    void buildFront(); void buildSteps(); void buildDrums(); void buildSound(); void lay(); void showPreset(); void presetMenu(); void timerCallback() override { refresh(); }

    NatillaProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 }; juce::Image face, cap; juce::uint32 pickedAt = 0;
    juce::OwnedArray<Slide> slides; juce::OwnedArray<Key> keys; juce::OwnedArray<ScreenField> fields; juce::OwnedArray<Pad> pads; std::array<bool, kDrawers> shownDrawer {}; Deck stepBox, drumBox, soundBox; steps::StepGrid grid; steps::BeatGrid beatGrid; Keys board { *this }; Lcd lcd { *this }; Wave wave { *this }; fx::PedalRowView pedals;
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr }; AdvancedPanel advPanel; float outLv = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NatillaWindow)
};

class NatillaEditor : public suite::ScaledEditor
{
public:
    explicit NatillaEditor (NatillaProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    NatillaWindow view;
};
