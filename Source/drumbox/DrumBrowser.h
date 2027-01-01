#pragma once
// DrumBrowser.h - PATTERNS, over the step grid: My patterns, the MIDI files of the folders one adds, the clips of Ableton's packs, chosen one by one, and the ones TR31NT4 brings.
//   the mouse over one: it sounds, with this kit and at this tempo      double click: it goes into the chosen pattern      1/2, x1, x2: how fast, for both
#include "DrumProcessor.h"
#include "../ui/Common.h"

class DrumBrowser : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DrumBrowser (DrumProcessor&); ~DrumBrowser() override { proc.audition ({}); }
    void paint (juce::Graphics&) override; void resized() override; void visibilityChanged() override; void refresh();
    void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void open (int folder); void setSpeed (int); int speed() const { return fast; } void hover (int card); void load (int card); int cards() const; void addFolder (const juce::File&); void reopen(); void folderMenu(); void cardMenu (int card);
    juce::Rectangle<int> cardAt (int i) const; juce::Rectangle<int> speedAt (int i) const { return { kList + 14 + 50 * i, 0, 46, 24 }; } juce::Rectangle<int> folderKey() const { return { 0, 0, kList - 6, 24 }; }
    std::function<void (const std::vector<drum::Pattern>&, const juce::String&)> onLoad; std::function<void (const juce::String&)> say;
    drum::ClipShelf shelf; juce::File fallback() const { return proc.library.folder().getChildFile ("Patterns"); }
private:
    static constexpr int kList = 196, kTop = 32, kRowH = 24, kCols = 4, kCardH = 58; double times() const { return fast == 0 ? 0.5 : fast == 2 ? 2.0 : 1.0; }
    struct Cards : juce::Component { DrumBrowser& b; explicit Cards (DrumBrowser& o) : b (o) {} void paint (juce::Graphics&) override; void mouseMove (const juce::MouseEvent& e) override { b.hover (at (e.getPosition())); } void mouseExit (const juce::MouseEvent&) override { b.hover (-1); } void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) b.cardMenu (at (e.getPosition())); } void mouseDoubleClick (const juce::MouseEvent& e) override { b.load (at (e.getPosition())); } int at (juce::Point<int>) const; } grid { *this };
    struct Names : juce::Component { DrumBrowser& b; int over = -1; explicit Names (DrumBrowser& o) : b (o) {} void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent& e) override { over = e.y / kRowH; repaint(); } void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); } } names { *this };
    DrumProcessor& proc; juce::Viewport gridView, nameView; struct Row { juce::String title; juce::File root; int folder = -1; }; std::vector<Row> rows; void lay(); int folder = 0, heard = -1, fast = 1, hot = -1, step = -1; bool waiting = false, pending = false; juce::String wasName, wasGroup; juce::File wanted; std::unique_ptr<juce::FileChooser> chooser;
};
