#pragma once
// StepEditor.h - CH1CL3's screen: the pattern drawn as notes on a grid, all of it in view, and five lanes under it.
//   click an empty place: a note (drag to draw more)      click a note: it goes      drag a note: up, down or to another step
//   drag its right end: it lasts longer                   right click: everything about that step
//   lanes: click, or drag across                          ruler: how long the pattern is
#include "AcidProcessor.h"
#include "../synthfx/ScreenField.h"

class StepEditor : public juce::Component, public juce::TooltipClient
{
public:
    explicit StepEditor (AcidProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String getTooltip() override;
    void refresh();                                      // from the window's timer
    // what the keys around the screen do to the pattern in it. All of it can be undone
    void change (const std::function<void (acid::Pattern&)>&); void undo() { back (past, future); } void redo() { back (future, past); } void shift (int steps, int semitones); void reverse(); void copy() { board = proc.pattern (proc.chosen()); hasCopy = true; } void paste(); void clear(); void twice(); void setLength (int); void remember();
    int length() const { return shown.length; }
    // WRITE: a step at a time from the keys of the front. The outlined step is the one just written, and the next note goes after it
    bool isWriting() const { return cursor >= 0; } void setWriting (bool); void go (int by); acid::Step atCursor() const; bool slides() const;
    void key (int note); void tie(); void rest(); void octaveBy (int); void flipAccent(); void flipSlide();

    enum Row { ruler, octave, notes, slide, accent, chance, hits, outside };
    juce::Rectangle<float> area (Row) const; juce::Rectangle<float> cell (int step, Row) const; juce::Rectangle<float> noteCell (int step, int note) const;
    int stepsShown() const { return shown.length <= 16 ? 16 : shown.length <= 32 ? 32 : 64; }
private:
    static constexpr float kLeft = 62.0f; static constexpr int kNotes = 13;
    struct Place { Row row = outside; int step = 0, note = 0; bool operator== (const Place& o) const { return row == o.row && step == o.step && note == o.note; } };
    Place at (juce::Point<float>, Row held = outside) const;
    static int owner (const acid::Pattern&, int step); static int endOf (const acid::Pattern&, int start);      // the note that sounds in a step (or -1), and the step after its last one
    static void put (acid::Pattern&, int step, int note); static void take (acid::Pattern&, int start);
    void menu (int step); void lane (int step); void paintNotes (juce::Graphics&) const; void paintLanes (juce::Graphics&) const;
    AcidProcessor& proc; acid::Pattern shown, before, board; bool hasCopy = false; int shownIndex = -1, shownVersion = -1, playing = -1, cursor = -1; bool written = false; void nextPlace(); void sound() const;
    std::vector<std::pair<int, acid::Pattern>> past, future; void back (std::vector<std::pair<int, acid::Pattern>>& from, std::vector<std::pair<int, acid::Pattern>>& to);
    enum Drag { none, draws, moves, stretches, lanes, lengths } drag = none; Place down, over; int grabbed = 0; bool moved = false; acid::Step laneValue;
};
