// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/tube2/Tube2Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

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

static void setP (Tube2Processor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto riff = makeRiff (fs);
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_default",         { } },
        { "02_clean",           { {"channel",0},{"vol1",5} } },
        { "03_clean_loud",      { {"channel",0},{"vol1",10},{"treble",7} } },
        { "04_crunch",          { {"channel",1},{"gain2",5} } },
        { "05_crunch_max",      { {"channel",1},{"gain2",10} } },
        { "06_lead",            { {"channel",2},{"gain3",7} } },
        { "07_lead_voice0",     { {"channel",2},{"gain3",8},{"voice3",0} } },
        { "08_lead_voice10",    { {"channel",2},{"gain3",8},{"voice3",10} } },
        { "09_scoop",           { {"channel",1},{"bass",10},{"mid",0},{"treble",8} } },
        { "10_cab12_room",      { {"channel",2},{"cabmodel",6},{"roommix",0.3f} } },
        { "11_poweramp_out",    { {"channel",1},{"cabon",0},{"roomon",0} } },
        { "12_hq_lead",         { {"hq",1},{"channel",2},{"gain3",10} } },
        { "17_crunch_sim",      { {"channel",1},{"gain2",6},{"roomon",0} } },
        { "18_crunch_2in",      { {"channel",1},{"gain2",6},{"cabmodel",1},{"roomon",0} } },
        { "19_crunch_5pig",     { {"channel",1},{"gain2",6},{"cabmodel",2},{"roomon",0} } },
        { "20_crunch_6in",      { {"channel",1},{"gain2",6},{"cabmodel",3},{"roomon",0} } },
        { "21_crunch_8in",      { {"channel",1},{"gain2",6},{"cabmodel",4},{"roomon",0} } },
        { "22_crunch_lid_half", { {"channel",1},{"gain2",6},{"lid",5},{"roomon",0} } },
        { "23_crunch_lid_shut", { {"channel",1},{"gain2",6},{"lid",0},{"roomon",0} } },
    };

    // an IR of the built-in speaker sim (stereo, quiet file): loading it must sound like SIM, at the same level
    auto irWav = outDir.getChildFile ("sim_ir.wav");
    {
        decade::Tube2SpeakerSim simIr; simIr.prepare (fs);
        juce::AudioBuffer<float> ir (2, 4096);
        for (int i = 0; i < 4096; ++i) { const float v = 0.05f * (float) simIr.process (i == 0 ? 1.0 : 0.0); ir.setSample (0, i, v); ir.setSample (1, i, v); }
        irWav.deleteFile(); juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (irWav), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
    }
    if (const char* user = std::getenv ("IRFILE")) irWav = juce::File (user);
    scenes.push_back ({ "15_lead_dry",  { {"channel",2},{"gain3",7},{"cabon",0},{"roomon",0},{"limiton",0} } });
    scenes.push_back ({ "16_lead_userIR", { {"channel",2},{"gain3",7},{"cabmodel",7},{"roomon",0},{"limiton",0} } });
    scenes.push_back ({ "13_lead_sim",  { {"channel",2},{"gain3",7},{"cabmodel",0},{"roomon",0} } });
    scenes.push_back ({ "14_lead_simIR", { {"channel",2},{"gain3",7},{"cabmodel",7},{"roomon",0} } });

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        Tube2Processor proc;
        proc.setPlayConfigDetails (1, 2, fs, block);
        if (juce::String (sc.name).endsWith ("IR")) proc.loadImpulseResponse (irWav);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        proc.prepareToPlay (fs, block);
        if (juce::String (sc.name).endsWith ("IR")) juce::Thread::sleep (300);   // the convolution swaps its engine in the background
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
        printf ("%-20s peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", sc.name, out.getMagnitude (0, out.getNumSamples()),
                out.getRMSLevel (0, 0, out.getNumSamples()), finite, 100.0 * ms / 1000.0 / (riff.getNumSamples() / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (juce::String (sc.name) + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    // also the dry DI for reference
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        Tube2Processor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // the ADVANCED drawer open, after some audio for the analyser
        Tube2Processor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (4); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= riff.getNumSamples(); s += block)
        {   juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_advanced.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { Tube2Processor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
