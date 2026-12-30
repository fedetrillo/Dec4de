#pragma once
// StepGrid.h - the grid of steps of 2VC0 (twovco/StepGrid.h) for any synth with a steps::Bank and the parameter "pattern", in its own colours.
//   click an empty place: a note (drag to draw more)      click a note: it goes      drag a note: up, down or to another step
//   drag its right end: it lasts longer                   right click: everything about that step
//   lanes: click, or drag across                          ruler: how long the pattern is
#include "Bank.h"
#include "../ui/Common.h"

namespace steps
{
struct Ink        // main: notes; hot: with an accent; deep: quiet marks; onMain: writing over a note; lit: what is under the mouse or sounding
{
    juce::Colour main { 0xffe5382c }, hot { 0xffffd9a0 }, deep { 0xff6f1c17 }, onMain { 0xff1c0704 }, text { 0xffb9b5a8 }, dim { 0xff6d6a62 }, line { 0xff3d3a36 }, field { 0xff1a1917 },
        white { 0xffe6e0cf }, black { 0xff131312 }, row { 0xff2a2826 }, rowDark { 0xff1c1b1a }, beat { 0xff4b4842 }, lit { 0xffffffff };
};
class StepGrid : public juce::Component, public juce::TooltipClient
{
public:
    StepGrid (juce::AudioProcessorValueTreeState&, Bank&, const Ink&); int chosen() const { return juce::jlimit (0, acid::kPatterns - 1, (int) apvts.getRawParameterValue ("pattern")->load()); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String getTooltip() override;
    void refresh();                                      // from the window's timer
    // what the keys around the screen do to the pattern in it. All of it can be undone
    void change (const std::function<void (acid::Pattern&)>&); void undo() { back (past, future); } void redo() { back (future, past); } void shift (int steps, int semitones); void reverse(); void copy() { board = bank.get (chosen()); hasCopy = true; } void paste(); void clear(); void twice(); void setLength (int); void remember();
    int length() const { return shown.length; }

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
    juce::AudioProcessorValueTreeState& apvts; Bank& bank; const Ink ink; acid::Pattern shown, before, board; bool hasCopy = false; int shownIndex = -1, shownVersion = -1, playing = -1;
    std::vector<std::pair<int, acid::Pattern>> past, future; void back (std::vector<std::pair<int, acid::Pattern>>& from, std::vector<std::pair<int, acid::Pattern>>& to);
    enum Drag { none, draws, moves, stretches, lanes, lengths } drag = none; Place down, over; int grabbed = 0; bool moved = false; acid::Step laneValue;
};
} // namespace steps
