#pragma once
// RoomFace.h - the front of V1NT4GE R00M in the suite: a studio console of the seventies with every control in sight, and the room
// behind the control-room glass. It takes the stage and the strip under it, 1320 x 690 points; coordinates are those of its picture.
#include "ReverbFaces.h"

// The room in perspective: pictures of it from the small studio (CHARACTER 0) to the medium room (1), and over them the speaker and the
// microphones where the engine has them. The camera grows with the room, so it always fills the glass; the size is written on it.
class RoomView : public juce::Component
{
public:
    RoomView (ReverbSuiteProcessor&);
    void paint (juce::Graphics&) override;
    void tick();                       // draws again only if something moved
private:
    struct State
    {
        float character = 0, Lx = 1, Ly = 1, Lz = 1, sx = 0, sy = 0, mx = 0, my[2] {}, mz = 0;
        int cab = 0, mic = 0; bool speaker = true, room = true, mics = true, mono = false;
        auto all() const { return std::make_tuple (character, Lx, Ly, Lz, sx, sy, mx, my[0], my[1], mz, cab, mic, speaker, room, mics, mono); }
    };
    struct Sprite { juce::Image picture; juce::Point<float> at; };      // at: the pixel that goes on its point
    struct Lens                        // from metres (x to the right, y from the far wall to the glass, z up) to points of the view
    {
        explicit Lens (const State&);
        juce::Point<float> at (float x, float y, float z) const;
        float scale (float y) const;   // points per metre at that depth
        float top (float y) const;     // the highest thing that shows there
    private:
        float Lx, far, height, ww, hh;
    };
    State read() const;
    void paintRoom (juce::Graphics&);
    void paintSpeaker (juce::Graphics&, const Lens&) const;
    void paintMic (juce::Graphics&, const Lens&, float y, float z) const;
    void paintPaths (juce::Graphics&, const Lens&, const std::vector<juce::Point<float>>& mics, const std::vector<float>& depths, float z) const;
    void paintWords (juce::Graphics&) const;
    static void place (juce::Graphics&, const Sprite&, juce::Point<float> to, float scale);

    ReverbSuiteProcessor& proc;
    State now;
    std::array<Sprite, 3> cabs; std::array<Sprite, 4> heads; Sprite feet;
    juce::Image frames[2]; int shown[2] { -1, -1 };        // small studio, medium room: the one in use of each
};

class RoomFace : public ReverbFace
{
public:
    explicit RoomFace (ReverbSuiteProcessor&);
    ~RoomFace() override;
    void paint (juce::Graphics&) override;
    void tick() override;
    static constexpr int kW = 1320, kH = 690;
    std::function<void()> onAdvanced;  // its own ADVANCED key
private:
    // a knob from its film; the face writes its value
    struct Pot : EmKnob { using EmKnob::EmKnob; void paint (juce::Graphics&) override; };
    // a row of push keys on a choice, or one on a switch: the one that is in shows the lit picture
    struct Keys : juce::Component, juce::SettableTooltipClient
    {
        Keys (RoomFace&, const juce::String& id, juce::Rectangle<int> first, int count, bool lastIsAll);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        RoomFace& face; const juce::Point<int> origin; const int step, count; const bool all; int selected = 0; juce::ParameterAttachment att;
    };
    struct Press : juce::Component, juce::SettableTooltipClient { void mouseDown (const juce::MouseEvent&) override { if (act) act(); } std::function<void()> act; };
    struct Fader : juce::LookAndFeel_V4 { void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override; int getSliderThumbRadius (juce::Slider&) override { return 13; } juce::Image cap; };

    float pv (const char* id) const { return value (("vr_" + juce::String (id)).toRawUTF8()); }
    void pot (const char* id, const juce::Image& film, float x, float y, float cell, float below, float height, const char* tip);
    void row (float x, float width, float y, const juce::Image& film, std::initializer_list<std::pair<const char*, const char*>>);
    void keys (const char* id, int x, int y, int width, int count, const char* tip, bool lastIsAll = false);
    void drawLit (juce::Graphics&, juce::Rectangle<int> piece, juce::Point<int> to) const;
    void paintMeter (juce::Graphics&) const;
    void paintLamp (juce::Graphics&, juce::Point<float>, juce::Colour, float how) const;

    struct Written { juce::RangedAudioParameter* param; juce::Rectangle<float> at; float height; };
    juce::Image panel, lit;
    std::vector<Written> values;
    juce::OwnedArray<Pot> pots; juce::OwnedArray<Keys> rows;
    Fader faderLook; juce::Slider mix; juce::AudioProcessorValueTreeState::SliderAttachment mixAtt;
    Press advanced;
    RoomView view;
    float needle = -20.0f, hot = 0.0f, open = 0.0f; bool drawer = false;
};
