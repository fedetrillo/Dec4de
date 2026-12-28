#pragma once
// PluginBase: what every plugin of the house has between the host and its sound, so that none has to look after it on its own.
//   - A sample that is not a number never gets in: one NaN from another plugin used to end up as the index of a table, and closed the DAW.
//     Should one be born inside all the same, that block is silent and the plugin starts afresh.
//   - Bypass gives the untouched input, as late as the plugin says it is, with 20 ms from one to the other.
//   - POWER off (the plugins that have one: powerSwitch) is that same untouched input: neither OUTPUT, nor the cuts, nor the limiter.
// A plugin writes prepareDsp and render where it would write prepareToPlay and processBlock. With neither bypass nor POWER off
// nothing here touches what render leaves in the buffer.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include <vector>

namespace zurra
{

// Goes into every saved session. Sessions without it are from before 2026-12-28; raise it when a saved setting changes
// its meaning, and look at it in setStateInformation to read the old ones as they were.
constexpr int kStateVersion = 1;

class PluginBase : public juce::AudioProcessor
{
public:
    explicit PluginBase (const BusesProperties& buses) : juce::AudioProcessor (buses) {}
    ~PluginBase() override { afresh.cancelPendingUpdate(); }

    virtual void prepareDsp (double sampleRate, int samplesPerBlock) = 0;
    virtual void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) = 0;

    void prepareToPlay (double sampleRate, int samplesPerBlock) final
    {
        rate = sampleRate; blockSize = samplesPerBlock;
        const int size = juce::nextPowerOfTwo (kMostLatency + juce::jmax (1, samplesPerBlock));
        for (auto& c : line) c.assign ((size_t) size, 0.0f);
        write = 0; first = true; tailLeft = 0; bypassed = false;
        quiet.ensureSize (64);
        prepareDsp (sampleRate, samplesPerBlock);
    }

    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) final { run (buffer, midi, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) final { run (buffer, midi, true); }

protected:
    std::atomic<float>* powerSwitch = nullptr;              // the POWER parameter, if the plugin has one
    virtual bool muted() const { return false; }            // the tuner's MUTE: it silences the dry signal of POWER off too

private:
    static constexpr int kMostLatency = 16384;

    void run (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypass)
    {
        const int n = buffer.getNumSamples(), channels = buffer.getNumChannels();
        const int ins = juce::jmin (channels, getTotalNumInputChannels()), outs = juce::jmin (channels, getTotalNumOutputChannels());
        if (n == 0) { if (! bypass) render (buffer, midi); return; }
        for (int c = 0; c < ins; ++c) clean (buffer.getWritePointer (c), n);

        // the dry signal goes in whether it is wanted or not: it has to be there, on time, the moment it is
        const int mask = (int) line[0].size() - 1, dryIns = juce::jmin (2, ins, getMainBusNumInputChannels()), from = write;
        const bool keep = mask > 0 && n <= mask;
        if (keep)
        {
            for (int c = 0; c < 2; ++c)
            {
                const float* in = dryIns > 0 ? buffer.getReadPointer (juce::jmin (c, dryIns - 1)) : nullptr;
                for (int i = 0; i < n; ++i) line[c][(size_t) ((from + i) & mask)] = in != nullptr ? in[i] : 0.0f;
            }
            write = (from + n) & mask;
        }

        const bool off = powerSwitch != nullptr && powerSwitch->load() < 0.5f;
        const float target = bypass || off ? 1.0f : 0.0f;
        if (first) { dryness = target; quietness = muted() && ! bypass ? 0.0f : 1.0f; }
        if (bypass && ! bypassed && ! first) tailLeft = (juce::int64) (rate * juce::jlimit (0.1, 10.0, getTailLengthSeconds()));
        const bool entering = bypass && ! bypassed;
        bypassed = bypass; first = false;

        // bypassed, it goes on in silence until its echoes have died away: they are not to come back with it
        if (! bypass) render (buffer, midi);
        else if (tailLeft > 0)
        {
            if (dryness >= 1.0f) for (int c = 0; c < ins; ++c) buffer.clear (c, 0, n);
            quiet.clear();
            if (entering && acceptsMidi()) for (int ch = 1; ch <= 16; ++ch) quiet.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
            render (buffer, quiet); tailLeft -= n;
        }
        if (bypass) midi.clear();

        if ((! bypass || tailLeft > 0 || dryness < 1.0f) && ! healthy (buffer, outs))
        {
            buffer.clear(); tailLeft = 0;
            if (isNonRealtime()) prepareDsp (rate, blockSize); else afresh.triggerAsyncUpdate();
        }
        if (target <= 0.0f && dryness <= 0.0f) return;

        const int late = juce::jlimit (0, juce::jmax (0, mask - n), getLatencySamples()); const float step = 1.0f / (0.02f * (float) juce::jmax (8000.0, rate)), loud = muted() && ! bypass ? 0.0f : 1.0f;
        for (int i = 0; i < n; ++i)
        {
            dryness = target > dryness ? juce::jmin (target, dryness + step) : juce::jmax (target, dryness - step);
            quietness = loud > quietness ? juce::jmin (loud, quietness + step) : juce::jmax (loud, quietness - step);
            const auto at = (size_t) ((from + i - late) & juce::jmax (0, mask));
            const float dry[2] { keep ? quietness * line[0][at] : 0.0f, keep ? quietness * line[1][at] : 0.0f };
            for (int c = 0; c < outs; ++c)
            {
                float* out = buffer.getWritePointer (c); const float d = outs == 1 && dryIns > 1 ? 0.5f * (dry[0] + dry[1]) : c < 2 ? dry[c] : 0.0f;
                out[i] = dryness >= 1.0f ? d : out[i] + dryness * (d - out[i]);
            }
        }
    }

    static void clean (float* x, int n) { for (int i = 0; i < n; ++i) if (! std::isfinite (x[i])) x[i] = 0.0f; }
    static bool healthy (const juce::AudioBuffer<float>& b, int channels)
    {
        for (int c = 0; c < channels; ++c)
        {
            const float* x = b.getReadPointer (c); float sum = 0.0f;       // 0 times anything is 0, except what is not a number
            for (int i = 0; i < b.getNumSamples(); ++i) sum += 0.0f * x[i];
            if (! (sum == 0.0f)) return false;
        }
        return true;
    }

    struct Afresh : juce::AsyncUpdater
    {
        explicit Afresh (PluginBase& p) : plugin (p) {}
        void handleAsyncUpdate() override
        {
            if (plugin.rate <= 0.0) return;
            plugin.suspendProcessing (true); plugin.prepareDsp (plugin.rate, plugin.blockSize); plugin.suspendProcessing (false);
        }
        PluginBase& plugin;
    } afresh { *this };

    double rate = 0.0;
    int blockSize = 0, write = 0;
    std::vector<float> line[2];
    juce::MidiBuffer quiet;
    juce::int64 tailLeft = 0;
    float dryness = 0.0f, quietness = 1.0f;
    bool first = true, bypassed = false;
};

} // namespace zurra
