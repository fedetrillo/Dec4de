#pragma once
// SuiteKit.h - what every suite window shares (amps, bass, pedals): the box that picks what plays, the name of
// the plugin and a window that scales by dragging its corner. Header only.
//
//   class MyEditor : public suite::ScaledEditor
//   {   MyEditor (MyProcessor& p) : ScaledEditor (p, p.apvts), view (p) { attach (view, &view.sizeBtn); }
//       MyView view; };                       // a Component that is laid out at one fixed size, as if at 100 %
//   When the view changes its own size (a drawer opens) call viewResized().
#include <juce_audio_processors/juce_audio_processors.h>
#include "Common.h"

namespace suite
{

// Preferences of the user that belong to no session: one file for every suite. Several windows may hold it
// open, so reload() before reading or changing something.
inline juce::PropertiesFile::Options settingsFile()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "ZURR4 suites"; o.filenameSuffix = "settings"; o.folderName = "Zurra"; o.osxLibrarySubFolder = "Application Support";
    return o;
}

// The name of the plugin, in the lettering of the amps. Under the ZURR4 of the top bar it needs no ZURR4 of its own.
class Title : public juce::Component
{
public:
    explicit Title (juce::String pluginName) : text (std::move (pluginName)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override       // as large as the space allows
    {
        juce::GlyphArrangement ga; ga.addLineOfText (ui::Fonts::get().anton (40.0f).withExtraKerningFactor (0.02f), text, 0.0f, 0.0f);
        const auto b = ga.getBoundingBox (0, -1, false);
        paintBrand (g, getLocalBounds().toFloat(), text, juce::jmin (40.0f * ((float) getWidth() - 10.0f) / juce::jmax (1.0f, b.getWidth()), 1.05f * (float) getHeight()));
    }
private:
    juce::String text;
};

// What an amp is inspired by, in two lines at the left of its name.
class Original : public juce::Component, public juce::SettableTooltipClient
{
public:
    Original() { setTooltip ("The real gear behind this circuit. Brands belong to their owners, who have no part in this plugin and do not endorse it"); }
    void show (const juce::String& t) { text = t; repaint(); }
    int textWidth() const { return juce::jmin (getWidth(), (int) std::ceil (juce::GlyphArrangement::getStringWidth (ui::Fonts::get().interBold (14.0f), text))); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (0, 3);
        g.setColour (juce::Colour (0xff9a9da3)); g.setFont (ui::Fonts::get().interMed (11.5f));
        g.drawText ("Inspired by", r.removeFromTop (14), juce::Justification::centredRight, false);
        g.setColour (ui::text); g.setFont (ui::Fonts::get().interBold (14.0f));
        g.drawFittedText (text, r, juce::Justification::centredRight, 1, 0.8f);
    }
private:
    juce::String text;
};

// A name between two arrows. Click the name for the whole list.
class Picker : public juce::Component
{
public:
    Picker (const juce::String& prevTip, const juce::String& nextTip, const juce::String& nameTip)
    {
        prev.setTooltip (prevTip); next.setTooltip (nextTip); name.setTooltip (nameTip);
        prev.forward = false;
        prev.onClick = [this] { if (onStep) onStep (-1); };
        next.onClick = [this] { if (onStep) onStep (1); };
        name.onClick = [this] { if (onOpen) onOpen(); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &prev, &name, &next }) { c->setMouseCursor (juce::MouseCursor::PointingHandCursor); addAndMakeVisible (c); }
    }
    std::function<void (int)> onStep;
    std::function<void()> onOpen;
    void show (const juce::String& text, bool listOpen) { name.text = text; name.open = listOpen; name.repaint(); }
    void setSmall() { name.small = true; resized(); }      // for a pedal's slot
    void resized() override
    {
        auto r = getLocalBounds();
        const int w = name.small ? 24 : 40; prev.setBounds (r.removeFromLeft (w)); next.setBounds (r.removeFromRight (w));
        name.setBounds (r.reduced (name.small ? 2 : 4, 0));
    }
    static juce::Font font (float height) { return ui::Fonts::get().interBold (height); }      // the lettering of the preset box
private:
    struct Hot : juce::Component, juce::SettableTooltipClient
    {
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        std::function<void()> onClick;
    };
    struct Arrow : Hot
    {
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            if (isMouseOver()) { g.setColour (juce::Colour (0xff2c2d31)); g.fillRoundedRectangle (r, 6.0f); }
            const auto c = r.getCentre(); const float d = forward ? 4.0f : -4.0f;
            juce::Path p; p.startNewSubPath (c.x - d, c.y - 7.0f); p.lineTo (c.x + d, c.y); p.lineTo (c.x - d, c.y + 7.0f);
            g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        bool forward = true;
    } prev, next;
    struct Name : Hot
    {
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (juce::Colour (open || isMouseOver() ? 0xff34363b : 0xff27282c)); g.fillRoundedRectangle (r, 6.0f);
            g.setColour (open ? ui::accent : juce::Colour (0xff4a4d53)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
            g.setColour (ui::text); g.setFont (font (small ? 14.0f : 22.0f));
            if (small) { g.drawText (text, r.reduced (8.0f, 0.0f), juce::Justification::centred); return; }
            g.drawText (text, r.reduced (34.0f, 0.0f), juce::Justification::centred);
            juce::Path p; const float x = r.getRight() - 22.0f, y = r.getCentreY(), d = open ? -3.0f : 3.0f;
            p.startNewSubPath (x - 6.0f, y - d); p.lineTo (x, y + d); p.lineTo (x + 6.0f, y - d);
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        juce::String text;
        bool open = false, small = false;
    } name;
};

// An editor that shows one fixed layout at any size: drag the corner (the shape is kept) or use the gear menu.
// The size goes with the session ("uiScale" in the plugin state) and is the one new instances open at.
// When that size does not fit (a drawer opens on a small screen, or the host gives less room than asked for)
// everything is drawn smaller, all of it in view, and the chosen size comes back as soon as there is room.
class ScaledEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr float kMin = 0.5f, kMax = 2.0f;
    ScaledEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s) : juce::AudioProcessorEditor (p), apvts (s) {}
    ~ScaledEditor() override
    {
        if (! chosen) return;
        juce::PropertiesFile f (settingsFile());
        f.setValue ("windowScale", wanted); f.saveIfNeeded();
    }
    float getScale() const { return scale; }
    void setScale (float s) { wanted = juce::jlimit (kMin, kMax, s); chosen = true; fit(); }
    void viewResized() { fit(); }

    void paint (juce::Graphics& g) override { g.fillAll (ui::bg); }
    void resized() override
    {
        if (view == nullptr) return;
        if (! fitting)       // dragged by the corner, or by the host
        {
            scale = scaleFor (getWidth(), getHeight());
            // right after asking for a size it is the host's answer, not a size somebody chose
            if (juce::Time::getMillisecondCounter() - asked > (juce::uint32) kAnswerMs && std::abs (scale - wanted) > 1.0e-4f)
            {
                wanted = scale; chosen = true;
                apvts.state.setProperty ("uiScale", wanted, nullptr);
            }
        }
        place();
    }
    // Some hosts (Ableton Live) cut the window to the screen while it is being asked for, and then only the frame
    // around the editor hears about it.
    void parentSizeChanged() override { if (! fitting) startTimer (kSettleMs); }

protected:
    // last thing in the constructor. The view already has its size, at 100 %
    void attach (juce::Component& v, SizeButton* menu)
    {
        view = &v;
        addAndMakeVisible (v);
        if (menu != nullptr)
        {
            menu->sizes = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
            menu->getScale = [this] { return scale; };
            menu->setScale = [this] (float s) { setScale (s); };
        }
        wanted = apvts.state.hasProperty ("uiScale") ? (float) apvts.state["uiScale"] : (float) juce::PropertiesFile (settingsFile()).getDoubleValue ("windowScale", 1.0);
        wanted = juce::jlimit (kMin, kMax, wanted);
        setResizable (true, true);
        fit();
    }

private:
    static constexpr int kSettleMs = 250, kAnswerMs = 600;

    // the largest scale that shows the whole view in that room
    float scaleFor (int w, int h) const
    {
        const float byWidth = (float) w / (float) view->getWidth(), byHeight = (float) (h + 1) / (float) view->getHeight();     // + 1: the height is rounded
        return juce::jlimit (0.1f, kMax, juce::jmin (byWidth, byHeight));
    }
    void place()
    {
        const float left = juce::jmax (0.0f, 0.5f * ((float) getWidth() - scale * (float) view->getWidth()));
        view->setTransform (juce::AffineTransform::scale (scale).translated (left < 1.0f ? 0.0f : left, 0.0f));
    }
    // never larger than the screen the window is on
    float screenLimit() const
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* d = getPeer() != nullptr ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
        if (d == nullptr) return kMax;
        return juce::jmin (0.96f * (float) d->userArea.getWidth() / (float) view->getWidth(), 0.92f * (float) d->userArea.getHeight() / (float) view->getHeight());
    }
    void fit()
    {
        if (view == nullptr) return;
        ask (juce::jmax (kMin, juce::jmin (wanted, screenLimit())));
        if (chosen) apvts.state.setProperty ("uiScale", wanted, nullptr);
        startTimer (kSettleMs);
    }
    void ask (float s)
    {
        const juce::ScopedValueSetter<bool> guard (fitting, true);
        asked = juce::Time::getMillisecondCounter();
        scale = s;
        const int w = view->getWidth(), h = view->getHeight();
        auto at = [] (int n, float f) { return juce::roundToInt ((float) n * f); };
        if (auto* c = getConstrainer())
        {
            const float low = juce::jmin (kMin, s);
            c->setFixedAspectRatio ((double) w / (double) h);
            c->setSizeLimits (at (w, low), at (h, low), at (w, kMax), at (h, kMax));
        }
        setSize (at (w, s), at (h, s));
        place();             // the size may not have changed, the view may have
    }
    // once the host has had its say: if the frame it left is smaller than the window, the window goes down to it
    void timerCallback() override
    {
        stopTimer();
        const auto* frame = getParentComponent();
        if (view == nullptr || frame == nullptr || frame->getWidth() < 50 || frame->getHeight() < 50) return;
        if (frame->getWidth() >= getWidth() - 1 && frame->getHeight() >= getHeight() - 1) return;
        ask (scaleFor (frame->getWidth(), frame->getHeight() - 1));
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::Component* view = nullptr;
    float scale = 1.0f, wanted = 1.0f;      // as drawn, and as chosen
    juce::uint32 asked = 0;
    bool fitting = false, chosen = false;
};

} // namespace suite
