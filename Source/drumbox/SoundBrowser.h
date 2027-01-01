#pragma once
// SoundBrowser.h - SOUNDS, over the step grid: every sound of the user's folders and of TR31NT4, in columns.
//   a click: chosen, and heard through the chosen pad if AUTOPLAY is on      its triangle: heard      double click: into the pad      drag it: to any pad or wave
//   the star: a favourite      the headings: in what order      up and down keys: the next one      right click: the rest
#include "DrumProcessor.h"
#include "Sounds.h"
#include "../ui/Common.h"

class SoundBrowser : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SoundBrowser (DrumProcessor&); ~SoundBrowser() override = default;
    void paint (juce::Graphics&) override; void resized() override; void visibilityChanged() override; void refresh(); void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
    void open (int source); void sortBy (int column); void find (const juce::String&); void choose (int row, bool sounds); void hear (int row); void load (int row); void addFolder (const juce::File&); void renew(); int rows() const { return (int) list.size(); } const drum::Sound& sound (int row) const { return *list[(size_t) row]; } int chosenRow() const;
    void setAutoplay (bool); bool autoplay() const { return plays; } void setPart (int p) { part = p; repaint(); } int toPart() const { return part; } void setForPad (bool);
    std::function<void (const juce::String&)> say; std::function<void (const juce::String& key, const juce::MouseEvent&, bool let)> onCarry;      // dragged over the front; let: dropped
    drum::SoundShelf shelf;
private:
    static constexpr int kList = 196, kTop = 32, kHead = 20, kRowH = 20, kStar = 26, kPlay = 24; enum Keys { AddFolder = 0, ForPad, Autoplay, Wave1, Wave2, kKeys }; juce::Rectangle<int> keyAt (int) const; juce::Range<int> column (int) const; int columnAt (int x) const;
    struct Table : juce::Component { SoundBrowser& b; int over = -1; bool carries = false; explicit Table (SoundBrowser& o) : b (o) { setWantsKeyboardFocus (true); } void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); } bool keyPressed (const juce::KeyPress&) override; } table { *this };
    struct Names : juce::Component { SoundBrowser& b; int over = -1; bool cross = false; explicit Names (SoundBrowser& o) : b (o) {} void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); } } names { *this };
    DrumProcessor& proc; juce::Viewport tableView, nameView; juce::TextEditor search; std::vector<const drum::Sound*> list; juce::String chosen; int source = 0, by = 0, part = 0, hot = -1, shownPad = -1; bool down = false, plays = true, forPad = false; std::unique_ptr<juce::FileChooser> chooser;
};
