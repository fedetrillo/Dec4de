#pragma once
// BeatGrid.h - the grid of drums of a steps::BeatBank. Click: a hit, or none (drag for several). With shift, or the wheel: soft, as it is, accent. Right click: all of it. Ruler: how long it is.
#include "Beats.h"
#include "StepGrid.h"

namespace steps
{
class BeatGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    BeatGrid (juce::AudioProcessorValueTreeState& s, const juce::String& param, BeatBank& b, const Ink& i) : apvts (s), id (param), bank (b), ink (i) { refresh(); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void refresh();
    int chosen() const { return juce::jlimit (0, kBeats - 1, (int) apvts.getRawParameterValue (id)->load()); } int length() const { return shown.length; }
    void change (const std::function<void (Beat&)>&); void remember(); void undo() { back (past, future); } void redo() { back (future, past); } void copy() { board = bank.get (chosen()); hasCopy = true; } void paste() { if (hasCopy) change ([this] (Beat& b) { b = board; }); }
    void clear() { change ([] (Beat& b) { b.lanes = {}; }); } void twice(); void shift (int by); void setLength (int n) { if (n != shown.length) change ([n] (Beat& b) { b.length = juce::jlimit (1, kBeatSteps, n); }); }
    static constexpr int kRuler = 18; juce::Rectangle<float> cell (int lane, int step) const;
private:
    int stepsShown() const { return shown.length <= 16 ? 16 : kBeatSteps; } bool at (juce::Point<int>, int& lane, int& step) const; void menu (int lane, int step); using Past = std::vector<std::pair<int, Beat>>; void back (Past& from, Past& to);
    juce::AudioProcessorValueTreeState& apvts; const juce::String id; BeatBank& bank; const Ink ink; Beat shown, board; bool hasCopy = false; Past past, future; int shownIndex = -1, shownVersion = -1, playing = -1, overLane = -1, overStep = -1, lane = -1, last = 0; Hit brush;
};
}
