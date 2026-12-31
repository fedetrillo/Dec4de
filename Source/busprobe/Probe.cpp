#include "Hub.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

using namespace probe;

static constexpr int kDelay = 4096;                       // what the DELAY role adds and reports
static const char* const kWhy[] = { "esperando", "sin audio", "no coincide" };
static const int kMargins[] = { 0, 512, 1024, 2048, 4096, 8192 };

class ProbeProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    // one line of results per situation: live or export, with or without a late track, and margin
    struct Row { bool offline = false, late = false; int margin = 0; struct Lead { bool seen = false, offsetKnown = false; int gap = 0, offset = 0, why = 0; double latePct = 0; } lead[2]; };

    ProbeProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo())),
          state (*this, nullptr, "STATE", {
              std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "role", 1 }, "Papel", juce::StringArray { "Nada", "Bateria", "Voz", "Bajo", "Retardo" }, 0),
              std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "margin", 1 }, "Margen", juce::StringArray { "0", "512", "1024", "2048", "4096", "8192" }, 0) }),
          roleP (state.getRawParameterValue ("role")), marginP (state.getRawParameterValue ("margin")), fft (17)
    {
        startTimerHz (4);
    }
    ~ProbeProcessor() override { stopTimer(); if (counted != off) --Hub::get().count[(size_t) counted]; }

    int role() const noexcept { return juce::jlimit (0, (int) numRoles - 1, juce::roundToInt (roleP->load())); }
    int margin() const noexcept { return kMargins[juce::jlimit (0, 5, juce::roundToInt (marginP->load()))]; }
    int wantedLatency() const noexcept { const int r = role(); return r == delay ? kDelay : r == bass ? margin() : 0; }

    void prepareToPlay (double sr, int block) override
    {
        rate = sr; maxBlock = block;
        line.setSize (2, 16384 + juce::jmax (block, 1)); line.clear(); writePos = 0;
        env[0] = env[1] = 0.0f; lastEnd = -1; settle = 0;
        setLatencySamples (wantedLatency());
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet() && ! l.getMainInputChannelSet().isDisabled() && l.getMainInputChannels() <= 2;
    }

    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        auto& hub = Hub::get();
        const int n = b.getNumSamples(), ch = juce::jmin (2, b.getNumChannels()), r = role();
        juce::int64 pos = 0; bool rolling = false;
        if (auto* ph = getPlayHead())
            if (auto p = ph->getPosition())
                if (auto t = p->getTimeInSamples()) { pos = *t; rolling = p->getIsPlaying() || p->getIsRecording(); noTimeline = false; }
        if (n == 0) return;

        if (r == drums || r == voice) { if (rolling) hub.leads[(size_t) (r - drums)].write (pos, b, ch); return; }
        if (r != bass && r != delay) return;

        const int lat = wantedLatency();
        if (r == bass && rolling)
        {
            // the song jumped, or the setup changed: let every copy get there before counting
            const double nowMs = juce::Time::getMillisecondCounterHiRes();
            if (newRun.exchange (false) || pos != lastEnd) { settle = 0; runStart = pos; runMs = nowMs; fast = false; }
            // some hosts export without saying so: a song that runs well ahead of the clock is an export too
            const double played = (double) (pos - runStart.load()) / rate;
            if (played > 2.0 && ! fast) fast = played * 1000.0 > 1.5 * (nowMs - runMs);
            const bool offl = isNonRealtime() || fast;
            if (offl != offline.load()) { offline = offl; arrivals[0].clear(); arrivals[1].clear(); settle = 0; }
            own.write (pos, b, ch);
            lastEnd = pos + n;
            if (++settle > 40)
                for (size_t k = 0; k < 2; ++k)
                    if (hub.count[k + drums].load() > 0)
                    {
                        const auto gap = pos + n - hub.leads[k].end.load (std::memory_order_acquire);
                        if (std::abs (gap) < Track::size / 2) arrivals[k].add ((int) gap);
                    }
        }
        const float up = std::exp (-1.0f / (0.002f * (float) rate)), down = std::exp (-1.0f / (0.08f * (float) rate));
        const int len = line.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            float gain = 1.0f;
            if (r == bass && rolling)
                for (size_t k = 0; k < 2; ++k)
                {
                    float in = 0.0f;
                    if (hub.count[k + drums].load (std::memory_order_relaxed) > 0)
                        in = std::abs (hub.leads[k].at (pos + i - lat + shift[k].load (std::memory_order_relaxed)));
                    env[k] = in + (env[k] - in) * (in > env[k] ? up : down);
                    gain /= 1.0f + 6.0f * juce::jmin (1.0f, env[k]);
                }
            int rd = writePos - lat; if (rd < 0) rd += len;
            for (int c = 0; c < ch; ++c)
            {
                auto* d = line.getWritePointer (c); auto* o = b.getWritePointer (c);
                d[writePos] = o[i]; o[i] = d[rd] * gain;
            }
            if (++writePos == len) writePos = 0;
        }
    }

    // ---- away from the audio thread
    void timerCallback() override
    {
        auto& hub = Hub::get();
        const int r = role();
        if (r != counted) { if (counted != off) --hub.count[(size_t) counted]; if (r != off) ++hub.count[(size_t) r]; counted = r; }
        if (getLatencySamples() != wantedLatency()) { setLatencySamples (wantedLatency()); restart(); }
        if (r != off && ! trackColour.isTransparent()) hub.colour[(size_t) r] = trackColour.getARGB();
        const bool lateNow = hub.count[delay].load() > 0;
        if (lateNow != wasLate) { wasLate = lateNow; restart(); }
        if (r == bass && ++ticks % 2 == 0) measure();
    }
    void restart() { arrivals[0].clear(); arrivals[1].clear(); shift[0] = shift[1] = 0; newRun = true; }
    void clearRows() { rows.clear(); restart(); }

    // finds how many samples apart the same clip lies in a lead and in this track
    void measure()
    {
        auto& hub = Hub::get();
        const auto ownEnd = own.end.load (std::memory_order_acquire);
        const auto start = runStart.load();
        if (newRun || ownEnd < 0 || ownEnd == lastMeasured || (double) (ownEnd - start) < 3.0 * rate) return;
        lastMeasured = ownEnd;
        Row now; now.offline = offline; now.late = wasLate; now.margin = margin();
        constexpr int win = 1 << 16, N = 1 << 17;
        bool any = false;
        for (size_t k = 0; k < 2; ++k)
        {
            auto& a = arrivals[k]; auto& L = now.lead[k];
            const auto blocks = a.blocks.load();
            if (hub.count[k + drums].load() == 0 || blocks < 20) continue;
            any = L.seen = true; L.gap = a.worst; L.latePct = 100.0 * (double) a.late.load() / (double) blocks;
            // newest stretch first, then older ones: the song may have ended in silence
            for (int back = 0; back < 3 && ! L.offsetKnown; ++back)
            {
                const auto e = juce::jmin (ownEnd, hub.leads[k].end.load()) - 1024 - (juce::int64) back * win;
                if (e < start + win || e < win) break;
                x.assign ((size_t) (2 * N), 0.0f); y.assign ((size_t) (2 * N), 0.0f);
                double ex = 0, ey = 0;
                for (int i = 0; i < win; ++i)
                {
                    x[(size_t) i] = hub.leads[k].at (e - win + i); y[(size_t) i] = own.at (e - win + i);
                    ex += x[(size_t) i] * x[(size_t) i]; ey += y[(size_t) i] * y[(size_t) i];
                }
                if (ex < 1e-3 || ey < 1e-3) { L.why = juce::jmax (L.why, 1); continue; }
                L.why = 2;
                fft.performRealOnlyForwardTransform (x.data()); fft.performRealOnlyForwardTransform (y.data());
                auto* X = reinterpret_cast<std::complex<float>*> (x.data()); auto* Y = reinterpret_cast<std::complex<float>*> (y.data());
                for (int i = 0; i < N; ++i) X[i] *= std::conj (Y[i]);
                fft.performRealOnlyInverseTransform (x.data());
                int best = 0; for (int i = 0; i < N; ++i) if (std::abs (x[(size_t) i]) > std::abs (x[(size_t) best])) best = i;
                const int off = best > N / 2 ? best - N : best;
                const double fit = std::abs (x[(size_t) best]) / std::sqrt (ex * ey) / (1.0 - std::abs (off) / (double) win + 1e-9);
                if (std::abs (off) < 20000 && fit > 0.7) { L.offsetKnown = true; L.offset = off; shift[k] = off; }   // from here on the ducking reads the right moment
            }
            if (! L.offsetKnown) keep (now, k);
        }
        if (! any) return;
        for (auto& w : rows) if (w.offline == now.offline && w.late == now.late && w.margin == now.margin) { w = now; return; }
        if (rows.size() < 9) rows.push_back (now);
    }
    void keep (Row& now, size_t k) { for (auto& w : rows) if (w.offline == now.offline && w.late == now.late && w.margin == now.margin) { now.lead[k].offset = w.lead[k].offset; now.lead[k].offsetKnown = w.lead[k].offsetKnown; } }

    juce::String report() const
    {
        auto& hub = Hub::get();
        juce::String s;
        s << "L4 S4L4 PRUEBA 0.3\n" << juce::PluginHostType().getHostDescription() << ", " << juce::SystemStats::getOperatingSystemName()
          << "\n" << juce::String (rate, 0) << " Hz, bloque " << maxBlock << (noTimeline.load() ? ", SIN posicion de la cancion" : "") << "\nPista: "
          << (trackName.isEmpty() ? juce::String ("el DAW no da el nombre") : trackName) << "\nCopias: bateria " << hub.count[drums].load() << ", voz " << hub.count[voice].load()
          << ", bajo " << hub.count[bass].load() << ", retardo " << hub.count[delay].load() << "\n";
        const auto col = [&hub] (int r) { const auto v = hub.colour[(size_t) r].load(); return v == 0 ? juce::String ("no llega") : "#" + juce::Colour (v).toDisplayString (false); };
        s << "Colores: bateria " << col (drums) << ", voz " << col (voice) << ", bajo " << col (bass) << "\n";
        for (auto& w : rows)
        {
            s << (w.offline ? "Exportando" : "En directo") << (w.late ? ", con retardo" : ", sin retardo") << ", margen " << w.margin << ":";
            for (int k = 0; k < 2; ++k) s << (k ? " | voz " : " bateria ") << cell (w.lead[k]);
            s << "\n";
        }
        return s;
    }
    juce::String cell (const Row::Lead& l) const
    {
        if (! l.seen) return "no llega";
        const auto ms = [this] (int n) { return juce::String (1000.0 * n / rate, 1) + " ms"; };
        return "desfase " + (l.offsetKnown ? juce::String (l.offset) + " (" + ms (l.offset) + ")" : juce::String (kWhy[l.why])) + ", falta " + juce::String (juce::jmax (0, l.gap)) + " (" + ms (juce::jmax (0, l.gap)) + ") en el " + juce::String (l.latePct, 0) + " %";
    }

    void updateTrackProperties (const TrackProperties& p) override
    { 
        // some hosts send only what changed: an empty name or a see-through colour then means "as before"
        const auto nm = p.name.value_or (juce::String()); const auto col = p.colour.value_or (juce::Colour());
        juce::MessageManager::callAsync ([ref = juce::WeakReference<ProbeProcessor> (this), nm, col] { if (ref != nullptr) { if (nm.isNotEmpty()) ref->trackName = nm; if (! col.isTransparent()) ref->trackColour = col.withAlpha (1.0f); } });
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "L4 S4L4 PRUEBA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& m) override { if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, m); }
    void setStateInformation (const void* d, int size) override { if (auto xml = getXmlFromBinary (d, size)) state.replaceState (juce::ValueTree::fromXml (*xml)); }

    juce::AudioProcessorValueTreeState state;
    std::vector<Row> rows;
    juce::String trackName;
    juce::Colour trackColour;                          // see-through until the DAW says one

private:
    std::atomic<float> *roleP, *marginP;
    Track own;
    Arrival arrivals[2];
    std::atomic<int> shift[2] { { 0 }, { 0 } };
    std::atomic<bool> offline { false }, noTimeline { true };
    juce::AudioBuffer<float> line;
    float env[2] {};
    double rate = 44100.0; int maxBlock = 0, writePos = 0, settle = 0, counted = off, ticks = 0;
    juce::int64 lastEnd = -1, lastMeasured = -1;
    std::atomic<juce::int64> runStart { 0 };
    std::atomic<bool> newRun { true };
    double runMs = 0.0; bool fast = false;
    bool wasLate = false;
    juce::dsp::FFT fft;
    std::vector<float> x, y;
    JUCE_DECLARE_WEAK_REFERENCEABLE (ProbeProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProbeProcessor)
};

class ProbeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ProbeEditor (ProbeProcessor& q) : AudioProcessorEditor (q), p (q)
    {
        const juce::StringArray names { "NADA", juce::String::fromUTF8 ("BATERÍA"), "VOZ", "BAJO", "RETARDO" };
        for (int i = 0; i < 5; ++i)
        {
            auto* b = roles.add (new juce::TextButton (names[i])); addAndMakeVisible (b);
            b->onClick = [this, i] { set ("role", i); };
        }
        for (int i = 0; i < 6; ++i)
        {
            auto* b = margins.add (new juce::TextButton (juce::String (kMargins[i]))); addAndMakeVisible (b);
            b->onClick = [this, i] { set ("margin", i); };
        }
        copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (p.report()); copy.setButtonText ("COPIADO"); };
        clear.onClick = [this] { p.clearRows(); copy.setButtonText ("COPIAR INFORME"); repaint(); };
        addAndMakeVisible (copy); addAndMakeVisible (clear);
        setSize (900, 560); startTimerHz (4); timerCallback();
    }
    void timerCallback() override
    {
        const int r = p.role();
        for (int i = 0; i < 5; ++i) paintButton (*roles[i], i == r);
        for (int i = 0; i < 6; ++i) { paintButton (*margins[i], kMargins[i] == p.margin()); margins[i]->setVisible (r == bass); }
        paintButton (copy, false); paintButton (clear, false); copy.setVisible (r == bass); clear.setVisible (r == bass);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff484a4f));
        const auto text = [&g] (juce::String s, int x, int y, int w, float size, juce::Colour c = juce::Colours::white, bool bold = false)
        { g.setColour (c); g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); g.drawText (s, x, y, w, 26, juce::Justification::centredLeft); };
        const auto soft = juce::Colour (0xffd3d6da);
        text ("L4 S4L4 PRUEBA 0.3", 24, 14, 400, 22.0f, juce::Colours::white, true);
        auto& hub = Hub::get();
        const juce::String seen = juce::String::fromUTF8 ("Copias que se ven:  batería ") + juce::String (hub.count[drums].load()) + "   voz " + juce::String (hub.count[voice].load())
            + "   bajo " + juce::String (hub.count[bass].load()) + "   retardo " + juce::String (hub.count[delay].load());
        text (seen, 24, 112, 860, 17.0f);
        text ("Pista: " + (p.trackName.isEmpty() ? juce::String ("el DAW no da el nombre") : p.trackName) + "      " + juce::PluginHostType().getHostDescription(), 24, 138, 500, 15.0f, soft);
        // the colour the DAW gives each track
        text ("Color de la pista:", 540, 138, 140, 15.0f, soft);
        int cx = 676;
        for (const auto& [r, nm] : { std::pair<int, const char*> { drums, "B" }, { voice, "V" }, { bass, "Bj" } })
        {
            const auto v = hub.colour[(size_t) r].load();
            if (v != 0) { g.setColour (juce::Colour (v)); g.fillEllipse ((float) cx, 142.0f, 18.0f, 18.0f); }
            g.setColour (soft); g.drawEllipse ((float) cx, 142.0f, 18.0f, 18.0f, 1.0f);
            text (nm, cx + 23, 138, 34, 15.0f, soft); cx += 62;
        }
        if (p.role() != bass)
        {
            text (p.role() == off ? juce::String::fromUTF8 ("Elige arriba qué bus es este.") : juce::String::fromUTF8 ("Listo. Los resultados salen en la copia puesta como BAJO."), 24, 190, 860, 20.0f);
            return;
        }
        text ("Margen", 24, 176, 100, 15.0f, soft);
        g.setColour (juce::Colour (0xff3b3d42)); g.fillRoundedRectangle (24.0f, 222.0f, 852.0f, 270.0f, 8.0f);
        text ("Caso", 40, 228, 200, 15.0f, soft); text (juce::String::fromUTF8 ("Batería"), 330, 228, 200, 15.0f, soft); text ("Voz", 606, 228, 200, 15.0f, soft);
        if (p.rows.empty()) text ("Dale al play.", 40, 262, 600, 20.0f);
        int y = 254;
        for (auto& w : p.rows)
        {
            text (juce::String (w.offline ? "Exportando" : "En directo") + (w.late ? ", con retardo" : "") + ", " + juce::String (w.margin), 40, y, 290, 16.0f);
            for (int k = 0; k < 2; ++k)
            {
                const auto& l = w.lead[k];
                const int gap = juce::jmax (0, l.gap - w.margin);
                const auto c = ! l.seen ? juce::Colour (0xffff8a7a) : l.offsetKnown && l.offset == 0 && gap == 0 ? juce::Colour (0xff8fe3a8) : juce::Colour (0xffffc35a);
                text (! l.seen ? juce::String ("no llega") : "desfase " + (l.offsetKnown ? juce::String (l.offset) : juce::String (kWhy[l.why])) + "   falta " + juce::String (juce::jmax (0, l.gap)), 330 + 276 * k, y, 270, 16.0f, c, true);
            }
            y += 28;
        }
    }
    void resized() override
    {
        for (int i = 0; i < 5; ++i) roles[i]->setBounds (24 + i * 172, 56, 164, 44);
        for (int i = 0; i < 6; ++i) margins[i]->setBounds (110 + i * 92, 174, 84, 32);
        copy.setBounds (24, 506, 220, 40); clear.setBounds (656, 506, 220, 40);
    }
private:
    void set (const char* id, int v)
    {
        auto* q = p.state.getParameter (id);
        q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) v)); q->endChangeGesture();
    }
    static void paintButton (juce::TextButton& b, bool on)
    {
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (on ? 0xffffb22e : 0xff676b72));
        b.setColour (juce::TextButton::textColourOffId, on ? juce::Colour (0xff1c1a14) : juce::Colours::white);
    }
    ProbeProcessor& p;
    juce::OwnedArray<juce::TextButton> roles, margins;
    juce::TextButton copy { "COPIAR INFORME" }, clear { "BORRAR RESULTADOS" };
};

juce::AudioProcessorEditor* ProbeProcessor::createEditor() { return new ProbeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ProbeProcessor(); }
