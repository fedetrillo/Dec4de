#include "B400Face.h"
#include "B400Params.h"
#include "B400Img.h"

using namespace juce;

namespace
{
    const Colour capChrome (0xffd2d5d9);
    constexpr const char* kBandLabels[6] = { "LO BASS", "HI BASS", "LO MID", "HI MID", "LO TREBLE", "HI TREBLE" };

    void drawLitRing (Graphics& g, Rectangle<float> j)
    {
        g.setColour (ui::accent.withAlpha (0.35f)); g.drawEllipse (j.expanded (3.5f), 3.0f);
        g.setColour (ui::accent); g.drawEllipse (j.expanded (2.0f), 1.5f);
    }
    Image img (const char* name)
    {
        int n = 0;
        if (auto* d = B400Img::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
        return {};
    }
    Image filmStrip (const char* name)
    {
        int n = 0;
        if (auto* d = B400Img::getNamedResource (name, n)) return loadRoundFilmStrip (d, n);
        return {};
    }
}

// ============================================================ strip
B400Strip::B400Strip (AudioProcessorValueTreeState& s, const String& pre)
    : chAtt (*s.getParameter (pre + "channel"), [this] (float v) { channel = roundToInt (v); repaint(); }, nullptr),
      jackAtt (*s.getParameter (pre + "injack"), [this] (float v) { jackSel = roundToInt (v); repaint(); }, nullptr),
      footAtt (*s.getParameter (pre + "harmon"), [this] (float v) { foot = v > 0.5f; repaint(); }, nullptr)
{
    chAtt.sendInitialUpdate(); jackAtt.sendInitialUpdate(); footAtt.sendInitialUpdate();
    setTooltip ("Click a jack to plug in (1 = high, 2 = low). Shift-click the other channel to use both. FOOTSWITCH engages the harmonics.");
}
Rectangle<float> B400Strip::jack (int ch, int idx) const
{
    // same places as in b4ss_front.py: rows at 274 / 344 / 414 of the window, the box starts at 226
    const float cx = getWidth() * 0.5f;
    if (ch == 2) return Rectangle<float> (22.0f, 22.0f).withCentre ({ cx, 188.0f });
    return Rectangle<float> (22.0f, 22.0f).withCentre ({ cx + (idx == 0 ? -34.0f : 34.0f), ch == 0 ? 48.0f : 118.0f });
}
void B400Strip::paint (Graphics& g)
{
    for (int ch = 0; ch < 2; ++ch)
        if (channel == 2 || channel == ch) drawLitRing (g, jack (ch, jackSel));
    if (foot) drawLitRing (g, jack (2, 0));
}
void B400Strip::mouseDown (const MouseEvent& e)
{
    if (jack (2, 0).expanded (8.0f).contains (e.position)) { footAtt.setValueAsCompleteGesture (foot ? 0.0f : 1.0f); return; }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 2; ++i)
            if (jack (ch, i).expanded (8.0f).contains (e.position))
            {
                int next = ch;
                if (e.mods.isShiftDown() && channel != ch && channel != 2) next = 2;    // add the other channel
                else if (e.mods.isShiftDown() && channel == 2) next = 1 - ch;           // unplug this one
                if (next != channel) chAtt.setValueAsCompleteGesture ((float) next);
                if (i != jackSel) jackAtt.setValueAsCompleteGesture ((float) i);
                return;
            }
}

// ============================================================ the front
B400Face::B400Face (AudioProcessorValueTreeState& s, const String& pre)
    : active (s),
      vol1 (s, pre + "vol1", "VOLUME", capChrome), slope (s, pre + "slope", "SLOPE", capChrome),
      level (s, b400kit::ownId (pre, "level"), "LEVELS", capChrome), harm (s, pre + "harm", "HARMONICS", capChrome),
      vol2 (s, pre + "vol2", "VOLUME", capChrome), treble (s, pre + "treble", "TREBLE", capChrome),
      middle (s, pre + "middle", "MIDDLE", capChrome), bass (s, pre + "bass", "BASS", capChrome),
      strip (s, pre), pChannel (s.getRawParameterValue (pre + "channel")), pFoot (s.getRawParameterValue (pre + "harmon"))
{
    for (int k = 0; k < 6; ++k)
    {
        bands[(size_t) k] = std::make_unique<FaceKnob> (s, pre + b400kit::kBandIds[k], kBandLabels[k], capChrome);
        bands[(size_t) k]->setGeometry (64, 40.0f, 11.0f, 12.5f);
        bands[(size_t) k]->setVintage (true);
        bands[(size_t) k]->setScaleLabels ({ "-12", "", "", "0", "", "", "+12" });
        bands[(size_t) k]->setLabelOnTop (true);
    }
    for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass }) k->setGeometry (70, 44.0f, 11.5f, 14.0f);
    for (auto* k : { &level, &harm }) k->setGeometry (76, 46.0f, 12.0f, 15.0f);
    for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass, &level, &harm }) k->setVintage (true);
    // rendered knobs (the scales and the labels are printed on the rendered panel)
    panelImg = img ("panel_jpg");
    {
        auto kVol = filmStrip ("knob_vol_jpg"), kDist = filmStrip ("knob_dist_jpg"), kBand = filmStrip ("knob_band_jpg");
        for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass }) k->setFilmStrip (kVol, 64);
        for (auto* k : { &level, &harm }) k->setFilmStrip (kDist, 64);
        for (auto& k : bands) k->setFilmStrip (kBand, 64);
    }

    for (Component* c : std::initializer_list<Component*> { &vol1, &slope, &level, &harm, &vol2, &treble, &middle, &bass, &strip }) addAndMakeVisible (c);
    for (auto& k : bands) addAndMakeVisible (*k);
}

void B400Face::tick()
{
    // the channel with nothing plugged in is dimmed
    const int ch = (int) pChannel->load();
    const bool foot = pFoot->load() > 0.5f;
    const float a1 = ch == 1 ? 0.4f : 1.0f, a2 = ch == 0 ? 0.4f : 1.0f;
    for (Component* c : std::initializer_list<Component*> { &vol1, &slope }) c->setAlpha (a1);
    for (auto& k : bands) k->setAlpha (a1);
    for (Component* c : std::initializer_list<Component*> { &level, &harm }) c->setAlpha (foot ? a1 : 0.4f);
    for (Component* c : std::initializer_list<Component*> { &vol2, &treble, &middle, &bass }) c->setAlpha (a2);
    if (active.isOn() != lit) { lit = active.isOn(); repaint (lamp.expanded (12.0f).toNearestInt()); }
}

void B400Face::mouseDown (const MouseEvent& e)
{
    if (lamp.expanded (12.0f).contains (e.position)) { active.toggle(); tick(); }
}

void B400Face::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    // the faceplate is one Blender render (panel.expanded (4): edge, trims, boxes, printing, jacks, lamp); knobs are film strips
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    Graphics::ScopedSaveState ss (g);
    Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.reduceClipRegion (clip);
    g.setOpacity (1.0f);
    g.drawImage (panelImg, pf.expanded (4.0f));
    paintBrand (g, Rectangle<float> (140.0f, 60.0f).withCentre ({ (float) boxBrand.getCentreX(), 90.0f }), "B4SS", 50.0f);
    if (! lit) paintDarkLamp (g, lamp);
}

void B400Face::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());

    // ---- faceplate, laid out like the original: boxes on top; the bottom strip stays free (the plugin puts CAB and ADVANCED on it)
    panel = getLocalBounds().reduced (18, 14);
    auto pnl = panel.reduced (10, 10);
    pnl.removeFromBottom (50);
    static constexpr int gap = 10;
    const auto boxLeft  = pnl.removeFromLeft (128); pnl.removeFromLeft (gap);
    const auto boxDist  = pnl.removeFromLeft (250); pnl.removeFromLeft (gap);
    const auto boxEq    = pnl.removeFromLeft (338); pnl.removeFromLeft (gap);
    const auto boxNorm  = pnl.removeFromLeft (232); pnl.removeFromLeft (gap);
    boxBrand = pnl;
    // VOLUME over SLOPE
    {
        auto b = boxLeft.reduced (8, 6);
        vol1.setBounds (b.removeFromTop (b.getHeight() / 2).withSizeKeepingCentre (118, 132));
        slope.setBounds (b.withSizeKeepingCentre (118, 132));
    }
    // DISTORTION: LEVELS, HARMONICS
    {
        auto b = boxDist.reduced (12, 10);
        b.removeFromTop (34);
        b.removeFromBottom (24);
        level.setBounds (b.removeFromLeft (b.getWidth() / 2).withSizeKeepingCentre (112, 132));
        harm.setBounds (b.withSizeKeepingCentre (112, 132));
    }
    // EQUALIZER: 3 x 2, title plate between the rows
    {
        auto b = boxEq.reduced (8, 4);
        auto rowA = b.removeFromTop ((b.getHeight() - 26) / 2);
        b.removeFromTop (26);   // EQUALIZER plate
        auto rowB = b;
        for (int k = 0; k < 6; ++k)
        {
            const auto& row = k < 3 ? rowA : rowB;
            const int cw = row.getWidth() / 3;
            bands[(size_t) k]->setBounds (Rectangle<int> (row.getX() + (k % 3) * cw, row.getY(), cw, row.getHeight())
                                              .withSizeKeepingCentre (114, 134));
        }
    }
    // NORMAL: VOLUME TREBLE / plate / MIDDLE BASS
    {
        auto b = boxNorm.reduced (8, 4);
        auto rowA = b.removeFromTop ((b.getHeight() - 26) / 2);
        b.removeFromTop (26);   // NORMAL plate
        auto rowB = b;
        vol2.setBounds (rowA.removeFromLeft (rowA.getWidth() / 2).withSizeKeepingCentre (118, 130));
        treble.setBounds (rowA.withSizeKeepingCentre (118, 130));
        middle.setBounds (rowB.removeFromLeft (rowB.getWidth() / 2).withSizeKeepingCentre (118, 130));
        bass.setBounds (rowB.withSizeKeepingCentre (118, 130));
    }
    // brand box: lamp, wordmark (rendered), then the input jacks
    strip.setBounds (boxBrand.withTrimmedTop (116));
    lamp = Rectangle<float> (14.0f, 14.0f).withCentre ({ (float) panel.getX() - 4.0f + 1166.0f, (float) panel.getY() - 4.0f + 34.0f });      // where it was rendered
}
