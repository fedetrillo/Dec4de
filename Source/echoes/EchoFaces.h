#pragma once
// EchoFaces.h - the fronts of the echo suite, 1320 points wide. Coordinates are those of their Blender scripts
// (echo_front.py, super_front.py, ng4_front.py, baby_front.py, oilwide_front.py; slap_front.py wide), whose y starts 86 higher.
#include "EchoSuiteProcessor.h"

class EchoFace : public juce::Component
{
public:
    explicit EchoFace (EchoSuiteProcessor& p) : proc (p) {}
    virtual void tick() = 0;                             // from the editor's timer: keys, lamps, readouts
    virtual int height() const = 0;
protected:
    // a push key of the machine: drawn from a second picture of the panel in which every key is down
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        Key (std::function<bool()> isDown, std::function<void()> press) : down (std::move (isDown)), click (std::move (press)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void mouseDown (const juce::MouseEvent&) override { click(); refresh(); }
        void refresh() { if (const bool d = down(); d != shown) { shown = d; repaint(); } }
        void paint (juce::Graphics&) override;
        juce::Image pressed;                             // this key's piece of that picture
        std::function<bool()> down; std::function<void()> click;
        bool shown = false;
    };
    EmKnob& knob (const char* id, const juce::Image& film, float x, float y, float cell, const char* tip);
    Key& key (juce::Rectangle<float> at, const char* tip, std::function<bool()> isDown, std::function<void()> press);
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    bool on (const char* id) const { return value (id) > 0.5f; }
    void toggle (const char* id) { proc.setParam (id, on (id) ? 0.0f : 1.0f); }
    juce::String timesText (juce::String& division) const;      // what the machine's own plate shows

    EchoSuiteProcessor& proc;
    juce::Image panel, panelDown;
    juce::OwnedArray<EmKnob> knobs;
    juce::OwnedArray<Key> keys;
    juce::String shownText, shownDivision;
    bool powered = true;
};

std::unique_ptr<EchoFace> makeEchoFace (int model, EchoSuiteProcessor&);
