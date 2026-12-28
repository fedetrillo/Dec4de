#include "Tube2Face.h"
#include "Tube2Img.h"

using namespace juce;

namespace
{
    const Colour amber     (0xffffa23a);
    const Colour amberDark (0xffa4500e);
    const Colour chanCol[3] { Colour (0xff4fc36b), Colour (0xffffb43a), Colour (0xffff4a2e) };   // green / amber / red LEDs
    static constexpr int kFrames = 64, kFrame = 132;   // knob film strip: 64 frames of 132 x 132 (66 px at 1x)

    Image loadImg (const char* name)
    {
        int size = 0;
        if (auto* data = Tube2Img::getNamedResource (name, size))
            return ImageFileFormat::loadFrom (data, (size_t) size);
        return {};
    }
    // the knob was rendered on its own and its border differs from the panel by a few levels:
    // fade each frame's outer 12 px (at 2x) into the panel so no square shows around it
    Image feather (const Image& im, int fh)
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
    }
}

Tube2Face::Tube2Face (AudioProcessorValueTreeState& s, const String& pre)
    : apvts (s), prefix (pre),
      vol1 (s, pre + "vol1"), gain2 (s, pre + "gain2"), vol2 (s, pre + "vol2"),
      gain3 (s, pre + "gain3"), voice3 (s, pre + "voice3"), vol3 (s, pre + "vol3"),
      bass (s, pre + "bass"), mid (s, pre + "mid"), treble (s, pre + "treble"), master (s, pre + "master")
{
    voice3.setTooltip ("Lead voicing: sweeps the bridged-T in front of the lead filter (mids forward at 0, scooped and brighter at 10)");
    panelImg = loadImg ("panel_jpg");
    knobImg = feather (loadImg ("knob_strip_jpg"), kFrame);
    for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master })
        k->onValueChange = [this, k] { repaint (k->getBounds()); };
    for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master }) addAndMakeVisible (k);
}

void Tube2Face::tick()
{
    outLv = jmax (drive != nullptr ? drive->load() : 0.0f, outLv * 0.85f);
    repaint (valveRect.expanded (6));
    if (const int ch = jlimit (0, 2, (int) apvts.getRawParameterValue (prefix + "channel")->load()); ch != shownCh) { shownCh = ch; repaint(); }
}

void Tube2Face::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
        if (headRect[i].contains (e.getPosition()))
            if (auto* prm = apvts.getParameter (prefix + "channel"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                prm->endChangeGesture();
                repaint();
            }
}

void Tube2Face::mouseMove (const MouseEvent& e)
{
    bool over = false;
    for (int i = 0; i < 3; ++i) over = over || headRect[i].contains (e.getPosition());
    setMouseCursor (over ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void Tube2Face::paintValve (Graphics& g, Rectangle<float> r)
{
    // a 12AX7 behind a window in the panel: glows warmer with the output level
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (r.expanded (5.0f), 8.0f);
    const float lv = jlimit (0.0f, 1.0f, outLv * 2.5f);
    auto glass = r.reduced (r.getWidth() * 0.22f, 4.0f);
    const float glow = 0.55f + 0.45f * lv;
    g.setGradientFill (ColourGradient (amber.withAlpha (0.55f * glow), glass.getCentreX(), glass.getBottom() - glass.getHeight() * 0.35f,
                                       Colours::transparentBlack, glass.getCentreX(), glass.getY(), true));
    g.fillRoundedRectangle (glass.expanded (glass.getWidth() * 0.5f, 0.0f), glass.getWidth() * 0.5f);
    g.setColour (Colour (0x30ffffff)); g.fillRoundedRectangle (glass, glass.getWidth() * 0.45f);
    g.setColour (Colour (0x80ffffff)); g.drawRoundedRectangle (glass, glass.getWidth() * 0.45f, 1.0f);
    // plates and heaters
    auto plates = glass.reduced (glass.getWidth() * 0.18f, glass.getHeight() * 0.22f);
    g.setColour (Colour (0xff4a4b4e)); g.fillRect (plates.removeFromLeft (plates.getWidth() * 0.42f));
    g.fillRect (plates.removeFromRight (plates.getWidth() * 0.72f));
    for (int i = 0; i < 2; ++i)
    {
        const float x = glass.getX() + glass.getWidth() * (0.35f + 0.3f * (float) i);
        g.setColour (amber.withMultipliedBrightness (glow)); g.fillEllipse (x - 2.5f, glass.getBottom() - glass.getHeight() * 0.3f, 5.0f, 5.0f);
    }
}

void Tube2Face::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    // front panel: the Blender render (brushed steel, printing, LED bezels), then the live parts
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (panelF.translated (0, 6), 10.0f);
    if (panelImg.isValid())
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (panelF, 9.0f);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, panelF);
    }
    paintValve (g, valveRect.toFloat());

    // channel LED: the lens of the active channel lights up
    const int ch = jlimit (0, 2, (int) apvts.getRawParameterValue (prefix + "channel")->load());
    {
        auto led = ledRect[ch].toFloat();
        const Colour c = chanCol[ch];
        g.setGradientFill (ColourGradient (c.withAlpha (0.45f), led.getCentreX(), led.getCentreY(),
                                           c.withAlpha (0.0f), led.getCentreX() + 11.0f, led.getCentreY(), true));
        g.fillEllipse (led.expanded (6.0f));
        g.setGradientFill (ColourGradient (c.brighter (0.6f), led.getX() + 3, led.getY() + 3, c, led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
    }

    // knobs: the film-strip frame for each value
    if (knobImg.isValid())
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master })
        {
            const int i = jlimit (0, kFrames - 1, roundToInt ((float) k->valueToProportionOfLength (k->getValue()) * (float) (kFrames - 1)));
            g.drawImage (knobImg.getClippedImage ({ 0, i * kFrame, kFrame, kFrame }), k->getBounds().toFloat());
        }
    }
}

void Tube2Face::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());

    // the preamp: brand, valve window and channel switch on the left, four knob groups
    body = getLocalBounds().reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 14);
    auto left = bb.removeFromLeft (170);
    left.removeFromTop (84);
    left.removeFromTop (10);
    valveRect = left.reduced (0, 10).withSizeKeepingCentre (60, jmin (left.getHeight() - 20, 100));
    bb.removeFromLeft (16);
    controlPlate = bb;
    panelF = body.toFloat().expanded (4.0f);   // the render covers body.expanded (4): 1292 x 220 (2584 x 440 at 2x)

    // groups: CLEAN (1 knob), CRUNCH (2), LEAD (3), EQ (4) -> 10 knob slots plus the gaps
    auto k = controlPlate;
    const int gap = 12, slot = (k.getWidth() - 3 * gap) / 10;
    Tube2Knob* groups[4][4] { { &vol1 }, { &gain2, &vol2 }, { &gain3, &voice3, &vol3 }, { &bass, &mid, &treble, &master } };
    const int counts[4] { 1, 2, 3, 4 };
    for (int i = 0; i < 4; ++i)
    {
        auto gr = k.removeFromLeft (slot * counts[i]);
        if (i < 3) k.removeFromLeft (gap);
        auto inner = gr.reduced (0, 8);
        headRect[i] = inner.removeFromTop (30).reduced (8, 0);
        if (i < 3) ledRect[i] = Rectangle<int> (10, 10).withCentre ({ headRect[i].getX() + 15, headRect[i].getCentreY() });
        inner.removeFromTop (4);
        for (int j = 0; j < counts[i]; ++j)
        {
            auto sl = inner.removeFromLeft (slot);
            groups[i][j]->setBounds (Rectangle<int> (66, 66).withCentre ({ sl.getCentreX(), sl.getY() + jmin (slot, 120) / 2 }));
        }
    }
}
