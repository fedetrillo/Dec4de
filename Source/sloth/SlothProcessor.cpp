#include "SlothProcessor.h"
#include "SlothEditor.h"

using namespace juce;

namespace
{
    constexpr float kOffDb = -60.0f;   // a level knob at its minimum is off
    float dbGain (float db) { return db <= kOffDb + 0.01f ? 0.0f : Decibels::decibelsToGain (db); }

    // a hosted plugin's own editor (or JUCE's generic one), in a floating window of its own
    class PluginWindow : public DocumentWindow
    {
    public:
        PluginWindow (AudioPluginInstance& p, const String& title, std::function<void()> closed)
            : DocumentWindow (title, Colour (0xff141517), DocumentWindow::closeButton), onClosed (std::move (closed))
        {
            AudioProcessorEditor* ed = p.hasEditor() ? p.createEditorIfNeeded() : nullptr;
            if (ed == nullptr) ed = new GenericAudioProcessorEditor (p);
            setUsingNativeTitleBar (true);
            setContentOwned (ed, true);
            setResizable (ed->isResizable(), false);
            setAlwaysOnTop (true);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            toFront (true);
        }
        ~PluginWindow() override { clearContentComponent(); }
        void closeButtonPressed() override { if (onClosed) onClosed(); }
    private:
        std::function<void()> onClosed;
    };

    class ScanWindow : public DocumentWindow
    {
    public:
        ScanWindow (Component* content, std::function<void()> closed)
            : DocumentWindow (String (CharPointer_UTF8 ("SL\xc3\x98TH - plugins instalados")), Colour (0xff141517), DocumentWindow::closeButton), onClosed (std::move (closed))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (content, false);
            setResizable (true, false);
            setResizeLimits (480, 300, 2000, 1600);
            setAlwaysOnTop (true);
            centreWithSize (760, 520);
            setVisible (true);
            toFront (true);
        }
        void closeButtonPressed() override { if (onClosed) onClosed(); }
    private:
        std::function<void()> onClosed;
    };
}

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout SlothProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return v <= kOffDb + 0.01f ? String ("OFF") : String (v, 1) + " dB"; });
    for (int i = 0; i < kSlots; ++i)
    {
        const String n = " " + String (i + 1);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id ("on", i), 1 }, "On" + n, true));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id ("level", i), 1 }, "Level" + n,
                                                      NormalisableRange<float> (kOffDb, 12.0f, 0.1f, 2.0f), 0.0f, dbAttr));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id ("pan", i), 1 }, "Pan" + n,
                                                      NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                      {
                                                          if (std::abs (v) < 0.005f) return String ("C");
                                                          return (v < 0 ? "L" : "R") + String (roundToInt (std::abs (v) * 100.0f));
                                                      })));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id ("phase", i), 1 }, "Phase invert" + n, false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id ("solo", i), 1 }, "Solo" + n, false));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, "Dry",
                                                  NormalisableRange<float> (kOffDb, 12.0f, 0.1f, 2.0f), kOffDb, dbAttr));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

SlothProcessor::SlothProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formats.addDefaultFormats();

    PropertiesFile::Options o;
    o.applicationName = "SL0TH";
    o.filenameSuffix = ".settings";
    o.folderName = "Zurra";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<PropertiesFile> (o);

    if (auto xml = XmlDocument::parse (dataDir().getChildFile ("plugins.xml")))
        knownPlugins.recreateFromXml (*xml);
    knownPlugins.addChangeListener (this);
    startTimerHz (5);
}

SlothProcessor::~SlothProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    knownPlugins.removeChangeListener (this);
    scanWindow.reset();
    scanContent.reset();
    for (auto& w : windows) w.reset();
    for (auto& s : slots)
    {
        ++s.generation;
        if (s.plugin != nullptr) s.plugin->releaseResources();
        s.plugin.reset();
    }
}

File SlothProcessor::dataDir() const
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    d = d.getChildFile ("Application Support");
   #endif
    d = d.getChildFile ("Zurra").getChildFile ("SL0TH");
    d.createDirectory();
    return d;
}

void SlothProcessor::saveKnownList()
{
    if (auto xml = knownPlugins.createXml())
        xml->writeTo (dataDir().getChildFile ("plugins.xml"));
}

void SlothProcessor::changeListenerCallback (ChangeBroadcaster*) { saveKnownList(); }

Array<PluginDescription> SlothProcessor::slotChoices() const
{
    Array<PluginDescription> out;
    for (auto& d : knownPlugins.getTypes())
        if (! d.isInstrument && d.name != JucePlugin_Name)
            out.add (d);
    return out;
}

//==============================================================================
bool SlothProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out == AudioChannelSet::stereo()) return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
    if (out == AudioChannelSet::mono()) return in == AudioChannelSet::mono();
    return false;
}

void SlothProcessor::prepareInstance (AudioPluginInstance& p) const
{
    // the plugin's main buses in stereo where it allows it (a mono-only plugin keeps its own layout)
    auto layout = p.getBusesLayout();
    if (layout.inputBuses.size() > 0) layout.inputBuses.getReference (0) = AudioChannelSet::stereo();
    if (layout.outputBuses.size() > 0) layout.outputBuses.getReference (0) = AudioChannelSet::stereo();
    if (! p.setBusesLayout (layout) && layout.inputBuses.size() > 0)
    {
        auto monoIn = layout;
        monoIn.inputBuses.getReference (0) = AudioChannelSet::mono();
        p.setBusesLayout (monoIn);
    }
    p.setNonRealtime (isNonRealtime());
    p.setRateAndBufferSizeDetails (sr, blockSize);
    p.prepareToPlay (sr, blockSize);
}

void SlothProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    blockSize = jmax (1, samplesPerBlock);
    dryBuf.setSize (2, blockSize);
    mixBuf.setSize (2, blockSize);
    dryDelay.prepare();
    dryGain.reset (sr, 0.02);
    outGain.reset (sr, 0.02);
    dryGain.setCurrentAndTargetValue (dbGain (apvts.getRawParameterValue ("dry")->load()));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));

    const ScopedLock il (instanceLock);
    for (auto& s : slots)
    {
        const SpinLock::ScopedLockType al (s.audioLock);
        s.delay.prepare();
        s.gainL.reset (sr, 0.02);
        s.gainR.reset (sr, 0.02);
        s.gainL.setCurrentAndTargetValue (0.0f);
        s.gainR.setCurrentAndTargetValue (0.0f);
        s.wasActive = false;
        int ch = 16;
        if (s.plugin != nullptr)
        {
            s.plugin->releaseResources();
            prepareInstance (*s.plugin);
            ch = jmax (ch, s.plugin->getTotalNumInputChannels(), s.plugin->getTotalNumOutputChannels());
        }
        s.work.setSize (ch, blockSize);
    }
    prepared = true;
    if (MessageManager::existsAndIsCurrentThread()) updateLatency();
}

void SlothProcessor::releaseResources()
{
    const ScopedLock il (instanceLock);
    for (auto& s : slots)
        if (s.plugin != nullptr)
            s.plugin->releaseResources();
}

void SlothProcessor::Delay::process (AudioBuffer<float>& io, int n, int d) noexcept
{
    const int cap = buf.getNumSamples();
    if (cap == 0) return;
    d = jlimit (0, cap - 1, d);
    for (int c = 0; c < 2; ++c)
    {
        auto* x = io.getWritePointer (c);
        auto* b = buf.getWritePointer (c);
        int wi = w, ri = w - d;
        if (ri < 0) ri += cap;
        for (int i = 0; i < n; ++i)
        {
            b[wi] = x[i];
            x[i] = b[ri];
            if (++wi == cap) wi = 0;
            if (++ri == cap) ri = 0;
        }
    }
    w = (w + n) % cap;
}

void SlothProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = jmin (getTotalNumInputChannels(), buffer.getNumChannels());
    const int outCh = buffer.getNumChannels();
    if (n == 0) return;
    if (dryBuf.getNumSamples() < n) { dryBuf.setSize (2, n, false, false, true); mixBuf.setSize (2, n, false, false, true); }

    for (int c = 0; c < 2; ++c)
    {
        if (inCh > 0) dryBuf.copyFrom (c, 0, buffer, jmin (c, inCh - 1), 0, n);
        else          dryBuf.clear (c, 0, n);
    }
    inMeter.store (jmax (inMeter.load() * 0.8f, dryBuf.getMagnitude (0, n)));
    mixBuf.clear (0, 0, n);
    mixBuf.clear (1, 0, n);

    bool anySolo = false;
    for (int i = 0; i < kSlots; ++i)
        anySolo = anySolo || apvts.getRawParameterValue (id ("solo", i))->load() > 0.5f;

    for (int i = 0; i < kSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        const bool on = apvts.getRawParameterValue (id ("on", i))->load() > 0.5f
                        && (! anySolo || apvts.getRawParameterValue (id ("solo", i))->load() > 0.5f);

        const SpinLock::ScopedLockType al (s.audioLock);
        auto* p = s.plugin.get();
        const bool active = on && p != nullptr && ! p->isSuspended();

        if (s.work.getNumSamples() < n) s.work.setSize (s.work.getNumChannels(), n, false, false, true);
        AudioBuffer<float> st (s.work.getArrayOfWritePointers(), 2, n);

        if (! active && ! s.wasActive)
        {
            // nothing to hear: keep the compensation line running on silence so it is clean when it comes back
            st.clear();
            s.delay.process (st, n, s.compDelay.load());
            s.meter.store (0.0f);
            continue;
        }

        const float lv = dbGain (apvts.getRawParameterValue (id ("level", i))->load());
        const float pan = apvts.getRawParameterValue (id ("pan", i))->load();
        const float sign = apvts.getRawParameterValue (id ("phase", i))->load() > 0.5f ? -1.0f : 1.0f;
        if (! s.wasActive) { s.gainL.setCurrentAndTargetValue (0.0f); s.gainR.setCurrentAndTargetValue (0.0f); }
        s.gainL.setTargetValue (active ? lv * jmin (1.0f, 1.0f - pan) * sign : 0.0f);
        s.gainR.setTargetValue (active ? lv * jmin (1.0f, 1.0f + pan) * sign : 0.0f);

        if (p != nullptr && s.work.getNumChannels() >= jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()))
        {
            const int pin = p->getTotalNumInputChannels(), pout = p->getTotalNumOutputChannels();
            AudioBuffer<float> view (s.work.getArrayOfWritePointers(), jmax (2, pin, pout), n);
            view.clear();
            if (pin >= 2)       { view.copyFrom (0, 0, dryBuf, 0, 0, n); view.copyFrom (1, 0, dryBuf, 1, 0, n); }
            else if (pin == 1)  { view.addFrom (0, 0, dryBuf, 0, 0, n, 0.5f); view.addFrom (0, 0, dryBuf, 1, 0, n, 0.5f); }
            p->setPlayHead (getPlayHead());
            emptyMidi.clear();
            p->processBlock (view, emptyMidi);
            if (pout == 1)      view.copyFrom (1, 0, view, 0, 0, n);
            else if (pout == 0) view.clear();
        }
        else
            st.clear();

        s.delay.process (st, n, s.compDelay.load());

        auto* l = st.getWritePointer (0);
        auto* r = st.getWritePointer (1);
        auto* ml = mixBuf.getWritePointer (0);
        auto* mr = mixBuf.getWritePointer (1);
        float peak = 0.0f;
        for (int k = 0; k < n; ++k)
        {
            const float a = l[k] * s.gainL.getNextValue(), b = r[k] * s.gainR.getNextValue();
            ml[k] += a; mr[k] += b;
            peak = jmax (peak, std::abs (a), std::abs (b));
        }
        s.meter.store (jmax (s.meter.load() * 0.8f, peak));
        // once faded out, the slot rests (its plugin is not called while it is off)
        s.wasActive = active || s.gainL.isSmoothing() || s.gainR.isSmoothing();
    }

    // DRY: the untouched input, delayed like the slowest slot
    dryDelay.process (dryBuf, n, dryComp.load());
    dryGain.setTargetValue (anySolo ? 0.0f : dbGain (apvts.getRawParameterValue ("dry")->load()));
    outGain.setTargetValue (Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
    {
        auto* dl = dryBuf.getReadPointer (0);
        auto* dr = dryBuf.getReadPointer (1);
        auto* ml = mixBuf.getWritePointer (0);
        auto* mr = mixBuf.getWritePointer (1);
        for (int k = 0; k < n; ++k)
        {
            const float g = dryGain.getNextValue(), o = outGain.getNextValue();
            ml[k] = (ml[k] + dl[k] * g) * o;
            mr[k] = (mr[k] + dr[k] * g) * o;
        }
    }

    if (outCh >= 2)
    {
        buffer.copyFrom (0, 0, mixBuf, 0, 0, n);
        buffer.copyFrom (1, 0, mixBuf, 1, 0, n);
        for (int c = 2; c < outCh; ++c) buffer.clear (c, 0, n);
    }
    else if (outCh == 1)
    {
        buffer.clear (0, 0, n);
        buffer.addFrom (0, 0, mixBuf, 0, 0, n, 0.5f);
        buffer.addFrom (0, 0, mixBuf, 1, 0, n, 0.5f);
    }
    outMeter.store (jmax (outMeter.load() * 0.8f, mixBuf.getMagnitude (0, n)));
}

double SlothProcessor::getTailLengthSeconds() const
{
    double t = 0.0;
    for (auto& s : slots)
        if (auto* p = s.plugin.get())
            t = jmax (t, p->getTailLengthSeconds());
    return jmin (t, 30.0);
}

//==============================================================================
void SlothProcessor::updateLatency()
{
    int mx = 0;
    for (auto& s : slots)
    {
        s.latency = s.plugin != nullptr ? jmax (0, s.plugin->getLatencySamples()) : 0;
        mx = jmax (mx, s.latency);
    }
    mx = jmin (mx, kMaxDelay - 1);
    for (auto& s : slots)
        s.compDelay.store (jmax (0, mx - s.latency));
    dryComp.store (mx);
    if (mx != maxLatency)
    {
        maxLatency = mx;
        setLatencySamples (mx);
    }
}

void SlothProcessor::timerCallback()
{
    // plugins can change their latency at any time (look-ahead, oversampling, linear-phase modes...)
    updateLatency();
}

void SlothProcessor::install (int slot, std::unique_ptr<AudioPluginInstance> inst)
{
    auto& s = slots[(size_t) slot];
    if (inst != nullptr)
    {
        prepareInstance (*inst);
        if (s.savedState.getSize() > 0)
            inst->setStateInformation (s.savedState.getData(), (int) s.savedState.getSize());
    }
    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock il (instanceLock);
        const SpinLock::ScopedLockType al (s.audioLock);
        if (inst != nullptr)
        {
            const int ch = jmax (16, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels());
            if (s.work.getNumChannels() < ch || s.work.getNumSamples() < blockSize)
                s.work.setSize (ch, jmax (blockSize, s.work.getNumSamples()));
        }
        old = std::move (s.plugin);
        s.plugin = std::move (inst);
        s.wasActive = false;
        s.loading = false;
    }
    if (old != nullptr)
    {
        old->releaseResources();
        old.reset();
    }
    updateLatency();
}

void SlothProcessor::instantiate (int slot, const PluginDescription& desc, MemoryBlock state)
{
    auto& s = slots[(size_t) slot];
    const int gen = ++s.generation;
    closeWindow (slot);
    install (slot, nullptr);
    s.desc = desc;
    s.hasDesc = true;
    s.loading = true;
    s.error = {};
    s.savedState = std::move (state);

    WeakReference<SlothProcessor> weak (this);
    auto done = [weak, slot, gen, desc] (std::unique_ptr<AudioPluginInstance> inst, const String& err)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        auto& sl = self->slots[(size_t) slot];
        if (gen != sl.generation) return;
        if (inst == nullptr)
        {
            // the session may come from another Mac or an older install: look for the same plugin elsewhere
            for (auto& d : self->knownPlugins.getTypes())
                if (d.name == desc.name && d.pluginFormatName == desc.pluginFormatName
                    && d.fileOrIdentifier != desc.fileOrIdentifier && d.manufacturerName == desc.manufacturerName)
                {
                    String e2;
                    if (auto again = self->formats.createPluginInstance (d, self->sr, self->blockSize, e2))
                    {
                        sl.desc = d;
                        self->install (slot, std::move (again));
                        return;
                    }
                }
            sl.loading = false;
            sl.error = err.isNotEmpty() ? err : String ("No se pudo cargar");
            return;
        }
        self->install (slot, std::move (inst));
    };
    formats.createPluginInstanceAsync (desc, sr, blockSize, std::move (done));
}

void SlothProcessor::loadSlot (int slot, const PluginDescription& d)
{
    instantiate (slot, d, {});
}

void SlothProcessor::clearSlot (int slot)
{
    auto& s = slots[(size_t) slot];
    ++s.generation;
    closeWindow (slot);
    install (slot, nullptr);
    s.hasDesc = false;
    s.loading = false;
    s.error = {};
    s.savedState.reset();
}

SlothProcessor::SlotInfo SlothProcessor::slotInfo (int slot) const
{
    auto& s = slots[(size_t) slot];
    SlotInfo i;
    if (s.hasDesc)
    {
        i.name = s.desc.name;
        i.maker = s.desc.manufacturerName;
        i.format = s.desc.pluginFormatName;
        i.uid = s.desc.createIdentifierString();
    }
    i.loaded = s.plugin != nullptr;
    i.loading = s.loading;
    i.failed = s.error.isNotEmpty();
    i.status = s.error;
    i.latency = s.latency;
    return i;
}

void SlothProcessor::closeWindow (int slot)
{
    windows[(size_t) slot].reset();
}

void SlothProcessor::openSlotEditor (int slot)
{
    auto& w = windows[(size_t) slot];
    if (w != nullptr) { w->toFront (true); return; }
    auto& s = slots[(size_t) slot];
    if (s.plugin == nullptr) return;
    WeakReference<SlothProcessor> weak (this);
    w = std::make_unique<PluginWindow> (*s.plugin, String (CharPointer_UTF8 ("SL\xc3\x98TH ")) + String (slot + 1) + " - " + s.desc.name, [weak, slot]
    {
        MessageManager::callAsync ([weak, slot] { if (auto* self = weak.get()) self->closeWindow (slot); });
    });
}

void SlothProcessor::openScanner()
{
    if (scanWindow != nullptr) { scanWindow->toFront (true); return; }
    auto* list = new PluginListComponent (formats, knownPlugins, dataDir().getChildFile ("scan-crash.txt"), settings.get(), true);
    list->setOptionsButtonText ("Opciones / escanear...");
    list->setSize (760, 520);
    WeakReference<SlothProcessor> weak (this);
    scanContent.reset (list);
    scanWindow = std::make_unique<ScanWindow> (list, [weak]
    {
        MessageManager::callAsync ([weak]
        {
            if (auto* self = weak.get())
            {
                self->scanWindow.reset();
                self->scanContent.reset();
                self->saveKnownList();
            }
        });
    });
}

//==============================================================================
void SlothProcessor::getStateInformation (MemoryBlock& dest)
{
    XmlElement root ("SLOTH");
    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());
    {
        const ScopedLock il (instanceLock);
        for (int i = 0; i < kSlots; ++i)
        {
            auto& s = slots[(size_t) i];
            if (! s.hasDesc) continue;
            auto* e = root.createNewChildElement ("SLOT");
            e->setAttribute ("index", i);
            if (auto d = s.desc.createXml()) e->addChildElement (d.release());
            MemoryBlock mb;
            if (s.plugin != nullptr) s.plugin->getStateInformation (mb);
            else                     mb = s.savedState;
            e->setAttribute ("state", mb.toBase64Encoding());
        }
    }
    copyXmlToBinary (root, dest);
}

void SlothProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("SLOTH")) return;
    if (auto* params = xml->getChildByName (apvts.state.getType()))
        apvts.replaceState (ValueTree::fromXml (*params));
    {
        const ScopedLock pl (pendingLock);
        pendingSlots = std::move (xml);
    }
    triggerAsyncUpdate();
    if (MessageManager::existsAndIsCurrentThread())
        handleUpdateNowIfNeeded();
}

void SlothProcessor::handleAsyncUpdate()
{
    std::unique_ptr<XmlElement> xml;
    {
        const ScopedLock pl (pendingLock);
        xml = std::move (pendingSlots);
    }
    if (xml == nullptr) return;
    for (int i = 0; i < kSlots; ++i)
    {
        const XmlElement* found = nullptr;
        for (auto* e : xml->getChildWithTagNameIterator ("SLOT"))
            if (e->getIntAttribute ("index", -1) == i) found = e;
        PluginDescription d;
        if (found == nullptr || found->getChildByName ("PLUGIN") == nullptr || ! d.loadFromXml (*found->getChildByName ("PLUGIN")))
        {
            clearSlot (i);
            continue;
        }
        MemoryBlock state;
        state.fromBase64Encoding (found->getStringAttribute ("state"));
        instantiate (i, d, std::move (state));
    }
}

AudioProcessorEditor* SlothProcessor::createEditor() { return new SlothEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SlothProcessor(); }
