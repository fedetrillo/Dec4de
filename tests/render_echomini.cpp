// Offline render (3CH0 M1N1): a riff through the full plugin chain, every preset plus a few moves, and GUI snapshots.
// RenderEchoMini <out dir>   DI=<mono 48 kHz wav> for a real take   GUI=1 for the pictures only
#include "../Source/echomini/EchoMiniProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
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

static void setP (EchoMiniProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static void save (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile(); juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, (unsigned) b.getNumChannels(), 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void shot (const juce::File& f, std::function<void (EchoMiniProcessor&)> prep)
{
    EchoMiniProcessor proc; proc.setPlayConfigDetails (2, 2, 48000, 256); proc.setCurrentProgram (0); proc.prepareToPlay (48000, 256);
    prep (proc);
    juce::MidiBuffer midi; juce::AudioBuffer<float> io (2, 256);
    for (int k = 0; k < 80; ++k) { for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) io.setSample (c, i, 0.2f * std::sin (0.03f * (float) (k * 256 + i))); proc.processBlock (io, midi); }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    if (std::getenv ("LIMITER")) return limiterShots<EchoMiniProcessor> (outDir, 2);   // limiter view only
    shot (outDir.getChildFile ("gui.png"), [] (auto&) {});
    shot (outDir.getChildFile ("gui_sync.png"), [] (auto& p) { p.setCurrentProgram (5); });
    shot (outDir.getChildFile ("gui_off.png"), [] (auto& p) { setP (p, "power", 0); setP (p, "tape", 0); });
    shot (outDir.getChildFile ("gui_adv.png"), [] (auto& p) { p.apvts.state.setProperty ("advOpen", true, nullptr); });
    if (std::getenv ("GUI")) return 0;

    auto riff = makeRiff (fs);
    if (const char* in = std::getenv ("DI"))
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (juce::File (in)), true));
        riff.setSize (1, (int) rd->lengthInSamples); rd->read (&riff, 0, (int) rd->lengthInSamples, 0, true, false);
    }
    const int tail = (int) (fs * 3.0), total = riff.getNumSamples() + tail;
    save (outDir.getChildFile ("00_DI.wav"), riff, fs);

    struct Move { double t; const char* id; float v; };
    struct Scene { juce::String name; int preset; std::vector<Move> moves; };
    std::vector<Scene> scenes;
    { EchoMiniProcessor p; for (int i = 0; i < p.getNumPrograms(); ++i) scenes.push_back ({ juce::String (i + 1).paddedLeft ('0', 2) + "_" + p.getProgramName (i).toLowerCase().replaceCharacters (" -", "__"), i, {} }); }
    scenes.push_back ({ "12_slider_moves", 0, { { 0, "strength", 7 }, { 0, "duration", 6 }, { 1.5, "time", 360 }, { 3.0, "time", 90 }, { 4.5, "time", 300 }, { 6.0, "time", 60 } } });
    scenes.push_back ({ "13_motor_stop", 9, { { 0, "duration", 8.3f }, { riff.getNumSamples() / fs + 0.8, "tape", 0 } } });
    for (auto& sc : scenes)
    {
        EchoMiniProcessor proc; proc.setCurrentProgram (sc.preset); proc.setPlayConfigDetails (2, 2, fs, block);
        for (auto& m : sc.moves) if (m.t <= 0) setP (proc, m.id, m.v);
        proc.prepareToPlay (fs, block);
        juce::AudioBuffer<float> out (2, total); juce::MidiBuffer midi;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int s = 0; s < total; s += block)
        {
            const int n = juce::jmin (block, total - s);
            for (auto& m : sc.moves) if (m.t > 0 && m.t * fs >= s && m.t * fs < s + block) setP (proc, m.id, m.v);
            juce::AudioBuffer<float> io (2, n); io.clear();
            const int have = juce::jlimit (0, n, riff.getNumSamples() - s);
            if (have > 0) for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, riff, 0, s, have);
            proc.processBlock (io, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("%-22s peak=%6.3f rms=%6.4f (DI %.4f) finite=%d cpu=%.1f%% latency=%d\n", sc.name.toRawUTF8(), out.getMagnitude (0, total), out.getRMSLevel (0, 0, riff.getNumSamples()),
                riff.getRMSLevel (0, 0, riff.getNumSamples()), finite, 100.0 * ms / 1000.0 / (total / fs), proc.getLatencySamples());
        save (outDir.getChildFile (sc.name + ".wav"), out, fs);
    }

    // checks: POWER off is the input (delayed by the latency), the side-chain reaches input II, state survives
    {
        EchoMiniProcessor proc; setP (proc, "power", 0); setP (proc, "limiton", 0); proc.setPlayConfigDetails (2, 2, fs, block); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi; double err = 0; const int lat = proc.getLatencySamples(); std::vector<float> in, out;
        for (int k = 0; k < 40; ++k) { juce::AudioBuffer<float> io (2, block); for (int i = 0; i < block; ++i) { const float v = 0.2f * std::sin (0.05f * (float) (k * block + i)); in.push_back (v); io.setSample (0, i, v); io.setSample (1, i, v); } proc.processBlock (io, midi); for (int i = 0; i < block; ++i) out.push_back (io.getSample (0, i)); }
        for (size_t i = 5000; i < out.size(); ++i) err = std::max (err, (double) std::abs (out[i] - in[i - (size_t) lat]));
        printf ("bypass error %.2g\n", err);
    }
    {
        EchoMiniProcessor proc; auto l = proc.getBusesLayout(); l.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        const bool ok = proc.setBusesLayout (l); setP (proc, "vol1", 0); setP (proc, "vol2", 5); setP (proc, "in2", 1); proc.setRateAndBufferSizeDetails (fs, block); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi; float side = 0, main = 0;
        for (int which = 0; which < 2; ++which) for (int k = 0; k < 40; ++k)
        {
            juce::AudioBuffer<float> io (4, block); io.clear(); for (int i = 0; i < block; ++i) io.setSample (which == 0 ? 2 : 0, i, 0.2f * std::sin (0.05f * (float) (k * block + i)));
            if (which == 1 && k == 0) { proc.prepareToPlay (fs, block); }
            proc.processBlock (io, midi); if (k > 20) (which == 0 ? side : main) = io.getMagnitude (0, 0, block);
        }
        printf ("side-chain layout %d: from side-chain %.3f, from the main input %.4f\n", ok, side, main);
        juce::MemoryBlock mb; proc.getStateInformation (mb); EchoMiniProcessor other; other.setStateInformation (mb.getData(), (int) mb.getSize());
        printf ("state %s\n", other.apvts.getRawParameterValue ("vol2")->load() == 5.0f && other.apvts.getRawParameterValue ("in2")->load() == 1.0f ? "ok" : "LOST");
    }
    return 0;
}
