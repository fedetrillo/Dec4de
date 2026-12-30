#pragma once
#include "NatillaProcessor.h"
#include "../steps/StepGrid.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// N4T1LL4's window: the rendered keyboard, always in view, and under it what the keys of the header open.
class NatillaWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 470;
    enum Drawer { Steps, Draw, Fx, Advanced, kDrawers }; static constexpr int kTall[] { 374, 190, 0, 480 };      // the pedals know their own height
    explicit NatillaWindow (NatillaProcessor&); ~NatillaWindow() override;
    void paint (juce::Graphics&) override; void resized() override;
    void open (Drawer, bool); bool isOpen (int d) const { return d == Fx ? pedals.isOpen() : shownDrawer[(size_t) d]; } void refresh();
    std::function<void()> changedSize; SizeButton sizeBtn;

    // CALC: the keyboard is a calculator, and SOUND turns its number into a sound, as in the original
    struct Calculator
    {
        juce::String shown = "0"; double stored = 0.0; juce::juce_wchar op = 0; bool fresh = true; void press (juce::juce_wchar); void put (double);
    } calc;
    bool calculating = false;
private:
    struct Control : juce::Slider { Control (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::Image&, const juce::String& tip); void paint (juce::Graphics&) override; juce::Image film; juce::AudioProcessorValueTreeState::SliderAttachment att; };
    // a key of the front, whose lamp is lit from the picture that has them all on
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> press; std::function<bool()> lit; bool shown = false; float round = 7.0f; int cap = 0; NatillaWindow* owner = nullptr;
        void mouseDown (const juce::MouseEvent&) override { press(); repaint(); } void mouseUp (const juce::MouseEvent&) override { repaint(); } void paint (juce::Graphics&) override;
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
        explicit Lcd (NatillaWindow& w) : owner (w) {} NatillaWindow& owner; juce::String big, small, right; int over = -1, held = -1, start = 0; void refresh(); void paint (juce::Graphics&) override; static void digit (juce::Graphics&, juce::Rectangle<float>, juce::juce_wchar);
        int at (int x) const { const int i = juce::roundToInt ((float) (x - 45) / 50.0f); return juce::isPositiveAndBelow (i, 8) ? i : -1; } void move (int digit, int to);
        void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); } void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; juce::String getTooltip() override;
    };
    struct Cells : juce::Component, juce::SettableTooltipClient      // OWN: the wave (two rows, up or down) or the three drums, sixteen places each
    {
        Cells (NatillaWindow& w, bool isWave) : owner (w), wave (isWave) {} NatillaWindow& owner; bool wave, sets = false; int row = -1, last = -1; std::array<int, 3> shown { -1, -1, -1 }; int length = 16, now = -1;
        void put (const juce::MouseEvent&, bool first); void mouseDown (const juce::MouseEvent& e) override { put (e, true); } void mouseDrag (const juce::MouseEvent& e) override { put (e, false); } void mouseUp (const juce::MouseEvent&) override; void refresh(); void paint (juce::Graphics&) override; const char* id (int r) const;
    };
    struct Deck : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics& g) override { if (draw) draw (g); } };

    void knob (int x, int y, const char* id, const char* tip); Key& key (int x, int y, int w, int h, const char* tip, std::function<void()> press, std::function<bool()> lit); void option (int x, int y, int w, const char* id, int value, const char* tip); void toggle (int x, int y, int w, int h, const char* id, const char* tip);
    ScreenField& field (juce::Component& on, juce::Rectangle<int>, const char* id, const char* name, const char* tip); Pad& pad (juce::Component& on, juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()> press, std::function<bool()> isOn = {});
    int choice (const char* id) const { return juce::roundToInt (proc.apvts.getRawParameterValue (id)->load()); } void choose (const char* id, int, bool gesture = true);
    void buildFront(); void buildSteps(); void buildDraw(); void lay(); void showPreset(); void presetMenu(); void timerCallback() override { refresh(); }

    NatillaProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 }; juce::Image face, lit, strip;
    juce::OwnedArray<Control> controls; juce::OwnedArray<Key> keys; juce::OwnedArray<ScreenField> fields; juce::OwnedArray<Pad> pads; std::array<bool, kDrawers> shownDrawer {}; Deck stepBox, drawBox; steps::StepGrid grid; Keys board { *this }; Lcd lcd { *this }; Cells waveCells { *this, true }, drumCells { *this, false }; fx::PedalRowView pedals; int shownMode = -1;
    suite::Picker presets { "Previous sound", "Next sound", "Click for every sound" }; int shownPreset = -1; suite::CompareBar compare { proc.compare, nullptr }; AdvancedPanel advPanel; float outLv = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NatillaWindow)
};

class NatillaEditor : public suite::ScaledEditor
{
public:
    explicit NatillaEditor (NatillaProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    NatillaWindow view;
};
