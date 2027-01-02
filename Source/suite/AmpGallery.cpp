#include "AmpGallery.h"
#include "SuiteImg.h"

using namespace juce;

// ---------------------------------------------------------------------------------------------- Favourites
Favourites::Favourites() : file (suite::settingsFile())
{
    reload();
}
void Favourites::reload() { file.reload(); list = StringArray::fromTokens (file.getValue ("favourites"), " ", {}); list.removeEmptyStrings(); }
void Favourites::toggle (const String& prefix)
{
    reload();
    if (list.contains (prefix)) list.removeString (prefix); else list.add (prefix);
    file.setValue ("favourites", list.joinIntoString (" "));
    file.saveIfNeeded();
}

// ---------------------------------------------------------------------------------------------- AmpGallery
class AmpGallery::Card : public Component
{
public:
    static constexpr int kPad = 8, kFoot = 64;
    Card (AmpGallery& o, int i) : owner (o), index (i), def (o.config.amps[(size_t) i])
    {
        int n = 0;
        if (auto* d = SuiteImg::getNamedResource ((String (def.prefix) + "jpg").toRawUTF8(), n)) picture = ImageCache::getFromMemory (d, n);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    bool fits (int f) const
    {
        return f == all || (f == favourites ? owner.favs.has (def.prefix) : (def.tags & (f == clean ? tagClean : f == crunch ? tagCrunch : tagHighGain)) != 0);
    }
    void paint (Graphics& g) override
    {
        auto& F = ui::Fonts::get();
        const bool on = owner.selected == index, hot = isMouseOver();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (hot ? Colour (0xff232428) : Colour (0xff1a1b1e)); g.fillRoundedRectangle (r, 7.0f);
        auto in = getLocalBounds().reduced (kPad);
        auto foot = in.removeFromBottom (kFoot);
        {
            Graphics::ScopedSaveState ss (g);
            Path clip; clip.addRoundedRectangle (in.toFloat(), 4.0f); g.reduceClipRegion (clip);
            g.setColour (Colour (0xff101113)); g.fillRect (in);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            if (picture.isValid()) g.drawImage (picture, in.toFloat(), RectanglePlacement::centred);
        }
        g.setColour (on ? ui::accent : hot ? Colour (0xff50535a) : Colour (0xff2b2d31)); g.drawRoundedRectangle (r, 7.0f, on ? 2.0f : 1.0f);
        foot.removeFromTop (6); foot.removeFromLeft (4);
        {
            const bool fav = owner.favs.has (def.prefix);
            Path star; star.addStar (starArea().toFloat().getCentre(), 5, 5.0f, 10.5f);
            g.setColour (fav ? Colour (0xffffc84a) : Colour (0xff7b7e84));
            if (fav) g.fillPath (star); else g.strokePath (star, PathStrokeType (1.3f));
        }
        foot.removeFromRight (40);
        g.setColour (Colours::white); g.setFont (suite::Picker::font (17.0f));
        g.drawText (String::fromUTF8 (def.name), foot.removeFromTop (24), Justification::centredLeft);
        {   // the real amp, right under the name and as easy to read as on the pedals
            auto line = foot.removeFromTop (19);
            g.setColour (ui::accent); g.setFont (F.interBold (13.5f));
            g.drawFittedText ("Inspired by " + String (def.original), line, Justification::centredLeft, 1, 0.8f);
        }
        g.setColour (Colour (0xff9a9da3)); g.setFont (F.interMed (12.0f));
        g.drawText (def.blurb, foot, Justification::centredLeft, true);
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (starArea().expanded (8).contains (e.getPosition()))
        {
            owner.favs.toggle (def.prefix);
            repaint();
            if (owner.filter == favourites) owner.layoutCards();
        }
        else if (owner.onPick) owner.onPick (index);
    }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
private:
    Rectangle<int> starArea() const { return Rectangle<int> (24, 24).withCentre ({ getWidth() - 26, getHeight() - kPad - kFoot / 2 + 2 }); }
    AmpGallery& owner;
    const int index;
    const AmpDef& def;
    Image picture;
};

void AmpGallery::FilterButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (on ? ui::accent : Colour (0xff202124)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (! on) { g.setColour (Colour (0xff36383d)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f); }
    g.setColour (on ? Colour (0xff0d0e10) : Colour (0xffc4c7cb));
    drawTracked (g, text, r, ui::Fonts::get().interBold (11.0f), 0.12f, Justification::centred);
}

AmpGallery::AmpGallery (const SuiteConfig& c) : config (c)
{
    const char* names[kFilters] { "ALL", "CLEAN", "CRUNCH", "HIGH GAIN", "FAVOURITES" };
    for (int i = 0; i < kFilters; ++i)
    {
        filters[i].text = names[i];
        filters[i].setMouseCursor (MouseCursor::PointingHandCursor);
        filters[i].onClick = [this, i] { setFilter (i); };
        addAndMakeVisible (filters[i]);
    }
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
    for (int i = 0; i < (int) config.amps.size(); ++i) { cards.push_back (std::make_unique<Card> (*this, i)); grid.addChildComponent (*cards.back()); }
    view.setViewedComponent (&grid, false);
    view.setScrollBarsShown (true, false);
    addAndMakeVisible (view);
    empty.setJustificationType (Justification::centred);
    empty.setInterceptsMouseClicks (false, false);
    empty.setFont (ui::Fonts::get().interMed (14.0f));
    empty.setColour (Label::textColourId, Colour (0xff9a9da3));
    addChildComponent (empty);
    filters[all].on = true;
}
AmpGallery::~AmpGallery() = default;

void AmpGallery::open (int amp)
{
    selected = amp;
    favs.reload();
    layoutCards();
    setVisible (true); toFront (false);
}
void AmpGallery::setFilter (int f)
{
    filter = f;
    for (int i = 0; i < kFilters; ++i) { filters[i].on = i == f; filters[i].repaint(); }
    view.setViewPosition (0, 0);
    layoutCards();
}
void AmpGallery::paint (Graphics& g)
{
    g.fillAll (Colour (0xff101113));
}
void AmpGallery::resized()
{
    auto r = getLocalBounds().reduced (22, 12);
    auto head = r.removeFromTop (28);
    const int widths[kFilters] { 64, 84, 92, 110, 124 };
    for (int i = 0; i < kFilters; ++i) { filters[i].setBounds (head.removeFromLeft (widths[i])); head.removeFromLeft (8); }
    close.setBounds (head.removeFromRight (76));
    r.removeFromTop (12);
    view.setBounds (r);
    empty.setBounds (r);
    layoutCards();
}
void AmpGallery::layoutCards()
{
    static constexpr int kCols = 3, kGap = 14;
    const int w = (view.getWidth() - view.getScrollBarThickness() - kGap * (kCols - 1) - 4) / kCols;
    const int h = (w - 2 * Card::kPad) * 250 / 1320 + 2 * Card::kPad + Card::kFoot;
    int n = 0;
    for (auto& c : cards)
    {
        const bool in = c->fits (filter);
        c->setVisible (in);
        if (! in) continue;
        c->setBounds ((n % kCols) * (w + kGap), (n / kCols) * (h + kGap), w, h);
        c->repaint();
        ++n;
    }
    grid.setSize (view.getWidth() - view.getScrollBarThickness(), jmax (1, (n + kCols - 1) / kCols * (h + kGap)));
    empty.setText (filter == favourites ? "No favourites yet: click the star of an amp" : "No amps here yet", dontSendNotification);
    empty.setVisible (n == 0);
}
