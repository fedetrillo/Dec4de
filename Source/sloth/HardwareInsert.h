#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

// HW INSERT: a slot that sends the chain out of a pair of outputs of an audio interface and brings it back
// in through a pair of inputs, like an external effect loop. It opens the interface itself (on a Mac,
// CoreAudio lets the plugin share the device the DAW is using). PING sends a click and times its return,
// and that round trip becomes the slot's latency, so SLOTH lines it up with the rest.
// Works while playing in real time only: in an offline bounce the interface cannot keep up, so the slot
// passes the signal through untouched.
class HardwareInsert : public juce::AudioPluginInstance, private juce::AudioIODeviceCallback, private juce::Timer
{
public:
    static constexpr const char* formatName = "SLOTH";
    static constexpr const char* pluginName = "HW INSERT";
    static juce::PluginDescription description();

    HardwareInsert();
    ~HardwareInsert() override;

    // ---- AudioProcessor
    const juce::String getName() const override { return pluginName; }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void fillInPluginDescription (juce::PluginDescription&) const override;

    // ---- settings (message thread)
    struct Route
    {
        juce::String type, device;   // device type (CoreAudio...) and device name
        int outCh = 0, inCh = 0;     // first channel of each pair (0-based)
        bool monoOut = false, monoIn = false;
        float sendDb = 0.0f, returnDb = 0.0f;
    };
    Route route() const { return current; }
    juce::String applyRoute (const Route&);    // opens the device; returns an error or {}
    void setGains (float sendDb, float returnDb);
    juce::AudioDeviceManager& devices() { return deviceManager; }
    std::atomic<float> sendMeter { 0.0f }, returnMeter { 0.0f };
    int roundTrip() const { return measured.load(); }
    double hostSampleRate() const { return hostRate; }
    bool hasRouteError() const { return routeError.isNotEmpty(); }

    void startPing();
    int pingState() const { return pingStage.load(); }   // 0 none, 1 running, 2 done, 3 no click came back
    juce::String status() const;
    bool isRunning() const { return deviceManager.getCurrentAudioDevice() != nullptr && running.load(); }

    // test hooks: run without an interface, and the device side of the loop as the interface would call it
    void startWithoutDevice (int deviceBlock);
    void deviceBlock (const float* const* in, int numIn, float* const* out, int numOut, int n);

private:
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void resetRings();
    void timerCallback() override;

    struct Ring
    {
        juce::AbstractFifo fifo { 1 << 16 };
        juce::AudioBuffer<float> buf { 2, 1 << 16 };
        void write (const float* l, const float* r, int n);
        int read (float* l, float* r, int n);   // returns how many were there; the rest is zeroed
    };

    juce::AudioDeviceManager deviceManager;
    Route current;
    Ring toHw, fromHw;
    std::atomic<bool> running { false }, primed { false }, primedOut { false };
    std::atomic<int> margin { 1024 };
    std::atomic<float> sendGain { 1.0f }, returnGain { 1.0f };
    std::atomic<int> pingStage { 0 };
    std::atomic<int> underruns { 0 };
    juce::int64 clock = 0, pingAt = -1, pingStart = 0, quietFor = 0;
    std::atomic<int> measured { -1 };
    juce::String routeError;
    double hostRate = 44100.0, devRate = 0.0;
    int hostBlock = 512;
    juce::AudioBuffer<float> scratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HardwareInsert)
};
