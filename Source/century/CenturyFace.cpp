#include "CenturyFace.h"
#include "../dsp/BassTools.h"
#include "CenturyImg.h"

using namespace juce;

namespace
{
    const Colour capBlack  (0xff2a2b2e);
    const Colour capChrome (0xffd2d5d9);
    const Colour capBlue   (0xff62acea);

    void drawLitRing (Graphics& g, Rectangle<float> j)
    {
        g.setColour (ui::accent.withAlpha (0.35f)); g.drawEllipse (j.expanded (4.0f), 3.0f);
        g.setColour (ui::accent); g.drawEllipse (j.expanded (2.5f), 1.5f);
    }
    Image img (const char* name)
    {
        int n = 0;
        if (auto* d = CenturyImg::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
        return {};
    }
    Image strip (const char* name)
    {
        int n = 0;
        if (auto* d = CenturyImg::getNamedResource (name, n)) return loadRoundFilmStrip (d, n);
        return {};
    }
}

// ============================================================ CenturyJacks
CenturyJacks::CenturyJacks (AudioProcessorValueTreeState& s, const String& pre)
    : att (*s.getParameter (pre + "injack"), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<float> CenturyJacks::jack (int i) const
{
    const float cx = getWidth() * 0.5f;
    return Rectangle<float> (34.0f, 34.0f).withCentre ({ cx, i == 0 ? 52.0f : (float) getHeight() - 40.0f });
}
void CenturyJacks::paint (Graphics& g)
{
    drawLitRing (g, jack (selected));
}
void CenturyJacks::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (jack (i).expanded (10.0f).contains (e.position) && i != selected)
            att.setValueAsCompleteGesture ((float) i);
}

// ============================================================ EqCurve
EqCurve::EqCurve (AudioProcessorValueTreeState& s, const String& pre)
    : low (s.getRawParameterValue (pre + "low")), mid (s.getRawParameterValue (pre + "paramid")),
      freq (s.getRawParameterValue (pre + "freq")), high (s.getRawParameterValue (pre + "high"))
{
    setInterceptsMouseClicks (false, false);
}
bool EqCurve::refresh()
{
    const float v[4] { low->load(), mid->load(), freq->load(), high->load() };
    bool changed = false;
    for (int i = 0; i < 4; ++i) if (v[i] != last[i]) { last[i] = v[i]; changed = true; }
    if (changed) repaint();
    return changed;
}
void EqCurve::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto r = getLocalBounds().toFloat();
    auto labels = r.removeFromBottom (14.0f);
    auto left = r.removeFromLeft (56.0f), right = r.removeFromRight (56.0f);
    auto plot = r.reduced (6.0f, 2.0f);

    g.setColour (Colour (0xffd9d9d9));
    g.setFont (F.narrow (11.0f));
    for (auto* side : { &left, &right })
    {
        auto s = *side;
        const auto j = side == &left ? Justification::centredRight : Justification::centredLeft;
        auto t = s.reduced (4.0f, 0);
        g.drawText ("SHELVING", t.withHeight (14.0f).withY (plot.getY() - 2.0f), j, false);
        g.drawText ("+15", t.withHeight (14.0f).withY (plot.getY() + 14.0f), j, false);
        g.drawText ("-15", t.withHeight (14.0f).withY (plot.getBottom() - 14.0f), j, false);
    }

    const double fLo = 30.0, fHi = 16000.0;
    auto xOf = [&] (double f) { return plot.getX() + (float) (std::log (f / fLo) / std::log (fHi / fLo)) * plot.getWidth(); };
    auto yOf = [&] (double db) { return plot.getCentreY() - (float) (jlimit (-16.0, 16.0, db) / 16.0) * (plot.getHeight() * 0.5f - 2.0f); };

    g.setColour (Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (plot.expanded (2.0f), 3.0f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
    g.setColour (Colours::white.withAlpha (0.08f));
    for (double f : { 100.0, 150.0, 1500.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
    // the FREQUENCY sweep range
    g.setColour (ui::accent.withAlpha (0.07f));
    g.fillRect (Rectangle<float>::leftTopRightBottom (xOf (150.0), plot.getY(), xOf (1500.0), plot.getBottom()));

    decade::CenturyEq::Params p { last[0] / 10.0, last[1] / 10.0, last[2] / 10.0, last[3] / 10.0 };
    Path curve, fill;
    const int N = 160;
    for (int i = 0; i <= N; ++i)
    {
        const double f = fLo * std::pow (fHi / fLo, (double) i / N);
        const float x = xOf (f), y = yOf (decade::CenturyEq::responseDb (p, f, 96000.0));
        if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getCentreY()); }
        else curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), plot.getCentreY()); fill.closeSubPath();
    g.setColour (ui::accent.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (ui::accent); g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    // centre marker of the paramid band
    const double fc = decade::CenturyEq::freqHz (p.freq);
    g.setColour (Colours::white);
    g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ xOf (fc), yOf (decade::CenturyEq::responseDb (p, fc, 96000.0)) }));

    g.setColour (Colour (0xffd9d9d9));
    g.setFont (F.narrow (11.0f));
    const std::pair<double, const char*> marks[] { { 40.0, "40 Hz" }, { 150.0, "150 Hz" }, { 600.0, "600 Hz" }, { 1500.0, "1.5 kHz" }, { 12000.0, "12 kHz" } };
    for (auto& [f, t] : marks)
        g.drawText (t, Rectangle<float> (60.0f, 14.0f).withCentre ({ xOf (f), labels.getCentreY() }), Justification::centred, false);
}

// ============================================================ GrMeter
void GrMeter::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::textDim);
    drawTracked (g, "GR", r.removeFromTop (14.0f), F.interBold (11.0f), 0.14f, Justification::centred);
    auto txt = r.removeFromBottom (15.0f);
    r.reduce (0, 3.0f);
    auto bar = r.withWidth (12.0f).withX (r.getX() + 14.0f);
    auto scale = r.withLeft (bar.getRight() + 6.0f);
    static constexpr float maxDb = 20.0f;
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (bar, 2.0f);
    // reduction grows down from 0 dB; colour warms up past 10 dB
    const float f = jlimit (0.0f, 1.0f, db / maxDb);
    auto fillR = bar.withHeight (f * bar.getHeight());
    g.setGradientFill (ColourGradient (ui::accent, 0, bar.getY(), Colour (0xffe8a33c), 0, bar.getBottom(), false));
    g.fillRoundedRectangle (fillR, 2.0f);
    g.setFont (F.interMed (9.5f));
    for (float d : { 0.0f, 3.0f, 6.0f, 10.0f, 15.0f, 20.0f })
    {
        const float y = bar.getY() + d / maxDb * bar.getHeight();
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) y, bar.getRight() + 1.0f, bar.getRight() + 4.0f);
        g.setColour (ui::textFaint);
        g.drawText (String ((int) d), Rectangle<float> (scale.getX(), y - 6.0f, 24.0f, 12.0f), Justification::centredLeft, false);
    }
    g.setColour (Colour (0xffd6d7d9));
    g.setFont (F.interMed (12.0f));
    g.drawText (db > 0.05f ? "-" + String (db, 1) + " dB" : "0 dB", txt, Justification::centred, false);
}

// ============================================================ the front
CenturyFace::CenturyFace (AudioProcessorValueTreeState& s, const String& prefix)
    : active (s),
      jacks (s, prefix),
      pre (s, prefix + "pre", "PRE", capBlack), sat (s, prefix + "sat", "SATURATION", capBlack),
      low (s, prefix + "low", "LOW", capBlack), paramid (s, prefix + "paramid", "PARAMID", capBlack),
      freq (s, prefix + "freq", "FREQUENCY", capChrome), high (s, prefix + "high", "HIGH", capBlack),
      post (s, prefix + "post", "POST", capBlue), curve (s, prefix)
{
    pre.setGeometry (60, 37.0f, 11.0f, 13.5f);
    sat.setGeometry (60, 37.0f, 11.0f, 13.5f);
    for (auto* k : { &low, &paramid, &high }) k->setGeometry (64, 41.0f, 12.0f, 15.0f);
    freq.setGeometry (72, 45.0f, 12.0f, 15.0f);
    post.setGeometry (80, 49.0f, 13.0f, 17.0f);
    // rendered knobs (the scale and the labels are printed on the rendered panel)
    panelImg = img ("panel_jpg");
    {
        auto kSmall = strip ("knob_small_jpg"), kMid = strip ("knob_mid_jpg");
        pre.setFilmStrip (kSmall, 64); sat.setFilmStrip (kSmall, 64);
        for (auto* k : { &low, &paramid, &high }) k->setFilmStrip (kMid, 64);
        freq.setFilmStrip (strip ("knob_freq_jpg"), 64);
        post.setFilmStrip (strip ("knob_post_jpg"), 64);
    }

    for (Component* c : std::initializer_list<Component*> { &jacks, &pre, &sat, &low, &paramid, &freq, &high, &post, &curve }) addAndMakeVisible (c);
    curve.refresh();
}

void CenturyFace::tick()
{
    curve.refresh();
    if (active.isOn() != lit) { lit = active.isOn(); repaint (lamp.expanded (12.0f).toNearestInt()); }
}

void CenturyFace::mouseDown (const MouseEvent& e)
{
    if (lamp.expanded (12.0f).contains (e.position)) { active.toggle(); tick(); }
}

void CenturyFace::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    // the faceplate is one Blender render (panel.expanded (4): black edge, chrome trim, printing, jacks, lamp);
    // the knobs are film strips and the EQ curve is drawn live into its dark window
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    Graphics::ScopedSaveState ss (g);
    Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.reduceClipRegion (clip);
    g.setOpacity (1.0f);
    g.drawImage (panelImg, pf.expanded (4.0f));
    auto br = secBrand.toFloat();
    paintBrand (g, br.withSizeKeepingCentre (br.getWidth(), 60.0f).translated (0, -12.0f), "C3NTURY", 54.0f);
    if (! lit) paintDarkLamp (g, lamp);
}

void CenturyFace::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());

    // ---- faceplate: INPUTS | PRE / SATURATION | EQUALIZATION | POST | brand
    panel = getLocalBounds().reduced (18, 16);
    auto pnl = panel;
    const auto secInput = pnl.removeFromLeft (100);
    const auto secGain  = pnl.removeFromLeft (112);
    secBrand = pnl.removeFromRight (196);
    const auto secPost  = pnl.removeFromRight (128);
    const auto secEq    = pnl;

    jacks.setBounds (secInput.reduced (4, 10));

    auto gcol = secGain.reduced (6, 6);
    pre.setBounds (gcol.removeFromTop (gcol.getHeight() / 2).withSizeKeepingCentre (96, 110).translated (0, 2));
    sat.setBounds (gcol.withSizeKeepingCentre (96, 110).translated (0, 2));

    auto eqr = secEq.reduced (16, 0).withTrimmedTop (34);
    auto knobs = eqr.removeFromTop (124);
    const int kw = knobs.getWidth() / 4;
    low.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    paramid.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    freq.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (112, 124).withY (knobs.getY()));
    high.setBounds (knobs.withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    curve.setBounds (eqr.withTrimmedTop (4).withTrimmedBottom (8));

    auto pc = secPost.reduced (4, 8);
    post.setBounds (pc.removeFromTop (148).withSizeKeepingCentre (126, 144));

    lamp = Rectangle<float> (14.0f, 14.0f).withCentre ({ (float) secBrand.getX() + 26.0f, (float) secBrand.getY() + 26.0f });
}
