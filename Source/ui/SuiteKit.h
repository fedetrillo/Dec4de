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
    static juce::Font font (float height) { return ui::Fonts::get().interBold (height).withExtraKerningFactor (0.05f); }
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
            g.setColour (juce::Colours::white); g.setFont (font (small ? 14.0f : 22.0f));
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
class ScaledEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr float kMin = 0.5f, kMax = 2.0f;
    ScaledEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s) : juce::AudioProcessorEditor (p), apvts (s) {}
    ~ScaledEditor() override
    {
        if (! chosen) return;
        juce::PropertiesFile f (settingsFile());
        f.setValue ("windowScale", scale); f.saveIfNeeded();
    }
    float getScale() const { return scale; }
    void setScale (float s) { scale = juce::jlimit (kMin, kMax, s); chosen = true; fit(); }
    void viewResized() { fit(); }

    void paint (juce::Graphics& g) override { g.fillAll (ui::bg); }
    void resized() override
    {
        if (view == nullptr) return;
        if (! fitting)       // dragged by the corner, or by the host
        {
            const float s = juce::jlimit (kMin, kMax, (float) getWidth() / (float) view->getWidth());
            if (std::abs (s - scale) > 1.0e-4f) { scale = s; chosen = true; }
            apvts.state.setProperty ("uiScale", scale, nullptr);
        }
        view->setTransform (juce::AffineTransform::scale (scale));
    }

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
        scale = apvts.state.hasProperty ("uiScale") ? (float) apvts.state["uiScale"] : (float) juce::PropertiesFile (settingsFile()).getDoubleValue ("windowScale", 1.0);
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())      // never open larger than the screen
            scale = juce::jmin (scale, 0.96f * (float) d->userArea.getWidth() / (float) v.getWidth(), 0.92f * (float) d->userArea.getHeight() / (float) v.getHeight());
        scale = juce::jlimit (kMin, kMax, scale);
        setResizable (true, true);
        fit();
    }

private:
    void fit()
    {
        if (view == nullptr) return;
        const juce::ScopedValueSetter<bool> guard (fitting, true);
        const int w = view->getWidth(), h = view->getHeight();
        auto at = [] (int n, float s) { return juce::roundToInt ((float) n * s); };
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio ((double) w / (double) h);
            c->setSizeLimits (at (w, kMin), at (h, kMin), at (w, kMax), at (h, kMax));
        }
        setSize (at (w, scale), at (h, scale));
        resized();           // the size may not have changed, the view may have
        if (chosen) apvts.state.setProperty ("uiScale", scale, nullptr);
    }
    juce::AudioProcessorValueTreeState& apvts;
    juce::Component* view = nullptr;
    float scale = 1.0f;
    bool fitting = false, chosen = false;
};

} // namespace suite
