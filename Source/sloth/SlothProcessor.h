#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Advanced.h"

// SLOTH (SL0TH, after Sloth from The Goonies): a small plugin host. Three columns run side by side on the
// same input and are summed (with a DRY path); each column is a chain of up to six VST3 / AU effects.
// Every column is delayed to the slowest one, so plugins with latency (linear-phase EQs, look-ahead
// limiters...) stay in phase with the others, and the total is reported to the DAW.
class SlothProcessor : public juce::AudioProcessor,
                       private juce::Timer,
                       private juce::AsyncUpdater,
                       private juce::ChangeListener
{
public:
    static constexpr int kCols = 3;
    static constexpr int kChain = 6;
    static constexpr int kMaxDelay = 1 << 18;   // ~5.4 s at 48 kHz of compensation per column

    SlothProcessor();
    ~SlothProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void setNonRealtime (bool) noexcept override;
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

    // plugins that can go in a slot (everything scanned except instruments and this plugin itself)
    juce::Array<juce::PluginDescription> slotChoices() const;
    void loadSlot (int col, int pos, const juce::PluginDescription&);
    void clearSlot (int col, int pos);
    void moveSlot (int col, int from, int to);
    void openSlotEditor (int col, int pos);
    void openScanner();
    // scans each plugin in the separate SL0THScanner process (a crash there cannot take the DAW down)
    static std::unique_ptr<juce::KnownPluginList::CustomScanner> makeScanner();

    struct SlotInfo { juce::String name, maker, format, status, uid; bool loaded = false, loading = false, failed = false; int latency = 0; };
    SlotInfo slotInfo (int col, int pos) const;
    int columnLatency (int col) const { return chains[(size_t) col].latency; }
    int totalLatency() const { return juce::jmax (0, maxLatency) + adv.latency(); }
    float columnLevel (int col) const { return chains[(size_t) col].meter.load(); }
    std::atomic<float> inMeter { 0.0f }, outMeter { 0.0f }, limitGR { 0.0f };
    decade::Advanced adv;   // ADVANCED drawer on the final mix: analyser, cuts, 6-band EQ, limiter / clipper

    // presets: whole sessions saved as .sloth files in the user's SL0TH folder
    juce::File presetDir() const;
    juce::Array<juce::File> presetFiles() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::File&);
    juce::String currentPreset() const { return apvts.state.getProperty ("preset").toString(); }

    // ALIGN: listens to the input and each column for a few seconds, then delays / flips each column so it
    // lines up with the dry signal (catches what plugins do not report: analog-style filters, hardware...)
    void startAlign();
    void resetAlign();
    int alignStatus() const { return alignState.load(); }            // 0 idle, 1 listening, 2 analysing
    float alignProgress() const { return (float) capPos.load() / (float) kCapture; }
    int columnAlign (int col) const { return alignOffset[(size_t) col]; }      // samples (+ = column was late)
    bool columnFlipped (int col) const { return alignFlip[(size_t) col]; }
    juce::String alignMessage() const { return alignMsg; }

    static juce::String colId (const char* base, int col) { return juce::String (base) + juce::String (col + 1); }
    static juce::String bypassId (int col, int pos) { return "byp" + juce::String (col + 1) + "_" + juce::String (pos + 1); }

private:
    struct Delay
    {
        juce::AudioBuffer<float> buf;
        int w = 0;
        void prepare (int cap) { buf.setSize (2, juce::jmax (1, cap)); buf.clear(); w = 0; }
        int capacity() const { return buf.getNumSamples(); }
        void process (juce::AudioBuffer<float>& io, int n, int d) noexcept;   // write, read d samples back
        void push (const juce::AudioBuffer<float>& in, int n) noexcept;        // write only
    };

    struct Slot
    {
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        juce::PluginDescription desc;                   // what the slot should hold (kept even if it fails to load)
        bool hasDesc = false, loading = false;
        juce::String error;
        juce::MemoryBlock savedState;                   // state to give the plugin once it loads
        int generation = 0;                             // drops callbacks of superseded async loads
        int latency = 0;
        std::atomic<int> runLatency { 0 };              // what the audio thread delays by when bypassed
        Delay bypassDelay;                              // a bypassed plugin keeps its latency, so the column stays aligned
    };

    struct Chain
    {
        juce::SpinLock audioLock;                       // the audio thread holds it while it runs the chain
        std::array<Slot, kChain> slots;
        juce::AudioBuffer<float> work;
        Delay delay;
        std::atomic<int> compDelay { 0 };
        std::atomic<float> meter { 0.0f };
        std::array<juce::LinearSmoothedValue<float>, 4> pan;   // L->L, L->R, R->L, R->R (level, polarity and double pan)
        bool wasActive = false;
        int latency = 0;
    };

    static constexpr int kCapture = 1 << 17;      // ~2.7 s at 48 kHz
    static constexpr int kMaxAlign = 4800;        // search +-100 ms at 48 kHz
    void analyseAlign();
    void applyAlignState();
    std::atomic<int> alignState { 0 }, capPos { 0 };
    juce::AudioBuffer<float> capture;             // channel 0 dry, 1..kCols the columns (mono)
    std::array<int, kCols> alignOffset {};
    std::array<bool, kCols> alignFlip {};
    std::array<std::atomic<float>, kCols> alignSign;
    juce::String alignMsg;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void handleAsyncUpdate() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void instantiate (int col, int pos, const juce::PluginDescription&, juce::MemoryBlock state);
    void install (int col, int pos, std::unique_ptr<juce::AudioPluginInstance>);
    void prepareInstance (juce::AudioPluginInstance&) const;
    void ensureBuffers (Chain&, Slot&, const juce::AudioPluginInstance*);
    void updateLatency();
    void closeWindow (int col, int pos);
    juce::File dataDir() const;
    void saveKnownList();
    std::unique_ptr<juce::XmlElement> createStateXml();
    void restoreStateXml (std::unique_ptr<juce::XmlElement>);

    std::array<Chain, kCols> chains;
    std::array<std::array<std::unique_ptr<juce::DocumentWindow>, kChain>, kCols> windows;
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
    int maxLatency = -1;
    double sr = 44100.0;
    int blockSize = 512;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SlothProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlothProcessor)
};
