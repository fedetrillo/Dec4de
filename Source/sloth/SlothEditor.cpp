#include "SlothEditor.h"
#include "HardwareInsert.h"

using namespace juce;

namespace
{
    constexpr int kW = 860, kH = 640, kAdvW = 1320, kAdvH = 438, kTop = 64, kMasterW = 140, kRowH = 42, kRowGap = 4, kGap = 10;
    const Colour colCols[] = { Colour (0xff5aa9e6), Colour (0xffe6a23c), Colour (0xff6ccf8e) };
    const String slothWord() { return String (CharPointer_UTF8 ("SL\xc3\x98TH")); }

    void setParam (RangedAudioParameter* p, float v01)
    {
        if (p == nullptr) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v01);
        p->endChangeGesture();
    }
}

//==============================================================================
float SlothEditor::meterPos (float gain)
{
    const float db = Decibels::gainToDecibels (gain, -100.0f);
    return jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
}

void SlothEditor::paintLevel (Graphics& g, Rectangle<int> bar, float level, float hold)
{
    auto r = bar.toFloat();
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (r, 2.0f);
    auto y = [&] (float db) { return r.getBottom() - r.getHeight() * jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); };
    ColourGradient grad (Colour (0xff3ccf5a), 0.0f, r.getBottom(), Colour (0xffff2b1c), 0.0f, r.getY(), false);
    auto stop = [&] (float db, Colour c) { grad.addColour (jlimit (0.0, 1.0, (double) ((r.getBottom() - y (db)) / r.getHeight())), c); };
    stop (-18.0f, Colour (0xff3ccf5a));
    stop (-9.0f, Colour (0xffe8d43c));
    stop (-3.0f, Colour (0xffff9a2e));
    stop (0.0f, Colour (0xffff2b1c));
    const float top = r.getBottom() - r.getHeight() * meterPos (level);
    if (top < r.getBottom())
    {
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r.withTop (top), 2.0f);
    }
    // 0 dBFS line and the peak hold
    g.setColour (Colours::white.withAlpha (0.25f));
    g.fillRect (r.getX(), y (0.0f), r.getWidth(), 1.0f);
    if (hold > 0.001f)
    {
        const float hy = r.getBottom() - r.getHeight() * meterPos (hold);
        g.setColour (hold >= 1.0f ? Colour (0xffff2b1c) : Colours::white.withAlpha (0.85f));
        g.fillRect (r.getX(), hy - 1.0f, r.getWidth(), 2.0f);
    }
}

void SlothEditor::paintScale (Graphics& g, Rectangle<int> bar, Rectangle<int> labels, Justification j)
{
    g.setFont (ui::Fonts::get().interMed (9.5f));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float yy = (float) bar.getBottom() - (float) bar.getHeight() * (db + 60.0f) / 66.0f;
        g.setColour (db == 0.0f ? ui::text : ui::textFaint);
        g.drawText (db > 0 ? "+" + String ((int) db) : String ((int) db),
                    Rectangle<float> ((float) labels.getX(), yy - 6.0f, (float) labels.getWidth(), 12.0f), j, false);
    }
}

void SlothEditor::paintFace (Graphics& g, Rectangle<float> area, Colour ink)
{
    // drawn on a 100 x 100 grid: lumpy bald head, one curl on top, a small high eye and a big low one
    // under a heavy brow, crooked grin with two teeth
    Path p;
    p.startNewSubPath (30, 92);
    p.cubicTo (18, 86, 14, 70, 16, 56);
    p.cubicTo (17, 42, 13, 28, 25, 18);
    p.cubicTo (37, 6, 67, 4, 79, 15);
    p.cubicTo (91, 25, 91, 41, 86, 53);
    p.cubicTo (83, 64, 88, 78, 76, 88);
    p.cubicTo (66, 96, 42, 98, 30, 92);
    p.closeSubPath();
    // curl
    p.startNewSubPath (49, 8);
    p.cubicTo (42, -2, 56, -8, 61, -1);
    p.cubicTo (65, 5, 57, 10, 54, 5);
    p.cubicTo (52, 2, 56, 0, 57, 2);
    // ear
    p.startNewSubPath (17, 49);
    p.cubicTo (7, 47, 7, 65, 17, 64);
    // brow over the big eye, and a lump on the forehead
    p.startNewSubPath (49, 39);
    p.quadraticTo (63, 31, 77, 41);
    p.startNewSubPath (28, 26);
    p.quadraticTo (34, 20, 42, 24);
    // small eye
    p.addEllipse (31.5f, 38.5f, 8.0f, 8.0f);
    // big droopy eye, lid hanging over it
    p.addEllipse (52.0f, 43.0f, 21.0f, 19.0f);
    p.startNewSubPath (51, 49);
    p.quadraticTo (62, 44, 74, 50);
    // nose
    p.startNewSubPath (46, 52);
    p.quadraticTo (43, 63, 50, 64);
    // crooked grin and teeth
    p.startNewSubPath (32, 73);
    p.cubicTo (42, 80, 58, 79, 72, 69);
    p.startNewSubPath (44, 77.5f);
    p.lineTo (44, 83); p.lineTo (49, 83); p.lineTo (49, 78.5f);
    p.startNewSubPath (53, 78);
    p.lineTo (54, 82); p.lineTo (58, 81); p.lineTo (57.5f, 76.5f);

    const float sc = jmin (area.getWidth(), area.getHeight()) / 100.0f;
    const auto t = AffineTransform::scale (sc).translated (area.getCentreX() - 50.0f * sc, area.getCentreY() - 50.0f * sc);
    g.setColour (ink);
    g.strokePath (p, PathStrokeType (jmax (1.2f, 3.0f * sc), PathStrokeType::curved, PathStrokeType::rounded), t);
    // pupils
    g.fillEllipse (Rectangle<float> (34.0f, 41.5f, 3.0f, 3.0f).transformedBy (t));
    g.fillEllipse (Rectangle<float> (58.0f, 53.0f, 6.0f, 6.0f).transformedBy (t));
}

//==============================================================================
void SlothEditor::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                         Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s); return; }
    const auto acc = ui::accentFor (&s);
    const float cx = (float) x + (float) w * 0.5f;
    // groove with dB ticks
    auto groove = Rectangle<float> (cx - 3.0f, (float) y, 6.0f, (float) h);
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (groove, 3.0f);
    g.setColour (acc.withAlpha (0.55f));
    g.fillRoundedRectangle (groove.withTop (pos), 3.0f);
    g.setColour (ui::textFaint);
    for (float db : { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -40.0f })
    {
        const float ty = (float) y + (float) h * (1.0f - (float) s.valueToProportionOfLength (db));
        const float len = db == 0.0f ? 10.0f : 6.0f;
        g.drawHorizontalLine (roundToInt (ty), cx - 8.0f - len, cx - 8.0f);
        g.drawHorizontalLine (roundToInt (ty), cx + 8.0f, cx + 8.0f + len);
    }
    // fader cap
    auto cap = Rectangle<float> (cx - 15.0f, pos - 11.0f, 30.0f, 22.0f);
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (cap.translated (0, 2), 4.0f);
    g.setGradientFill (ColourGradient (Colour (0xff4a4c51), 0, cap.getY(), Colour (0xff242528), 0, cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 4.0f);
    g.setColour (Colour (0xff5c5f65)); g.drawRoundedRectangle (cap, 4.0f, 1.0f);
    g.setColour (acc); g.fillRect (cap.getX() + 4.0f, pos - 1.0f, cap.getWidth() - 8.0f, 2.0f);
}

void SlothEditor::Lnf::drawButtonBackground (Graphics& g, Button& b, const Colour& c, bool highlighted, bool down)
{
    if (! b.getProperties().contains ("key")) { DecadeLookAndFeel::drawButtonBackground (g, b, c, highlighted, down); return; }
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto lit = Colour::fromString (b.getProperties()["key"].toString());
    const bool on = b.getToggleState();
    g.setColour (on ? lit : Colour (0xff202124));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? lit.brighter (0.3f) : (highlighted ? Colour (0xff55585d) : Colour (0xff34363a)));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void SlothEditor::Lnf::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool down)
{
    if (! b.getProperties().contains ("key")) { DecadeLookAndFeel::drawButtonText (g, b, highlighted, down); return; }
    g.setColour (b.getToggleState() ? Colour (0xff111214) : (highlighted ? ui::text : Colour (0xffc9cacc)));
    g.setFont (ui::Fonts::get().interBold (15.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
}

//==============================================================================
SlothEditor::SlotRow::SlotRow (SlothProcessor& p, int c, int k) : proc (p), col (c), pos (k)
{
    setRepaintsOnMouseActivity (true);
    refresh();
}

bool SlothEditor::SlotRow::bypassed() const
{
    return proc.apvts.getRawParameterValue (SlothProcessor::bypassId (col, pos))->load() > 0.5f;
}

void SlothEditor::SlotRow::refresh()
{
    auto ni = proc.slotInfo (col, pos);
    const bool b = bypassed();
    if (ni.name != info.name || ni.loaded != info.loaded || ni.loading != info.loading || ni.failed != info.failed
        || ni.latency != info.latency || b != lastBypass)
    {
        info = ni; lastBypass = b;
        setTooltip (info.name.isEmpty() ? "Click to load a plugin"
                    : info.maker + " - " + info.format + (info.latency > 0 ? ", latency " + String (info.latency) + " samples" : String())
                      + (info.failed ? "\nCould not load: " + info.status : String()));
        repaint();
    }
}

void SlothEditor::SlotRow::paint (Graphics& g)
{
    const auto acc = colCols[col];
    auto r = getLocalBounds().toFloat();
    const bool over = isMouseOver (true);
    const bool empty = info.name.isEmpty();
    g.setColour (empty ? Colour (0xff111214) : Colour (0xff1d1f23));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (over ? acc.withAlpha (0.6f) : Colour (0xff2a2c30));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

    if (empty)
    {
        g.setColour (over ? acc : ui::textFaint);
        const auto c = r.getCentre();
        g.fillRect (c.x - 7.0f, c.y - 1.0f, 14.0f, 2.0f);
        g.fillRect (c.x - 1.0f, c.y - 7.0f, 2.0f, 14.0f);
        return;
    }

    const bool on = ! lastBypass && info.loaded;
    // power (bypass)
    auto pw = powerArea().toFloat().withSizeKeepingCentre (16.0f, 16.0f);
    Path arc;
    arc.addCentredArc (pw.getCentreX(), pw.getCentreY() + 1.0f, 6.5f, 6.5f, 0.0f, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
    g.setColour (on ? acc : ui::textFaint);
    g.strokePath (arc, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawLine (pw.getCentreX(), pw.getY() - 0.5f, pw.getCentreX(), pw.getCentreY() + 0.5f, 1.8f);
    // window button
    auto wb = windowArea().toFloat().withSizeKeepingCentre (18.0f, 13.0f);
    g.setColour (info.loaded ? (on ? acc : ui::textDim) : ui::textFaint);
    g.drawRoundedRectangle (wb, 2.0f, 1.4f);
    g.fillRect (wb.removeFromTop (3.5f));
    // number + name
    auto t = getLocalBounds().withTrimmedLeft (34).withTrimmedRight (34).toFloat();
    g.setColour (ui::textFaint);
    g.setFont (ui::Fonts::get().interBold (11.0f));
    g.drawText (String (pos + 1), t.removeFromLeft (14.0f), Justification::centredLeft, false);
    Colour nc = on ? ui::text : ui::textDim;
    String name = info.name;
    if (info.loading) { name = info.name + "..."; nc = acc; }
    if (info.failed) nc = ui::led;
    g.setColour (nc);
    g.setFont (ui::Fonts::get().interBold (14.0f));
    g.drawFittedText (name, t.toNearestInt(), Justification::centredLeft, 1, 0.8f);
}

void SlothEditor::SlotRow::mouseUp (const MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (info.name.isNotEmpty() && powerArea().contains (e.getPosition()))
    {
        setParam (proc.apvts.getParameter (SlothProcessor::bypassId (col, pos)), bypassed() ? 0.0f : 1.0f);
        refresh();
        return;
    }
    if (info.loaded && windowArea().contains (e.getPosition()) && ! e.mods.isPopupMenu())
    {
        proc.openSlotEditor (col, pos);
        return;
    }
    showMenu();
}

void SlothEditor::SlotRow::showMenu()
{
    const auto types = proc.slotChoices();
    PopupMenu list;
    if (! types.isEmpty())
        KnownPluginList::addToMenu (list, types, KnownPluginList::sortByManufacturer, info.loaded ? info.uid : String());

    PopupMenu m;
    if (info.name.isEmpty())
    {
        if (types.isEmpty()) m.addItem (1, "Scan installed plugins...");
        else { m = list; m.addSeparator(); m.addItem (1, "Scan / manage plugins..."); }
        m.addItem (7, "HW INSERT (audio interface out / in)");
    }
    else
    {
        m.addSectionHeader (info.name);
        m.addItem (3, "Open window", info.loaded);
        m.addItem (4, bypassed() ? "Enable" : "Bypass");
        if (! types.isEmpty()) m.addSubMenu ("Replace with", list);
        m.addItem (7, "Replace with HW INSERT");
        m.addItem (5, "Move up", pos > 0);
        m.addItem (6, "Move down", pos < SlothProcessor::kChain - 1);
        m.addSeparator();
        m.addItem (2, "Remove");
        m.addItem (1, "Scan / manage plugins...");
    }

    SafePointer<SlotRow> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
        [safe, types] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& p = safe->proc;
            const int c = safe->col, k = safe->pos;
            switch (r)
            {
                case 1: p.openScanner(); return;
                case 2: p.clearSlot (c, k); break;
                case 3: p.openSlotEditor (c, k); return;
                case 4: setParam (p.apvts.getParameter (SlothProcessor::bypassId (c, k)), safe->bypassed() ? 0.0f : 1.0f); break;
                case 5: p.moveSlot (c, k, k - 1); break;
                case 6: p.moveSlot (c, k, k + 1); break;
                case 7: p.loadSlot (c, k, HardwareInsert::description()); p.openSlotEditor (c, k); break;
                default:
                {
                    const int idx = KnownPluginList::getIndexChosenByMenu (types, r);
                    if (isPositiveAndBelow (idx, types.size())) p.loadSlot (c, k, types.getReference (idx));
                }
            }
            if (auto* parent = dynamic_cast<Column*> (safe->getParentComponent())) parent->refresh();
        });
}

//==============================================================================
SlothEditor::Column::Column (SlothProcessor& p, int c)
    : proc (p), col (c),
      faderAtt (p.apvts, SlothProcessor::colId ("level", c), fader),
      soloAtt (p.apvts, SlothProcessor::colId ("solo", c), soloBtn),
      muteAtt (p.apvts, SlothProcessor::colId ("mute", c), muteBtn),
      phaseAtt (p.apvts, SlothProcessor::colId ("phase", c), phaseBtn),
      panL (p.apvts, SlothProcessor::colId ("panl", c), "PAN L"),
      panR (p.apvts, SlothProcessor::colId ("panr", c), "PAN R")
{
    getProperties().set ("accent", colCols[c].toString());
    for (int k = 0; k < SlothProcessor::kChain; ++k)
    {
        rows[(size_t) k] = std::make_unique<SlotRow> (p, c, k);
        addAndMakeVisible (*rows[(size_t) k]);
    }
    fader.setSliderStyle (Slider::LinearVertical);
    fader.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.setTooltip ("Chain level (double-click: 0 dB)");
    fader.onValueChange = [this] { repaint (valueRect); };
    phaseBtn.setButtonText (String (CharPointer_UTF8 ("\xc3\x98")));
    soloBtn.setTooltip ("Solo: hear this chain (and any other soloed ones)");
    muteBtn.setTooltip ("Mute: silence the chain (its plugins stop processing)");
    phaseBtn.setTooltip ("Invert the polarity of the chain");
    soloBtn.getProperties().set ("key", Colour (0xffe8c547).toString());
    muteBtn.getProperties().set ("key", Colour (0xffe8743c).toString());
    phaseBtn.getProperties().set ("key", Colour (0xff5aa9e6).toString());
    panL.slider.setTooltip ("Where the left channel of the chain goes (dual pan, Pro Tools style)");
    panR.slider.setTooltip ("Where the right channel of the chain goes");
    for (auto* k : { &panL, &panR }) k->slider.setDoubleClickReturnValue (true, k == &panL ? -1.0 : 1.0);
    for (auto* b : { &soloBtn, &muteBtn, &phaseBtn }) b->setClickingTogglesState (true);
    for (Component* x : std::initializer_list<Component*> { &fader, &soloBtn, &muteBtn, &phaseBtn, &panL, &panR })
        addAndMakeVisible (x);
}

void SlothEditor::Column::refresh()
{
    for (auto& r : rows) r->refresh();
    const float m = proc.columnLevel (col);
    if (m >= hold) { hold = m; holdAge = 0; }
    else if (++holdAge > 30) hold = jmax (m, hold * 0.92f);   // holds ~1.5 s, then falls
    if (std::abs (m - meter) > 0.002f || holdAge > 30) { meter = m; repaint (meterRect.expanded (2)); }
    if (proc.columnLatency (col) != latency || proc.columnAlign (col) != align || proc.columnFlipped (col) != flipped)
    {
        latency = proc.columnLatency (col); align = proc.columnAlign (col); flipped = proc.columnFlipped (col);
        repaint (head);
    }
}

void SlothEditor::Column::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    head = r.removeFromTop (34);
    r.removeFromTop (6);
    chainArea = r.removeFromTop (SlothProcessor::kChain * (kRowH + kRowGap) - kRowGap);
    auto ca = chainArea;
    for (auto& row : rows)
    {
        row->setBounds (ca.removeFromTop (kRowH));
        ca.removeFromTop (kRowGap);
    }
    r.removeFromTop (12);
    strip = r;
    auto st = r.reduced (0, 4);
    valueRect = st.removeFromBottom (18);
    meterRect = st.removeFromLeft (10).reduced (0, 10);
    scaleRect = st.removeFromLeft (22).withY (meterRect.getY()).withHeight (meterRect.getHeight());
    fader.setBounds (st.removeFromLeft (44));
    st.removeFromLeft (6);
    auto pans = st.removeFromTop (st.getHeight() - 44);
    const int pw = pans.getWidth() / 2;
    panL.setBounds (pans.removeFromLeft (pw).withSizeKeepingCentre (pw, jmin (pans.getHeight(), 96)));
    panR.setBounds (pans.withSizeKeepingCentre (pw, jmin (pans.getHeight(), 96)));
    st.removeFromTop (8);
    const int bw = (st.getWidth() - 2 * 6) / 3;
    auto keys = st.removeFromTop (34);
    soloBtn.setBounds (keys.removeFromLeft (bw)); keys.removeFromLeft (6);
    muteBtn.setBounds (keys.removeFromLeft (bw)); keys.removeFromLeft (6);
    phaseBtn.setBounds (keys);
}

void SlothEditor::Column::paint (Graphics& g)
{
    const auto acc = colCols[col];
    paintCard (g, getLocalBounds(), {}, true, false);
    auto h = head.toFloat();
    auto badge = h.removeFromLeft (30.0f).withSizeKeepingCentre (28.0f, 28.0f);
    g.setColour (acc); g.fillRoundedRectangle (badge, 6.0f);
    g.setColour (ui::bg);
    g.setFont (ui::Fonts::get().anton (20.0f));
    g.drawText (String (col + 1), badge, Justification::centred, false);
    const double fs = jmax (1.0, proc.getSampleRate());
    const bool aligned = align != 0 || flipped;
    if (! aligned)
    {
        g.setColour (ui::textDim);
        drawTracked (g, "CHAIN", h.withTrimmedLeft (10.0f), ui::Fonts::get().interBold (11.0f), 0.18f, Justification::centredLeft);
    }
    auto right = head.withTrimmedLeft (40);
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.setColour (latency > 0 ? ui::textDim : ui::textFaint);
    const String lt = latency > 0 ? String (1000.0 * latency / fs, 1) + " ms" : String ("0 ms");
    g.drawText (lt, right, Justification::centredRight, false);
    if (aligned)
    {
        // what ALIGN did to this column, beside its latency
        g.setColour (acc);
        const String at = "ALIGN " + (align != 0 ? String (align > 0 ? "+" : "") + String (1000.0 * align / fs, 2) : String())
                          + (flipped ? String (CharPointer_UTF8 (" \xc3\x98")) : String());
        g.drawFittedText (at, right.withTrimmedRight (52), Justification::centredLeft, 1, 0.8f);
    }

    g.setColour (ui::hair);
    g.drawHorizontalLine (strip.getY() - 6, (float) strip.getX(), (float) strip.getRight());
    paintLevel (g, meterRect, meter, hold);
    paintScale (g, meterRect, scaleRect, Justification::centred);
    g.setColour (ui::text);
    g.setFont (ui::Fonts::get().interMed (12.0f));
    if (auto* prm = proc.apvts.getParameter (SlothProcessor::colId ("level", col)))
        g.drawText (prm->getCurrentValueAsText(), valueRect.withX (fader.getX() - 20).withWidth (fader.getWidth() + 40), Justification::centred, false);
}

//==============================================================================
SlothEditor::SlothEditor (SlothProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      dry (p.apvts, "dry", "DRY"), output (p.apvts, "output", "OUTPUT"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    for (int c = 0; c < SlothProcessor::kCols; ++c)
    {
        columns[(size_t) c] = std::make_unique<Column> (p, c);
        holder.addAndMakeVisible (*columns[(size_t) c]);
    }
    dry.slider.setTooltip ("The unprocessed signal, added to the chains (in phase with them)");
    output.slider.setTooltip ("Output level of the mix");
    advBtn.setTooltip ("ADVANCED: analyser, filters, 6-band EQ and limiter / clipper on the final mix");
    advBtn.onClick = [this] { setAdvanced (! advOpen); };
    holder.addChildComponent (advPanel);
    advPanel.setWaveView (true);   // limiter / clipper waveform view (in, out, GR)
    alignBtn.setTooltip ("Play something with every chain sounding: SLOTH measures the delay and polarity of each chain against the dry signal and lines them up");
    alignBtn.onClick = [this] { proc.startAlign(); };
    alignReset.setTooltip ("Clear the ALIGN correction");
    alignReset.onClick = [this] { proc.resetAlign(); };
    saveBtn.setTooltip ("Save everything (plugins, their settings and the mix) as a preset");
    saveBtn.onClick = [this] { savePresetDialog(); };
    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    auto step = [this] (int d)
    {
        if (presets.isEmpty()) return;
        int i = presetBox.getSelectedItemIndex();
        i = i < 0 ? (d > 0 ? 0 : presets.size() - 1) : (i + d + presets.size()) % presets.size();
        presetBox.setSelectedItemIndex (i, sendNotificationSync);
    };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };
    presetBox.setTextWhenNothingSelected ("No preset");
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedItemIndex();
        if (isPositiveAndBelow (i, presets.size()) && presets[i].getFileNameWithoutExtension() != proc.currentPreset())
            proc.loadPreset (presets[i]);
        shownPreset = proc.currentPreset();
    };
    for (Component* c : std::initializer_list<Component*> { &dry, &output, &advBtn, &presetBox, &prevBtn, &nextBtn, &saveBtn, &alignBtn, &alignReset })
        holder.addAndMakeVisible (c);
    refreshPresets();

    holder.painter = [this] (Graphics& g) { paintContent (g); };
    addAndMakeVisible (holder);
    setResizable (true, true);
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    startTimerHz (20);
}

SlothEditor::~SlothEditor() { setLookAndFeel (nullptr); }

int SlothEditor::baseW() const { return advOpen ? kAdvW : kW; }
int SlothEditor::baseH() const { return advOpen ? kH + kAdvH : kH; }

void SlothEditor::applyLimits()
{
    setResizeLimits (baseW() / 2, baseH() / 2, baseW() * 2, baseH() * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW() / (double) baseH());
}

void SlothEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advBtn.getProperties().set ("active", open);
    advBtn.repaint();
    advPanel.setVisible (open);
    // the drawer needs the width of the other plugins' windows; the columns widen with it
    const float sc = jlimit (0.5f, 2.0f, (float) proc.apvts.state.getProperty ("uiScale", 1.0f));
    applyLimits();
    setSize (roundToInt ((float) baseW() * sc), roundToInt ((float) baseH() * sc));
    resized();
}

void SlothEditor::refreshPresets()
{
    presets = proc.presetFiles();
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < presets.size(); ++i)
        presetBox.addItem (presets[i].getFileNameWithoutExtension(), i + 1);
    shownPreset = proc.currentPreset();
    int sel = -1;
    for (int i = 0; i < presets.size(); ++i)
        if (presets[i].getFileNameWithoutExtension() == shownPreset) sel = i;
    presetBox.setSelectedItemIndex (sel, dontSendNotification);
    if (sel < 0 && shownPreset.isNotEmpty()) presetBox.setText (shownPreset, dontSendNotification);
}

void SlothEditor::savePresetDialog()
{
    auto* w = new AlertWindow ("Save preset", "Preset name:", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPreset());
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    SafePointer<SlothEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = w->getTextEditorContents ("name");
        if (safe->proc.savePreset (name)) safe->refreshPresets();
    }), true);
}

void SlothEditor::timerCallback()
{
    for (auto& c : columns) c->refresh();
    const float a = proc.inMeter.load(), b = proc.outMeter.load();
    auto holdIt = [] (float v, float& h, int& age) { if (v >= h) { h = v; age = 0; } else if (++age > 30) h = jmax (v, h * 0.92f); };
    holdIt (a, inHold, inAge);
    holdIt (b, outHold, outAge);
    if (std::abs (a - inLv) > 0.002f || std::abs (b - outLv) > 0.002f || inAge > 30 || outAge > 30)
    {
        inLv = a; outLv = b;
        holder.repaint (inMeterR.getUnion (outMeterR).expanded (4));
    }
    if (proc.totalLatency() != lastLatency) { lastLatency = proc.totalLatency(); holder.repaint (latArea); }
    if (proc.currentPreset() != shownPreset) refreshPresets();
    const int as = proc.alignStatus();
    if (as != lastAlignState || as == 1 || proc.alignMessage() != lastAlignMsg)
    {
        lastAlignState = as; lastAlignMsg = proc.alignMessage();
        alignBtn.setButtonText (as == 1 ? "LISTENING " + String (roundToInt (proc.alignProgress() * 100.0f)) + "%" : String ("ALIGN"));
        alignBtn.getProperties().set ("active", as != 0);
        alignBtn.repaint();
        holder.repaint (alignMsgR);
    }
}

void SlothEditor::resized()
{
    const float sc = (float) getWidth() / (float) baseW();
    holder.setTransform ({});
    holder.setBounds (0, 0, baseW(), baseH());
    holder.setTransform (AffineTransform::scale (sc));
    if (std::abs (sc - (float) proc.apvts.state.getProperty ("uiScale", 1.0f)) > 0.001f)
        proc.apvts.state.setProperty ("uiScale", sc, nullptr);
    layout();
}

void SlothEditor::layout()
{
    const auto all = holder.getLocalBounds();
    auto r = all.withHeight (kH);
    advPanel.setBounds (all.withTop (kH));
    topBar = r.removeFromTop (kTop);
    auto tb = topBar.reduced (14, 12);
    logoArea = tb.removeFromLeft (170);
    tb.removeFromLeft (14);
    auto pr = tb.removeFromLeft (330).withSizeKeepingCentre (330, 34);
    prevBtn.setBounds (pr.removeFromLeft (28));
    saveBtn.setBounds (pr.removeFromRight (86));
    pr.removeFromRight (6);
    nextBtn.setBounds (pr.removeFromRight (28));
    presetBox.setBounds (pr.reduced (2, 0));
    advBtn.setBounds (tb.removeFromRight (104).withSizeKeepingCentre (104, 34));
    tb.removeFromRight (8);
    makerArea = tb.removeFromRight (96);

    r = r.reduced (14, 12);
    master = r.removeFromRight (kMasterW);
    r.removeFromRight (kGap);
    const int w = (r.getWidth() - 2 * kGap) / 3;
    for (auto& c : columns)
    {
        c->setBounds (r.removeFromLeft (w));
        r.removeFromLeft (kGap);
    }
    auto m = master.reduced (10, 10);
    m.removeFromTop (34);
    auto meters = m.removeFromBottom (196).withTrimmedBottom (24);
    {
        auto mc = meters.withSizeKeepingCentre (12 + 30 + 12, meters.getHeight());
        inMeterR = mc.removeFromLeft (12).reduced (0, 6);
        outMeterR = mc.removeFromRight (12).reduced (0, 6);
        masterScaleR = mc.withY (inMeterR.getY()).withHeight (inMeterR.getHeight());
    }
    m.removeFromBottom (6);
    latArea = m.removeFromBottom (30);
    alignMsgR = m.removeFromBottom (36);
    auto ab = m.removeFromBottom (32);
    alignReset.setBounds (ab.removeFromRight (34));
    ab.removeFromRight (6);
    alignBtn.setBounds (ab);
    m.removeFromBottom (8);
    const int kh = jmin (104, m.getHeight() / 2);
    dry.setBounds (m.removeFromTop (m.getHeight() / 2).withSizeKeepingCentre (92, kh));
    output.setBounds (m.withSizeKeepingCentre (92, kh));
}

void SlothEditor::paint (Graphics& g) { g.fillAll (ui::bg); }

void SlothEditor::paintContent (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::bar);
    g.fillRect (topBar);
    g.setColour (ui::hair);
    g.drawHorizontalLine (topBar.getBottom() - 1, 0.0f, (float) holder.getWidth());

    auto lg = logoArea.toFloat().withY ((float) topBar.getY() + 5.0f).withHeight ((float) topBar.getHeight() - 10.0f);
    paintFace (g, lg.removeFromLeft (lg.getHeight()), Colours::white);
    paintBrand (g, lg.removeFromLeft (96.0f), slothWord(), 40.0f);

    const int lat = proc.totalLatency();
    paintMakerLogo (g, makerArea.toFloat());

    paintCard (g, master, "MIX", true, false);
    g.setColour (lat > 0 ? ui::text : ui::textFaint);
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.drawFittedText (lat > 0 ? "Latency " + String (1000.0 * lat / jmax (1.0, proc.getSampleRate()), 1) + " ms\n(" + String (lat) + " samples)"
                              : "No latency",
                      latArea, Justification::centred, 2);
    g.setColour (ui::textDim);
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.drawFittedText (proc.alignMessage(), alignMsgR, Justification::centredTop, 3);
    paintLevel (g, inMeterR, inLv, inHold);
    paintLevel (g, outMeterR, outLv, outHold);
    paintScale (g, inMeterR, masterScaleR, Justification::centred);
    g.setColour (ui::textDim);
    g.setFont (ui::Fonts::get().interBold (10.0f));
    g.drawText ("IN", inMeterR.withY (inMeterR.getBottom() + 3).withHeight (14).expanded (12, 0), Justification::centred, false);
    g.drawText ("OUT", outMeterR.withY (outMeterR.getBottom() + 3).withHeight (14).expanded (12, 0), Justification::centred, false);
}
