// A tiny pretend DAW with the finished VST3: latency, sound, yields between copies, session, the window, and copies leaving in the middle.
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
struct Head : juce::AudioPlayHead { juce::int64 pos = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setTimeInSamples (pos); i.setIsPlaying (true); return i; } };
using Plug = std::unique_ptr<juce::AudioPluginInstance>;
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; std::cout << std::unitbuf; int bad = 0; const auto check = [&bad] (bool ok, const juce::String& s) { std::cout << (ok ? "  ok   " : "  FAIL ") << s << std::endl; if (! ok) ++bad; };
    juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> found; fmt.findAllTypesForFile (found, argc > 1 ? argv[1] : ""); if (found.isEmpty()) { std::cout << "no plugin\n"; return 1; }
    const double sr = 48000; const int block = 512, n = 48000 * 5; Head head; const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const auto make = [&] (const juce::String& name) { juce::String e; auto p = fmt.createInstanceFromDescription (*found[0], sr, block, e); p->setPlayHead (&head); p->enableAllBuses(); p->prepareToPlay (sr, block);
        // Live sends the colour and the name apart, each with the other one blank
        juce::AudioProcessor::TrackProperties t; t.name = juce::String(); t.colour = juce::Colour (0xff2f6fe0); p->updateTrackProperties (t); t.name = name; t.colour = juce::Colour(); p->updateTrackProperties (t); pump (80); return p; };
    const auto param = [] (Plug& p, const juce::String& name) -> juce::AudioProcessorParameter* { for (auto* q : p->getParameters()) if (q->getName (60) == name) return q; return nullptr; };
    std::vector<Plug> c; for (auto* s : { "Drums", "Vox", "GTR L", "GTR R" }) c.push_back (make (s));
    check (c[0]->getLatencySamples() == 2048, "latency " + juce::String (c[0]->getLatencySamples()));
    check (std::abs (param (c[0], "Limit")->getValue() - 0.8125f) < 0.01f, "Drums placed by its name"); check (std::abs (param (c[2], "Pan")->getValue() - param (c[3], "Pan")->getValue()) > 0.05f, "the guitars apart");
    juce::Random r (3); juce::AudioBuffer<float> in (2, n); for (int k = 0; k < 2; ++k) for (int i = 0; i < n; ++i) in.setSample (k, i, 0.2f * (r.nextFloat() * 2 - 1));
    const auto run = [&] { std::vector<float> e (c.size()); juce::MidiBuffer m; for (int at = 0; at + block <= n; at += block) { head.pos = at; for (size_t i = 0; i < c.size(); ++i) { juce::AudioBuffer<float> b (2, block); for (int k = 0; k < 2; ++k) b.copyFrom (k, 0, in, k, at, block); c[i]->processBlock (b, m); if (at > n / 2) e[i] += b.getRMSLevel (0, 0, block) + b.getRMSLevel (1, 0, block); } if (at % (block * 60) == 0) pump (10); } for (auto& x : e) x = juce::Decibels::gainToDecibels (x); return e; };
    const auto before = run(); param (c[1], "Everyone yields")->setValueNotifyingHost (1); param (c[1], "Everyone yields amount")->setValueNotifyingHost (0.5f); pump (800); const auto after = run(); check (after[2] < before[2] - 1.5f && std::abs (after[1] - before[1]) < 0.2f, "the guitar gives way to the voice, " + juce::String (after[2] - before[2], 1) + " dB");
    juce::MemoryBlock mb; c[2]->getStateInformation (mb); auto d = make ("GTR L"); d->setStateInformation (mb.getData(), (int) mb.getSize()); check (std::abs (param (d, "Pan")->getValue() - param (c[2], "Pan")->getValue()) < 0.001f, "a duplicated track keeps its place"); c.push_back (std::move (d));
    std::unique_ptr<juce::AudioProcessorEditor> w (c[0]->createEditorIfNeeded()); check (w != nullptr && w->getWidth() >= 960, "window"); if (w != nullptr) { w->addToDesktop (juce::ComponentPeer::windowHasTitleBar); w->setVisible (true); pump (800); }
    c.erase (c.begin() + 1); pump (200); run(); check (true, "a copy removed with the window open"); w = nullptr; pump (100);
    for (int i = 0; i < 12; ++i) c.push_back (make ("Synth " + juce::String (i))); run(); check (true, "sixteen copies"); while (! c.empty()) c.pop_back(); pump (100);
    std::cout << (bad ? "FAILED" : "all fine") << std::endl; return bad;
}
