// Offline render (SUPR3M): synthesised plucked-string riff through the full plugin chain.
#include "../Source/suprem/SupremProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"
#include "limiter_shot.h"

static juce::AudioBuffer<float> makeRiff (double fs)
{
    // Karplus-Strong guitar: E2 A2 D3 G3 B3 + a held E4, ~0.25 peak
    struct Note { double f, t, len; };
    std::vector<Note> notes { {82.41,0.0,0.9},{110.0,0.9,0.9},{146.8,1.8,0.9},{196.0,2.7,0.9},{246.9,3.6,0.6},{329.6,4.2,1.4} };
    const int N = (int) (fs * 5.6);
    juce::AudioBuffer<float> b (1, N); b.clear();
    std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1.f, 1.f);
    for (auto& n : notes)
    {
        int L = (int) std::round (fs / n.f); std::vector<float> line ((size_t) L);
        for (auto& s : line) s = d (rng);
        int s0 = (int) (n.t * fs), len = (int) (n.len * fs); int idx = 0; float prev = 0;
        for (int i = 0; i < len && s0 + i < N; ++i)
        {
            float y = line[(size_t) idx]; float nx = 0.9985f * 0.5f * (y + prev); prev = y; line[(size_t) idx] = nx;
            idx = (idx + 1) % L;
            float fade = i > len - 200 ? (float) (len - i) / 200.f : 1.f;
            b.addSample (0, s0 + i, 0.25f * y * fade);
        }
    }
    return b;
}

static void setP (SupremProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

struct FakeDaw : juce::AudioPlayHead
{
    double bpm = 100.0, ppq = 0.0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); return p; }
};

// SYNC: a steady tone through the vibrato; where the loudest points fall (in quarters) and how far apart they are
static bool syncCheck (double fs, int block)
{
    bool ok = true;
    for (int model = 0; model < 2; ++model) for (int div : { 3, 6, 8 })
    {
        SupremProcessor p; FakeDaw daw; daw.ppq = 7.3; p.setPlayHead (&daw);
        setP (p, "model", (float) model); setP (p, "volume", model ? 2.0f : 1.0f); setP (p, "master", 0); setP (p, "vibon", 1); setP (p, "vibrato", 6);
        setP (p, "vibsync", 1); setP (p, "tempo", (float) div); setP (p, "cabon", 0); setP (p, "roomon", 0); setP (p, "limiton", 0);
        p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer midi;
        const double q = SupremProcessor::divQuarters (div), perSample = daw.bpm / 60.0 / fs; double re = 0, im = 0; long n = 0;
        for (int k = 0; k < (int) (7.0 * fs / block); ++k)
        {
            for (int i = 0; i < block; ++i, ++n) b.setSample (0, i, 0.01f * (float) std::sin (n * 6.283185307 * 600.0 / fs));
            p.processBlock (b, midi);
            if (n > fs) for (int i = 0; i < block; ++i)      // the envelope's first harmonic: its phase is where the peak is
            { const double a = 6.283185307 * (daw.ppq + (i - p.getLatencySamples()) * perSample) / q, e = std::abs (b.getSample (0, i)); re += e * std::cos (a); im += e * std::sin (a); }
            daw.ppq += block * perSample;
        }
        const double off = std::atan2 (im, re) / 6.283185307, ms = off * q * 60000.0 / daw.bpm;
        printf ("sync %s %-5s loudest point %+5.1f ms from the beat (%+.3f of a cycle)\n", model ? "Luxor 30" : "Super 80", SupremProcessor::divName (div), ms, off);
        ok = ok && std::abs (off) < 0.08 && std::hypot (re, im) > 0;
        p.setPlayHead (nullptr);
    }
    return ok;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (std::getenv ("SYNC")) return syncCheck (48000, 256) ? 0 : 1;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    if (std::getenv ("LIMITER")) return limiterShots<SupremProcessor> (outDir, 1);   // limiter view only
    auto riff = makeRiff (fs);
    if (const char* in = std::getenv ("DI"))   // a real mono 48 kHz DI instead of the synthesised riff
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::FileInputStream (juce::File (in)), true));
        if (r == nullptr) { printf ("cannot read %s\n", in); return 1; }
        riff.setSize (1, (int) r->lengthInSamples); r->read (&riff, 0, riff.getNumSamples(), 0, true, false);
    }
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_super_crunch",  { {"model",0},{"volume",3.5f},{"treble",6} } },
        { "02_luxor_clean",   { {"model",1},{"volume",3.5f},{"bass",7},{"hall",4} } },
        { "03_no_cab",        { {"model",1},{"volume",5},{"cabon",0} } },
        { "04_power_off",     { {"power",0} } },
    };

    if (std::getenv ("PRESETS"))      // the factory presets instead of the scenes
    {
        scenes.clear();
        for (int i = 0; i < SupremProcessor().getNumPrograms(); ++i) scenes.push_back ({ nullptr, {} });
    }
    int index = -1;
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (sc.name != nullptr && juce::String (sc.name) != juce::String (only)) continue;
        SupremProcessor proc;
        ++index;
        const juce::String name = sc.name != nullptr ? juce::String (sc.name)
            : juce::String (index + 1).paddedLeft ('0', 2) + "_" + proc.getProgramName (index).toLowerCase().replaceCharacter (' ', '_').removeCharacters ("\"");
        if (sc.name == nullptr) proc.setCurrentProgram (index);
        proc.setPlayConfigDetails (1, 2, fs, block);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        if (const char* hq = std::getenv ("HQ")) setP (proc, "hq", (float) std::atof (hq));
        proc.prepareToPlay (fs, block);
        juce::AudioBuffer<float> out (2, riff.getNumSamples()); juce::MidiBuffer midi;
        double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int s = 0; s < riff.getNumSamples(); s += block)
        {
            int n = juce::jmin (block, riff.getNumSamples() - s);
            juce::AudioBuffer<float> io (2, n);
            io.copyFrom (0, 0, riff, 0, s, n); io.clear (1, 0, n);
            proc.processBlock (io, midi);
            out.copyFrom (0, s, io, 0, 0, n); out.copyFrom (1, s, io, 1, 0, n);
        }
        double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("%-20s peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", name.toRawUTF8(), out.getMagnitude (0, out.getNumSamples()),
                out.getRMSLevel (0, 0, out.getNumSamples()), finite, 100.0 * ms / 1000.0 / (riff.getNumSamples() / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (name + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    // also the dry DI for reference
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        SupremProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // ... and of the other model
        SupremProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (5); setP (proc, "vibsync", 1); setP (proc, "vibon", 1); setP (proc, "tempo", 6); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_luxor.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open
        SupremProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_adv.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { SupremProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
