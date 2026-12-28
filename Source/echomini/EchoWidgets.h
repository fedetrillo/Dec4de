#pragma once
// EchoWidgets.h - what the 3CH0 M1N1 and the echo suite share: the parts of its front and the maths of its times.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"

namespace echotime
{
    static constexpr float kMinMs = 60.0f, kMaxMs = 360.0f, kLong = 4.0f;   // the Mini's slider; LONG = four times the tape
    static constexpr int kDivs = 9;
    const juce::StringArray& divisionNames();
    double divisionBeats (int i);
    double syncedMs (int division, double bpm);
}

// rendered pieces are opaque cells: fade their edge so the panel's own light carries on underneath
juce::Image fadeCells (const juce::Image& src, int cellH, bool round);

// Knob drawn from a Blender film strip (square cells stacked vertically, 2x).
class EmKnob : public juce::Component
{
public:
    EmKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~EmKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Image film;
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Push key bound to a bool parameter: out = on, pressed in = off, as on the machine. film: two cells (in, out).
class EmKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    EmKey (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    juce::Image film;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// The record head's slider. Free: 60 .. 360 ms (x4 with the long tape). In SYNC it steps through the divisions.
class EmTape : public juce::Component, public juce::SettableTooltipClient
{
public:
    // ids: the slider's own time; the rest (sync, div, long) are the same in every plugin that has it
    EmTape (juce::AudioProcessorValueTreeState&, const std::atomic<double>& hostBpm, const juce::String& timeId = "time");
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool hitTest (int x, int y) override;
    void refresh();                     // follows host tempo and automation
    static constexpr int kTravel = 460, kMargin = 40;
    juce::Image handle;
private:
    bool synced() const;
    float wanted() const;               // 0..1 along the slot
    void moveTo (float pos01);
    juce::AudioProcessorValueTreeState& apvts;
    const std::atomic<double>& bpm;
    std::atomic<float>& timeValue;
    juce::ParameterAttachment time, div;
    float shown = 0.5f, grab = 0.0f;
    bool dragging = false;
};

// the family's button row, with a tooltip
struct EmSegmented : Segmented, juce::SettableTooltipClient { using Segmented::Segmented; };
