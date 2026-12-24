#pragma once
// SeqEditor.h - 2SIX's sequencer as a piano roll: three octaves in view, up to 64 steps, and the force of each step below.
//   click an empty place: a note (drag to the right: longer)      click a note: it goes      drag a note: to another place
//   drag its right end: it lasts longer      lane below: how hard      wheel, or drag the keys: other octaves
#include "SixProcessor.h"
#include "../ui/Common.h"

class SeqEditor : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    explicit SeqEditor (SixProcessor&);
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && f[0].endsWithIgnoreCase (".mid"); } void filesDropped (const juce::StringArray& f, int, int) override { remember(); proc.importMidi (proc.chosen(), f[0]); refresh(); centre(); }
    void refresh();                                      // from the window's timer
    void change (const std::function<void (seq::Pattern&)>&); void remember(); void undo() { back (past, future); } void redo() { back (future, past); }
    void copy() { board = shown; hasCopy = true; } void paste() { if (hasCopy) change ([this] (auto& p) { p = board; }); } void clear() { change ([] (auto& p) { p.count = 0; }); } void twice(); void move (int steps, int semitones); void setLength (int);
    int length() const { return shown.length; }
    // writing with the hands: a chord goes in where the cursor is, and it moves on when the last key is let go
    bool isRecording() const { return proc.recording.load(); } void record (bool); void rest(); void tie(); int cursor = 0;
    juce::Rectangle<float> cell (int step, int key) const; int stepsShown() const { return shown.length <= 16 ? 16 : shown.length <= 32 ? 32 : 64; } void centre();
private:
    static constexpr int kRows = 36; static constexpr float kLeft = 46.0f, kTop = 18.0f, kLane = 46.0f;
    float rowH() const { return ((float) getHeight() - kTop - kLane) / (float) kRows; } float stepW() const { return ((float) getWidth() - kLeft) / (float) stepsShown(); }
    int stepAt (float x) const { return juce::jlimit (0, stepsShown() - 1, (int) std::floor ((x - kLeft) / stepW())); } int keyAt (float y) const { return low + kRows - 1 - (int) std::floor ((y - kTop) / rowH()); }
    using Past = std::vector<std::pair<int, seq::Pattern>>; void back (Past& from, Past& to); void lane (const juce::MouseEvent&);
    SixProcessor& proc; seq::Pattern shown, before, board; bool hasCopy = false; int shownIndex = -1, shownVersion = -1, playing = -1, shownCursor = -1, low = 40, lowWas = 0, handsDown = 0;
    Past past, future; enum Drag { none, draws, moves, stretches, forces, scrolls, lengths } drag = none; seq::Note held; int grab = 0; bool moved = false;
};
