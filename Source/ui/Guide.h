// Guide.h - the short guide behind the "?" of a plugin: numbers over its controls, and below them what each one is for.
// A plugin with a drawer shows a GuidePanel there, and draws the numbers over its own controls from paintOverChildren with
// GuidePanel::badge. The first time a plugin is opened on a computer its guide is open, with a band that points at the button
// that brings it back: if (guide::firstTime (name)) show it with welcome (x of the button), and guide::seen (name) when it is closed. Keep the texts up to date: whatever a new version changes, changes here too.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Common.h"
#include <functional>
#include <vector>

namespace guide
{
// Kept on the computer, by plugin, never in the session or a preset: so it does not come back in every track
inline juce::PropertiesFile::Options seenFile()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "ZURR4 guides"; o.filenameSuffix = "settings"; o.folderName = "Zurra"; o.osxLibrarySubFolder = "Application Support";
    return o;
}
inline bool firstTime (const juce::String& plugin) { return ! juce::PropertiesFile (seenFile()).getBoolValue (plugin.removeCharacters (" ")); }
inline void seen (const juce::String& plugin) { juce::PropertiesFile f (seenFile()); f.setValue (plugin.removeCharacters (" "), true); f.saveIfNeeded(); }
}

// What opens and closes it, for every window: a button in the colour of the plugin that says so. A bare "?" went unseen
class GuideButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kWidth = 92, kHeight = 30;
    GuideButton() { setTooltip ("What everything is, in short"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onClick;
    void setOn (bool b) { on = b; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? ui::text : ui::accentFor (this).brighter (isMouseOver() ? 0.25f : 0.0f)); g.fillRoundedRectangle (r, 0.5f * r.getHeight());
        g.setColour (juce::Colour (0xff101113)); g.setFont (ui::Fonts::get().interBold (14.0f));
        g.drawText (on ? "CLOSE" : "?  GUIDE", getLocalBounds(), juce::Justification::centred, false);
    }
private:
    bool on = false;
};

class GuidePanel : public juce::Component
{
public:
    struct Entry { const char *title, *text; };

    // `numbered`: how many of the entries, from the first, have their number on the window. The others get a "?"
    GuidePanel (std::vector<Entry> list, int columnsToUse, int numbered)
        : entries (std::move (list)), columns (columnsToUse), numbers (numbered) {}

    std::function<void()> onClose;      // a click anywhere on it
    void mouseDown (const juce::MouseEvent&) override { if (onClose) onClose(); }
    // the first time: a band on top whose arrow points up at the GUIDE button, at this x of the panel. Below 0, none
    void setWelcome (int buttonX) { arrowX = buttonX; repaint(); }
    bool welcoming() const { return arrowX >= 0; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff111214));
        g.setColour (juce::Colour (0xff1f2023)); g.drawHorizontalLine (0, 0.0f, (float) getWidth());
        auto& F = ui::Fonts::get();
        if (welcoming()) paintWelcome (g);
        const int top = welcoming() ? kBand + 14 : kMargin, rows = ((int) entries.size() + columns - 1) / columns;
        const int w = (getWidth() - 2 * kMargin) / columns, h = (getHeight() - top - (welcoming() ? 4 : kMargin)) / juce::jmax (1, rows);
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& e = entries[(size_t) i];
            auto cell = juce::Rectangle<int> (kMargin + w * (i % columns), top + h * (i / columns), w, h).withTrimmedRight (24);
            auto title = cell.removeFromTop (26);
            badge (g, title.removeFromLeft (22).getCentre(), i < numbers ? juce::String (i + 1) : juce::String ("?"), ui::accentFor (this));
            title.removeFromLeft (10); cell.removeFromLeft (32); cell.removeFromTop (4);
            g.setColour (ui::text); g.setFont (F.interBold (14.0f));
            g.drawText (e.title, title, juce::Justification::centredLeft, false);
            juce::AttributedString s; s.setLineSpacing (3.0f); s.append (e.text, F.interMed (13.0f), juce::Colour (0xffb9bcc1));
            s.draw (g, cell.toFloat());
        }
    }

    static void badge (juce::Graphics& g, juce::Point<int> centre, const juce::String& t, juce::Colour c)
    {
        const auto r = juce::Rectangle<float> (20.0f, 20.0f).withCentre (centre.toFloat());
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (r.expanded (2.0f));
        g.setColour (c); g.fillEllipse (r);
        g.setColour (juce::Colour (0xff101113)); g.setFont (ui::Fonts::get().interBold (12.0f));
        g.drawText (t, r, juce::Justification::centred, false);
    }

private:
    void paintWelcome (juce::Graphics& g)
    {
        auto& F = ui::Fonts::get(); const auto c = ui::accentFor (this); const float x = (float) arrowX;
        juce::Path arrow; arrow.addTriangle (x - 13.0f, 12.0f, x + 13.0f, 12.0f, x, 0.0f);
        auto band = getLocalBounds().withHeight (kBand).withTrimmedTop (11);
        g.setColour (c); g.fillPath (arrow); g.fillRect (band);
        band.reduce (kMargin, 0); auto ok = band.removeFromRight (104).reduced (0, 6);
        g.setColour (juce::Colour (0xff101113)); g.fillRoundedRectangle (ok.toFloat(), 0.5f * (float) ok.getHeight());
        g.setFont (F.interBold (15.0f)); g.drawFittedText ("Welcome! This is what everything does. To see it again, click  ? GUIDE  up here, whenever you need it.", band.withTrimmedRight (16), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (c); g.setFont (F.interBold (14.0f)); g.drawText ("GOT IT", ok, juce::Justification::centred, false);
    }
    static constexpr int kMargin = 18, kBand = 51;
    int arrowX = -1;
    std::vector<Entry> entries;
    int columns, numbers;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuidePanel)
};
