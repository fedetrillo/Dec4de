// Offline harness: runs a WAV through the DIC4DE processor (HQ, as on export).
// usage: ProcessDic4de in.wav out.wav [param=value ...]   (param ids as in createLayout)
//        PRESET=n loads a factory preset first; REALTIME=1 runs as while playing (ECO unless hq=1)
#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { printf ("usage: ProcessDic4de in.wav out.wav [id=value ...]\n"); return 1; }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[1])));
    if (rd == nullptr) { printf ("cannot read %s\n", argv[1]); return 1; }
    const double fs = rd->sampleRate; const int N = (int) rd->lengthInSamples, block = 256;
    juce::AudioBuffer<float> in ((int) rd->numChannels, N); rd->read (&in, 0, N, 0, true, true);

    DecadeOctProcessor proc;
    proc.setNonRealtime (std::getenv ("REALTIME") == nullptr);
    if (const char* pr = std::getenv ("PRESET")) proc.setCurrentProgram (std::atoi (pr));
    proc.setPlayConfigDetails (1, 2, fs, block);
    for (int a = 3; a < argc; ++a)
    {
        const juce::String s (argv[a]); const auto id = s.upToFirstOccurrenceOf ("=", false, false);
        if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (s.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
        else { printf ("unknown parameter %s\n", id.toRawUTF8()); return 1; }
    }
    proc.prepareToPlay (fs, block);
    juce::AudioBuffer<float> out (2, N); juce::MidiBuffer midi;
    for (int s = 0; s < N; s += block)
    {
        const int n = juce::jmin (block, N - s);
        juce::AudioBuffer<float> io (2, n);
        io.copyFrom (0, 0, in, 0, s, n); io.clear (1, 0, n);
        proc.processBlock (io, midi);
        out.copyFrom (0, s, io, 0, 0, n); out.copyFrom (1, s, io, 1, 0, n);
    }
    juce::File f (argv[2]); f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (out, 0, N);
    return 0;
}
