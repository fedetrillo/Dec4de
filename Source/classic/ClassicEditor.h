#pragma once
#include "ClassicProcessor.h"
#include "../steps/StepGrid.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"

// CL4SSICB04RD's window: the rendered organ, and over its lower half what the keys of the header open, one thing at a time. The window keeps its size.
class ClassicWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 754, kH = kHead + kFace;
    enum Drawer { Steps, Sound, Fx, Advanced, Guide, kDrawers }; static constexpr int kTall[] { 380, 204, 322, 484, 330 };      // Guide: what the ? opens
    explicit ClassicWindow (ClassicProcessor&); ~ClassicWindow() override;
    void paint (juce::Graphics&) override; void resized() override; void paintOverChildren (juce::Graphics&) override;
    void open (int d); int opened() const { return drawer; } void refresh();      // -1: none
    void say (const juce::String&);      // for a moment, where the name of the preset is
    SizeButton sizeBtn;
private:
    // a value of the front, with what every way of moving it shares
    struct Handle : juce::Component, juce::SettableTooltipClient
    {
        Handle (ClassicWindow& w, const juce::String& id) : owner (w), param (*w.proc.apvts.getParameter (id)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        ClassicWindow& owner; juce::RangedAudioParameter& param; float shown = -1.0f, start = 0.0f, travel = 180.0f; bool downIsMore = false;
        float value() const { return param.getValue(); } void refresh() { if (const float v = value(); std::abs (v - shown) > 0.0005f) { shown = v; repaint(); } } void put (float v); void tell();
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    };
    struct Knob : Handle { using Handle::Handle; void paint (juce::Graphics&) override; bool hitTest (int x, int y) override { return std::hypot (x - getWidth() / 2, y - getHeight() / 2) < 26.0; } };
    struct Bar : Handle { using Handle::Handle; void paint (juce::Graphics&) override; juce::Image empty, full; };
    struct Switch : juce::Component, juce::SettableTooltipClient      // a tab, a key of KEYS or a lamp: the picture of it on, over the front where it is off
    {
        juce::Image off, on; juce::Point<int> from; bool lit = false, tellsAll = false; std::function<bool()> isOn; std::function<void()> press;      // from: where it is in the picture, in points
        void refresh() { if (const bool a = isOn(); std::exchange (lit, a) != a) repaint(); } void mouseDown (const juce::MouseEvent&) override { press(); refresh(); } void paint (juce::Graphics&) override;
    };
    struct Strip : juce::Component      // the registers of the machine of a manual
    {
        Strip (ClassicWindow& w, int m) : owner (w), manual (m) {} ClassicWindow& owner; const int manual; int shown = -1; juce::Image off; juce::OwnedArray<Bar> bars; juce::OwnedArray<Switch> tabs; void show (int machine); void refresh(); void paint (juce::Graphics&) override;
    };
    struct Selector : juce::Component, juce::SettableTooltipClient      // which machine: click its symbol, turn it, or click the knob for the list
    {
        Selector (ClassicWindow& w, int m) : owner (w), manual (m) {} ClassicWindow& owner; const int manual; int shown = -1, start = 0; bool moved = false; int now() const; void choose (int machine); int symbolAt (juce::Point<float>) const; void refresh() { if (const int n = now(); std::exchange (shown, n) != n) repaint(); }
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void paint (juce::Graphics&) override;
    };
    struct Keys : juce::Component, juce::TooltipClient      // 61 keys, from C1 to C6. They are in the picture: this finds them and presses them
    {
        Keys (ClassicWindow& w, int m) : owner (w), manual (m) {} static constexpr int kKeys = 61, kLow = 36; ClassicWindow& owner; const int manual; int held = -1; bool dragsSplit = false; std::array<bool, kKeys> lit {}; juce::Image whites, blacks; int splitShown = -1, modeShown = -1;
        static bool black (int k) { return (0x54a >> (k % 12) & 1) != 0; } juce::Rectangle<int> cap (int k) const; int at (juce::Point<int>) const; bool plays (int k) const; float boundary() const; void go (int k, float vel); float vel (const juce::MouseEvent&) const; bool onSplit (juce::Point<int>) const; void moveSplit (int x); void refresh();
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; juce::String getTooltip() override; void paint (juce::Graphics&) override;
    };
    struct Pad : juce::Component, juce::SettableTooltipClient      // a button of the header or of a drawer: filled while it is on
    {
        juce::String text; bool on = false, big = false, dragged = false; std::function<void()> press, drag; std::function<bool()> isOn;
        void refresh() { if (const bool a = isOn && isOn(); std::exchange (on, a) != a) repaint(); }
        void mouseDown (const juce::MouseEvent&) override { dragged = false; repaint(); } void mouseDrag (const juce::MouseEvent& e) override { if (drag && ! dragged && e.getDistanceFromDragStart() > 5) { dragged = true; drag(); } }
        void mouseUp (const juce::MouseEvent& e) override { repaint(); if (! dragged && press && getLocalBounds().contains (e.getPosition())) press(); } void paint (juce::Graphics&) override;
    };
    struct Deck : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics&) override; };

    Switch& put (Switch*, juce::Rectangle<int> where, juce::Point<int> from, juce::Image on, const juce::String& tip, std::function<bool()> isOn, std::function<void()> press); Switch& lampOf (juce::Point<int> centre, juce::Image on, juce::Point<int> origin, const juce::String& tip, std::function<bool()> isOn, std::function<void()> press);
    ScreenField& field (juce::Component& on, juce::Rectangle<int>, const juce::String& id, const char* name, const char* tip); Pad& pad (juce::Component& on, juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()> press, std::function<bool()> isOn = {});
    int choice (const juce::String& id) const { return juce::roundToInt (proc.apvts.getRawParameterValue (id)->load()); } void choose (const juce::String& id, int);
    void buildFront(); void buildSteps(); void buildSound(); void buildGuide(); void showPreset(); void presetMenu(); void timerCallback() override { refresh(); }

    ClassicProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 }; juce::Image face, hoodOn, knobs; int drawer = -1, shownPreset = -1; juce::uint32 saidAt = 0; bool saying = false;
    juce::OwnedArray<Switch> switches; juce::OwnedArray<Knob> dials; juce::OwnedArray<ScreenField> fields; juce::OwnedArray<Pad> pads; Strip strips[2] { { *this, 0 }, { *this, 1 } }; Selector selectors[2] { { *this, 0 }, { *this, 1 } }; Keys manuals[2] { { *this, 0 }, { *this, 1 } };
    Deck stepBox, soundBox, fxBox, advBox, guideBox; steps::StepGrid grid; fx::PedalRowView pedals; AdvancedPanel advPanel; suite::Picker presets { "Previous sound", "Next sound", "Click for every sound" }; suite::CompareBar compare { proc.compare, nullptr }; float outLv = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClassicWindow)
};

class ClassicEditor : public suite::ScaledEditor
{
public:
    explicit ClassicEditor (ClassicProcessor& p) : ScaledEditor (p, p.apvts), view (p) { attach (view, &view.sizeBtn); }
    ClassicWindow view;
};
