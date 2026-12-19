// SL0TH host test (Linux / Mac): loads two VST3 effects into the slots, checks the DRY path is exact,
// that the slots sound, that a saved session comes back with its plugins, and saves a snapshot of the editor.
//   TestSloth <plugin1.vst3> <plugin2.vst3> [snapshot.png]
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/sloth/SlothProcessor.h"

using namespace juce;

static bool waitLoaded (SlothProcessor& p, std::initializer_list<int> which)
{
    for (int t = 0; t < 400; ++t)
    {
        bool all = true;
        for (int i : which) all = all && p.slotInfo (i).loaded;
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
            const float x = 0.3f * std::sin ((float) (b * 512 + i) * 0.0573f) + 0.02f * (r.nextFloat() - 0.5f);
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

    auto p = std::make_unique<SlothProcessor>();
    OwnedArray<PluginDescription> found;
    for (int a = 1; a <= 2; ++a)
        for (auto* f : p->formats.getFormats())
            f->findAllTypesForFile (found, File::getCurrentWorkingDirectory().getChildFile (argv[a]).getFullPathName());
    check (found.size() >= 2, "found " + String (found.size()) + " plugins");
    if (found.size() < 2) return 1;
    for (auto* d : found) p->knownPlugins.addType (*d);
    check (p->slotChoices().size() >= 2, "slot choices");

    p->setRateAndBufferSizeDetails (48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    AudioBuffer<float> out;

    // DRY only, no plugins: the output is the input, bit for bit
    setP (*p, "dry", 0.0f);
    run (*p, out, 4);   // let the gain ramp settle
    {
        AudioBuffer<float> o2; run (*p, o2, 2);
        Random r (1); float err = 0.0f;
        // first block of a fresh run uses the same generator seed: compare against the formula
        for (int i = 0; i < 512 * 2; ++i)
        {
            const float x = 0.3f * std::sin ((float) i * 0.0573f) + 0.02f * (r.nextFloat() - 0.5f);
            if (i % 512 == 0 && i > 0) {}
            err = jmax (err, std::abs (o2.getSample (0, i) - x), std::abs (o2.getSample (1, i) - x * 0.8f));
        }
        check (err < 1.0e-6f, "dry path exact (max err " + String (err) + ")");
    }

    p->loadSlot (0, *found[0]);
    p->loadSlot (1, *found[1]);
    check (waitLoaded (*p, { 0, 1 }), "both slots loaded: " + p->slotInfo (0).name + " / " + p->slotInfo (1).name);
    setP (*p, "dry", -60.0f);
    setP (*p, "on2", 0.0f);
    const float r1 = run (*p, out, 40);
    check (r1 > 1.0e-4f, "slot 1 alone sounds (rms " + String (r1) + ")");
    setP (*p, "on1", 0.0f); setP (*p, "on2", 1.0f);
    run (*p, out, 4);
    const float r2 = run (*p, out, 40);
    check (r2 > 1.0e-4f, "slot 2 alone sounds (rms " + String (r2) + ")");
    setP (*p, "on1", 1.0f);
    setP (*p, "solo1", 1.0f);
    run (*p, out, 4);
    const float rs = run (*p, out, 40);
    check (std::abs (rs - r1) < 0.25f * r1, "solo 1 ~ slot 1 alone (" + String (rs) + " vs " + String (r1) + ")");
    setP (*p, "solo1", 0.0f);
    setP (*p, "level2", 6.0f);
    setP (*p, "pan1", -0.5f);

    // session round trip
    MemoryBlock state;
    p->getStateInformation (state);
    auto q = std::make_unique<SlothProcessor>();
    for (auto* d : found) q->knownPlugins.addType (*d);
    q->setRateAndBufferSizeDetails (48000.0, 512);
    q->prepareToPlay (48000.0, 512);
    q->setStateInformation (state.getData(), (int) state.getSize());
    check (waitLoaded (*q, { 0, 1 }), "restored session reloads both plugins");
    check (std::abs (q->apvts.getRawParameterValue ("level2")->load() - 6.0f) < 0.05f
           && std::abs (q->apvts.getRawParameterValue ("pan1")->load() + 0.5f) < 0.01f, "restored parameters");
    check (q->slotInfo (2).name.isEmpty(), "slot 3 stays empty");
    p->clearSlot (1);
    check (! p->slotInfo (1).loaded && p->slotInfo (1).name.isEmpty(), "clear slot");

    if (argc > 3)
    {
        std::unique_ptr<AudioProcessorEditor> ed (q->createEditor());
        setP (*q, "solo2", 0.0f);
        for (int i = 0; i < 10; ++i) MessageManager::getInstance()->runDispatchLoopUntil (60);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        File f (File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat().writeImageToStream (img, os);
        std::cout << "snapshot " << f.getFullPathName() << "\n";
        ed.reset();
    }
    q.reset(); p.reset();
    std::cout << (fails == 0 ? "ALL OK\n" : "FAILURES: " + String (fails) + "\n");
    return fails == 0 ? 0 : 1;
}
