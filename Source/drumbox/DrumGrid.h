#pragma once
// DrumGrid.h - TR31NT4's screen: the twelve tracks, all of them in view, and a lane with one thing of every hit of the chosen pad.
//   click or drag on the steps: hits, or takes them away      drag a hit up and down: how hard      right click: everything about it
//   the names at the left: choose the pad and hear it; M and S      ruler: how long the pattern is      lane: drag across; double click for rest
#include "DrumProcessor.h"

class DrumGrid : public juce::Component, public juce::TooltipClient
{
public:
    explicit DrumGrid (DrumProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override; void refresh();
    void change (const std::function<void (drum::Pattern&)>&); void undo() { back (past, future); } void redo() { back (future, past); } void remember();
    void shift (int steps); void copy() { board = get (key()); hasCopy = true; } void paste(); void clear (bool onlyPad); void twice(); void setLength (int); void load (const std::vector<drum::Pattern>&); void random (bool onlyPad); void mutate (bool onlyPad);
    // the same screen, for the fill of the pattern: the bar it is in, faint up to where the fill starts. The ruler moves its start
    void setFill (bool); bool isFill() const { return drawsFill; } void keepFill (bool); void newFill();
    int length() const { return shown.length - shown.from; }

    enum Lane { velocity = 0, chance, rolls, place, pitch, decay, pan, filter, balance, kLanes }; void setLane (int l) { lane = l; repaint(); } int getLane() const { return lane; }
    juce::Rectangle<float> cell (int step, int pad) const; juce::Rectangle<float> laneCell (int step) const; juce::Rectangle<float> tab (int) const;
    static constexpr float kLeft = 132.0f, kRuler = 16.0f, kRow = 20.0f, kLane = 62.0f; static constexpr int kTall = (int) (kRuler + 12 * kRow + 8 + kLane);
private:
    int key() const { return proc.chosen() + (drawsFill ? drum::kPatterns : 0); } drum::Pattern get (int key) const; void set (int key, const drum::Pattern&); bool drawsFill = false;
    int stepsShown() const { return shown.length <= 16 ? 16 : shown.length <= 32 ? 32 : 64; } int stepAt (float x) const; void flip (const char* what, int pad); void menu (int pad, int step); void lanePaint (juce::Graphics&) const; void setLaneValue (int step, float y);
    static int valueOf (const drum::Hit&, int lane); static void setValue (drum::Hit&, int lane, int v); static juce::Range<int> rangeOf (int lane); static juce::String textOf (int lane, int v);
    void back (std::vector<std::pair<int, drum::Pattern>>& from, std::vector<std::pair<int, drum::Pattern>>& to);
    DrumProcessor& proc; drum::Pattern shown, board; bool hasCopy = false; int shownIndex = -1, shownVersion = -1, playing = -1, lane = velocity, shownPad = -1, flags = -1; std::vector<std::pair<int, drum::Pattern>> past, future;
    enum Drag { none, writes, erases, hardness, lanes, lengths } drag = none; int downPad = 0, downStep = 0, startVel = 100, overStep = -1, overPad = -1, overTab = -1; bool moved = false;
};
