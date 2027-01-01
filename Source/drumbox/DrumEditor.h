#pragma once
#include "DrumGrid.h"
#include "DrumBrowser.h"
#include "SoundBrowser.h"
#include "../ui/SuiteKit.h"
#include "../ui/AdvancedPanel.h"
#include "../synthfx/PedalRowView.h"
#include "../synthfx/ScreenField.h"

// a setting of the chosen pad on the green screen: its name over its value. Drag it; double click for rest; lists and switches with a click
class LcdField : public juce::Component, public juce::SettableTooltipClient
{
public:
    LcdField (DrumProcessor& p, const juce::String& what, const juce::String& name, const juce::String& tip); void refresh(); void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    juce::RangedAudioParameter& param() const; std::function<bool()> asleep;      // drawn faint: it does nothing now
private:
    DrumProcessor& proc; const juce::String what, name; juce::String shown; float start = 0; bool moved = false, faint = false, stepped = false;
};

// one setting of SYNTH, in the place of a wave that is one
class SynthField : public juce::Component, public juce::SettableTooltipClient
{
public:
    SynthField (DrumProcessor& p, int part, int knob); void refresh(); void paint (juce::Graphics&) override; static juce::String textOf (int knob, int v);
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    int now() const; void set (int v, bool sounds); DrumProcessor& proc; const int part, knob; juce::String shown; int start = 0; bool moved = false;
};

// the green screen: the two waves of the chosen pad and what is done to them
class DrumLcd : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DrumLcd (DrumProcessor&); void paint (juce::Graphics&) override; void refresh(); void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    juce::Rectangle<int> column (int part) const { return { 12 + 316 * part, 32, 304, 250 }; } int partAt (juce::Point<int> p) const { return column (0).contains (p) ? 0 : column (1).contains (p) ? 1 : -1; } void waveMenu (int part); void step (int part, int by);
    std::function<void()> chooseFolder; juce::String note; juce::uint32 noteUntil = 0; void say (const juce::String& t) { note = t; noteUntil = juce::Time::getMillisecondCounter() + 4000; repaint(); }
private:
    int hotAt (juce::Point<int>) const; DrumProcessor& proc; juce::OwnedArray<LcdField> fields; juce::OwnedArray<SynthField> synth; int shownPad = -1, shownSound = -1, over = -1; juce::String shape; std::unique_ptr<juce::FileChooser> chooser;
};

// TR31NT4's window: the rendered front, the screen with the pattern, the row of pedals and the ADVANCED drawer. All but the front can be hidden.
class DrumWindow : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int kW = 1440, kHead = 50, kFace = 610, kScreen = 400, kFills = 46, kDrawer = 480;
    explicit DrumWindow (DrumProcessor&); ~DrumWindow() override { proc.fillShown = -1; setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override; void resized() override; void refresh(); void setAdvanced (bool); void setSteps (bool);
    bool isInterestedInFileDrag (const juce::StringArray&) override; void fileDragMove (const juce::StringArray&, int x, int y) override; void fileDragExit (const juce::StringArray&) override { dropPad = dropPart = -1; repaint(); } void filesDropped (const juce::StringArray&, int x, int y) override;
    std::function<void()> changedSize; SizeButton sizeBtn; DrumGrid grid; DrumBrowser browser; SoundBrowser sounds; void setBrowsing (bool); void setSounds (bool); void setGuide (bool); void savePattern(); void keepPattern (const juce::File& folder); void drawFill (bool); void pressFill (bool); void anotherFill(); bool isMidi (const juce::File& f) const { return drum::ClipShelf::isClip (f); } void loadClip (const std::vector<drum::Pattern>&, const juce::String& name); DrumLcd lcd; fx::PedalRowView pedals;
    struct Pad : juce::Component, juce::SettableTooltipClient { DrumWindow& w; int k; float glow = 0; int seen = 0; Pad (DrumWindow& o, int n) : w (o), k (n) {} void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { repaint(); } };
    juce::OwnedArray<Pad> pads;
    struct Wheel : juce::Component, juce::SettableTooltipClient { DrumWindow& w; juce::Image film; float start = 0; int shown = 10; explicit Wheel (DrumWindow&); void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; } wheel;
    struct Targets : juce::Component, juce::SettableTooltipClient      // what the pedals are on: the whole kit, or the pads one lights
    {
        explicit Targets (DrumWindow&); void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hot = -2; repaint(); } juce::String getTooltip() override;
        juce::Rectangle<float> cell (int k) const; int at (juce::Point<int>) const; void refresh(); static constexpr int kTall = 34;      // k: -1, the whole kit; then the pads
        DrumWindow& w; int hot = -2; juce::String shown;
    };
    Targets targets { *this };
    // the guide behind the ?: what everything is, over the screen, with its numbers on the front
    struct Guide : juce::Component { void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { if (close) close(); } std::function<void()> close; } guide; struct Numbers : juce::Component { Numbers() { setInterceptsMouseClicks (false, false); } void paint (juce::Graphics&) override; } numbers;
    // the name of a pattern that is being saved, over the keys of the grid
    struct NameBox : juce::Component { NameBox(); void paint (juce::Graphics&) override; juce::TextEditor name; juce::String title; } nameBox;
private:
    // a cap that runs along its slot
    struct Fader : juce::Component, juce::SettableTooltipClient
    {
        Fader (juce::RangedAudioParameter&, juce::Image, bool vertical, bool upsideDown); void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void refresh() { if (std::exchange (shown, param.getValue()) != param.getValue()) repaint(); }
        juce::RangedAudioParameter& param; juce::Image cap; bool vertical, flipped; float shown = -1; juce::String text() const;
    };
    struct Key : juce::Component, juce::SettableTooltipClient { std::function<void()> press; void mouseDown (const juce::MouseEvent&) override { repaint(); } void mouseUp (const juce::MouseEvent& e) override { repaint(); if (press && getLocalBounds().contains (e.getPosition())) press(); } void paint (juce::Graphics&) override; };
    struct Soft : Key { std::function<void (bool)> hold; void mouseDown (const juce::MouseEvent& e) override { if (hold) hold (true); Key::mouseDown (e); } bool amber = false; std::function<int()> state; juce::String text; bool big = false; std::function<bool()> lit; std::function<void()> dragOut; bool out = false; void mouseDrag (const juce::MouseEvent& e) override { if (dragOut && ! out && e.getDistanceFromDragStart() > 5) { out = true; dragOut(); } } void mouseUp (const juce::MouseEvent& e) override { if (hold) hold (false); if (! std::exchange (out, false)) Key::mouseUp (e); } void paint (juce::Graphics&) override; };
    Key& key (juce::Rectangle<int>, const juce::String& tip, std::function<void()>); Soft& soft (juce::Rectangle<int>, const juce::String& text, const juce::String& tip, std::function<void()>); void field (juce::Rectangle<int>, const char* id, const char* name, const char* tip);
    juce::RangedAudioParameter& par (const juce::String& id) const { return *proc.apvts.getParameter (id); } int value (const juce::String& id) const { return (int) proc.apvts.getRawParameterValue (id)->load(); } void choose (const juce::String& id, int i); void toggle (const juce::String& id) { choose (id, value (id) > 0 ? 0 : 1); }
    void lay(); void timerCallback() override { refresh(); } void showKit(); void kitMenu(); void stepKit (int by); void pickFolder(); void saveKit(); void folderKit (bool any); bool onlyPad() const { return proc.apvts.state.getProperty ("onlyPad", false); } void drop (int x, int y);

    std::array<juce::String, drum::kPatterns> names; juce::File sure; Soft* saveHere = nullptr; Soft* fillKey = nullptr; int fillLit = -1; bool fillHeld = false;
    struct Lamp { juce::Point<float> at; std::function<bool()> on; bool lit = false; }; std::vector<Lamp> lamps;
    DrumProcessor& proc; DecadeLookAndFeel lnf; juce::TooltipWindow tips { this, 700 }; juce::Component board; juce::Image face, screen; juce::OwnedArray<Fader> faders; juce::OwnedArray<Key> keys; juce::OwnedArray<Soft> softs; juce::OwnedArray<ScreenField> fields;
    suite::Picker kits { "Previous kit", "Next kit", "Click for every kit. The patterns stay as they are" }; suite::CompareBar compare { proc.compare, nullptr }; juce::TextButton stepsButton { "STEPS" }, advButton { "ADVANCED" }, helpButton { "?" }; AdvancedPanel advPanel; bool advOpen = false, stepsOpen = true; float outLv = 0; juce::String shownKit; int dropPad = -1, dropPart = -1, padState = -1; std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumWindow)
};

class DrumEditor : public suite::ScaledEditor
{
public:
    explicit DrumEditor (DrumProcessor& p) : ScaledEditor (p, p.apvts), view (p) { view.changedSize = [this] { viewResized(); }; attach (view, &view.sizeBtn); }
    DrumWindow view;
};
