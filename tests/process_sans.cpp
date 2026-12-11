// Offline: run a WAV through S4NS CL4SSIC with given parameters (for A/B against reference takes).
//   ProcessSans in.wav out.wav [id=value ...]   (HQ is forced by the offline render; room/limit off unless set)
#include "../Source/sans/SansProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: ProcessSans in.wav out.wav [id=value ...]\n"); return 1; }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[1])));
    if (rd == nullptr) return 2;
    const double fs = rd->sampleRate; const int N = (int) rd->lengthInSamples, block = 512;
    juce::AudioBuffer<float> in (1, N); rd->read (&in, 0, N, 0, true, false);
    SansProcessor proc;
    proc.setNonRealtime (true);
    proc.setPlayConfigDetails (1, 2, fs, block);
    auto set = [&] (const juce::String& id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("roomon", 0); set ("limiton", 0);
    for (int a = 3; a < argc; ++a) { juce::String s (argv[a]); if (s.startsWith ("program=")) { proc.setCurrentProgram (s.fromFirstOccurrenceOf ("=", false, false).getIntValue()); continue; } set (s.upToFirstOccurrenceOf ("=", false, false), s.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
    proc.prepareToPlay (fs, block);
    juce::AudioBuffer<float> out (1, N); juce::MidiBuffer midi;
    for (int s = 0; s < N; s += block)
    {
        const int n = juce::jmin (block, N - s);
        juce::AudioBuffer<float> io (2, n); io.copyFrom (0, 0, in, 0, s, n); io.copyFrom (1, 0, in, 0, s, n);
        proc.processBlock (io, midi);
        out.copyFrom (0, s, io, 0, 0, n);
    }
    juce::File f (argv[2]); f.deleteFile(); juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 32, {}, 0));
    w->writeFromAudioSampleBuffer (out, 0, N);
    return 0;
}
