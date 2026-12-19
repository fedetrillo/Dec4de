#include "SlothProcessor.h"
#include "SlothEditor.h"
#include "HardwareInsert.h"
#include <juce_dsp/juce_dsp.h>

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

    // Scans every plugin in a separate process (SL0THScanner, shipped inside the SL0TH bundle),
    // so a plugin that crashes or hangs while being scanned never takes the DAW down with it.
    // A plugin that crashes or times out is reported as failed and goes on the scan's blacklist.
    class OutOfProcessScanner : public KnownPluginList::CustomScanner
    {
    public:
        static File findHelper()
        {
            const String env = SystemStats::getEnvironmentVariable ("SLOTH_SCANNER", {});
            if (env.isNotEmpty() && File (env).existsAsFile()) return File (env);
            const File bin = File::getSpecialLocation (File::currentExecutableFile);
            for (auto f : { bin.getParentDirectory().getSiblingFile ("Helpers").getChildFile ("SL0THScanner"),
                            bin.getSiblingFile ("SL0THScanner") })
                if (f.existsAsFile()) return f;
            return {};
        }

        bool findPluginTypesFor (AudioPluginFormat& format, OwnedArray<PluginDescription>& result,
                                 const String& fileOrIdentifier) override
        {
            const File helper = findHelper();
            if (! helper.existsAsFile())
            {
                format.findAllTypesForFile (result, fileOrIdentifier);   // no helper: the old in-process scan
                return true;
            }

            TemporaryFile out ("sloth-scan.xml");
            ChildProcess child;
            if (! child.start (StringArray { helper.getFullPathName(), format.getName(), fileOrIdentifier,
                                             out.getFile().getFullPathName() }, 0))
                return false;

            const auto start = Time::getMillisecondCounter();
            while (child.isRunning())
            {
                if (shouldExit()) { child.kill(); return true; }   // scan cancelled: not the plugin's fault
                if (Time::getMillisecondCounter() - start > kTimeoutMs) { child.kill(); return false; }
                Thread::sleep (20);
            }

            auto xml = XmlDocument::parse (out.getFile());
            if (xml == nullptr || ! xml->hasTagName ("SCAN") || ! xml->getBoolAttribute ("done"))
                return false;   // it crashed before it could answer

            for (auto* e : xml->getChildIterator())
            {
                auto d = std::make_unique<PluginDescription>();
                if (d->loadFromXml (*e)) result.add (d.release());
            }
            return true;
        }

    private:
        static constexpr uint32 kTimeoutMs = 60000;   // licence dialogs and big shells can take a while
    };

    class ScanWindow : public DocumentWindow
    {
    public:
        ScanWindow (Component* content, std::function<void()> closed)
            : DocumentWindow (String (CharPointer_UTF8 ("SL\xc3\x98TH - installed plugins")), Colour (0xff141517), DocumentWindow::closeButton), onClosed (std::move (closed))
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
    for (int c = 0; c < kCols; ++c)
    {
        const String n = " " + String (c + 1);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { colId ("level", c), 1 }, "Level" + n,
                                                      NormalisableRange<float> (kOffDb, 12.0f, 0.1f, 2.5f), 0.0f, dbAttr));
        // Pro Tools style double pan: where the left and the right of the column go
        auto panText = [] (float v, int)
        {
            if (std::abs (v) < 0.005f) return String ("C");
            return (v < 0 ? "<" : "") + String (roundToInt (std::abs (v) * 100.0f)) + (v > 0 ? ">" : "");
        };
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { colId ("panl", c), 1 }, "Pan L" + n,
                                                      NormalisableRange<float> (-1.0f, 1.0f, 0.01f), -1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (panText)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { colId ("panr", c), 1 }, "Pan R" + n,
                                                      NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (panText)));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { colId ("mute", c), 1 }, "Mute" + n, false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { colId ("solo", c), 1 }, "Solo" + n, false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { colId ("phase", c), 1 }, "Phase invert" + n, false));
        for (int s = 0; s < kChain; ++s)
            l.add (std::make_unique<AudioParameterBool> (ParameterID { bypassId (c, s), 1 },
                                                         "Bypass " + String (c + 1) + "." + String (s + 1), false));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, "Dry",
                                                  NormalisableRange<float> (kOffDb, 12.0f, 0.1f, 2.5f), kOffDb, dbAttr));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")
                                                      .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "limiton", 1 }, "Limiter", false));
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::Layout advParams;
    decade::Advanced::addParameters (advParams);
    for (auto& prm : advParams) l.add (std::move (prm));
    return l;
}

SlothProcessor::SlothProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formats.addDefaultFormats();
    adv.bind (apvts);

    PropertiesFile::Options o;
    o.applicationName = "SL0TH";
    o.filenameSuffix = ".settings";
    o.folderName = "Zurra";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<PropertiesFile> (o);

    if (auto xml = XmlDocument::parse (dataDir().getChildFile ("plugins.xml")))
        knownPlugins.recreateFromXml (*xml);
    knownPlugins.setCustomScanner (makeScanner());
    knownPlugins.addChangeListener (this);
    for (auto& a : alignSign) a.store (1.0f);
    capture.setSize (kCols + 1, kCapture);
    startTimerHz (5);
}

SlothProcessor::~SlothProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    knownPlugins.removeChangeListener (this);
    scanWindow.reset();
    scanContent.reset();
    for (auto& col : windows)
        for (auto& w : col) w.reset();
    for (auto& ch : chains)
        for (auto& s : ch.slots)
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
    dryDelay.prepare (kMaxDelay);
    adv.prepare (sr);
    dryGain.reset (sr, 0.02);
    outGain.reset (sr, 0.02);
    dryGain.setCurrentAndTargetValue (dbGain (apvts.getRawParameterValue ("dry")->load()));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));

    const ScopedLock il (instanceLock);
    for (auto& ch : chains)
    {
        const SpinLock::ScopedLockType al (ch.audioLock);
        ch.delay.prepare (kMaxDelay);
        for (auto& g : ch.pan) { g.reset (sr, 0.02); g.setCurrentAndTargetValue (0.0f); }
        ch.wasActive = false;
        int nch = 16;
        for (auto& s : ch.slots)
        {
            s.bypassDelay.prepare (s.bypassDelay.capacity());
            if (s.plugin != nullptr)
            {
                s.plugin->releaseResources();
                prepareInstance (*s.plugin);
                nch = jmax (nch, s.plugin->getTotalNumInputChannels(), s.plugin->getTotalNumOutputChannels());
            }
        }
        ch.work.setSize (nch, blockSize);
    }
    if (MessageManager::existsAndIsCurrentThread()) updateLatency();
}

void SlothProcessor::setNonRealtime (bool b) noexcept
{
    AudioProcessor::setNonRealtime (b);
    for (auto& ch : chains)
        for (auto& s : ch.slots)
            if (s.plugin != nullptr) s.plugin->setNonRealtime (b);
}

void SlothProcessor::releaseResources()
{
    const ScopedLock il (instanceLock);
    for (auto& ch : chains)
        for (auto& s : ch.slots)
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

void SlothProcessor::Delay::push (const AudioBuffer<float>& in, int n) noexcept
{
    const int cap = buf.getNumSamples();
    if (cap == 0) return;
    for (int c = 0; c < 2; ++c)
    {
        auto* x = in.getReadPointer (c);
        auto* b = buf.getWritePointer (c);
        int wi = w;
        for (int i = 0; i < n; ++i)
        {
            b[wi] = x[i];
            if (++wi == cap) wi = 0;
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

    auto raw = [this] (const String& pid) { return apvts.getRawParameterValue (pid)->load(); };
    // ALIGN listens only while something is playing
    const bool capturing = alignState.load() == 1 && capture.getNumSamples() == kCapture && dryBuf.getMagnitude (0, n) > 1.0e-4f;
    if (capturing)
        for (int c = 1; c <= kCols; ++c) capture.clear (c, capPos.load(), jmin (n, kCapture - capPos.load()));
    bool anySolo = false;
    for (int c = 0; c < kCols; ++c)
        anySolo = anySolo || raw (colId ("solo", c)) > 0.5f;

    for (int c = 0; c < kCols; ++c)
    {
        auto& ch = chains[(size_t) c];
        bool active = raw (colId ("mute", c)) < 0.5f && (! anySolo || raw (colId ("solo", c)) > 0.5f);

        const SpinLock::ScopedLockType al (ch.audioLock);
        bool anyPlugin = false;   // an empty column is silent (it would only double the dry signal)
        for (auto& s : ch.slots) anyPlugin = anyPlugin || s.plugin != nullptr;
        active = active && anyPlugin;
        if (ch.work.getNumSamples() < n) ch.work.setSize (ch.work.getNumChannels(), n, false, false, true);
        AudioBuffer<float> st (ch.work.getArrayOfWritePointers(), 2, n);

        if (! active && ! ch.wasActive)
        {
            // nothing to hear: keep the compensation line running on silence so it is clean when it comes back
            st.clear();
            ch.delay.process (st, n, ch.compDelay.load());
        if (capturing)
        {
            const int m = jmin (n, kCapture - capPos.load());
            auto* d = capture.getWritePointer (c + 1, capPos.load());
            for (int k = 0; k < m; ++k) d[k] = st.getSample (0, k) + st.getSample (1, k);
        }
            ch.meter.store (0.0f);
            continue;
        }

        const float lv = dbGain (raw (colId ("level", c)));
        const float sign = (raw (colId ("phase", c)) > 0.5f ? -1.0f : 1.0f) * alignSign[(size_t) c].load();
        const float g = active ? lv * sign : 0.0f;
        // -3 dB in the centre, unity hard left / right
        const float aL = (raw (colId ("panl", c)) + 1.0f) * MathConstants<float>::pi * 0.25f;
        const float aR = (raw (colId ("panr", c)) + 1.0f) * MathConstants<float>::pi * 0.25f;
        const float targets[4] = { g * std::cos (aL), g * std::sin (aL), g * std::cos (aR), g * std::sin (aR) };
        for (int q = 0; q < 4; ++q)
        {
            if (! ch.wasActive) ch.pan[q].setCurrentAndTargetValue (0.0f);
            ch.pan[q].setTargetValue (targets[q]);
        }

        st.copyFrom (0, 0, dryBuf, 0, 0, n);
        st.copyFrom (1, 0, dryBuf, 1, 0, n);

        // the chain, top to bottom
        for (int k = 0; k < kChain; ++k)
        {
            auto& s = ch.slots[(size_t) k];
            auto* p = s.plugin.get();
            if (p == nullptr) continue;
            const int lat = s.runLatency.load();
            if (raw (bypassId (c, k)) > 0.5f || p->isSuspended())
            {
                // bypassed: the signal goes round the plugin, delayed by its latency so the column stays put
                if (lat > 0 && s.bypassDelay.capacity() > lat) s.bypassDelay.process (st, n, lat);
                continue;
            }
            if (lat > 0) s.bypassDelay.push (st, n);   // keeps the bypass line fresh for when it is switched

            const int pin = p->getTotalNumInputChannels(), pout = p->getTotalNumOutputChannels();
            const int need = jmax (2, pin, pout);
            if (ch.work.getNumChannels() < need) continue;
            AudioBuffer<float> view (ch.work.getArrayOfWritePointers(), need, n);
            for (int x = 2; x < need; ++x) view.clear (x, 0, n);
            if (pin == 1) { view.applyGain (0, 0, n, 0.5f); view.addFrom (0, 0, view, 1, 0, n, 0.5f); }
            p->setPlayHead (getPlayHead());
            emptyMidi.clear();
            p->processBlock (view, emptyMidi);
            if (pout == 1)      view.copyFrom (1, 0, view, 0, 0, n);
            else if (pout == 0) { view.clear (0, 0, n); view.clear (1, 0, n); }
        }

        ch.delay.process (st, n, ch.compDelay.load());
        if (capturing)
        {
            const int m = jmin (n, kCapture - capPos.load());
            auto* d = capture.getWritePointer (c + 1, capPos.load());
            for (int k = 0; k < m; ++k) d[k] = st.getSample (0, k) + st.getSample (1, k);
        }

        auto* l = st.getWritePointer (0);
        auto* r = st.getWritePointer (1);
        auto* ml = mixBuf.getWritePointer (0);
        auto* mr = mixBuf.getWritePointer (1);
        float peak = 0.0f;
        for (int k = 0; k < n; ++k)
        {
            const float ll = ch.pan[0].getNextValue(), lr = ch.pan[1].getNextValue();
            const float rl = ch.pan[2].getNextValue(), rr = ch.pan[3].getNextValue();
            const float a = l[k] * ll + r[k] * rl, b = l[k] * lr + r[k] * rr;
            ml[k] += a; mr[k] += b;
            peak = jmax (peak, std::abs (a), std::abs (b));
        }
        ch.meter.store (jmax (ch.meter.load() * 0.8f, peak));
        // once faded out, the column rests (its plugins are not called while it is muted)
        ch.wasActive = active || ch.pan[0].isSmoothing() || ch.pan[1].isSmoothing() || ch.pan[2].isSmoothing() || ch.pan[3].isSmoothing();
    }

    // DRY: the untouched input, delayed like the slowest column
    dryDelay.process (dryBuf, n, dryComp.load());
    if (capturing)
    {
        const int at = capPos.load(), m = jmin (n, kCapture - at);
        auto* d = capture.getWritePointer (0, at);
        for (int k = 0; k < m; ++k) d[k] = dryBuf.getSample (0, k) + dryBuf.getSample (1, k);
        capPos.store (at + m);
        if (at + m >= kCapture) alignState.store (2);
    }
    dryGain.setTargetValue (anySolo ? 0.0f : dbGain (raw ("dry")));
    outGain.setTargetValue (Decibels::decibelsToGain (raw ("output")));
    {
        auto* dl = dryBuf.getReadPointer (0);
        auto* dr = dryBuf.getReadPointer (1);
        auto* ml = mixBuf.getWritePointer (0);
        auto* mr = mixBuf.getWritePointer (1);
        adv.update();
        const bool limitOn = raw ("limiton") > 0.5f;
        for (int k = 0; k < n; ++k)
        {
            const float g = dryGain.getNextValue(), o = outGain.getNextValue();
            // ADVANCED on the final mix: output cuts, EQ, limiter (the analyser compares it with the input)
            float a = (float) adv.cut ((ml[k] + dl[k] * g) * o, 0);
            float b = (float) adv.cut ((mr[k] + dr[k] * g) * o, 1);
            adv.finish (a, b, limitOn, 0.5f * (dl[k] + dr[k]));
            ml[k] = a; mr[k] = b;
        }
        adv.endBlock();
        limitGR.store (adv.gainReduction());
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
    for (auto& ch : chains)
    {
        double sum = 0.0;
        for (auto& s : ch.slots)
            if (auto* p = s.plugin.get())
                sum += p->getTailLengthSeconds();
        t = jmax (t, sum);
    }
    return jmin (t, 30.0);
}

//==============================================================================
void SlothProcessor::updateLatency()
{
    int mx = 0;
    for (auto& ch : chains)
    {
        int sum = 0;
        for (auto& s : ch.slots)
        {
            s.latency = s.plugin != nullptr ? jmax (0, s.plugin->getLatencySamples()) : 0;
            if (s.latency > 0 && s.bypassDelay.capacity() <= s.latency)
            {
                // room for the bypass line, allocated here and handed over under the lock
                AudioBuffer<float> nb (2, s.latency + 1024);
                nb.clear();
                const SpinLock::ScopedLockType al (ch.audioLock);
                std::swap (s.bypassDelay.buf, nb);
                s.bypassDelay.w = 0;
            }
            s.runLatency.store (s.latency);
            sum += s.latency;
        }
        ch.latency = sum;
    }
    // the path of each column: what its plugins report, corrected by ALIGN
    std::array<int, kCols> eff {};
    for (int c = 0; c < kCols; ++c)
    {
        eff[(size_t) c] = chains[(size_t) c].latency + alignOffset[(size_t) c];   // may be < 0: a column that is early
        mx = jmax (mx, eff[(size_t) c]);
    }
    mx = jmin (mx, kMaxDelay - 1);
    for (int c = 0; c < kCols; ++c)
        chains[(size_t) c].compDelay.store (jmax (0, mx - eff[(size_t) c]));
    dryComp.store (mx);
    if (mx != maxLatency)
    {
        maxLatency = mx;
        setLatencySamples (mx + adv.latency());   // + the ADVANCED limiter's look-ahead
    }
}

void SlothProcessor::timerCallback()
{
    if (alignState.load() == 2) analyseAlign();
    // plugins can change their latency at any time (look-ahead, oversampling, linear-phase modes...)
    updateLatency();
}

void SlothProcessor::ensureBuffers (Chain& ch, Slot&, const AudioPluginInstance* p)
{
    const int need = p != nullptr ? jmax (16, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()) : 16;
    if (ch.work.getNumChannels() >= need && ch.work.getNumSamples() >= blockSize) return;
    AudioBuffer<float> nb (jmax (need, ch.work.getNumChannels()), jmax (blockSize, ch.work.getNumSamples()));
    nb.clear();
    const SpinLock::ScopedLockType al (ch.audioLock);
    std::swap (ch.work, nb);
}

void SlothProcessor::install (int col, int pos, std::unique_ptr<AudioPluginInstance> inst)
{
    auto& ch = chains[(size_t) col];
    auto& s = ch.slots[(size_t) pos];
    if (inst != nullptr)
    {
        prepareInstance (*inst);
        if (s.savedState.getSize() > 0)
            inst->setStateInformation (s.savedState.getData(), (int) s.savedState.getSize());
        ensureBuffers (ch, s, inst.get());
    }
    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock il (instanceLock);
        const SpinLock::ScopedLockType al (ch.audioLock);
        old = std::move (s.plugin);
        s.plugin = std::move (inst);
        s.runLatency.store (0);   // set for real by updateLatency(), once the bypass line has room
        s.loading = false;
    }
    if (old != nullptr)
    {
        old->releaseResources();
        old.reset();
    }
    updateLatency();
}

void SlothProcessor::instantiate (int col, int pos, const PluginDescription& desc, MemoryBlock state)
{
    auto& s = chains[(size_t) col].slots[(size_t) pos];
    const int gen = ++s.generation;
    closeWindow (col, pos);
    install (col, pos, nullptr);
    s.desc = desc;
    s.hasDesc = true;
    s.loading = true;
    s.error = {};
    s.savedState = std::move (state);

    if (desc.pluginFormatName == HardwareInsert::formatName)
    {
        install (col, pos, std::make_unique<HardwareInsert>());
        return;
    }

    WeakReference<SlothProcessor> weak (this);
    auto done = [weak, col, pos, gen, desc] (std::unique_ptr<AudioPluginInstance> inst, const String& err)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        auto& sl = self->chains[(size_t) col].slots[(size_t) pos];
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
                        self->install (col, pos, std::move (again));
                        return;
                    }
                }
            sl.loading = false;
            sl.error = err.isNotEmpty() ? err : String ("Could not load");
            return;
        }
        self->install (col, pos, std::move (inst));
    };
    formats.createPluginInstanceAsync (desc, sr, blockSize, std::move (done));
}

void SlothProcessor::loadSlot (int col, int pos, const PluginDescription& d)
{
    if (auto* b = apvts.getParameter (bypassId (col, pos))) b->setValueNotifyingHost (0.0f);
    instantiate (col, pos, d, {});
}

void SlothProcessor::clearSlot (int col, int pos)
{
    auto& s = chains[(size_t) col].slots[(size_t) pos];
    ++s.generation;
    closeWindow (col, pos);
    install (col, pos, nullptr);
    s.hasDesc = false;
    s.loading = false;
    s.error = {};
    s.savedState.reset();
}

void SlothProcessor::moveSlot (int col, int from, int to)
{
    if (! isPositiveAndBelow (from, kChain) || ! isPositiveAndBelow (to, kChain) || from == to) return;
    auto& ch = chains[(size_t) col];
    auto& a = ch.slots[(size_t) from];
    auto& b = ch.slots[(size_t) to];
    closeWindow (col, from);
    closeWindow (col, to);
    {
        const ScopedLock il (instanceLock);
        const SpinLock::ScopedLockType al (ch.audioLock);
        std::swap (a.plugin, b.plugin);
        std::swap (a.desc, b.desc);
        std::swap (a.hasDesc, b.hasDesc);
        std::swap (a.loading, b.loading);
        std::swap (a.error, b.error);
        std::swap (a.savedState, b.savedState);
        std::swap (a.latency, b.latency);
        std::swap (a.bypassDelay.buf, b.bypassDelay.buf);
        std::swap (a.bypassDelay.w, b.bypassDelay.w);
        const int la = a.runLatency.load();
        a.runLatency.store (b.runLatency.load());
        b.runLatency.store (la);
        ++a.generation; ++b.generation;   // a load still on its way is dropped (the slot shows it failed to arrive)
        if (a.loading) { a.loading = false; a.error = "Moved while loading: pick it again"; }
        if (b.loading) { b.loading = false; b.error = "Moved while loading: pick it again"; }
    }
    auto* pa = apvts.getParameter (bypassId (col, from));
    auto* pb = apvts.getParameter (bypassId (col, to));
    const float va = pa->getValue(), vb = pb->getValue();
    pa->setValueNotifyingHost (vb);
    pb->setValueNotifyingHost (va);
}

SlothProcessor::SlotInfo SlothProcessor::slotInfo (int col, int pos) const
{
    auto& s = chains[(size_t) col].slots[(size_t) pos];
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

void SlothProcessor::closeWindow (int col, int pos)
{
    windows[(size_t) col][(size_t) pos].reset();
}

void SlothProcessor::openSlotEditor (int col, int pos)
{
    auto& w = windows[(size_t) col][(size_t) pos];
    if (w != nullptr) { w->toFront (true); return; }
    auto& s = chains[(size_t) col].slots[(size_t) pos];
    if (s.plugin == nullptr) return;
    WeakReference<SlothProcessor> weak (this);
    w = std::make_unique<PluginWindow> (*s.plugin, String (CharPointer_UTF8 ("SL\xc3\x98TH ")) + String (col + 1) + "." + String (pos + 1) + " - " + s.desc.name,
        [weak, col, pos]
        {
            MessageManager::callAsync ([weak, col, pos] { if (auto* self = weak.get()) self->closeWindow (col, pos); });
        });
}

void SlothProcessor::openScanner()
{
    if (scanWindow != nullptr) { scanWindow->toFront (true); return; }
    auto* list = new PluginListComponent (formats, knownPlugins, dataDir().getChildFile ("scan-crash.txt"), settings.get(), true);
    list->setOptionsButtonText ("Options / scan...");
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
std::unique_ptr<XmlElement> SlothProcessor::createStateXml()
{
    auto root = std::make_unique<XmlElement> ("SLOTH");
    if (auto params = apvts.copyState().createXml())
        root->addChildElement (params.release());
    const ScopedLock il (instanceLock);
    for (int c = 0; c < kCols; ++c)
        for (int k = 0; k < kChain; ++k)
        {
            auto& s = chains[(size_t) c].slots[(size_t) k];
            if (! s.hasDesc) continue;
            auto* e = root->createNewChildElement ("SLOT");
            e->setAttribute ("col", c);
            e->setAttribute ("pos", k);
            if (auto d = s.desc.createXml()) e->addChildElement (d.release());
            MemoryBlock mb;
            if (s.plugin != nullptr) s.plugin->getStateInformation (mb);
            else                     mb = s.savedState;
            e->setAttribute ("state", mb.toBase64Encoding());
        }
    return root;
}

void SlothProcessor::restoreStateXml (std::unique_ptr<XmlElement> xml)
{
    if (xml == nullptr || ! xml->hasTagName ("SLOTH")) return;
    if (auto* params = xml->getChildByName (apvts.state.getType()))
        apvts.replaceState (ValueTree::fromXml (*params));
    for (int c = 0; c < kCols; ++c)
    {
        alignOffset[(size_t) c] = jlimit (-kMaxDelay / 2, kMaxDelay / 2, (int) apvts.state.getProperty ("align" + String (c + 1), 0));
        alignFlip[(size_t) c] = (bool) apvts.state.getProperty ("flip" + String (c + 1), false);
        alignSign[(size_t) c].store (alignFlip[(size_t) c] ? -1.0f : 1.0f);
    }
    if (MessageManager::existsAndIsCurrentThread()) updateLatency();
    {
        const ScopedLock pl (pendingLock);
        pendingSlots = std::move (xml);
    }
    triggerAsyncUpdate();
    if (MessageManager::existsAndIsCurrentThread())
        handleUpdateNowIfNeeded();
}

void SlothProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = createStateXml())
        copyXmlToBinary (*xml, dest);
}

void SlothProcessor::setStateInformation (const void* data, int size)
{
    restoreStateXml (getXmlFromBinary (data, size));
}

void SlothProcessor::handleAsyncUpdate()
{
    std::unique_ptr<XmlElement> xml;
    {
        const ScopedLock pl (pendingLock);
        xml = std::move (pendingSlots);
    }
    if (xml == nullptr) return;
    for (int c = 0; c < kCols; ++c)
        for (int k = 0; k < kChain; ++k)
        {
            const XmlElement* found = nullptr;
            for (auto* e : xml->getChildWithTagNameIterator ("SLOT"))
                if (e->getIntAttribute ("col", -1) == c && e->getIntAttribute ("pos", -1) == k) found = e;
            PluginDescription d;
            if (found == nullptr || found->getChildByName ("PLUGIN") == nullptr || ! d.loadFromXml (*found->getChildByName ("PLUGIN")))
            {
                if (chains[(size_t) c].slots[(size_t) k].hasDesc) clearSlot (c, k);
                continue;
            }
            MemoryBlock state;
            state.fromBase64Encoding (found->getStringAttribute ("state"));
            instantiate (c, k, d, std::move (state));
        }
}

//==============================================================================
void SlothProcessor::startAlign()
{
    capPos.store (0);
    alignMsg = "Listening: play something...";
    alignState.store (1);
}

void SlothProcessor::resetAlign()
{
    alignState.store (0);
    for (int c = 0; c < kCols; ++c) { alignOffset[(size_t) c] = 0; alignFlip[(size_t) c] = false; alignSign[(size_t) c].store (1.0f); }
    alignMsg = {};
    applyAlignState();
    updateLatency();
}

void SlothProcessor::applyAlignState()
{
    for (int c = 0; c < kCols; ++c)
    {
        apvts.state.setProperty ("align" + String (c + 1), alignOffset[(size_t) c], nullptr);
        apvts.state.setProperty ("flip" + String (c + 1), alignFlip[(size_t) c], nullptr);
    }
}

void SlothProcessor::analyseAlign()
{
    // cross-correlation of each column with the dry signal through an FFT; the peak gives the lag, its sign
    // the polarity. Only a clear peak is trusted.
    constexpr int order = 18, N = 1 << order;
    static_assert (N >= 2 * kCapture, "FFT too small");
    dsp::FFT fft (order);
    std::vector<float> X ((size_t) N * 2, 0.0f), Y ((size_t) N * 2, 0.0f);
    // Hann window on both: otherwise the common start / end of the two captures looks like a match at lag 0
    std::vector<float> win ((size_t) kCapture);
    for (int i = 0; i < kCapture; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) (kCapture - 1));
    for (int i = 0; i < kCapture; ++i) X[(size_t) i] = capture.getSample (0, i) * win[(size_t) i];
    fft.performRealOnlyForwardTransform (X.data());
    double ex = 0.0;
    for (int i = 0; i < kCapture; ++i) ex += (double) capture.getSample (0, i) * capture.getSample (0, i);
    const int maxLag = jmin (kMaxAlign * jmax (1, roundToInt (sr / 48000.0)), kCapture / 4);

    StringArray report;
    for (int c = 0; c < kCols; ++c)
    {
        const float* y = capture.getReadPointer (c + 1);
        double ey = 0.0;
        for (int i = 0; i < kCapture; ++i) ey += (double) y[i] * y[i];
        if (ey < 1.0e-6 || ex < 1.0e-6) { report.add (String (c + 1) + ": -"); continue; }
        std::fill (Y.begin(), Y.end(), 0.0f);
        for (int i = 0; i < kCapture; ++i) Y[(size_t) i] = y[i] * win[(size_t) i];
        fft.performRealOnlyForwardTransform (Y.data());
        for (int k = 0; k <= N / 2; ++k)
        {
            // conj(X) * Y
            const float xr = X[(size_t) 2 * k], xi = X[(size_t) 2 * k + 1], yr = Y[(size_t) 2 * k], yi = Y[(size_t) 2 * k + 1];
            const float rr = xr * yr + xi * yi, ri = xr * yi - xi * yr;
            // phase transform (GCC-PHAT): whitened, so a riff or a held note gives one sharp peak, not one per cycle
            const float mag = std::pow (rr * rr + ri * ri, 0.375f) + 1.0e-9f;   // beta-PHAT, beta = 0.75
            Y[(size_t) 2 * k]     = rr / mag;
            Y[(size_t) 2 * k + 1] = ri / mag;
        }
        fft.performRealOnlyInverseTransform (Y.data());
        int best = 0; float bestV = 0.0f;
        for (int lag = -maxLag; lag <= maxLag; ++lag)
        {
            const float v = Y[(size_t) (lag >= 0 ? lag : N + lag)];
            if (std::abs (v) > std::abs (bestV)) { bestV = v; best = lag; }
        }
        // a tonal take (a held note, a pure riff) gives several peaks of about the same height: don't guess
        float second = 0.0f;
        for (int lag = -maxLag; lag <= maxLag; ++lag)
            if (std::abs (lag - best) > 8)
                second = jmax (second, std::abs (Y[(size_t) (lag >= 0 ? lag : N + lag)]));
        if (second > 0.8f * std::abs (bestV))
        {
            report.add (String (c + 1) + ": unsure, play something with more attack");
            continue;
        }
        // polarity and confidence from the plain correlation at that lag
        double xy = 0.0;
        const float* xd = capture.getReadPointer (0);
        for (int i = jmax (0, -best); i < kCapture - jmax (0, best); ++i) xy += (double) xd[i] * y[i + best];
        const double corr = xy / std::sqrt (ex * ey);
        if (std::abs (corr) < 0.15)
        {
            report.add (String (c + 1) + ": does not resemble the input");
            continue;
        }
        alignOffset[(size_t) c] += best;
        if (corr < 0.0) alignFlip[(size_t) c] = ! alignFlip[(size_t) c];
        alignSign[(size_t) c].store (alignFlip[(size_t) c] ? -1.0f : 1.0f);
        report.add (String (c + 1) + ": " + (best == 0 ? String ("ok") : (best > 0 ? "+" : "") + String (best) + " samples")
                    + (corr < 0.0 ? " flipped" : ""));
    }
    alignMsg = report.joinIntoString ("  ");
    alignState.store (0);
    applyAlignState();
    updateLatency();
}

//==============================================================================
File SlothProcessor::presetDir() const
{
    auto d = dataDir().getChildFile ("Presets");
    d.createDirectory();
    return d;
}

Array<File> SlothProcessor::presetFiles() const
{
    auto files = presetDir().findChildFiles (File::findFiles, false, "*.sloth");
    std::sort (files.begin(), files.end(), [] (const File& a, const File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return files;
}

bool SlothProcessor::savePreset (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    apvts.state.setProperty ("preset", clean, nullptr);
    auto xml = createStateXml();
    return xml != nullptr && xml->writeTo (presetDir().getChildFile (clean + ".sloth"));
}

bool SlothProcessor::loadPreset (const File& f)
{
    auto xml = XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("SLOTH")) return false;
    const var scale = apvts.state.getProperty ("uiScale", 1.0f);   // the window size is not part of a preset
    restoreStateXml (std::move (xml));
    apvts.state.setProperty ("uiScale", scale, nullptr);
    apvts.state.setProperty ("preset", f.getFileNameWithoutExtension(), nullptr);
    return true;
}

AudioProcessorEditor* SlothProcessor::createEditor() { return new SlothEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SlothProcessor(); }

std::unique_ptr<KnownPluginList::CustomScanner> SlothProcessor::makeScanner()
{
    return std::make_unique<OutOfProcessScanner>();
}
