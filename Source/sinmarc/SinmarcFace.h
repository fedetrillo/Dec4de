#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// A knob drawn from a Blender film strip (square cells stacked vertically, 2x).
class SmKnob : public juce::Slider
{
public:
    SmKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::Image& strip);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
private:
    juce::Image film;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// S1N M4RC4: the front of a Sinmarc B 2160 C. CONTRABAJO on the left, GUITARRA BAJA next to it, and the magic
// eye on top, whose two halves meet when the output stage gives all it has.
class SinmarcFace : public AmpFace
{
public:
    SinmarcFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<float>& supply);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::MouseCursor getMouseCursor() override;
    int height() const override { return 330; }
private:
    int choice (const char* id) const;
    void setChoice (const char* id, int v);
    int jackAt (juce::Point<int>) const;      // 0, 1: CONTRABAJO; 2, 3: GUITARRA BAJA; -1: none
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::atomic<float>& supply;
    LampSwitch power;
    juce::Image panel, panelOn[2], knobStrip;
    SmKnob vol1, treb1, bass1, vol2, treb2, bass2;
    Segmented inputSel;
    float eye = 0.0f, warm = 1.0f;
    int shown = -1;
};
