#pragma once
// ReverbFaces.h - the fronts of the reverb suite. A front takes the whole stage, 1320 x 540 points, over the strip with the
// suite's own controls (a smaller one is centred, a larger one drawn smaller); the room has no strip. Coordinates of a box are those of its picture (at 2x).
#include "ReverbSuiteProcessor.h"
#include "../echomini/EchoWidgets.h"
#include "../vintageroom/VrBody.h"

class ReverbFace : public juce::Component
{
public:
    explicit ReverbFace (ReverbSuiteProcessor& p) : proc (p) {}
    virtual void tick() = 0;                             // from the editor's timer: lamps, needles, springs
protected:
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    bool on (const char* id) const { return value (id) > 0.5f; }
    void toggle (const char* id) { proc.setParam (id, on (id) ? 0.0f : 1.0f); }
    ReverbSuiteProcessor& proc;
};

// the springs, seen through their window, moving; pressing it kicks them
class SpringWindow : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpringWindow (ReverbSuiteProcessor&, const char* film, bool frame);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();
private:
    ReverbSuiteProcessor& proc; const bool framed; juce::Image film; int shown = 0;
};

class BoxFace : public ReverbFace
{
public:
    // panel: its picture; part: what of it is the box, in points
    BoxFace (ReverbSuiteProcessor&, const char* panel, juce::Rectangle<int> part);
    void paint (juce::Graphics&) override;
    void tick() override;
protected:
    static constexpr int kStageW = 1320, kStageH = 540;
    void knob (const char* id, const char* film, float x, float y, float cell, const char* tip);
    void lamp (const char* picture, juce::Rectangle<int> at, std::function<bool()> lit);                       // a piece of the panel as it looks when lit, or thrown
    void press (juce::Rectangle<int> at, const char* tip, std::function<void()> action);                       // a switch, a foot, a pad
    const juce::Rectangle<int> part;
private:
    struct Lamp { juce::Image picture; juce::Rectangle<int> at; std::function<bool()> lit; bool shown = false; };
    struct Press : juce::Component, juce::SettableTooltipClient { void mouseDown (const juce::MouseEvent&) override { act(); } std::function<void()> act; };
    juce::Image panel; std::vector<Lamp> lamps; juce::OwnedArray<EmKnob> knobs; juce::OwnedArray<Press> presses;
};

class RoomFace : public ReverbFace
{
public:
    explicit RoomFace (ReverbSuiteProcessor&);
    void tick() override { body.tick (proc.outLevel.load()); }
    void resized() override {}
    static constexpr int kW = 1320, kH = 584;
    VrBody body;
};

std::unique_ptr<ReverbFace> makeReverbFace (int model, ReverbSuiteProcessor&);
juce::Image reverbPicture (const char* name);
