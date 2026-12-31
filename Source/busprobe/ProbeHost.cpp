// A tiny pretend DAW: three tracks with the same clip, a late track if asked, tracks run in any order,
// and a song position that either allows for the late track or doesn't. Checks what the probe reports.
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

struct Head : juce::AudioPlayHead
{
    juce::int64 pos = 0;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setTimeInSamples (pos); i.setIsPlaying (true); return i; }
};
using Plug = std::unique_ptr<juce::AudioPluginInstance>;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::cout << std::unitbuf;
    juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile (found, argv[1]);
    if (found.isEmpty()) { std::cout << "no plugin\n"; return 1; }
    const int block = 512; const double sr = 48000.0; int bad = 0;
    if (found[0]->name.contains ("RETARDO"))   // the fixed delay: right latency once prepared, and the audio really that late
    {
        juce::String err; auto p = fmt.createInstanceFromDescription (*found[0], sr, block, err);
        if (! p) { std::cout << err << "\n"; return 1; }
        p->enableAllBuses(); p->prepareToPlay (sr, block);
        juce::MidiBuffer m; int at = -1;
        for (int i = 0; i < 20; ++i)
        {
            juce::AudioBuffer<float> b (2, block); b.clear(); if (i == 0) { b.setSample (0, 0, 1.0f); b.setSample (1, 0, 1.0f); }
            p->processBlock (b, m);
            for (int k = 0; k < block; ++k) if (at < 0 && b.getSample (1, k) > 0.5f) at = i * block + k;
        }
        std::cout << "fixed delay: reported " << p->getLatencySamples() << ", measured " << at << "\n";
        return p->getLatencySamples() == 4096 && at == 4096 ? 0 : 1;
    }
    juce::Random rnd (7); std::vector<float> clip ((size_t) (sr * 40));
    float e = 0; for (auto& s : clip) { if (rnd.nextInt (9000) == 0) e = 0.7f; e *= 0.9995f; s = e * (rnd.nextFloat() * 2 - 1); }

    const auto make = [&] (int role, int margin, Head* h) {
        juce::String err; Plug p = fmt.createInstanceFromDescription (*found[0], sr, block, err);
        for (auto* q : p->getParameters()) { const auto n = q->getName (40); if (n == "Papel") q->setValueNotifyingHost ((float) role / 4.0f); if (n == "Margen") q->setValueNotifyingHost ((float) margin / 5.0f); }
        p->setPlayHead (h); p->enableAllBuses(); p->prepareToPlay (sr, block);
        if (role < 4)   // Live sends the colour and the name in separate calls, each with the other one blank
        {
            juce::AudioProcessor::TrackProperties a; a.colour = juce::Colour (role == 1 ? 0xff2f7de1 : role == 2 ? 0xffe9d64a : 0xffb183f0); a.name = juce::String(); p->updateTrackProperties (a);
            a.name = juce::String (role == 1 ? "BATERIA" : role == 2 ? "VOZ" : "BAJO"); a.colour = juce::Colour(); p->updateTrackProperties (a);
        }
        return p; };
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    // late: the drums carry a 4096-sample delay. shifted: the DAW moves their song position by it. bassFirst: the bass runs before the others.
    const auto run = [&] (const char* name, bool late, bool shifted, bool bassFirst, int margin, bool offline, const char* expect, bool replay = false) {
        Head h[4]; Plug p[4] = { make (1, 0, &h[0]), make (2, 0, &h[1]), make (3, margin, &h[2]), late ? make (4, 0, &h[3]) : Plug() };
        pump (600); for (auto& q : p) if (q) { q->setNonRealtime (offline); q->prepareToPlay (sr, block); }
        if (late && p[3]->getLatencySamples() != 4096) { std::cout << "latency " << p[3]->getLatencySamples() << "\n"; ++bad; }
        juce::MidiBuffer m; float peak = 0;
        const auto track = [&] (int t, juce::int64 pos) {
            juce::AudioBuffer<float> b (2, block); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, clip.data() + pos, block);
            if (t == 0 && late) { h[3].pos = pos; p[3]->processBlock (b, m); }
            h[t].pos = pos - (t == 0 && shifted ? 4096 : 0); p[t]->processBlock (b, m);
            peak = juce::jmax (peak, b.getMagnitude (0, block)); };
        for (int i = 0; i < 1100; ++i)
        {
            const auto pos = (juce::int64) i * block;
            if (bassFirst) { track (2, pos); track (0, pos); track (1, pos); } else { track (0, pos); track (1, pos); track (2, pos); }
            if (i % 40 == 0) pump (30);
        }
        // stop, change the setup and play again from the top, as a person does; then a silent tail
        if (replay)
        {
            for (auto* q : p[2]->getParameters()) if (q->getName (40) == "Margen") q->setValueNotifyingHost (0.4f);
            pump (600);
            for (int i = 0; i < 700; ++i)
            {
                const auto pos = (juce::int64) i * block;
                if (i == 560) std::fill (clip.begin() + pos, clip.begin() + pos + 140 * block, 0.0f);
                track (0, pos); track (1, pos); track (2, pos); if (i % 40 == 0) pump (30);
            }
        }
        pump (700);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p[2]->createEditorIfNeeded()); juce::MemoryBlock mb;
        ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar); ed->setVisible (true); pump (700);
        std::cout << name << " | expected " << expect << " | peak " << peak << "\n";
        if (argc > 2) { std::cout << "EDITOR " << name << std::endl; pump (400); juce::ChildProcess c; c.start ("import -window root " + juce::File (argv[2]).getChildFile (juce::String (name) + ".png").getFullPathName()); c.waitForProcessToFinish (8000); }
        ed = nullptr; };
    run ("1-in-order",        false, false, false, 0, false, "0/0");
    run ("2-bass-first",      false, false, true,  0, false, "offset 0, missing 512");
    run ("3-late-raw",        true,  false, false, 0, false, "drums offset 4096, missing 0");
    run ("4-late-shifted",    true,  true,  false, 0, false, "drums offset 0, missing 4096");
    run ("5-export-margin",   false, false, true,  1, true,  "export, offset 0, missing 512 at margin 512");
    run ("6-stop-and-replay", true,  false, false, 0, false, "a second row at margin 1024, drums 4096", true);
    return bad;
}
