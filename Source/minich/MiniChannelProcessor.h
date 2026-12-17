#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/MiniChannel.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"

// MINICH4NNEL: one channel of a 4-track cassette portastudio (Tascam Porta One service manual).
// in -> INPUT -> 2x (MIC/LINE input amp with TRIM -> HIGH / LOW shelving EQ -> FADER -> REC bus amp)
//    -> cassette: dbx II encode -> tape at 4.8 cm/s (WOW, FLUTTER, HISS, AGE) -> dbx II decode -> PITCH
//    -> MONITOR (INPUT / TAPE / CUE) -> PAN -> ADVANCED (cuts, six-band EQ, limiter / clipper, analyser) -> OUTPUT
// The transport keys run the tape: STOP (and REW / FF) spin it down and the deck monitors the input; PLAY spins it back up.
class MiniChannelProcessor : public juce::AudioProcessor
{
public:
    MiniChannelProcessor();
    ~MiniChannelProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MINICH4NNEL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    enum Monitor { monInput = 0, monTape, monCue };
    enum Transport { tStop = 0, tPlay, tRew, tFf };

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    tuner::Feed tunerFeed;
    // meters: VU = REC bus level (1 = 0 VU), drive = input amp near its rail, speed = tape speed (for reels / counter)
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, vu { 0.0f }, drive { 0.0f }, speed { 1.0f };
    std::atomic<double> tapeSeconds { 0.0 };
    void resetCounter() { counterReset.store (true); }

    // the DAW's track name, written on the cassette label (empty when the host does not say)
    void updateTrackProperties (const TrackProperties& p) override
    {
        const juce::ScopedLock sl (nameLock);
        trackName = p.name.value_or (juce::String()).trim();
    }
    juce::String getTrackName() const { const juce::ScopedLock sl (nameLock); return trackName; }

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    juce::CriticalSection nameLock;
    juce::String trackName;
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    decade::MiniChannelStrip strip[2];
    int lastQ = -1;
    decade::MiniCassette cassette;
    decade::MiniCueAmp cue;
    decade::OnePole dcBlock;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 }, inputDelay { 8192 };
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::HeapBlock<float> inTap;

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };
    std::atomic<bool> counterReset { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0, vuEnv = 0.0, vuCoef = 0.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sInGain, sOutGain, sTrim, sLow, sHigh, sFader, sPan, sMonIn, sMonTape, sMonCue;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pInSel, *pTrim, *pLow, *pHigh, *pPan, *pFader, *pDbx, *pMonitor, *pPitch,
                       *pWow, *pFlutter, *pHiss, *pAge, *pTransport, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MiniChannelProcessor)
};
