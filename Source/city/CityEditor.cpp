#include "CityEditor.h"

using namespace juce;

namespace
{
    const Colour ink      (0xff16171a);
    const Colour inkSoft  (0xff3a3c40);
    const Colour cream    (0xffe9e3d3);
    const Colour capBlack (0xff1b1b1c);

    Image makeCreamTolex (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (cream);
        Random rnd (11);
        for (int y = 0; y < h; y += 3)
            for (int x = (y / 3) % 2 ? 1 : 0; x < w; x += 3)
            {
                const float v = rnd.nextFloat();
                g.setColour (v > 0.5f ? Colour (0xfff7f3e8).withAlpha (0.6f * v) : Colour (0xffbdb5a2).withAlpha (0.5f * (1.0f - v)));
                g.fillRect (x, y, 2, 2);
            }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), 0, 0, Colours::black.withAlpha (0.22f), 0, (float) h, false));
        g.fillAll();
        return img;
    }

    // wheat / brown basket-weave grille cloth
    Image makeCloth (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (Colour (0xff2a2119));
        for (int y = 0; y < h; y += 4)
            for (int x = 0; x < w; x += 4)
            {
                const bool a = ((x / 4) + (y / 4)) % 2 == 0;
                g.setColour (a ? Colour (0xffb59a74) : Colour (0xff5a4634));
                g.fillRect (x, y + (a ? 1 : 0), 3, a ? 2 : 3);
            }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), 0, 0, Colours::black.withAlpha (0.35f), 0, (float) h, false));
        g.fillAll();
        return img;
    }

    Image makeBrushed (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.setGradientFill (ColourGradient (Colour (0xffd9dcdf), 0, 0, Colour (0xffb7bbc0), 0, (float) h, false));
        g.fillAll();
        Random rnd (5);
        for (int y = 0; y < h; ++y)
        {
            g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f + 0.05f * rnd.nextFloat()));
            g.drawHorizontalLine (y, 0.0f, (float) w);
        }
        return img;
    }

    void drawJack (Graphics& g, Rectangle<float> j, bool lit)
    {
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (j.translated (0, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), j.getX(), j.getY(), Colour (0xff6d7075), j.getRight(), j.getBottom(), false));
        g.fillEllipse (j);
        g.setColour (Colour (0xff5d6065)); g.drawEllipse (j.reduced (j.getWidth() * 0.13f), 1.2f);
        g.setColour (Colour (0xff030303)); g.fillEllipse (j.reduced (j.getWidth() * 0.29f));
        if (lit)
        {
            g.setColour (Colour (0xffd23a22).withAlpha (0.30f)); g.drawEllipse (j.expanded (4.0f), 3.0f);
            g.setColour (Colour (0xffd23a22)); g.drawEllipse (j.expanded (2.2f), 1.8f);
        }
    }

    void drawBatToggle (Graphics& g, Rectangle<float> r, bool up)
    {
        auto nut = r.withSizeKeepingCentre (r.getWidth(), r.getWidth());
        g.setColour (Colours::black.withAlpha (0.3f)); g.fillEllipse (nut.translated (0, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xfff2f3f4), nut.getX(), nut.getY(), Colour (0xff6f7378), nut.getRight(), nut.getBottom(), false));
        g.fillEllipse (nut);
        g.setColour (Colour (0xff44474b)); g.drawEllipse (nut.reduced (nut.getWidth() * 0.22f), 1.0f);
        const auto c = nut.getCentre();
        const float len = r.getHeight() * 0.42f, dir = up ? -1.0f : 1.0f;
        Path bat;
        bat.startNewSubPath (c.x - 2.2f, c.y);
        bat.lineTo (c.x - 3.6f, c.y + dir * len);
        bat.lineTo (c.x + 3.6f, c.y + dir * len);
        bat.lineTo (c.x + 2.2f, c.y);
        bat.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xfffafafa), c.x - 4, c.y, Colour (0xff8a8e93), c.x + 4, c.y, false));
        g.fillPath (bat);
        g.setColour (Colour (0xff55585c)); g.strokePath (bat, PathStrokeType (0.8f));
        g.setColour (Colour (0xffe8eaec)); g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ c.x, c.y + dir * len }));
    }
}

CityEditor::CityEditor (CityProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      normal (p.apvts, "normal", "NORMAL VOLUME", capBlack), brilliant (p.apvts, "brilliant", "BRILLIANT VOLUME", capBlack),
      bass (p.apvts, "bass", "BASS", capBlack), middle (p.apvts, "middle", "MIDDLE", capBlack),
      treble (p.apvts, "treble", "TREBLE", capBlack), presence (p.apvts, "presence", "PRESENCE", capBlack),
      sag (p.apvts, "sag", "SAG"), roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabtype", { "1x12", "2x12", "4x12 V30", "IR" })
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    sag.slider.setTooltip ("How much the supply droops when you dig in (the 450 V rail feeding six EL34s)");

    for (auto* k : { &normal, &brilliant, &bass, &middle, &treble, &presence })
    {
        k->setGeometry (62, 40.0f, 11.0f, 12.5f);
        k->setVintage (true);
        k->setInk (inkSoft, ink);
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &normal, &brilliant, &bass, &middle, &treble, &presence, &sag, &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedItemIndex(); if (i >= 0) proc.setCurrentProgram (i); };
    auto step = [this] (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };

    setSize (1180, 500);
    startTimerHz (30);
}

CityEditor::~CityEditor() { setLookAndFeel (nullptr); }

void CityEditor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void CityEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (grRect.expanded (2));
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    normal.setAlpha (jack == CityProcessor::jackBrilliant ? 0.55f : 1.0f);
    brilliant.setAlpha (jack == CityProcessor::jackNormal ? 0.55f : 1.0f);
}

// jack grid: col 0 = SLAVE (decorative), 1 = ATTEN INPUT, 2 = INPUT; row 0 = NORMAL, 1 = BRILLIANT
Rectangle<float> CityEditor::jackRect (int col, int row) const
{
    const float d = 26.0f;
    const float cx = (float) jackArea.getX() + 22.0f + (float) col * 58.0f;
    const float cy = (float) jackArea.getCentreY() + (row == 0 ? -34.0f : 34.0f);
    return Rectangle<float> (d, d).withCentre ({ cx, cy });
}

Rectangle<float> CityEditor::toggleRect (int i) const
{
    return Rectangle<float> (22.0f, 46.0f).withCentre ({ (float) brandRect.getX() + 70.0f + (float) i * 70.0f, (float) brandRect.getBottom() - 30.0f });
}

void CityEditor::mouseDown (const MouseEvent& e)
{
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    const bool atten = proc.apvts.getRawParameterValue ("atten")->load() > 0.5f;
    bool n = jack != CityProcessor::jackBrilliant, b = jack != CityProcessor::jackNormal;
    for (int col = 1; col <= 2; ++col)
        for (int row = 0; row < 2; ++row)
            if (jackRect (col, row).expanded (8.0f).contains (e.position))
            {
                const bool wantAtten = col == 1;
                if (wantAtten != atten) { n = row == 0; b = row == 1; setParam ("atten", wantAtten ? 1.0f : 0.0f); }
                else if (row == 0) n = ! n || ! b;   // toggle this channel, never leave both unplugged
                else               b = ! b || ! n;
                setParam ("jack", (float) (n && b ? CityProcessor::jackBridged : (n ? CityProcessor::jackNormal : CityProcessor::jackBrilliant)));
                return;
            }
    if (toggleRect (0).expanded (10.0f).contains (e.position))
        setParam ("standby", proc.apvts.getRawParameterValue ("standby")->load() > 0.5f ? 0.0f : 1.0f);
}

void CityEditor::paintPanel (Graphics& g)
{
    auto& F = ui::Fonts::get();

    // grille cloth band and cream piping, as on the head
    auto cr = clothRect.toFloat();
    g.drawImageAt (cloth, clothRect.getX(), clothRect.getY());
    g.setColour (Colour (0xfff3efe4)); g.drawRoundedRectangle (cr.expanded (3.0f), 6.0f, 3.0f);

    // brushed aluminium control panel with screen-printed black legends
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (pf.translated (0, 4).expanded (2), 4.0f);
    g.drawImageAt (brushed, panel.getX(), panel.getY());
    g.setColour (Colour (0xff8d9196)); g.drawRoundedRectangle (pf.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawHorizontalLine (panel.getY() + 1, pf.getX() + 3, pf.getRight() - 3);
    for (auto pt : { pf.getTopLeft().translated (9, 9), pf.getTopRight().translated (-9, 9), pf.getBottomLeft().translated (9, -9), pf.getBottomRight().translated (-9, -9) })
    {
        g.setColour (Colour (0xff6a6e73)); g.fillEllipse (Rectangle<float> (7, 7).withCentre (pt));
        g.setColour (Colour (0xffe6e8ea)); g.drawLine (pt.x - 2.5f, pt.y, pt.x + 2.5f, pt.y, 1.0f);
    }

    // jacks: hexagon outline joining them, like the screen print
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    const bool atten = proc.apvts.getRawParameterValue ("atten")->load() > 0.5f;
    const bool n = jack != CityProcessor::jackBrilliant, b = jack != CityProcessor::jackNormal;
    {
        auto a = jackRect (0, 0).getCentre(), c = jackRect (2, 0).getCentre(), d = jackRect (2, 1).getCentre(), f = jackRect (0, 1).getCentre();
        Path hex;
        hex.startNewSubPath (a.x, a.y - 24); hex.lineTo (jackRect (1, 0).getCentreX(), a.y - 34); hex.lineTo (c.x, c.y - 24);
        hex.lineTo (c.x + 22, (c.y + d.y) * 0.5f); hex.lineTo (d.x, d.y + 24); hex.lineTo (jackRect (1, 1).getCentreX(), d.y + 34);
        hex.lineTo (f.x, f.y + 24); hex.lineTo (f.x - 22, (a.y + f.y) * 0.5f); hex.closeSubPath();
        g.setColour (inkSoft.withAlpha (0.7f)); g.strokePath (hex, PathStrokeType (1.0f));
        g.setColour (ink);
        g.setFont (F.narrow (11.0f));
        const float midY = (a.y + f.y) * 0.5f;
        g.drawText ("SLAVE", Rectangle<float> (60, 14).withCentre ({ a.x, midY }), Justification::centred, false);
        g.drawText ("ATTEN", Rectangle<float> (60, 14).withCentre ({ jackRect (1, 0).getCentreX(), midY - 7 }), Justification::centred, false);
        g.drawText ("INPUT", Rectangle<float> (60, 14).withCentre ({ jackRect (1, 0).getCentreX(), midY + 7 }), Justification::centred, false);
        g.drawText ("INPUT", Rectangle<float> (60, 14).withCentre ({ c.x, midY }), Justification::centred, false);
        g.drawText ("NORMAL", Rectangle<float> (80, 14).withCentre ({ jackRect (1, 0).getCentreX(), a.y - 44 }), Justification::centred, false);
        g.drawText ("BRILLIANT", Rectangle<float> (80, 14).withCentre ({ jackRect (1, 1).getCentreX(), f.y + 44 }), Justification::centred, false);
    }
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 2; ++row)
        {
            const bool plugged = col > 0 && (col == 1) == atten && (row == 0 ? n : b);
            drawJack (g, jackRect (col, row), plugged);
        }

    // name, model plate and the two toggles
    auto br = brandRect.toFloat();
    {
        auto f = F.anton (46.0f).withExtraKerningFactor (0.02f);
        g.setFont (f);
        g.setColour (Colours::white.withAlpha (0.45f)); g.drawText ("C1TY 120", br.withHeight (50.0f).translated (0, 1.5f), Justification::centred, false);
        g.setColour (ink); g.drawText ("C1TY 120", br.withHeight (50.0f), Justification::centred, false);
    }
    g.setColour (ink);
    drawTracked (g, "MARK IV  CUSTOM BUILT", br.withTrimmedTop (50.0f).withHeight (14.0f), F.narrow (11.5f), 0.22f, Justification::centred);

    const bool standby = proc.apvts.getRawParameterValue ("standby")->load() > 0.5f;
    for (int i = 0; i < 2; ++i)
    {
        auto t = toggleRect (i);
        g.setColour (ink);
        g.setFont (F.narrow (11.5f));
        g.drawText (i == 0 ? "STANDBY" : "MAINS", t.withY (t.getY() - 18.0f).withHeight (14.0f).expanded (30.0f, 0), Justification::centred, false);
        g.drawText ("ON", t.withY (t.getBottom() + 3.0f).withHeight (14.0f).expanded (20.0f, 0), Justification::centred, false);
        drawBatToggle (g, t, i == 0 ? ! standby : true);
    }
    // pilot jewel
    auto led = Rectangle<float> (14.0f, 14.0f).withCentre ({ toggleRect (1).getRight() + 40.0f, toggleRect (1).getCentreY() });
    g.setColour (Colour (0xffd23a22).withAlpha (0.35f)); g.fillEllipse (led.expanded (5.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffb09c), led.getX() + 2, led.getY() + 2, Colour (0xffb51d0d), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff6a6e73)); g.drawEllipse (led.expanded (1.5f), 2.0f);
}

void CityEditor::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, logoSlot.toFloat());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintPanel (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cPower, "POWER", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    g.setColour (ui::textDim);
    g.setFont (F.interMed (12.0f));
    g.drawFittedText ("6 x EL34  push-pull\n450 V solid-state rectifier", cPower.withTrimmedLeft (120).reduced (10, 30), Justification::centredLeft, 2);
    g.setColour (Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText ("no IR loaded", irNameRect, Justification::centredLeft, true);
}

void CityEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (260);
    tolex = makeCreamTolex (stage.getWidth(), stage.getHeight());

    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    t.removeFromLeft (34);
    gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    t.removeFromLeft (8);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76));
    outMeter = t.removeFromRight (4).withSizeKeepingCentre (4, 56);
    t.removeFromRight (10);
    outKnob.setBounds (t.removeFromRight (64).withSizeKeepingCentre (64, 76));
    t.removeFromRight (14);
    {
        auto lim = t.removeFromRight (84);
        limitToggle.setBounds (lim.withSizeKeepingCentre (84, 24).translated (0, -6));
        grRect = Rectangle<int> (lim.getX(), lim.getCentreY() + 12, 84, 3);
    }
    t.removeFromRight (12);
    highCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    lowCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    t.removeFromRight (12);
    hqToggle.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 24));
    t.removeFromRight (14);
    auto pa = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 36);
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // the head: cloth band on top, aluminium panel below
    auto s = stage.reduced (22, 16);
    clothRect = s.removeFromTop (44);
    cloth = makeCloth (clothRect.getWidth(), clothRect.getHeight());
    s.removeFromTop (14);
    panel = s;
    brushed = makeBrushed (panel.getWidth(), panel.getHeight());
    auto pp = panel.reduced (22, 10);
    jackArea = pp.removeFromLeft (170);
    pp.removeFromLeft (16);
    brandRect = pp.removeFromRight (280).withTrimmedTop (2);
    pp.removeFromRight (10);
    const int w = pp.getWidth() / 6;
    for (auto* k : { &normal, &brilliant, &bass, &middle, &treble, &presence })
        k->setBounds (pp.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 124), panel.getHeight() - 14));

    auto st = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cPower = st.removeFromLeft (300); st.removeFromLeft (10);
    cRoom = st.removeFromLeft (220); st.removeFromLeft (10);
    cCab = st;
    constexpr int kH = 100;
    {
        auto b = layoutCardHeader (cPower, nullptr, 0, nullptr, 0);
        sag.setBounds (b.removeFromLeft (100).withSizeKeepingCentre (76, kH));
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
