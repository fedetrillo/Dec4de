#include "HardwareInsert.h"
#include "../ui/Common.h"

using namespace juce;

namespace
{
    constexpr float kClick = 0.7f, kDetect = 0.08f;
}

PluginDescription HardwareInsert::description()
{
    PluginDescription d;
    d.name = pluginName;
    d.descriptiveName = "Hardware insert (audio interface output and input)";
    d.pluginFormatName = formatName;
    d.category = "Hardware";
    d.manufacturerName = "Zurra";
    d.version = "1.0";
    d.fileOrIdentifier = "sloth.hwinsert";
    d.uniqueId = d.deprecatedUid = 0x534c4877;   // 'SLHw'
    d.isInstrument = false;
    d.numInputChannels = 2;
    d.numOutputChannels = 2;
    return d;
}

void HardwareInsert::fillInPluginDescription (PluginDescription& d) const { d = description(); }

HardwareInsert::HardwareInsert()
    : AudioPluginInstance (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                            .withOutput ("Output", AudioChannelSet::stereo(), true))
{
    startTimerHz (10);
}

HardwareInsert::~HardwareInsert()
{
    stopTimer();
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
}

//==============================================================================
void HardwareInsert::Ring::write (const float* l, const float* r, int n)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n, s1, n1, s2, n2);
    if (n1 > 0) { buf.copyFrom (0, s1, l, n1); buf.copyFrom (1, s1, r, n1); }
    if (n2 > 0) { buf.copyFrom (0, s2, l + n1, n2); buf.copyFrom (1, s2, r + n1, n2); }
    fifo.finishedWrite (n1 + n2);
}

int HardwareInsert::Ring::read (float* l, float* r, int n)
{
    int s1, n1, s2, n2;
    fifo.prepareToRead (n, s1, n1, s2, n2);
    if (n1 > 0) { FloatVectorOperations::copy (l, buf.getReadPointer (0, s1), n1); FloatVectorOperations::copy (r, buf.getReadPointer (1, s1), n1); }
    if (n2 > 0) { FloatVectorOperations::copy (l + n1, buf.getReadPointer (0, s2), n2); FloatVectorOperations::copy (r + n1, buf.getReadPointer (1, s2), n2); }
    fifo.finishedRead (n1 + n2);
    const int got = n1 + n2;
    if (got < n) { FloatVectorOperations::clear (l + got, n - got); FloatVectorOperations::clear (r + got, n - got); }
    return got;
}

void HardwareInsert::resetRings()
{
    toHw.fifo.reset();
    fromHw.fifo.reset();
    primed.store (false);
    primedOut.store (false);
}

//==============================================================================
void HardwareInsert::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const bool changed = std::abs (sampleRate - hostRate) > 0.5 || samplesPerBlock != hostBlock;
    hostRate = sampleRate;
    hostBlock = jmax (1, samplesPerBlock);
    scratch.setSize (2, jmax (hostBlock, 8192));
    // the rings must stay ahead of both callbacks: one block of each side plus a little air
    margin.store (hostBlock + jmax (hostBlock, deviceManager.getCurrentAudioDevice() != nullptr
                                                   ? deviceManager.getCurrentAudioDevice()->getCurrentBufferSizeSamples() : 512) + 64);
    resetRings();
    if (changed && current.device.isNotEmpty() && MessageManager::existsAndIsCurrentThread())
        applyRoute (current);   // reopen at the new rate / block size
}

void HardwareInsert::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;
    if (isNonRealtime() || ! running.load())
        return;   // offline bounce or no interface: the slot is a wire

    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);

    // ---- out to the interface (or the click of a PING)
    const bool pinging = pingStage.load() == 1;
    if (pinging && pingAt < 0 && quietFor >= 4096)
    {
        // the loop has gone quiet: send the click
        buffer.clear();
        l[0] = r[0] = kClick;
        pingAt = clock;
    }
    else if (pinging)
        buffer.clear();
    else
        buffer.applyGain (sendGain.load());
    sendMeter.store (jmax (sendMeter.load() * 0.8f, buffer.getMagnitude (0, n)));
    if (toHw.fifo.getFreeSpace() >= n) toHw.write (l, r, n);

    // ---- back from the interface
    if (! primed.load())
    {
        if (fromHw.fifo.getNumReady() >= margin.load()) primed.store (true);
        else { buffer.clear(); clock += n; if (pinging && pingAt < 0) quietFor = 0; return; }
    }
    const int got = fromHw.read (l, r, n);
    if (got < n) { underruns.fetch_add (1); primed.store (false); }

    if (pinging)
    {
        if (pingAt < 0)
        {
            // first wait until what was still travelling round the loop has come back
            const float pk = jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n));
            quietFor = got == n && pk < kDetect * 0.25f ? quietFor + n : 0;
            if (clock - pingStart > (int64) (hostRate * 3.0)) pingStage.store (3);
        }
        else
        {
            for (int i = 0; i < n; ++i)
                if (clock + i > pingAt && (std::abs (l[i]) > kDetect || std::abs (r[i]) > kDetect))
                {
                    measured.store ((int) (clock + i - pingAt));
                    pingStage.store (2);
                    break;
                }
            if (pingStage.load() == 1 && clock + n - pingAt > (int64) (hostRate * 2.0)) pingStage.store (3);
        }
        buffer.clear();   // the click itself is not heard
    }
    else
        buffer.applyGain (returnGain.load());
    returnMeter.store (jmax (returnMeter.load() * 0.8f, buffer.getMagnitude (0, n)));
    clock += n;
}

//==============================================================================
void HardwareInsert::deviceBlock (const float* const* in, int numIn, float* const* out, int numOut, int n)
{
    if (scratch.getNumSamples() < n) { for (int c = 0; c < numOut; ++c) if (out[c]) FloatVectorOperations::clear (out[c], n); return; }
    auto* l = scratch.getWritePointer (0);
    auto* r = scratch.getWritePointer (1);

    // the plugin's side feeds this; wait for a cushion before playing it out, so the stream never has gaps
    if (! primedOut.load() && toHw.fifo.getNumReady() >= margin.load()) primedOut.store (true);
    if (primedOut.load())
    {
        if (toHw.read (l, r, n) < n) { primedOut.store (false); underruns.fetch_add (1); }
    }
    else
    {
        FloatVectorOperations::clear (l, n);
        FloatVectorOperations::clear (r, n);
    }
    if (current.monoOut || numOut == 1)
    {
        if (numOut > 0 && out[0] != nullptr) { FloatVectorOperations::copy (out[0], l, n); FloatVectorOperations::addWithMultiply (out[0], r, 1.0f, n); FloatVectorOperations::multiply (out[0], 0.5f, n); }
        for (int c = 1; c < numOut; ++c) if (out[c]) FloatVectorOperations::clear (out[c], n);
    }
    else
    {
        if (numOut > 0 && out[0] != nullptr) FloatVectorOperations::copy (out[0], l, n);
        if (numOut > 1 && out[1] != nullptr) FloatVectorOperations::copy (out[1], r, n);
        for (int c = 2; c < numOut; ++c) if (out[c]) FloatVectorOperations::clear (out[c], n);
    }

    // what comes back goes to the plugin's side
    if (numIn > 0 && in[0] != nullptr && primedOut.load())
    {
        const float* il = in[0];
        const float* ir = (numIn > 1 && ! current.monoIn && in[1] != nullptr) ? in[1] : in[0];
        if (fromHw.fifo.getFreeSpace() >= n) fromHw.write (il, ir, n);
        else { fromHw.fifo.reset(); primed.store (false); }   // the plugin side stopped reading: start over
    }
}

void HardwareInsert::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                                       const AudioIODeviceCallbackContext&)
{
    deviceBlock (in, numIn, out, numOut, n);
}

void HardwareInsert::audioDeviceAboutToStart (AudioIODevice* d)
{
    devRate = d->getCurrentSampleRate();
    margin.store (hostBlock + jmax (hostBlock, d->getCurrentBufferSizeSamples()) + 64);
    scratch.setSize (2, jmax (8192, d->getCurrentBufferSizeSamples() * 2, hostBlock));
    resetRings();
    running.store (true);
}

void HardwareInsert::startWithoutDevice (int deviceBlock)
{
    margin.store (hostBlock + jmax (hostBlock, deviceBlock) + 64);
    scratch.setSize (2, jmax (8192, deviceBlock * 2, hostBlock));
    resetRings();
    running.store (true);
}

void HardwareInsert::audioDeviceStopped() { running.store (false); }

void HardwareInsert::timerCallback()
{
    // the measured round trip becomes this slot's latency (SLOTH polls it and lines the columns up)
    const int m = measured.load();
    if (m >= 0 && m != getLatencySamples()) setLatencySamples (m);
}

//==============================================================================
String HardwareInsert::applyRoute (const Route& r)
{
    current = r;
    sendGain.store (Decibels::decibelsToGain (r.sendDb));
    returnGain.store (Decibels::decibelsToGain (r.returnDb));
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
    running.store (false);
    routeError = {};
    if (r.device.isEmpty()) return {};

    if (r.type.isNotEmpty()) deviceManager.setCurrentAudioDeviceType (r.type, true);
    AudioDeviceManager::AudioDeviceSetup s;
    s.outputDeviceName = s.inputDeviceName = r.device;
    s.sampleRate = hostRate;
    s.bufferSize = hostBlock;
    s.useDefaultInputChannels = s.useDefaultOutputChannels = false;
    s.inputChannels.setRange (r.inCh, r.monoIn ? 1 : 2, true);
    s.outputChannels.setRange (r.outCh, r.monoOut ? 1 : 2, true);
    routeError = deviceManager.setAudioDeviceSetup (s, true);
    if (routeError.isNotEmpty()) return routeError;
    deviceManager.addAudioCallback (this);
    if (auto* d = deviceManager.getCurrentAudioDevice())
        if (std::abs (d->getCurrentSampleRate() - hostRate) > 0.5)
            routeError = "The interface runs at " + String (d->getCurrentSampleRate(), 0) + " Hz and the DAW at " + String (hostRate, 0) + " Hz";
    return routeError;
}

void HardwareInsert::setGains (float sendDb, float returnDb)
{
    current.sendDb = sendDb; current.returnDb = returnDb;
    sendGain.store (Decibels::decibelsToGain (sendDb));
    returnGain.store (Decibels::decibelsToGain (returnDb));
}

void HardwareInsert::startPing()
{
    pingAt = -1;
    quietFor = 0;
    pingStart = clock;
    pingStage.store (1);
}

String HardwareInsert::status() const
{
    if (current.device.isEmpty()) return "Choose the interface, the output and the input";
    if (routeError.isNotEmpty()) return routeError;
    if (! running.load()) return "The interface is not running";
    String s;
    switch (pingStage.load())
    {
        case 1:  s = "PING: measuring..."; break;
        case 3:  s = "PING: the click did not come back (check cables and levels)"; break;
        default:
            s = measured.load() >= 0 ? "Round trip: " + String (measured.load()) + " samples ("
                                         + String (1000.0 * measured.load() / hostRate, 2) + " ms)"
                                     : String ("Press PING to measure the round trip");
    }
    if (underruns.load() > 0) s << "\nDropouts: " << underruns.load() << " (if it sounds shifted, PING again)";
    return s;
}

//==============================================================================
void HardwareInsert::getStateInformation (MemoryBlock& dest)
{
    XmlElement x ("HWINSERT");
    x.setAttribute ("type", current.type);
    x.setAttribute ("device", current.device);
    x.setAttribute ("out", current.outCh);
    x.setAttribute ("in", current.inCh);
    x.setAttribute ("monoOut", current.monoOut);
    x.setAttribute ("monoIn", current.monoIn);
    x.setAttribute ("send", current.sendDb);
    x.setAttribute ("return", current.returnDb);
    x.setAttribute ("latency", measured.load());
    copyXmlToBinary (x, dest);
}

void HardwareInsert::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName ("HWINSERT")) return;
    Route r;
    r.type = x->getStringAttribute ("type");
    r.device = x->getStringAttribute ("device");
    r.outCh = x->getIntAttribute ("out");
    r.inCh = x->getIntAttribute ("in");
    r.monoOut = x->getBoolAttribute ("monoOut");
    r.monoIn = x->getBoolAttribute ("monoIn");
    r.sendDb = (float) x->getDoubleAttribute ("send");
    r.returnDb = (float) x->getDoubleAttribute ("return");
    measured.store (x->getIntAttribute ("latency", -1));
    if (measured.load() >= 0) setLatencySamples (measured.load());
    if (MessageManager::existsAndIsCurrentThread()) applyRoute (r);
    else current = r;
}

//==============================================================================
namespace
{
    // HW INSERT window, in the SLOTH style: the interface on top, SEND and RETURN as two modules
    // (routing, level knob, meter), and PING with a big round-trip readout
    class InsertEditor : public AudioProcessorEditor, private Timer
    {
    public:
        explicit InsertEditor (HardwareInsert& h) : AudioProcessorEditor (h), hw (h)
        {
            setLookAndFeel (&lnf);
            for (auto* b : { &typeBox, &deviceBox, &outBox, &inBox }) { addAndMakeVisible (b); b->onChange = [this, b] { changed (b); }; }
            sendKnob.getProperties().set ("accent", sendCol.toString());
            retKnob.getProperties().set ("accent", retCol.toString());
            for (auto* k : { &sendKnob, &retKnob })
            {
                k->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
                k->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
                k->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
                k->setRange (-24.0, 24.0, 0.1);
                k->setDoubleClickReturnValue (true, 0.0);
                k->setMouseDragSensitivity (180);
                k->onValueChange = [this] { hw.setGains ((float) sendKnob.getValue(), (float) retKnob.getValue()); repaint(); };
                addAndMakeVisible (k);
            }
            sendKnob.setTooltip ("Level sent to the hardware (double-click: 0 dB)");
            retKnob.setTooltip ("Level of what comes back (double-click: 0 dB)");
            pingBtn.setTooltip ("Sends a click out and times how long it takes to come back in");
            pingBtn.onClick = [this] { hw.startPing(); };
            addAndMakeVisible (pingBtn);
            const auto r = hw.route();
            sendKnob.setValue (r.sendDb, dontSendNotification);
            retKnob.setValue (r.returnDb, dontSendNotification);
            fillTypes();
            setSize (560, 500);
            startTimerHz (20);
        }
        ~InsertEditor() override { setLookAndFeel (nullptr); }

        void paint (Graphics& g) override
        {
            g.fillAll (ui::bg);
            g.setColour (ui::bar); g.fillRect (top);
            g.setColour (ui::hair); g.drawHorizontalLine (top.getBottom() - 1, 0.0f, (float) getWidth());
            paintBrand (g, top.reduced (16, 10).removeFromLeft (170).toFloat(), "HW INSERT", 30.0f);
            // running light
            const bool run = hw.isRunning() && ! hw.hasRouteError();
            auto chip = top.reduced (16, 18).removeFromRight (150).toFloat();
            g.setColour (run ? Colour (0xff3ccf5a) : (hw.route().device.isEmpty() ? ui::textFaint : ui::led));
            g.fillEllipse (chip.removeFromLeft (10.0f).withSizeKeepingCentre (9.0f, 9.0f));
            g.setColour (ui::textDim);
            g.setFont (ui::Fonts::get().interBold (11.0f));
            g.drawText (run ? "RUNNING  " + String (hw.hostSampleRate() / 1000.0, 1) + " kHz" : (hw.route().device.isEmpty() ? "NO INTERFACE" : "STOPPED"),
                        chip.withTrimmedLeft (8.0f), Justification::centredLeft, false);

            paintCard (g, cIf, "INTERFACE", true, false);
            label (g, "DRIVER", typeBox);
            label (g, "DEVICE", deviceBox);
            paintCard (g, cSend, {}, true, false);
            paintCard (g, cRet, {}, true, false);
            moduleHead (g, cSend, "SEND", "to the hardware", sendCol);
            moduleHead (g, cRet, "RETURN", "from the hardware", retCol);
            label (g, "OUTPUT", outBox);
            label (g, "INPUT", inBox);
            knobValue (g, sendKnob);
            knobValue (g, retKnob);
            meter (g, sendMeterR, sendLv);
            meter (g, retMeterR, retLv);

            paintCard (g, cPing, {}, true, false);
            auto rd = readout.toFloat();
            g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (rd, 6.0f);
            g.setColour (ui::hair); g.drawRoundedRectangle (rd.reduced (0.5f), 6.0f, 1.0f);
            const int rt = hw.roundTrip();
            const int st = hw.pingState();
            String big = rt >= 0 ? String (1000.0 * rt / jmax (1.0, hw.hostSampleRate()), 2) + " ms" : String ("--.-- ms");
            if (st == 1) big = "...";
            g.setColour (st == 3 ? ui::led : (rt >= 0 ? ui::text : ui::textFaint));
            g.setFont (ui::Fonts::get().anton (34.0f));
            g.drawText (big, rd.reduced (16.0f, 0.0f).withTrimmedBottom (rd.getHeight() * 0.38f), Justification::bottomLeft, false);
            g.setColour (ui::textDim);
            g.setFont (ui::Fonts::get().interMed (11.5f));
            String sub = rt >= 0 ? "ROUND TRIP  " + String (rt) + " samples" : String ("ROUND TRIP");
            g.drawText (sub, rd.reduced (16.0f, 0.0f).withTrimmedTop (rd.getHeight() * 0.64f).withHeight (16.0f), Justification::centredLeft, false);
            g.setColour (hw.hasRouteError() || st == 3 ? ui::led : ui::textFaint);
            g.setFont (ui::Fonts::get().interMed (11.0f));
            g.drawFittedText (hw.status(), statusR, Justification::centredLeft, 2);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            top = r.removeFromTop (54);
            r = r.reduced (12, 10);
            cIf = r.removeFromTop (100);
            {
                auto c = cIf.reduced (14, 10).withTrimmedTop (30);
                auto a = c.removeFromLeft (c.getWidth() / 3);
                typeBox.setBounds (a.withTrimmedTop (18).withHeight (28).withTrimmedRight (8));
                deviceBox.setBounds (c.withTrimmedTop (18).withHeight (28));
            }
            r.removeFromTop (10);
            cPing = r.removeFromBottom (96);
            r.removeFromBottom (10);
            cSend = r.removeFromLeft ((r.getWidth() - 10) / 2);
            r.removeFromLeft (10);
            cRet = r;
            auto module = [] (Rectangle<int> card, ComboBox& route, Slider& knob, Rectangle<int>& meterR)
            {
                auto c = card.reduced (14, 10).withTrimmedTop (34);
                route.setBounds (c.removeFromTop (46).withTrimmedTop (18).withHeight (28));
                c.removeFromTop (14);
                meterR = c.removeFromRight (10).withTrimmedBottom (20);
                knob.setBounds (c.withTrimmedBottom (20).withSizeKeepingCentre (84, 84));
            };
            module (cSend, outBox, sendKnob, sendMeterR);
            module (cRet, inBox, retKnob, retMeterR);
            auto p = cPing.reduced (14, 12);
            pingBtn.setBounds (p.removeFromLeft (110));
            p.removeFromLeft (12);
            readout = p.removeFromLeft (230);
            p.removeFromLeft (12);
            statusR = p;
        }

    private:
        void label (Graphics& g, const String& t, Component& c)
        {
            g.setColour (ui::textDim);
            drawTracked (g, t, c.getBounds().translated (0, -17).withHeight (14).toFloat(), ui::Fonts::get().interBold (10.0f), 0.16f, Justification::centredLeft);
        }
        void moduleHead (Graphics& g, Rectangle<int> card, const String& name, const String& hint, Colour col)
        {
            auto h = card.reduced (14, 10).removeFromTop (26).toFloat();
            g.setColour (col); g.fillRoundedRectangle (h.removeFromLeft (6.0f).withSizeKeepingCentre (6.0f, 20.0f), 2.0f);
            g.setColour (ui::text);
            drawTracked (g, name, h.withTrimmedLeft (10.0f), ui::Fonts::get().interBold (13.0f), 0.18f, Justification::centredLeft);
            g.setColour (ui::textFaint);
            g.setFont (ui::Fonts::get().interMed (11.0f));
            g.drawText (hint, h, Justification::centredRight, false);
        }
        void knobValue (Graphics& g, Slider& k)
        {
            g.setColour (ui::text);
            g.setFont (ui::Fonts::get().interMed (12.0f));
            const double v = k.getValue();
            g.drawText ((v > 0 ? "+" : "") + String (v, 1) + " dB", k.getBounds().withY (k.getBottom() + 2).withHeight (16).expanded (20, 0), Justification::centred, false);
        }
        static void meter (Graphics& g, Rectangle<int> r, float lv)
        {
            auto rf = r.toFloat();
            g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (rf, 2.0f);
            const float pos = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (lv, -100.0f) + 60.0f) / 66.0f);
            ColourGradient grad (Colour (0xff3ccf5a), 0.0f, rf.getBottom(), Colour (0xffff2b1c), 0.0f, rf.getY(), false);
            grad.addColour (42.0 / 66.0, Colour (0xff3ccf5a));
            grad.addColour (51.0 / 66.0, Colour (0xffe8d43c));
            grad.addColour (57.0 / 66.0, Colour (0xffff9a2e));
            g.setGradientFill (grad);
            g.fillRoundedRectangle (rf.withTop (rf.getBottom() - rf.getHeight() * pos), 2.0f);
        }
        void timerCallback() override
        {
            sendLv = hw.sendMeter.load(); retLv = hw.returnMeter.load();
            repaint();
        }

        void fillTypes()
        {
            typeBox.clear (dontSendNotification);
            auto& types = hw.devices().getAvailableDeviceTypes();
            for (int i = 0; i < types.size(); ++i) typeBox.addItem (types[i]->getTypeName(), i + 1);
            const auto cur = hw.route().type;
            int sel = 0;
            for (int i = 0; i < types.size(); ++i) if (types[i]->getTypeName() == cur) sel = i;
            typeBox.setSelectedItemIndex (sel, dontSendNotification);
            fillDevices();
        }
        AudioIODeviceType* type() const
        {
            auto& types = hw.devices().getAvailableDeviceTypes();
            const int i = typeBox.getSelectedItemIndex();
            return isPositiveAndBelow (i, types.size()) ? types[i] : nullptr;
        }
        void fillDevices()
        {
            deviceBox.clear (dontSendNotification);
            deviceBox.addItem ("(none)", 1);
            if (auto* t = type())
            {
                t->scanForDevices();
                names = t->getDeviceNames (false);
                for (int i = 0; i < names.size(); ++i) deviceBox.addItem (names[i], i + 2);
                const int k = names.indexOf (hw.route().device);
                deviceBox.setSelectedId (k >= 0 ? k + 2 : 1, dontSendNotification);
            }
            fillChannels();
        }
        void fillChannels()
        {
            outBox.clear (dontSendNotification);
            inBox.clear (dontSendNotification);
            const int k = deviceBox.getSelectedId() - 2;
            auto* t = type();
            if (t == nullptr || ! isPositiveAndBelow (k, names.size())) return;
            std::unique_ptr<AudioIODevice> d (t->createDevice (names[k], names[k]));
            if (d == nullptr) return;
            auto fill = [] (ComboBox& b, const StringArray& ch)
            {
                // ids: 1000 + first channel = stereo pair, 2000 + channel = mono
                for (int i = 0; i + 1 < ch.size(); i += 2) b.addItem (String (i + 1) + "-" + String (i + 2) + "   " + ch[i] + " / " + ch[i + 1], 1000 + i);
                for (int i = 0; i < ch.size(); ++i) b.addItem (String (i + 1) + " mono   " + ch[i], 2000 + i);
            };
            fill (outBox, d->getOutputChannelNames());
            fill (inBox, d->getInputChannelNames());
            const auto r = hw.route();
            outBox.setSelectedId ((r.monoOut ? 2000 : 1000) + r.outCh, dontSendNotification);
            inBox.setSelectedId ((r.monoIn ? 2000 : 1000) + r.inCh, dontSendNotification);
        }
        void changed (ComboBox* which)
        {
            if (which == &typeBox) { fillDevices(); }
            else if (which == &deviceBox)
            {
                fillChannels();
                if (outBox.getNumItems() > 0 && outBox.getSelectedId() == 0) outBox.setSelectedItemIndex (0, dontSendNotification);
                if (inBox.getNumItems() > 0 && inBox.getSelectedId() == 0) inBox.setSelectedItemIndex (0, dontSendNotification);
            }
            HardwareInsert::Route r;
            if (auto* t = type()) r.type = t->getTypeName();
            const int k = deviceBox.getSelectedId() - 2;
            r.device = isPositiveAndBelow (k, names.size()) ? names[k] : String();
            const int o = outBox.getSelectedId(), i = inBox.getSelectedId();
            r.monoOut = o >= 2000; r.outCh = jmax (0, o - (r.monoOut ? 2000 : 1000));
            r.monoIn = i >= 2000;  r.inCh = jmax (0, i - (r.monoIn ? 2000 : 1000));
            r.sendDb = (float) sendKnob.getValue();
            r.returnDb = (float) retKnob.getValue();
            hw.applyRoute (r);
            repaint();
        }

        HardwareInsert& hw;
        DecadeLookAndFeel lnf;
        const Colour sendCol { 0xff5aa9e6 }, retCol { 0xffe6a23c };
        ComboBox typeBox, deviceBox, outBox, inBox;
        Slider sendKnob, retKnob;
        TextButton pingBtn { "PING" };
        StringArray names;
        Rectangle<int> top, cIf, cSend, cRet, cPing, readout, statusR, sendMeterR, retMeterR;
        float sendLv = 0.0f, retLv = 0.0f;
    };
}

AudioProcessorEditor* HardwareInsert::createEditor() { return new InsertEditor (*this); }
