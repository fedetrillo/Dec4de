#include "RockAceFace.h"
#include "RockAceImg.h"

using namespace juce;

namespace
{
    const Colour metalBlue (0xff2a8fc0);
    const Colour guitarRed (0xffd8402a);
    const Colour mockPurple (0xff8a56a8);
    const Colour fetGold (0xffc49a2c);
    const Colour x100Silver (0xffaab0b8);
    const Colour ink (0xfff4f8fa);
}

void AcePush::paintButton (Graphics& g, bool over, bool down)
{
    if (imageMode) return;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    // black bezel
    g.setColour (Colour (0xff0a0a0b)); g.fillRoundedRectangle (r, 2.5f);
    g.setColour (Colour (0xff3a3c40)); g.drawRoundedRectangle (r, 2.5f, 1.0f);
    // cap: proud of the bezel when out, sunk into it when latched in
    const bool in = getToggleState() || down;
    if (in)
    {
        auto well = r.reduced (3.0f);
        g.setColour (Colour (0xff000000)); g.fillRoundedRectangle (well, 2.0f);
        auto cap = well.reduced (5.0f).translated (0.0f, 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff1a1b1d), cap.getX(), cap.getY(), Colour (0xff0c0c0d), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 1.5f);
        g.setColour (Colours::black.withAlpha (0.8f));
        for (int i = 1; i < 5; ++i)
            g.drawHorizontalLine ((int) (cap.getY() + cap.getHeight() * (float) i / 5.0f), cap.getX() + 2.0f, cap.getRight() - 2.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (well.reduced (1.0f), 2.0f, 2.5f);   // shadow of the bezel over the sunk cap
    }
    else
    {
        auto cap = r.reduced (3.0f).translated (0.0f, -2.0f);
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (cap.translated (1.5f, 4.0f), 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a4c51), cap.getX(), cap.getY(), Colour (0xff1c1d1f), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.0f);
        g.setColour (Colours::black.withAlpha (0.55f));
        for (int i = 1; i < 5; ++i)
            g.drawHorizontalLine ((int) (cap.getY() + cap.getHeight() * (float) i / 5.0f), cap.getX() + 3.0f, cap.getRight() - 3.0f);
        g.setColour (Colours::white.withAlpha (0.22f)); g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 2.0f, cap.getRight() - 2.0f);
    }
    if (over) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 2.5f); }
}

RockAceFace::RockAceFace (AudioProcessorValueTreeState& s, const String& pre)
    : apvts (s), prefix (pre),
      modelSel (s, pre + "model", { "GUITAR ACE", "METAL ACE", "MOCKMAN", "FETMAN", "X100" }),
      distAtt (s, pre + "dist", distBtn), heavyAtt (s, pre + "heavy", heavyBtn),
      volAtt (s, pre + "volume", volume), lidAtt (s, "lid", lid)
{
    distBtn.setTooltip ("CLN (out) / DIST (in): clean path or the diode clipper");
    heavyBtn.setTooltip ("SEMI (out) / HVY (in): with DIST, HVY lets more mids into the compressor and takes the fuller filter into the clipper");
    volume.setTooltip ("Volume: the pot in front of the LM386 headphone amp (it distorts too when cranked)");
    lid.setTooltip ("Lid: a lid shut in front of the speaker (from P1GNO1SE). Left = shut (muffled, boxy), right = open. Acts on every cab and the IR, not on ORIG");
    volume.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    volume.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    lid.setSliderStyle (Slider::LinearHorizontal);
    for (auto* sl : { &volume, &lid })
    {
        sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        auto* prm = s.getParameter (sl == &volume ? pre + "volume" : String ("lid"));
        sl->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    distBtn.imageMode = heavyBtn.imageMode = true;
    for (Component* c : std::initializer_list<Component*> { &modelSel, &distBtn, &heavyBtn, &volume, &lid }) addAndMakeVisible (c);
    tick();
}

void RockAceFace::tick()
{
    ledLv = jmax (drive != nullptr ? drive->load() : 0.0f, ledLv * 0.8f);
    repaint (ledRect.expanded (12));
    if (const int m = model(); m != shownModel) { shownModel = m; loadImages (m); repaint(); }
    const auto* cab = apvts.getRawParameterValue ("cabtype");       // the plugin's; "cabmodel" in the suite. 0 = no speaker
    if (cab == nullptr) cab = apvts.getRawParameterValue ("cabmodel");
    lid.setAlpha ((int) cab->load() == 0 ? 0.45f : 1.0f);
    distBtn.setAlpha (shownModel == 2 ? 0.45f : 1.0f);
    const float v = (float) volume.getValue(), l = (float) lid.getValue(), la = lid.getAlpha();
    const bool d = distBtn.getToggleState(), h = heavyBtn.getToggleState();
    if (v != lastVol || l != lastLid || la != lastLed || d != lastDist || h != lastHeavy)
    {
        lastVol = v; lastLid = l; lastLed = la; lastDist = d; lastHeavy = h;
        repaint (panelF.getSmallestIntegerContainer());
    }
}

Colour RockAceFace::panelColour() const
{
    const int m = model();
    return m == 1 ? guitarRed : m == 2 ? mockPurple : m == 3 ? fetGold : m == 4 ? x100Silver : metalBlue;   // Fede: Guitar blue, Metal red, Mockman purple, Fetman gold, X100 silver
}

void RockAceFace::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const Colour pc = panelColour();
    const bool mock = shownModel == 2, fetm = shownModel == 3, xh = shownModel == 4;

    g.setGradientFill (ColourGradient (Colour (0xff202124), 0, 0, Colour (0xff121315), 0, (float) getHeight(), false));
    g.fillRect (getLocalBounds());

    // shadow + black ABS box
    auto u = unit.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (u.translated (0, 10).expanded (6), 18.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1c1d1f), u.getX(), u.getY(), Colour (0xff09090a), u.getX(), u.getBottom(), false));
    g.fillRoundedRectangle (u, 16.0f);
    g.setColour (Colour (0xff2c2d30)); g.drawRoundedRectangle (u, 16.0f, 1.2f);

    // lid (seen from the front edge): silkscreened logo
    auto l = lidArea.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff131415), l.getX(), l.getY(), Colour (0xff1e1f21), l.getX(), l.getBottom(), false));
    g.fillRoundedRectangle (l, 10.0f);
    g.setColour (Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (l, 10.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (l.reduced (10.0f, 8.0f), 4.0f, 0.8f);
    {
        auto lr = l.reduced (36.0f, 12.0f);
        auto left = lr.removeFromLeft (lr.getWidth() * 0.55f);
        g.setColour (pc);
        drawTracked (g, "R0CK 4CE", left.removeFromTop (left.getHeight() * 0.58f), F.anton (44.0f), 0.08f, Justification::centredLeft);
        g.setColour (ink);
        drawTracked (g, shownModel == 1 ? "METAL ACE" : mock ? "MOCKMAN 2.0" : fetm ? "FETMAN" : xh ? "X100" : "GUITAR ACE", left, F.wide (17.0f), 0.18f, Justification::centredLeft);
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (F.narrow (12.0f));
        g.drawText ("MODEL", modelSel.getBounds().toFloat().translated (0, -18.0f).withHeight (14.0f), Justification::centred);
    }

    // front panel: the Blender render (Resources/rockace, 2x) with its moving parts on top
    if (panelImg.isNull()) return;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);   // drawImage takes the current colour's alpha (the MODEL caption left it at 0.55)
    g.drawImage (panelImg, panelF);
    auto frame = [&] (const Image& strip, int frames, int fw, int fh, float pos01, Rectangle<float> dst)
    {
        const int i = jlimit (0, frames - 1, roundToInt (pos01 * (float) (frames - 1)));
        g.drawImage (strip.getClippedImage ({ 0, i * fh, fw, fh }), dst);
    };
    frame (volImg, 64, 299, 299, (float) volume.valueToProportionOfLength (volume.getValue()), volF);
    {
        Graphics::ScopedSaveState ss (g);
        g.setOpacity (lid.getAlpha());
        frame (lidImg, 24, 549, 125, (float) lid.valueToProportionOfLength (lid.getValue()), lidF);
    }
    {
        Graphics::ScopedSaveState ss (g);
        g.setOpacity (distBtn.getAlpha());
        g.drawImage (distBtn.getToggleState() ? downImg : upImg, btnLF);
    }
    g.drawImage (heavyBtn.getToggleState() ? downImg : upImg, btnRF);
    // LED1 on the compressor's detector: the lit render faded in on the peaks
    if (const float lv = jlimit (0.0f, 1.0f, ledLv * 2.5f); lv > 0.02f)
    {
        Graphics::ScopedSaveState ss (g);
        g.setOpacity (lv);
        g.drawImage (ledImg, ledF);
    }
}

void RockAceFace::loadImages (int m)
{
    if (m == imgModel) return;
    imgModel = m;
    static const char* names[] { "guitar", "metal", "mockman", "fetman", "x100" };
    const String n (names[jlimit (0, 4, m)]);
    auto get = [&] (const String& part)
    {
        int size = 0;
        const auto res = (part + "_" + n + "_jpg");
        if (auto* data = RockAceImg::getNamedResource (res.toRawUTF8(), size))
            return ImageFileFormat::loadFrom (data, (size_t) size);   // not cached: only the shown model stays in memory
        return Image();
    };
    // the parts were rendered on their own and their borders differ from the panel by a few levels:
    // fade each frame's outer 12 px (at 2x) into the panel so no square shows around them
    auto feather = [] (Image im, int fh)
    {
        if (im.isNull()) return im;
        Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
        Image::BitmapData src (im, Image::BitmapData::readOnly), dst (out, Image::BitmapData::writeOnly);
        static constexpr int kF = 12;
        const int w = im.getWidth();
        for (int y = 0; y < im.getHeight(); ++y)
        {
            const int fy = y % fh, dy = jmin (fy, fh - 1 - fy);
            for (int x = 0; x < w; ++x)
            {
                const int d = jmin (dy, jmin (x, w - 1 - x));
                const float a = d >= kF ? 1.0f : (float) d / (float) kF;
                dst.setPixelColour (x, y, src.getPixelColour (x, y).withMultipliedAlpha (a * a * (3.0f - 2.0f * a)));
            }
        }
        return out;
    };
    panelImg = get ("panel");
    volImg = feather (get ("volume_strip"), 299); lidImg = feather (get ("lid_strip"), 125);
    upImg = feather (get ("btn_up"), 122); downImg = feather (get ("btn_down"), 122); ledImg = feather (get ("led_on"), 66);
}

void RockAceFace::resized()
{
    // ---- the unit: lid with the logo and model selector, then the front panel in four cells
    unit = getLocalBounds().reduced (14, 26);   // same side margins as the strip below
    auto ub = unit.reduced (14, 18);
    lidArea = ub.removeFromTop (118);
    modelSel.setBounds (lidArea.reduced (30, 0).removeFromRight (540).withSizeKeepingCentre (540, 34).translated (0, 8));
    // the rendered panel strip: 2522 x 349 at 2x, at (59, 363) of the 2x front; its parts at their 2x offsets
    panelF = { 29.5f, 181.5f, 1261.0f, 174.5f };
    auto part = [this] (float x, float y, float w, float h) { return Rectangle<float> (x, y, w, h) * 0.5f + panelF.getPosition(); };
    volF = part (1125, 43, 299, 299);
    lidF = part (1862, 124, 549, 125);
    btnLF = part (543, 162, 122, 122);
    btnRF = part (816, 162, 122, 122);
    ledF = part (1610, 152, 66, 66);
    volume.setBounds (volF.toNearestInt());
    lid.setBounds (lidF.toNearestInt());
    distBtn.setBounds (btnLF.toNearestInt());
    heavyBtn.setBounds (btnRF.toNearestInt());
    ledRect = ledF.toNearestInt();
}
