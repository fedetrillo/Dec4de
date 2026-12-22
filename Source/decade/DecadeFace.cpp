#include "DecadeFace.h"
#include "DecadeImg.h"

using namespace juce;

// ============================================================ ModeButtons
ModeButtons::ModeButtons (AudioProcessorValueTreeState& s, const String& paramId)
    : att (*s.getParameter (paramId), [this] (float v) { mode = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<int> ModeButtons::buttonRect (int i) const
{
    return Rectangle<int> (26, 26).withCentre ({ getWidth() / 2, 18 + i * 58 });
}
void ModeButtons::paint (Graphics& g)
{
    const char* names[] = { "SATURATION", "FUZZ" };
    for (int i = 0; i < 2; ++i)
    {
        const bool on = (mode == i + 1);
        auto r = buttonRect (i).toFloat();
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 3.0f), 3.0f);
        g.setGradientFill (ColourGradient (on ? Colours::white : Colour (0xffb5b8bc), r.getX(), r.getY(),
                                           on ? Colour (0xffd6d8db) : Colour (0xff8a8e93), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f, 1.0f);
        if (on) { g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (r.expanded (3.0f), 5.0f, 2.0f); }
        g.setColour (ui::text);
        drawTracked (g, names[i], Rectangle<float> (0, r.getBottom() + 5.0f, (float) getWidth(), 14.0f),
                     ui::Fonts::get().narrow (12.5f), 0.03f, Justification::centred);
    }
}
void ModeButtons::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (buttonRect (i).expanded (6).contains (e.getPosition()))
            att.setValueAsCompleteGesture ((float) (mode == i + 1 ? 0 : i + 1));
}

// ============================================================ DecadeFace
DecadeFace::DecadeFace (AudioProcessorValueTreeState& s, const String& prefix)
    : pre (s, prefix + "pre", "PRE", Colour (0xffece5d3)), post (s, prefix + "post", "POST", Colour (0xff62acea)),
      low (s, prefix + "low", "LOW", Colour (0xffbcbfc3)), mid (s, prefix + "mid", "MID", Colour (0xffbcbfc3)),
      high (s, prefix + "high", "HIGH", Colour (0xffbcbfc3)), modeButtons (s, prefix + "mode")
{
    {   // rendered faceplate and knobs (scales and labels are printed on the panel)
        int n = 0;
        if (auto* d = DecadeImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        auto film = [] (const char* name) { int m = 0; auto* d = DecadeImg::getNamedResource (name, m); return d ? loadRoundFilmStrip (d, m) : Image(); };
        pre.setFilmStrip (film ("knob_pre_jpg"), 64);
        post.setFilmStrip (film ("knob_post_jpg"), 64);
        auto eq = film ("knob_eq_jpg");
        for (auto* k : { &low, &mid, &high }) k->setFilmStrip (eq, 64);
    }

    for (Component* c : std::initializer_list<Component*> { &pre, &post, &low, &mid, &high, &modeButtons }) addAndMakeVisible (c);
}

void DecadeFace::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    // the faceplate is one Blender render (panel.expanded (4): edge, chrome trim, printing, jack, POWER lamp);
    // the knobs are film strips, the SATURATION / FUZZ buttons and the brand are drawn live
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 9.0f);
        g.reduceClipRegion (clip);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, pf.expanded (4.0f));
    }
    auto br = secBrand.toFloat();
    paintBrand (g, br.withSizeKeepingCentre (br.getWidth(), 56.0f).translated (0, -14.0f), "DIC4DE", 52.0f);
}

void DecadeFace::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());
    panel = getLocalBounds().reduced (18, 14);
    auto pnl = panel;
    pnl.removeFromLeft (110);
    const auto secGain = pnl.removeFromLeft (124 + 84 + 124 + 28);
    const auto secEq = pnl.removeFromLeft (124 * 3 + 28);
    secBrand = pnl;
    auto knobRow = [&] (Rectangle<int> sec) { return sec.withTrimmedTop (38).withHeight (140).reduced (14, 0); };
    auto gr = knobRow (secGain);
    pre.setBounds (gr.removeFromLeft (124).withHeight (136));
    post.setBounds (gr.removeFromRight (124).withHeight (136));
    modeButtons.setBounds (gr.withTrimmedTop (22).withHeight (110));
    auto er = knobRow (secEq);
    for (auto* k : { &low, &mid, &high }) k->setBounds (er.removeFromLeft (124).withHeight (136));
    ledRect = Rectangle<int> (10, 10).withCentre ({ secBrand.getCentreX() - 26, panel.getY() + panel.getHeight() / 2 + 40 });
}
