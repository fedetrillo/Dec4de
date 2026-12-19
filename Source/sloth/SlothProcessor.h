#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

// SLOTH (SL0TH, after Sloth from The Goonies): a small plugin host. Three slots, each holding any VST3 / AU effect, run side by side on the
// same input and are summed (with a DRY path). Every path is delayed to the slowest slot, so plugins with
// latency (linear-phase EQs, look-ahead limiters...) stay in phase with the others, and the total is
// reported to the DAW.
class SlothProcessor : public juce::AudioProcessor,
                          private juce::Timer,
                          private juce::AsyncUpdater,
                          private juce::ChangeListener
{
public:
    static constexpr int kSlots = 3;
    static constexpr int kMaxDelay = 1 << 18;   // ~5.4 s at 48 kHz of compensation per path

    SlothProcessor();
    ~SlothProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread)
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList knownPlugins;

    // plugins that can go in a slot (everything scanned except this plugin itself)
    juce::Array<juce::PluginDescription> slotChoices() const;
    void loadSlot (int slot, const juce::PluginDescription&);
    void clearSlot (int slot);
    void openSlotEditor (int slot);
    bool isSlotEditorOpen (int slot) const { return windows[(size_t) slot] != nullptr; }
    void openScanner();

    struct SlotInfo { juce::String name, maker, format, status, uid; bool loaded = false, loading = false, failed = false; int latency = 0; };
    SlotInfo slotInfo (int slot) const;
    int totalLatency() const { return maxLatency; }
    float slotLevel (int slot) const { return slots[(size_t) slot].meter.load(); }
    std::atomic<float> inMeter { 0.0f }, outMeter { 0.0f };

    static juce::String id (const char* base, int slot) { return juce::String (base) + juce::String (slot + 1); }

private:
    struct Delay
    {
        juce::AudioBuffer<float> buf;
        int w = 0;
        void prepare() { buf.setSize (2, kMaxDelay); buf.clear(); w = 0; }
        void process (juce::AudioBuffer<float>& io, int n, int d) noexcept;
    };

    struct Slot
    {
        juce::SpinLock audioLock;                       // the audio thread holds it while it uses `plugin`
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        juce::PluginDescription desc;                   // what the slot should hold (kept even if it fails to load)
        bool hasDesc = false, loading = false;
        juce::String error;
        juce::MemoryBlock savedState;                   // state to give the plugin once it loads
        int generation = 0;                             // drops callbacks of superseded async loads
        int latency = 0;
        std::atomic<int> compDelay { 0 };
        std::atomic<float> meter { 0.0f };
        juce::AudioBuffer<float> work;
        Delay delay;
        juce::LinearSmoothedValue<float> gainL, gainR;
        bool wasActive = false;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void handleAsyncUpdate() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void instantiate (int slot, const juce::PluginDescription&, juce::MemoryBlock state);
    void install (int slot, std::unique_ptr<juce::AudioPluginInstance>);
    void prepareInstance (juce::AudioPluginInstance&) const;
    void updateLatency();
    void closeWindow (int slot);
    juce::File dataDir() const;
    void saveKnownList();

    std::array<Slot, kSlots> slots;
    std::array<std::unique_ptr<juce::DocumentWindow>, kSlots> windows;
    std::unique_ptr<juce::DocumentWindow> scanWindow;
    std::unique_ptr<juce::Component> scanContent;
    std::unique_ptr<juce::PropertiesFile> settings;

    juce::CriticalSection instanceLock;                 // message-side: guards swaps vs. state saves
    std::unique_ptr<juce::XmlElement> pendingSlots;     // slots restored from a session, loaded on the message thread
    juce::CriticalSection pendingLock;

    juce::AudioBuffer<float> dryBuf, mixBuf;
    Delay dryDelay;
    juce::LinearSmoothedValue<float> dryGain, outGain;
    juce::MidiBuffer emptyMidi;
    std::atomic<int> dryComp { 0 };
    int maxLatency = 0;
    double sr = 44100.0;
    int blockSize = 512;
    bool prepared = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SlothProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlothProcessor)
};
