#pragma once
// PedalRowView.h - the row of pedals in a synth's window. Grab one by its name, or by any part without a control, and take it to its new place.
// It gives itself its size (1424 x 303, for a window 1440 wide): place it and call refresh() from the window's timer.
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
    static constexpr int kPedalH = 277, kHead = 26, kGap = 6;
private:
    struct Slot : juce::Component
    {
        Slot (PedalRowView&, juce::AudioProcessorValueTreeState&, int which); void paint (juce::Graphics&) override; void resized() override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
        PedalRowView& row; const int pedal; PedalView view; std::atomic<float>& on; int downX = 0, target = -1; bool lit = false; std::unique_ptr<ScreenField> echo;
    };
    void lay(); int placeOf (int pedal) const;
    PedalRow& pedalRow; juce::Colour accent; juce::OwnedArray<Slot> slots; PedalRow::Order order {}; int dropAt = -1;
};
}
