#include "SlothEditor.h"

using namespace juce;

namespace
{
    constexpr int kW = 1040, kH = 500, kTop = 64, kMasterW = 170;
    const Colour slotCols[] = { Colour (0xff5aa9e6), Colour (0xffe6a23c), Colour (0xff6ccf8e) };
}

//==============================================================================
SlothEditor::SlotCard::SlotCard (SlothProcessor& p, int i)
    : proc (p), index (i),
      onAtt (p.apvts, SlothProcessor::id ("on", i), onToggle),
      soloAtt (p.apvts, SlothProcessor::id ("solo", i), soloBtn),
      phaseAtt (p.apvts, SlothProcessor::id ("phase", i), phaseBtn),
      level (p.apvts, SlothProcessor::id ("level", i), "LEVEL"),
      pan (p.apvts, SlothProcessor::id ("pan", i), "PAN")
{
    getProperties().set ("accent", slotCols[i].toString());
    onToggle.setButtonText ("ON");
    onToggle.setTooltip ("Apagado: el plugin deja de procesar y no suena");
    pickBtn.setTooltip ("Elegir el plugin de este slot");
    editBtn.setTooltip ("Abrir la ventana del plugin");
    soloBtn.setTooltip ("Escuchar solo este slot (y los demas en SOLO)");
    phaseBtn.setTooltip ("Invertir la polaridad de este slot");
    soloBtn.setClickingTogglesState (true);
    phaseBtn.setClickingTogglesState (true);
    pickBtn.onClick = [this] { showMenu(); };
    editBtn.onClick = [this] { proc.openSlotEditor (index); };
    for (Component* c : std::initializer_list<Component*> { &onToggle, &pickBtn, &editBtn, &soloBtn, &phaseBtn, &level, &pan })
        addAndMakeVisible (c);
    refresh();
}

void SlothEditor::SlotCard::showMenu()
{
    const auto types = proc.slotChoices();
    PopupMenu m;
    if (types.isEmpty())
        m.addItem (1, "Escanear plugins instalados...");
    else
    {
        KnownPluginList::addToMenu (m, types, KnownPluginList::sortByManufacturer,
                                    info.loaded ? info.uid : String());
        m.addSeparator();
        m.addItem (1, "Escanear / gestionar plugins...");
    }
    if (info.name.isNotEmpty())
        m.addItem (2, "Vaciar slot");

    SafePointer<SlotCard> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&pickBtn).withMinimumWidth (pickBtn.getWidth()),
        [safe, types] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1) { safe->proc.openScanner(); return; }
            if (r == 2) { safe->proc.clearSlot (safe->index); safe->refresh(); return; }
            const int k = KnownPluginList::getIndexChosenByMenu (types, r);
            if (isPositiveAndBelow (k, types.size()))
            {
                safe->proc.loadSlot (safe->index, types.getReference (k));
                safe->refresh();
            }
        });
}

void SlothEditor::SlotCard::refresh()
{
    auto ni = proc.slotInfo (index);
    const bool changed = ni.name != info.name || ni.loaded != info.loaded || ni.loading != info.loading
                         || ni.failed != info.failed || ni.latency != info.latency;
    info = ni;
    pickBtn.setButtonText (info.name.isEmpty() ? "ELEGIR PLUGIN" : "CAMBIAR");
    editBtn.setEnabled (info.loaded);
    soloBtn.getProperties().set ("active", soloBtn.getToggleState());
    phaseBtn.getProperties().set ("active", phaseBtn.getToggleState());
    const float m = proc.slotLevel (index);
    if (changed || std::abs (m - meter) > 0.002f) { meter = m; repaint(); }
}

void SlothEditor::SlotCard::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto head = r.removeFromTop (28);
    onToggle.setBounds (head.removeFromRight (70));
    r.removeFromTop (6);
    plate = r.removeFromTop (96);
    r.removeFromTop (8);
    auto row = r.removeFromTop (30);
    pickBtn.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
    row.removeFromLeft (8);
    editBtn.setBounds (row);
    r.removeFromTop (8);
    row = r.removeFromTop (26);
    soloBtn.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
    row.removeFromLeft (8);
    phaseBtn.setBounds (row);
    r.removeFromTop (10);
    meterRect = r.removeFromRight (10).withTrimmedTop (16).withTrimmedBottom (18);
    r.removeFromRight (6);
    const int w = r.getWidth() / 2;
    level.setBounds (r.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 92), jmin (r.getHeight(), 120)));
    pan.setBounds (r.withSizeKeepingCentre (jmin (w, 92), jmin (r.getHeight(), 120)));
}

void SlothEditor::SlotCard::paint (Graphics& g)
{
    const auto col = slotCols[index];
    const bool on = onToggle.getToggleState();
    paintCard (g, getLocalBounds(), {}, on, false);
    auto head = getLocalBounds().reduced (14, 10).removeFromTop (28).toFloat();
    // slot number badge
    auto badge = head.removeFromLeft (28.0f).withSizeKeepingCentre (26.0f, 26.0f);
    g.setColour (col.withAlpha (on ? 1.0f : 0.35f));
    g.fillRoundedRectangle (badge, 6.0f);
    g.setColour (ui::bg);
    g.setFont (ui::Fonts::get().anton (19.0f));
    g.drawText (String (index + 1), badge, Justification::centred, false);
    g.setColour (ui::textDim);
    drawTracked (g, "SLOT", head.withTrimmedLeft (10.0f), ui::Fonts::get().interBold (11.0f), 0.18f, Justification::centredLeft);

    // nameplate: what is in the slot
    auto pr = plate.toFloat();
    g.setColour (Colour (0xff0f1012)); g.fillRoundedRectangle (pr, 7.0f);
    g.setColour (info.loaded ? col.withAlpha (on ? 0.8f : 0.3f) : ui::hair);
    g.drawRoundedRectangle (pr.reduced (0.5f), 7.0f, 1.0f);
    auto t = pr.reduced (12.0f, 10.0f);
    if (info.name.isEmpty())
    {
        g.setColour (ui::textFaint);
        g.setFont (ui::Fonts::get().interMed (13.0f));
        g.drawFittedText ("Vacio. Pulsa ELEGIR PLUGIN para cargar un efecto VST3 o AU.", t.toNearestInt(), Justification::centred, 3);
    }
    else
    {
        g.setColour (ui::text.withAlpha (on ? 1.0f : 0.5f));
        g.setFont (ui::Fonts::get().interBold (18.0f));
        g.drawFittedText (info.name, t.removeFromTop (26.0f).toNearestInt(), Justification::centredLeft, 1);
        g.setColour (ui::textDim);
        g.setFont (ui::Fonts::get().interMed (12.0f));
        g.drawFittedText (info.maker + (info.format.isNotEmpty() ? "  -  " + info.format : String()),
                          t.removeFromTop (18.0f).toNearestInt(), Justification::centredLeft, 1);
        t.removeFromTop (6.0f);
        String status; Colour sc = ui::textFaint;
        if (info.loading)      { status = "Cargando..."; sc = col; }
        else if (info.failed)  { status = "No se pudo cargar: " + info.status; sc = ui::led; }
        else if (info.loaded)
        {
            status = info.latency > 0 ? "Latencia " + String (info.latency) + " muestras (" + String (1000.0 * info.latency / jmax (1.0, proc.getSampleRate()), 1) + " ms)"
                                      : "Sin latencia";
        }
        g.setColour (sc);
        g.setFont (ui::Fonts::get().interMed (11.5f));
        g.drawFittedText (status, t.toNearestInt(), Justification::topLeft, 2);
    }
    paintMeter (g, meterRect, meter);
}

//==============================================================================
SlothEditor::SlothEditor (SlothProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      dry (p.apvts, "dry", "DRY"), output (p.apvts, "output", "OUTPUT")
{
    setLookAndFeel (&lnf);
    for (int i = 0; i < SlothProcessor::kSlots; ++i)
    {
        cards[(size_t) i] = std::make_unique<SlotCard> (p, i);
        addAndMakeVisible (*cards[(size_t) i]);
    }
    dry.slider.setTooltip ("La senal sin procesar, sumada a los slots (en fase con ellos)");
    output.slider.setTooltip ("Nivel de salida de la mezcla");
    scanBtn.setTooltip ("Buscar plugins instalados (VST3 y AU) y gestionar la lista");
    scanBtn.onClick = [this] { proc.openScanner(); };
    for (Component* c : std::initializer_list<Component*> { &dry, &output, &scanBtn, &sizeBtn })
        addAndMakeVisible (c);

    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    setSize (kW, kH);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (20);
}

SlothEditor::~SlothEditor() { setLookAndFeel (nullptr); }

void SlothEditor::timerCallback()
{
    for (auto& c : cards) c->refresh();
    const float a = proc.inMeter.load(), b = proc.outMeter.load();
    if (std::abs (a - inLv) > 0.002f || std::abs (b - outLv) > 0.002f)
    {
        inLv = a; outLv = b;
        repaint (master);
    }
    if (proc.totalLatency() != lastLatency) { lastLatency = proc.totalLatency(); repaint (topBar); }
}

void SlothEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (kTop);
    auto tb = topBar.reduced (16, 14);
    sizeBtn.setBounds (tb.removeFromRight (36));
    tb.removeFromRight (10);
    scanBtn.setBounds (tb.removeFromRight (110));

    r = r.reduced (14, 12);
    master = r.removeFromRight (kMasterW);
    r.removeFromRight (12);
    const int w = (r.getWidth() - 2 * 12) / 3;
    for (auto& c : cards)
    {
        c->setBounds (r.removeFromLeft (w));
        r.removeFromLeft (12);
    }
    auto m = master.reduced (14, 10);
    m.removeFromTop (34);
    auto meters = m.removeFromBottom (96);
    inMeterR = meters.removeFromLeft (m.getWidth() / 2).withSizeKeepingCentre (12, 74);
    outMeterR = meters.withSizeKeepingCentre (12, 74);
    dry.setBounds (m.removeFromTop (m.getHeight() / 2).withSizeKeepingCentre (96, 116));
    output.setBounds (m.withSizeKeepingCentre (96, 116));
}

void SlothEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::bar);
    g.fillRect (topBar);
    g.setColour (ui::hair);
    g.drawHorizontalLine (topBar.getBottom() - 1, 0.0f, (float) getWidth());

    auto tb = topBar.reduced (16, 8);
    paintBrand (g, tb.removeFromLeft (170).toFloat(), String (CharPointer_UTF8 ("SL\xc3\x98TH")), 46.0f);
    tb.removeFromLeft (16);
    g.setColour (ui::textDim);
    drawTracked (g, "3 SLOTS EN PARALELO", tb.removeFromLeft (220).toFloat(), ui::Fonts::get().interBold (11.0f), 0.18f, Justification::centredLeft);
    const int lat = proc.totalLatency();
    g.setColour (lat > 0 ? ui::text : ui::textFaint);
    g.setFont (ui::Fonts::get().interMed (12.0f));
    auto latR = tb.removeFromLeft (260);
    g.drawText (lat > 0 ? "Compensando " + String (lat) + " muestras (" + String (1000.0 * lat / jmax (1.0, proc.getSampleRate()), 1) + " ms)"
                        : "Sin latencia",
                latR, Justification::centredLeft, false);
    paintMakerLogo (g, tb.withTrimmedRight (170).removeFromRight (120).toFloat());

    paintCard (g, master, "MEZCLA", true, false);
    paintMeter (g, inMeterR, inLv);
    paintMeter (g, outMeterR, outLv);
    g.setColour (ui::textDim);
    g.setFont (ui::Fonts::get().interBold (10.0f));
    g.drawText ("IN", inMeterR.withY (inMeterR.getBottom() + 2).withHeight (14).expanded (12, 0), Justification::centred, false);
    g.drawText ("OUT", outMeterR.withY (outMeterR.getBottom() + 2).withHeight (14).expanded (12, 0), Justification::centred, false);
}
