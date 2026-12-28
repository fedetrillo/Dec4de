// PluginCheck: loads a built VST3 the way a DAW does and checks it from outside.
//   PluginCheck <plugin.vst3> check  [name=value ...]          pass / fail: bad samples, bypass, latency, block sizes, state
//   PluginCheck <plugin.vst3> render <folder> [name=value ...] records how every model sounds (raw 32-bit float stereo, 48 kHz)
//   PluginCheck <plugin.vst3> compare <folder> [name=value ...] plays the same again and says how far it is from the recording
// Every model of a suite is gone through ("Amp", "Machine" or "Slot 1 Pedal"); ONLY=3,7 in the environment picks some of them.
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <limits>
#include <random>

using namespace juce;
using Wave = std::array<std::vector<float>, 2>;

namespace
{
constexpr double kRate = 48000.0;
AudioPluginFormatManager formats;
PluginDescription plugin;
StringPairArray fixedParams;
int failures = 0;

double dB (double x) { return 20.0 * std::log10 (std::max (x, 1e-10)); }
void say (const String& s) { std::cout << s << std::endl; }
void verdict (bool ok, const String& what) { if (! ok) ++failures; say (String (ok ? "ok    " : "FAIL  ") + what); }

AudioProcessorParameter* find (AudioPluginInstance& p, const String& name)
{
    for (auto* q : p.getParameters()) if (q->getName (200) == name) return q;
    return nullptr;
}

struct Model { String param, text; float value = 0.0f; int index = -1; };

struct Rig
{
    std::unique_ptr<AudioPluginInstance> p;
    AudioBuffer<float> buffer;
    MidiBuffer midi;
    int block;

    // seed 0: factory settings; any other: every knob at random, always the same for the same seed
    Rig (const Model& m, int blockSize, unsigned seed = 0, bool offline = false) : block (blockSize)
    {
        String error;
        p = formats.createPluginInstance (plugin, kRate, block, error);
        if (p == nullptr) { say ("FAIL  could not open it: " + error); std::exit (2); }
        p->enableAllBuses();
        p->setRateAndBufferSizeDetails (kRate, block);
        if (seed != 0) scramble (seed);
        else for (int k = 1; k <= 12; ++k) if (auto* q = find (*p, "Slot 1 Knob " + String (k))) q->setValue (0.5f);       // a pedal chosen by the host finds its knobs wherever they were
        for (auto& k : fixedParams.getAllKeys()) if (auto* q = find (*p, k)) q->setValue (fixedParams[k].getFloatValue());
        if (m.index >= 0) if (auto* q = find (*p, m.param)) q->setValue (m.value);
        p->setNonRealtime (offline);
        p->prepareToPlay (kRate, block);
        buffer.setSize (std::max ({ p->getTotalNumInputChannels(), p->getTotalNumOutputChannels(), 2 }), block);
    }

    // POWER, bypass and the tuner's mute are left alone, and so are the slots after the first one of the pedal board
    void scramble (unsigned seed)
    {
        for (auto* q : p->getParameters())
        {
            const auto n = q->getName (200);
            std::mt19937 dice (seed * 7919u + (unsigned) n.hashCode()); const float v = (float) (dice() % 10001u) / 10000.0f;
            if (q == p->getBypassParameter() || n.containsIgnoreCase ("bypass") || n.containsIgnoreCase ("power") || n.containsIgnoreCase ("mute") || n.containsIgnoreCase ("tuner") || n.contains ("Footswitch") || n == "CON" || n.endsWith ("Tape Model")
                || n.startsWith ("Slot 2") || n.startsWith ("Slot 3") || n.startsWith ("Slot 4") || n.startsWith ("Slot 5") || n.startsWith ("MIDI CC")) continue;
            q->setValue (v);
        }
    }

    Wave run (const Wave& in, std::function<void (int)> before = {}, bool unevenBlocks = false)
    {
        const size_t total = in[0].size(); Wave out { std::vector<float> (total), std::vector<float> (total) };
        const int ins = p->getTotalNumInputChannels(), outs = p->getTotalNumOutputChannels(); std::mt19937 dice (5); int k = 0;
        for (size_t at = 0; at < total; ++k)
        {
            const int n = (int) std::min ((size_t) (unevenBlocks ? 1 + (int) (dice() % (unsigned) block) : block), total - at);
            buffer.clear();
            for (int c = 0; c < ins; ++c) for (int i = 0; i < n; ++i) buffer.setSample (c, i, in[(size_t) (c & 1)][at + (size_t) i]);
            if (before) before (k);
            if (plugin.isInstrument) play (at, n);
            AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
            p->processBlock (view, midi); midi.clear();
            for (int c = 0; c < 2 && outs > 0; ++c) for (int i = 0; i < n; ++i) out[(size_t) c][at + (size_t) i] = buffer.getSample (std::min (c, outs - 1), i);
            at += (size_t) n;
        }
        return out;
    }

    // a note every 0.4 s, 0.3 s long, two at once (45 and 36: a drum machine has a pad there too)
    void play (size_t at, int n)
    {
        const size_t every = (size_t) (0.4 * kRate), length = (size_t) (0.3 * kRate);
        for (int i = 0; i < n; ++i)
            for (int note : { 45, 36 })
            {
                if ((at + (size_t) i) % every == 0) midi.addEvent (MidiMessage::noteOn (1, note, 0.9f), i);
                if ((at + (size_t) i) % every == length) midi.addEvent (MidiMessage::noteOff (1, note), i);
            }
    }
};

// decaying plucks with harmonics, something like a DI, a little softer on the right; the last half second is silence
Wave plucks (double seconds, double level = 0.25)
{
    Wave w; const double notes[] { 82.4, 110.0, 146.8, 196.0, 246.9 };
    for (size_t i = 0; i < (size_t) (seconds * kRate); ++i)
    {
        const double t = (double) i / kRate, u = std::fmod (t, 0.4), f = notes[(int) (t / 0.4) % 5]; double s = 0.0;
        for (int h = 1; h < 9; ++h) s += std::sin (MathConstants<double>::twoPi * f * h * u) / h * std::exp (-u * (2.0 + h));
        const float v = t > seconds - 0.5 ? 0.0f : (float) (level * 0.6 * s * std::min (1.0, u * 500.0));
        w[0].push_back (v); w[1].push_back (0.8f * v);
    }
    return w;
}
Wave constant (double seconds, float v) { std::vector<float> x ((size_t) (seconds * kRate), v); return { x, x }; }

bool finite (const Wave& w) { for (auto& c : w) for (float x : c) if (! std::isfinite (x)) return false; return true; }
double rms (const Wave& w, size_t from = 0) { double s = 0.0; size_t n = 0; for (auto& c : w) for (size_t i = from; i < c.size(); ++i, ++n) s += (double) c[i] * c[i]; return std::sqrt (s / (double) std::max<size_t> (1, n)); }
double difference (const Wave& a, const Wave& b, size_t from = 0, size_t lagOfB = 0)
{
    double s = 0.0; size_t n = 0;
    for (size_t c = 0; c < 2; ++c) for (size_t i = from; i + lagOfB < std::min (a[c].size(), b[c].size()); ++i, ++n) { const double d = (double) b[c][i + lagOfB] - a[c][i]; s += d * d; }
    return std::sqrt (s / (double) std::max<size_t> (1, n));
}
double biggestStep (const Wave& w, size_t from, size_t to) { double m = 0.0; for (auto& c : w) for (size_t i = from + 1; i < std::min (to, c.size()); ++i) m = std::max (m, (double) std::abs (c[i] - c[i - 1])); return m; }

std::vector<Model> modelsOf()
{
    Rig r ({}, 512); std::vector<Model> all; StringArray only; only.addTokens (SystemStats::getEnvironmentVariable ("ONLY", {}), ",", {});
    const std::pair<const char*, int> selectors[] { { "Amp", 32 }, { "Machine", 0 }, { "Slot 1 Pedal", 128 } };       // whole numbers do not tell a host how many there are
    for (auto [name, count] : selectors)
        if (auto* q = find (*r.p, name); q != nullptr && (count > 0 || q->getNumSteps() < 1000))
        {
            StringArray seen; const int steps = count > 0 ? count : q->getNumSteps();
            for (int i = 0; i < steps; ++i)
            {
                const float v = (float) i / (float) (steps - 1); const auto text = q->getText (v, 100);
                if (text.isEmpty() || text == "-" || text == "Empty" || ! seen.addIfNotAlreadyThere (text)) continue;
                if (only.isEmpty() || only.contains (String (i))) all.push_back ({ name, text, v, i });
            }
            return all;
        }
    all.push_back ({}); return all;
}

struct Take { const char* name; unsigned seed; bool offline; };
constexpr Take kTakes[] { { "factory", 0, false }, { "factory-offline", 0, true }, { "random1", 1, false }, { "random2", 2, false } };
Wave record (const Model& m, const Take& t) { Rig r (m, 256, t.seed, t.offline); return r.run (plucks (3.0)); }
File fileOf (const File& folder, const Model& m, const Take& t) { return folder.getChildFile (File::createLegalFileName (plugin.name + (m.index >= 0 ? " " + String (m.index).paddedLeft ('0', 2) : String()) + " " + t.name + ".f32")); }

void renderAll (const File& folder)
{
    folder.createDirectory();
    for (auto& m : modelsOf()) for (auto& t : kTakes)
    {
        const auto w = record (m, t); MemoryOutputStream s; s.write (w[0].data(), w[0].size() * 4); s.write (w[1].data(), w[1].size() * 4);
        fileOf (folder, m, t).replaceWithData (s.getData(), s.getDataSize());
        say ("REC   " + plugin.name + " [" + m.text + "] " + t.name + " " + String (dB (rms (w)), 1) + " dB" + (finite (w) ? "" : " NOT FINITE"));
    }
}

void compareAll (const File& folder)
{
    for (auto& m : modelsOf()) for (auto& t : kTakes)
    {
        MemoryBlock old; if (! fileOf (folder, m, t).loadFileAsData (old)) { say ("NEW   " + plugin.name + " [" + m.text + "] " + t.name); continue; }
        const size_t n = old.getSize() / 8; const auto* f = static_cast<const float*> (old.getData());
        const Wave was { std::vector<float> (f, f + n), std::vector<float> (f + n, f + 2 * n) }, now = record (m, t);
        const double level = std::max (rms (was), 1e-6), away = dB (difference (was, now) / level);
        verdict (finite (now) && away < -60.0, plugin.name + " [" + m.text + "] " + t.name + ": " + String (away, 1) + " dB from the recording (level " + String (dB (level), 1) + ", now " + String (dB (rms (now)), 1) + ")");
    }
}

// a host may start the plugin again at any rate with the knobs anywhere: auval does it on every Mac build
void restarts (const Model& m)
{
    const String who = plugin.name + (m.text.isNotEmpty() ? " [" + m.text + "]" : String()); say ("try   " + who + ": started again with the knobs anywhere");
    const auto shortPlay = plucks (0.1); bool good = true;
    for (unsigned seed = 11; seed < 14; ++seed)
    {
        Rig r (m, 512, seed);
        for (double rate : { 11025.0, 22050.0, 44100.0, 96000.0, 192000.0 })
        {
            r.scramble (seed * 100u + (unsigned) (rate / 1000.0)); if (m.index >= 0) if (auto* q = find (*r.p, m.param)) q->setValue (m.value);
            r.p->releaseResources(); r.p->setRateAndBufferSizeDetails (rate, 512); r.p->prepareToPlay (rate, 512); good = finite (r.run (shortPlay)) && good;
        }
    }
    verdict (good, who + ": started again at five rates with the knobs anywhere");
}

void check (const Model& m)
{
    restarts (m);
    const String who = plugin.name + (m.text.isNotEmpty() ? " [" + m.text + "]" : String()); say ("----  " + who);
    const auto normal = plucks (1.5); const size_t third = (size_t) (0.5 * kRate);
    Wave clean; int latency = 0; { Rig r (m, 256); latency = r.p->getLatencySamples(); clean = r.run (normal); }
    verdict (finite (clean), who + ": plays, " + String (dB (rms (clean)), 1) + " dB, latency " + String (latency));

    // samples no host should send, and that some do: it has to go on, and to sound as before a moment later
    const std::pair<const char*, float> bad[] { { "NaN", std::numeric_limits<float>::quiet_NaN() }, { "infinity", std::numeric_limits<float>::infinity() }, { "+60 dB", 1000.0f } };
    if (! plugin.isInstrument) for (auto& b : bad)
    {
        say ("try   " + who + ": " + b.first); Rig r (m, 256); auto x = normal; x[0][20000] = x[1][20000] = b.second;
        const auto hit = r.run (x); r.run (constant (2.0, 0.0f)); MessageManager::getInstance()->runDispatchLoopUntil (50); const auto after = r.run (normal);
        const double change = dB (rms (after, third)) - dB (rms (clean, third));
        verdict (finite (hit) && finite (after) && std::abs (change) < 3.0, who + ": one sample of " + b.first + ", level afterwards " + String (change, 2) + " dB");
    }

    // bypass: the dry signal, as late as the plugin says it is, and no step on the way in or out
    if (! plugin.isInstrument)
    {
        Rig r (m, 256); auto* b = r.p->getBypassParameter();
        if (b == nullptr) verdict (false, who + ": no bypass");
        else
        {
            const auto out = r.run (normal, [&] (int k) { if (k == 20) b->setValue (1.0f); });
            verdict (dB (difference (normal, out, 3 * 48 * 100, (size_t) latency) / rms (normal)) < -90.0, who + ": bypass gives the dry signal, " + String (dB (difference (normal, out, 14400, (size_t) latency) / rms (normal)), 1) + " dB");
        }
    }
    {
        Rig r (m, 512); const auto even = r.run (normal); Rig q (m, 512); const double same = dB (difference (even, q.run (normal)) / std::max (rms (even), 1e-6));
        Rig s (m, 512); const double uneven = dB (difference (even, s.run (normal, {}, true)) / std::max (rms (even), 1e-6));
        verdict (uneven < std::max (-60.0, same + 6.0), who + ": blocks of any size, " + String (uneven, 1) + " dB (twice the same: " + String (same, 1) + ")");
    }
    {
        Rig a (m, 256, 3); a.run (plucks (0.6)); MessageManager::getInstance()->runDispatchLoopUntil (50); a.run (plucks (0.6)); MemoryBlock s; a.p->getStateInformation (s);
        Rig b (m, 256); b.p->setStateInformation (s.getData(), (int) s.getSize()); b.run (plucks (0.6)); int lost = 0; String first;
        for (int i = 0; i < a.p->getParameters().size(); ++i)
        {
            auto* p = a.p->getParameters()[i]; auto* q = b.p->getParameters()[i];
            const auto name = p->getName (200);
            if (name.startsWith ("MIDI CC") || name == "Program" || name == "Wheel" || name == "Fill" || name == "Record") continue;       // these are held or played, TR31NT4 lets go of them on purpose
            if (p->getText (p->getValue(), 100) == q->getText (q->getValue(), 100) || std::abs (p->getValue() - q->getValue()) < 0.002f) continue;
            if (lost++ == 0) first = p->getName (100);
        }
        const char junk[] = "not a state"; b.p->setStateInformation (junk, (int) sizeof (junk)); const bool lives = finite (b.run (plucks (0.6)));
        verdict (lives && lost == 0, who + ": keeps its settings, " + String (lost) + " lost" + (lost ? " (" + first + ")" : String()));
    }
}
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; if (argc < 3) { say ("PluginCheck <plugin.vst3> check | render <folder> | compare <folder> [name=value ...]"); return 2; }
    formats.addFormat (new VST3PluginFormat()); const auto here = File::getCurrentWorkingDirectory(); const String mode (argv[2]);
    OwnedArray<PluginDescription> found; for (auto* f : formats.getFormats()) f->findAllTypesForFile (found, here.getChildFile (String::fromUTF8 (argv[1])).getFullPathName());
    if (found.isEmpty()) { say ("FAIL  not a plugin: " + String (argv[1])); return 2; }
    plugin = *found[0]; const int first = mode == "check" ? 3 : 4; if (argc < first) return 2;
    for (int i = first; i < argc; ++i) { const auto s = String::fromUTF8 (argv[i]); fixedParams.set (s.upToFirstOccurrenceOf ("=", false, false), s.fromFirstOccurrenceOf ("=", false, false)); }
    if (mode == "render") renderAll (here.getChildFile (argv[3])); else if (mode == "compare") compareAll (here.getChildFile (argv[3])); else if (mode == "restarts") { for (auto& m : modelsOf()) restarts (m); } else for (auto& m : modelsOf()) check (m);
    say (String (failures) + " failed"); std::cout.flush(); return failures == 0 ? 0 : 1;
}
