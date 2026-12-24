#pragma once
// Compare.h - two settings of the whole plugin, A and B, one click from each other.
//
// Only the side that is not playing is stored, as text in the plugin's state ("abOther"), so it goes with the session
// without the processor doing anything. The first time you go to a side it starts as a copy of the other.
//   Compare ab { apvts };  ab.keep = what is not a parameter (which preset, the IR);  CompareBar bar { ab, &match };
#include "LevelMatch.h"
#include "Common.h"

namespace suite
{

class Compare
{
public:
    explicit Compare (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

    std::function<void (juce::ValueTree&)> save;              // what is not a parameter, as properties
    std::function<void (const juce::ValueTree&)> load;
    std::function<bool (const juce::String& id)> leave;       // parameters that act when they change (a kick to the springs): not touched
    std::function<void()> before;                             // about to load the other side

    int side() const { return (int) apvts.state.getProperty ("abSide", 0) != 0 ? 1 : 0; }
    void go (int to)
    {
        if (to == side()) return;
        const auto other = apvts.state.getProperty ("abOther", "").toString();
        copy(); apvts.state.setProperty ("abSide", to, nullptr);
        if (other.isEmpty()) return;
        if (before) before();
        const auto tree = juce::ValueTree::fromXml (other); if (! tree.isValid()) return;
        const auto values = tree.getChildWithName ("VALUES");
        each ([&] (juce::RangedAudioParameter& p)
        {
            if (! values.hasProperty (p.paramID)) return;       // newer than what was stored
            const float v = p.convertTo0to1 ((float) values[p.paramID]);
            if (std::abs (v - p.getValue()) < 1.0e-6f) return;
            p.beginChangeGesture(); p.setValueNotifyingHost (v); p.endChangeGesture();
        });
        if (load) load (tree);
    }
    void toggle() { go (1 - side()); }
    void copy() { apvts.state.setProperty ("abOther", now(), nullptr); }      // the other side becomes what plays now

private:
    template <typename Fn> void each (Fn&& fn)
    {
        for (auto* q : apvts.processor.getParameters())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (q); p != nullptr && ! (leave && leave (p->paramID))) fn (*p);
    }
    juce::String now()
    {
        juce::ValueTree tree ("SIDE"), values ("VALUES");
        each ([&] (juce::RangedAudioParameter& p) { values.setProperty (p.paramID, p.convertFrom0to1 (p.getValue()), nullptr); });
        if (save) save (tree);
        tree.appendChild (values, nullptr);
        return tree.toXmlString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
    }
    juce::AudioProcessorValueTreeState& apvts;
};

// A | B, COPY TO the other side and, where models can be changed, MATCH LEVEL.
class CompareBar : public juce::Component, private juce::Timer
{
public:
    CompareBar (Compare& c, LevelMatch* m) : ab (c), match (m)
    {
        for (int i = 0; i < 2; ++i)
        {
            side[i].text = i == 0 ? "A" : "B"; side[i].setTooltip ("Two settings of everything, one click from each other. Set one up, go to the other, change what you like and compare");
            side[i].onClick = [this, i] { ab.go (i); refresh(); };
            addAndMakeVisible (side[i]);
        }
        copy.onClick = [this] { ab.copy(); copied = 8; refresh(); }; addAndMakeVisible (copy);
        level.setTooltip ("Changing model keeps the loudness: play, and the volume of the new one moves until it is as loud as the one before. Moving that volume yourself ends it");
        level.lamp = true; level.text = "MATCH LEVEL"; level.onClick = [this] { match->setOn (! match->isOn()); refresh(); };
        if (match != nullptr) addAndMakeVisible (level);
        refresh(); startTimerHz (8);
    }
    int width() const { return match != nullptr ? 292 : 164; }
    static constexpr int kHeight = 28;
    void resized() override
    {
        auto r = getLocalBounds(); side[0].setBounds (r.removeFromLeft (34)); side[1].setBounds (r.removeFromLeft (34)); r.removeFromLeft (6);
        copy.setBounds (r.removeFromLeft (90)); r.removeFromLeft (10); level.setBounds (r.removeFromLeft (118));
    }
private:
    struct Key : juce::Component, juce::SettableTooltipClient
    {
        Key() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void show (const juce::String& t, bool isLit) { if (t == text && isLit == lit) return; text = t; lit = isLit; repaint(); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f); const auto accent = ui::accentFor (this); const bool full = lit && ! lamp;
            g.setColour (full ? accent : juce::Colour (isMouseOver() ? 0xff34363b : 0xff27282c)); g.fillRoundedRectangle (r, 5.0f);
            if (! full) { g.setColour (juce::Colour (0xff3a3c41)); g.drawRoundedRectangle (r, 5.0f, 1.0f); }
            if (lamp) { const auto dot = juce::Rectangle<float> (7, 7).withCentre ({ r.getX() + 13.0f, r.getCentreY() }); g.setColour (lit ? accent : juce::Colour (0xff4a4d53)); g.fillEllipse (dot); r.removeFromLeft (18.0f); }
            g.setColour (full ? juce::Colour (0xff101113) : lamp && ! lit ? ui::textDim : ui::text);
            g.setFont (ui::Fonts::get().interBold (text.length() == 1 ? 15.0f : 11.0f)); g.drawText (text, r, juce::Justification::centred, false);
        }
        std::function<void()> onClick; juce::String text; bool lit = false, lamp = false;
    };
    void timerCallback() override { if (copied > 0) --copied; blink = ! blink; refresh(); }
    void refresh()
    {
        const int s = ab.side(); for (int i = 0; i < 2; ++i) side[i].show (side[i].text, i == s);
        const juce::String other = s == 0 ? "B" : "A"; copy.show (copied > 0 ? "COPIED" : "COPY TO " + other, false);
        copy.setTooltip ("Makes " + other + " the same as what you hear now");
        if (match != nullptr) level.show (level.text, match->isOn() && ! (match->isWorking() && blink));      // blinks while it listens
    }
    Compare& ab; LevelMatch* match; Key side[2], copy, level; int copied = 0; bool blink = false;
};

} // namespace suite
