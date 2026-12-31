#pragma once
#include "Mixer.h"
#include "SceneData.h"

// The room. Drawn at 1600 x 900 and scaled whole; every copy opens the same one.
class Window : public juce::AudioProcessorEditor, public juce::TooltipClient, private juce::Timer
{
public:
    explicit Window (MixerProcessor&); ~Window() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getTooltip() override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // for the checks: where the thing with this name is, in window pixels
    juce::Point<int> find (const juce::String& name) const;
private:
    using P = juce::Point<float>; using R = juce::Rectangle<float>; using C = juce::Colour;
    struct Hit { R area; juce::String name; juce::MouseCursor::StandardCursorType cursor = juce::MouseCursor::PointingHandCursor; std::function<void (P)> down, drag, up; std::function<void()> twice; std::function<void (float)> wheel; std::function<bool (P)> inside; bool tip = true; };
    struct Give { MixerProcessor* to; float amount; bool hits, lead; };
    struct Seat { mix::Place p; float s, x, y, r, low, high, sx, sy; std::vector<int> own; int kind; C colour; juce::String name; bool dim; };
    struct Clash { int a, b; float l, h, z; bool low; };
    struct Knob { juce::String label, text; float min, max, step, value, rest; std::function<void (float)> put; std::function<void()> begin, end; };

    void timerCallback() override;
    void sit();                                     // works out where every bus is drawn
    void drawTop(); void drawRoom(); void drawModules(); void drawBus (float y); void drawYields (float y); void drawMixer (float y); void drawTable (float y); void drawPicker(); void drawMenu(); void drawTour();
    void header (float y, float h, int module, const char* name, const char* icon, const juce::String& note);
    void knob (float cx, float top, const Knob&);
    Hit& hit (R, const juce::String& name, std::function<void (P)> down = {});
    void square (R, const char* icon, const juce::String& name, std::function<void()>, bool on = false);
    void line (const char* path, float x, float y, C, float size = 20);
    void icon (int kind, C, float x, float y, float size);
    void text (const juce::String&, float x, float base, float size, C, int weight = 600, float align = 0, float most = 0, C halo = {});
    float textWidth (const juce::String&, float size, int weight = 600) const;
    juce::Font font (float size, int weight) const;
    void box (R, float corner, C fill, C edge = {}, float width = 1);
    void arrow (P a, float ra, P b, float rb, float amount, C, bool dots, float alpha, std::function<void()> pick);
    C reads (C) const;
    bool has (int m) const; void toggle (int m); float moduleHeight (int m) const; std::vector<int> fits (std::vector<int>) const;

    MixerProcessor* chosen(); int chosenIndex() const; std::vector<Give> givesOf (MixerProcessor&) const; Give* pairOf (std::vector<Give>&) const;
    void choose (MixerProcessor*); void link (MixerProcessor& from, MixerProcessor& to); void rename(); void endRename (bool keep);
    mix::Duck duckOf (MixerProcessor& me, const Give&) const; void setDuck (MixerProcessor& me, const Give&, const mix::Duck&);
    float usual (int seat, float octave) const; float curve (const std::array<float, mix::kBands>&, float octave) const;
    void listenTo (mix::Listen);
    void refreshListening();
    P roomOut (P p) const { return { (p.x - 20.33f) / 1.0547f - 20.0f, (p.y - 70.0f) / 1.0547f + 100.0f }; }
    P roomIn (P p) const { return { 20.33f + (p.x + 20.0f) * 1.0547f, 70.0f + (p.y - 100.0f) * 1.0547f }; }
    R roomIn (R r) const { const auto a = roomIn (r.getPosition()); return { a.x, a.y, r.getWidth() * 1.0547f, r.getHeight() * 1.0547f }; }

    MixerProcessor& mine; juce::Graphics* g = nullptr; const scene::Look* look = nullptr;
    juce::Typeface::Ptr bold, medium; std::vector<juce::Path> lines, solids;
    std::vector<MixerProcessor*> buses; std::vector<Seat> seats; std::vector<Hit> hits;
    juce::String sel, focus; std::vector<int> open { 0, 1 }; bool picking = false, menu = false, linking = false, graphOnly = false; int tour = -1, seen = 0; float hover = -1, turned = 0; P pointer;
    std::unique_ptr<Hit> held; bool wasMoving = false;
    std::array<float, mix::kBands> leadNow {}, meNow {}, cutNow {}; bool live = false; R graphArea;
    std::unique_ptr<juce::TextEditor> name; R nameArea; juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};
