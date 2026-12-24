// What a synth costs, in per cent of one core: every program sounding, at rest with the song stopped, and what each pedal adds.
// Built once for each synth (BenchSix, BenchAcidBox, BenchTwoVco, BenchDrumBox): it only knows it as an AudioProcessor.
// Bench..            WHAT=rest,programs,pedals  ONLY=program number  RATE=48000  BLOCK=256  NOTES=5
#include <juce_audio_processors/juce_audio_processors.h>
#include <chrono>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static double env (const char* n, double d) { const char* v = std::getenv (n); return v != nullptr ? std::atof (v) : d; }
struct Host : juce::AudioPlayHead
{
    double ppq = 0; bool on = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (120); p.setPpqPosition (ppq); p.setIsPlaying (on); return p; }
};
struct Bench
{
    std::unique_ptr<juce::AudioProcessor> p { createPluginFilter() }; Host h; double fs = env ("RATE", 48000); int block = (int) env ("BLOCK", 256), notes = (int) env ("NOTES", 5); double loudest = 0;
    Bench() { p->setPlayHead (&h); p->setRateAndBufferSizeDetails (fs, block); }
    void put (const juce::String& id, float v) { for (auto* q : p->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q); r != nullptr && r->paramID == id) r->setValueNotifyingHost (r->convertTo0to1 (v)); }
    // the middle one of its half seconds: another program on the machine does not count
    double run (double seconds, bool play)
    {
        static const int key[] { 45, 57, 60, 64, 67, 71, 74, 76, 79, 81, 84, 88 }; const int blocks = (int) (seconds * fs / block), part = juce::jmax (1, (int) (0.5 * fs / block)); std::vector<double> took; double sum = 0; loudest = 0;
        for (int i = 0; i < blocks; ++i)
        {
            juce::AudioBuffer<float> io (juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), block); io.clear(); juce::MidiBuffer mb;
            if (play && i % (2 * part) == 0 && i + 2 * part <= blocks) for (int k = 0; k < notes; ++k) mb.addEvent (juce::MidiMessage::noteOn (1, key[k], 0.9f), 0);
            if (play && i % (2 * part) == 2 * part - part / 4) for (int k = 0; k < notes; ++k) mb.addEvent (juce::MidiMessage::noteOff (1, key[k]), 0);
            const auto t = std::chrono::steady_clock::now(); p->processBlock (io, mb); sum += std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); h.ppq += block / fs * 2; loudest = juce::jmax (loudest, (double) io.getMagnitude (0, block));
            if ((i + 1) % part == 0) { took.push_back (100.0 * sum * fs / block / part); sum = 0; }
        }
        std::sort (took.begin(), took.end()); return took.empty() ? 0.0 : took[took.size() / 2];
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI init; const juce::String what (std::getenv ("WHAT") ? std::getenv ("WHAT") : "rest,programs,pedals"); const int only = (int) env ("ONLY", -1);
    if (what.contains ("rest"))
    {
        Bench b; b.h.on = false; b.p->prepareToPlay (b.fs, b.block); std::printf ("rest, never played        %5.2f %%\n", b.run (3, false));
        b.h.on = true; b.run (2, true); b.h.on = false; b.run (12, false); const double c = b.run (3, false); std::printf ("rest, 12 s after playing  %5.2f %%   loudest %.1e\n", c, b.loudest);
        for (int i = 1; i <= 8; ++i) b.put ("s" + juce::String (i) + "on", 1); b.run (2, true); b.run (25, false); const double d = b.run (3, false); std::printf ("rest, all pedals on       %5.2f %%   loudest %.1e\n", d, b.loudest);
    }
    if (what.contains ("programs"))
    {
        double sum = 0, most = 0; int n = 0; for (int i = 0, all = Bench().p->getNumPrograms(); i < all; ++i) { if (only >= 0 && i != only) continue; Bench b; b.p->setCurrentProgram (i); b.p->prepareToPlay (b.fs, b.block); const double c = b.run (4, true); std::printf ("%2d %-26s %5.2f %%\n", i, b.p->getProgramName (i).toRawUTF8(), c); sum += c; most = juce::jmax (most, c); ++n; }
        std::printf ("mean %.2f %%   most %.2f %%\n", sum / juce::jmax (1, n), most);
    }
    if (what.contains ("pedals"))
    {
        static const char* names[] { "R4T", "B1G F00T", "M0T0S13RR4", "Z4P4T34D0", "L4 QU3R1D4", "M4R34", "C4MP30N", "S0L1D SURF" };
        Bench b; b.p->setCurrentProgram (0); b.p->prepareToPlay (b.fs, b.block); for (int i = 1; i <= 8; ++i) b.put ("s" + juce::String (i) + "on", 0); b.run (1, true); const double none = b.run (4, true); std::printf ("no pedals    %5.2f %%\n", none);
        for (int i = 1; i <= 8; ++i) { b.put ("s" + juce::String (i) + "on", 1); b.run (1, true); std::printf ("%-12s +%5.2f %%\n", names[i - 1], b.run (3, true) - none); b.put ("s" + juce::String (i) + "on", 0); b.run (0.5, true); }
    }
    return 0;
}
