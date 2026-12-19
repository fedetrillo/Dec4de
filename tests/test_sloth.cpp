// SL0TH host test (Linux / Mac): loads two VST3 effects into the slots, checks the DRY path is exact,
// that the slots sound, that a saved session comes back with its plugins, and saves a snapshot of the editor.
//   TestSloth <plugin1.vst3> <plugin2.vst3> [snapshot.png]
#include <deque>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/sloth/SlothProcessor.h"
#include "../Source/sloth/HardwareInsert.h"

using namespace juce;

static bool waitLoaded (SlothProcessor& p, std::initializer_list<int> which)
{
    for (int t = 0; t < 400; ++t)
    {
        bool all = true;
        for (int i : which) all = all && p.slotInfo (i / 10, i % 10).loaded;
        if (all) return true;
        MessageManager::getInstance()->runDispatchLoopUntil (10);
    }
    return false;
}

static void setP (SlothProcessor& p, const String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static bool noiseIn = false;
static float run (SlothProcessor& p, AudioBuffer<float>& out, int blocks)
{
    MidiBuffer m;
    float rms = 0.0f;
    Random r (1);
    AudioBuffer<float> in (2, 512);
    out.setSize (2, 512 * blocks);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            float x = 0.3f * std::sin ((float) (b * 512 + i) * 0.0573f) + 0.02f * (r.nextFloat() - 0.5f);
            if (noiseIn) x = 0.3f * (r.nextFloat() - 0.5f) * (0.5f + 0.5f * std::sin ((float) (b * 512 + i) * 0.0004f));
            in.setSample (0, i, x); in.setSample (1, i, x * 0.8f);
        }
        AudioBuffer<float> io (in);
        p.processBlock (io, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, b * 512, io, c, 0, 512);
        rms += io.getRMSLevel (0, 0, 512);
    }
    return rms / (float) blocks;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cout << "usage: TestSloth a.vst3 b.vst3 [snap.png]\n"; return 2; }
    int fails = 0;
    auto check = [&] (bool ok, const String& what) { std::cout << (ok ? "OK   " : "FAIL ") << what << "\n"; if (! ok) ++fails; };

    // HW INSERT with a simulated interface: host blocks of 512, device blocks of 160, 37 samples of converters
    {
        HardwareInsert hw;
        hw.setRateAndBufferSizeDetails (48000.0, 512);
        hw.prepareToPlay (48000.0, 512);
        hw.startWithoutDevice (160);
        std::deque<float> air (37 + 160, 0.0f);   // what the converters and cables hold
        std::vector<float> hostIn, hostOut;
        Random rnd (7);
        int devDebt = 0;
        auto hostBlock = [&] (bool noise)
        {
            AudioBuffer<float> b (2, 512);
            for (int i = 0; i < 512; ++i) { const float x = noise ? 0.4f * (rnd.nextFloat() - 0.5f) : 0.0f; b.setSample (0, i, x); b.setSample (1, i, x); hostIn.push_back (x); }
            MidiBuffer m; hw.processBlock (b, m);
            for (int i = 0; i < 512; ++i) hostOut.push_back (b.getSample (0, i));
            devDebt += 512;
            while (devDebt >= 160)
            {
                float il[160], ol[160], orr[160];
                for (int i = 0; i < 160; ++i) { il[i] = air.front(); air.pop_front(); }
                const float* ins[] = { il, il };
                float* outs[] = { ol, orr };
                hw.deviceBlock (ins, 2, outs, 2, 160);
                for (int i = 0; i < 160; ++i) air.push_back (ol[i]);
                devDebt -= 160;
            }
        };
        for (int k = 0; k < 20; ++k) hostBlock (true);
        hw.startPing();
        for (int k = 0; k < 40 && hw.pingState() == 1; ++k) hostBlock (false);
        std::cout << "     " << hw.status() << "\n";
        int lat = -1;
        {
            MemoryBlock st; hw.getStateInformation (st);
            auto x = AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
            lat = x != nullptr ? x->getIntAttribute ("latency", -1) : -1;
        }
        check (hw.pingState() == 2 && lat > 37, "HW INSERT ping measured " + String (lat));
        hostIn.clear(); hostOut.clear();
        // the device side lags the host side by a fixed amount: after PING the return must be the send, exactly lat late
        for (int k = 0; k < 60; ++k) hostBlock (true);
        float err = 0.0f;
        for (size_t i = (size_t) lat + 2048; i < hostOut.size(); ++i) err = jmax (err, std::abs (hostOut[i] - hostIn[i - (size_t) lat]));
        check (lat > 0 && err < 1.0e-6f, "HW INSERT return lines up with the ping (max err " + String (err) + ")");
    }

    auto p = std::make_unique<SlothProcessor>();
    OwnedArray<PluginDescription> found;
    for (int a = 1; a <= 2; ++a)
        for (auto* f : p->formats.getFormats())
            f->findAllTypesForFile (found, File::getCurrentWorkingDirectory().getChildFile (argv[a]).getFullPathName());
    check (found.size() >= 2, "found " + String (found.size()) + " plugins");
    if (found.size() < 2) return 1;
    for (auto* d : found) p->knownPlugins.addType (*d);
    check (p->slotChoices().size() >= 2, "slot choices");

    // out-of-process scan: a real plugin is found through SL0THScanner, a crashing one only gets blacklisted
    if (SystemStats::getEnvironmentVariable ("SLOTH_SCANNER", {}).isNotEmpty())
    {
        KnownPluginList scanned;
        scanned.setCustomScanner (SlothProcessor::makeScanner());
        AudioPluginFormat* vst3 = nullptr;
        for (auto* f : p->formats.getFormats()) if (f->getName() == "VST3") vst3 = f;
        OwnedArray<PluginDescription> got;
        const String good = File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();
        scanned.scanAndAddFile (good, false, got, *vst3);
        check (got.size() >= 1 && scanned.getNumTypes() >= 1, "out-of-process scan finds " + (got.isEmpty() ? String ("nothing") : got[0]->name));
        const String crash = SystemStats::getEnvironmentVariable ("SLOTH_CRASH_VST3", {});
        if (crash.isNotEmpty())
        {
            OwnedArray<PluginDescription> none;
            scanned.scanAndAddFile (crash, false, none, *vst3);
            check (none.isEmpty() && scanned.getBlacklistedFiles().contains (crash),
                   "a plugin that crashes while scanned is blacklisted and the host survives");
        }
    }

    p->setRateAndBufferSizeDetails (48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    AudioBuffer<float> out;

    // DRY only, no plugins: the output is the input, bit for bit
    setP (*p, "dry", 0.0f);
    run (*p, out, 4);   // let the gain ramp settle
    {
        AudioBuffer<float> o2; run (*p, o2, 2);
        Random r (1); float err = 0.0f;
        const int L = p->totalLatency();   // the ADVANCED limiter's look-ahead
        std::vector<float> xs;
        for (int i = 0; i < 512 * 2; ++i) xs.push_back (0.3f * std::sin ((float) i * 0.0573f) + 0.02f * (r.nextFloat() - 0.5f));
        for (int i = L; i < 512 * 2; ++i)
            err = jmax (err, std::abs (o2.getSample (0, i) - xs[(size_t) (i - L)]), std::abs (o2.getSample (1, i) - xs[(size_t) (i - L)] * 0.8f));
        check (err < 1.0e-6f, "dry path exact, " + String (p->totalLatency()) + " samples late (max err " + String (err) + ")");
    }

    // column 1: plugin A then B in series; column 2: B alone
    p->loadSlot (0, 0, *found[0]);
    p->loadSlot (0, 1, *found[1]);
    p->loadSlot (1, 0, *found[1]);
    check (waitLoaded (*p, { 0, 1, 10 }), "slots loaded: " + p->slotInfo (0, 0).name + " > " + p->slotInfo (0, 1).name + " | " + p->slotInfo (1, 0).name);
    check (p->columnLatency (0) == p->slotInfo (0, 0).latency + p->slotInfo (0, 1).latency
           && p->totalLatency() == p->columnLatency (0) + p->adv.latency(), "chain latency adds up (" + String (p->totalLatency()) + ")");
    setP (*p, "dry", -60.0f);
    setP (*p, "mute2", 1.0f);
    const float r1 = run (*p, out, 40);
    check (r1 > 1.0e-4f, "slot 1 alone sounds (rms " + String (r1) + ")");
    setP (*p, "byp1_2", 1.0f);
    run (*p, out, 4);
    const float rb = run (*p, out, 40);
    check (rb > 1.0e-4f && std::abs (rb - r1) > 1.0e-4f, "bypass of slot 1.2 changes the sound (" + String (rb) + ")");
    setP (*p, "byp1_2", 0.0f);
    setP (*p, "mute1", 1.0f); setP (*p, "mute2", 0.0f);
    run (*p, out, 4);
    const float r2 = run (*p, out, 40);
    check (r2 > 1.0e-4f, "slot 2 alone sounds (rms " + String (r2) + ")");
    setP (*p, "mute1", 0.0f);
    setP (*p, "solo1", 1.0f);
    run (*p, out, 4);
    const float rs = run (*p, out, 40);
    check (std::abs (rs - r1) < 0.25f * r1, "solo 1 ~ slot 1 alone (" + String (rs) + " vs " + String (r1) + ")");
    setP (*p, "solo1", 0.0f);
    setP (*p, "level2", 6.0f);
    setP (*p, "panl1", -0.5f);

    // session round trip
    MemoryBlock state;
    p->getStateInformation (state);
    auto q = std::make_unique<SlothProcessor>();
    for (auto* d : found) q->knownPlugins.addType (*d);
    q->setRateAndBufferSizeDetails (48000.0, 512);
    q->prepareToPlay (48000.0, 512);
    q->setStateInformation (state.getData(), (int) state.getSize());
    check (waitLoaded (*q, { 0, 1, 10 }), "restored session reloads all three plugins");
    check (std::abs (q->apvts.getRawParameterValue ("level2")->load() - 6.0f) < 0.05f
           && std::abs (q->apvts.getRawParameterValue ("panl1")->load() + 0.5f) < 0.01f, "restored parameters");
    check (q->slotInfo (2, 0).name.isEmpty() && q->slotInfo (0, 2).name.isEmpty(), "empty slots stay empty");
    p->moveSlot (0, 1, 0);
    check (p->slotInfo (0, 0).name == found[1]->name && p->slotInfo (0, 1).name == found[0]->name, "move slot up");
    p->clearSlot (0, 1);
    check (! p->slotInfo (0, 1).loaded && p->slotInfo (0, 1).name.isEmpty(), "clear slot");
    // ALIGN: put a wrong 100-sample correction on column 2 through a session, ALIGN must take it back to ~0
    {
        setP (*q, "solo1", 0.0f); setP (*q, "mute1", 1.0f); setP (*q, "mute2", 0.0f); setP (*q, "mute3", 1.0f);
        MemoryBlock mb; q->getStateInformation (mb);
        auto x = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        x->getChildByName ("PARAMS")->setAttribute ("align2", 100);
        q->setStateInformation (nullptr, 0);
        MemoryBlock mb2; AudioProcessor::copyXmlToBinary (*x, mb2);
        q->setStateInformation (mb2.getData(), (int) mb2.getSize());
        waitLoaded (*q, { 0, 1, 10 });
        check (q->columnAlign (1) == 100, "wrong correction loaded (" + String (q->columnAlign (1)) + ")");
        noiseIn = true;   // broadband: a pure tone is ambiguous for any aligner (ALIGN says so and leaves it)
        q->startAlign();
        for (int t = 0; t < 40 && q->alignStatus() != 0; ++t)
        {
            AudioBuffer<float> o; run (*q, o, 20);
            MessageManager::getInstance()->runDispatchLoopUntil (250);
        }
        std::cout << "     align says: " << q->alignMessage() << "\n";
        check (std::abs (q->columnAlign (1)) <= 2 && ! q->columnFlipped (1), "ALIGN fixes it (" + String (q->columnAlign (1)) + ")");
        noiseIn = false;
        setP (*q, "mute1", 0.0f); setP (*q, "mute3", 0.0f);
    }
    // presets
    check (q->savePreset ("zz test sloth"), "save preset");
    setP (*q, "level2", -10.0f);
    q->clearSlot (1, 0);
    const auto pf = q->presetDir().getChildFile ("zz test sloth.sloth");
    check (q->loadPreset (pf) && waitLoaded (*q, { 10 }) && std::abs (q->apvts.getRawParameterValue ("level2")->load() - 6.0f) < 0.05f,
           "load preset brings back plugin and level");
    check (q->currentPreset() == "zz test sloth", "preset name shown");
    if (argc <= 3) pf.deleteFile();

    if (argc > 3)
    {
        std::unique_ptr<AudioProcessorEditor> ed (q->createEditor());
        q->loadSlot (2, 0, *found[0]); q->loadSlot (2, 1, *found[1]); q->loadSlot (0, 2, *found[0]);
        waitLoaded (*q, { 20, 21, 2 });
        q->loadSlot (1, 1, HardwareInsert::description());
        check (q->slotInfo (1, 1).loaded && q->slotInfo (1, 1).name == "HW INSERT", "HW INSERT goes in a slot");
        setP (*q, "byp3_2", 1.0f); setP (*q, "solo2", 1.0f); setP (*q, "level3", -4.5f);
        { AudioBuffer<float> o; run (*q, o, 30); }
        for (int i = 0; i < 10; ++i) MessageManager::getInstance()->runDispatchLoopUntil (60);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        File f (File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat().writeImageToStream (img, os);
        std::cout << "snapshot " << f.getFullPathName() << "\n";
        ed->setSize (645, 480);   // the window resizes (aspect kept); everything scales
        {
            auto small = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            File fs (f.getSiblingFile ("sloth-small.png"));
            fs.deleteFile();
            FileOutputStream oss (fs);
            PNGImageFormat().writeImageToStream (small, oss);
        }
        ed.reset();
        check (std::abs ((float) q->apvts.state.getProperty ("uiScale") - 0.75f) < 0.01f, "window scale remembered");
        q->apvts.state.setProperty ("uiScale", 1.0f, nullptr);
        {
            q->apvts.state.setProperty ("advOpen", true, nullptr);
            std::unique_ptr<AudioProcessorEditor> ea (q->createEditor());
            for (int i = 0; i < 6; ++i) { AudioBuffer<float> o; run (*q, o, 4); MessageManager::getInstance()->runDispatchLoopUntil (60); }
            auto ia = ea->createComponentSnapshot (ea->getLocalBounds(), true, 1.0f);
            File f3 (f.getSiblingFile ("sloth-advanced.png"));
            f3.deleteFile();
            FileOutputStream os3 (f3);
            PNGImageFormat().writeImageToStream (ia, os3);
            ea.reset();
            q->apvts.state.setProperty ("advOpen", false, nullptr);
        }
        {
            HardwareInsert hw;
            hw.prepareToPlay (48000.0, 512);
            {
                XmlElement x ("HWINSERT"); x.setAttribute ("latency", 595); x.setAttribute ("send", -3.0); x.setAttribute ("return", 2.5);
                MemoryBlock mb; AudioProcessor::copyXmlToBinary (x, mb);
                hw.setStateInformation (mb.getData(), (int) mb.getSize());
            }
            std::unique_ptr<AudioProcessorEditor> he (hw.createEditor());
            auto im = he->createComponentSnapshot (he->getLocalBounds(), true, 1.0f);
            File f2 (f.getSiblingFile ("hwinsert.png"));
            f2.deleteFile();
            FileOutputStream os2 (f2);
            PNGImageFormat().writeImageToStream (im, os2);
        }
        pf.deleteFile();
    }
    q.reset(); p.reset();
    std::cout << (fails == 0 ? "ALL OK\n" : "FAILURES: " + String (fails) + "\n");
    return fails == 0 ? 0 : 1;
}
