#pragma once
// PedalRowView.h - the row of pedals in a synth's window. Grab one by its name, or by any part without a control, and take it to its new place.
// The lamp by each name switches it on and off. Closed, only the names stay: they can still be switched, moved and synced.
// It gives itself its size (some 1424 wide, for a window of 1440): place it, put toggleButton somewhere in the header, follow onSize and call refresh() from the window's timer.
#include "PedalRow.h"
#include "ScreenField.h"
#include "../pedals/PedalView.h"

namespace fx
{
class PedalRowView : public juce::Component
{
public:
    PedalRowView (juce::AudioProcessorValueTreeState&, PedalRow&, juce::Colour accent);
    void refresh(); void paintOverChildren (juce::Graphics&) override;
    bool isOpen() const; void setOpen (bool);            // goes with the session ("pedalsOpen" in the state)
    std::function<void()> onSize; juce::TextButton toggleButton { "PEDALS" };
    static constexpr int kPedalH = 277, kHead = 26, kGap = 6;
private:
    struct Slot : juce::Component
    {
        Slot (PedalRowView&, juce::AudioProcessorValueTreeState&, int which); void paint (juce::Graphics&) override; void resized() override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
        bool onLamp (juce::Point<int> p) const { return p.x < 24 && p.y < kHead; }
        PedalRowView& row; const int pedal; PedalView view; juce::RangedAudioParameter& on; int downX = 0, target = -1; bool lit = false; std::unique_ptr<ScreenField> sync;
    };
    void lay(); int placeOf (int pedal) const; void fit();
    juce::AudioProcessorValueTreeState& apvts; PedalRow& pedalRow; juce::Colour accent; juce::OwnedArray<Slot> slots; PedalRow::Order order {}; int dropAt = -1; bool open = true;
};
}
