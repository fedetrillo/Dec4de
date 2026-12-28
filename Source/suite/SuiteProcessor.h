#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "AmpDef.h"
#include "../dsp/SpeakerBank.h"
#include "../dsp/Room.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

// A suite: every amp of a list (AmpDef.h) in one plugin, one sounding at a time, inside a chain they share.
// in -> INPUT -> gate -> [pedals of the amp] -> 2x / 4x ([BOOST] -> circuit of the chosen amp) -> AMP LEVEL -> CAB ([SPEAKER DRIVE] -> SpeakerBank, + LID)
//       (twice, left and right, for the amps with a stereo output) -> [effect of the amp]
//    -> POWER (off = dry input) -> ROOM -> ADVANCED -> OUTPUT
// Each amp keeps its own knobs, level and preset; everything outside the amp stays put when the amp changes, except that
// choosing one by hand (chooseAmp) puts ADVANCED back to rest and moves its level to sound as loud as the last (LevelMatch).
class SuiteProcessor : public zurra::PluginBase
{
public:
    SuiteProcessor();
    ~SuiteProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool muted() const override { return tunerFeed.muting.load(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return config.name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // the program list runs through every amp's presets, amp after amp
    int getNumPrograms() override;
    int getCurrentProgram() override { return firstProgram (ampIndex()) + presetOf[(size_t) ampIndex()].load(); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }

    const SuiteConfig& config;
    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    int ampIndex() const { return juce::jlimit (0, (int) config.amps.size() - 1, (int) pAmp->load()); }
    void selectAmp (int i) { set ("amp", (float) i); }
    void chooseAmp (int i);          // the user's hand on the picker
    int presetIndex() const { return presetOf[(size_t) ampIndex()].load(); }
    void loadPreset (int amp, int preset);
    void set (const juce::String& id, float value) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value)); }
    int ownSpeaker (int amp) const { return voices[(size_t) amp]->speaker (config.amps[(size_t) amp].ownSpeaker); }
    std::atomic<float>& supplyOf (int i) { return voices[(size_t) i]->supply; }
    AmpVoice& voiceOf (int i) { return *voices[(size_t) i]; }

    static constexpr int kAmpSlots = 32, kCabSlots = 64;   // room for the future without shifting old automation

    tuner::Feed tunerFeed;
    suite::LevelMatch match { *this, apvts, { [this] { return juce::String (config.amps[(size_t) ampIndex()].prefix) + "level"; }, [this] { return juce::String (ampIndex()); } } };
    suite::Compare compare { apvts };
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;
    int firstProgram (int amp) const { int n = 0; for (int a = 0; a < amp; ++a) n += (int) config.amps[(size_t) a].presets().size(); return n; }

    std::vector<std::unique_ptr<AmpVoice>> voices;      // one per amp, all settled in prepare
    std::vector<std::atomic<float>*> pLevel;
    std::vector<std::atomic<int>> presetOf;
    int active = 0;                      // the amp that sounds; a change fades out, switches, fades in
    float ampGain = 1.0f;

    // everything oversampled is kept ready at each order (1x, 2x, 4x); order() is the one an amp runs at
    static constexpr int kOrders = 3;
    int order (int amp, int quality) const
    {
        const auto& def = config.amps[(size_t) amp];
        if ((def.tags & tagHighGain) != 0) return sr >= 80000.0 ? 1 : 2;      // hard clipping: always at its best
        return quality + (def.plainRate || sr >= 80000.0 ? 0 : 1);
    }
    decade::PignoseBoost boost[kOrders];
    bool boostWasOn = false;
    int lastQ = -1, pad[kOrders] {};
    decade::SpeakerBank speakers[2];         // left (and every mono amp), right
    bool driveWasOn = false, rightWasOn = false;
    decade::SpeakerDrive spkDrive[2];         // ahead of the bank, on the cab's signal only; bypassed at 0
    decade::PignoseLid lidFilter[2];
    int effectAmp = -1;                      // the amp whose effect runs after the cab, -1 none
    float effectGain = 0.0f;
    juce::HeapBlock<float> cabBuf, coneBuf, inTap, right;
    bool anyDirect = false;                  // some amp has a path around the speaker (AmpVoice::direct)
    juce::HeapBlock<float> directAdd, directKeep;
    float keepNow = 1.0f;
    double volts[kChunk * 4] {};
    juce::File irFile;
    std::atomic<bool> irLoaded { false };

    // every order is padded to the same latency; the dry signal (POWER off) waits for them
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> wetDelay { 64 }, dryDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
    int roomTail = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler[kOrders];

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    Transport transport;

    juce::SmoothedValue<float> sBoost, sLevel, sInGain, sOutGain, sRoomMix, sRoomGain, sPower, sCabGain, sDrive, sSides;      // sSides: 0 = the right is a copy of the left, 1 = it has its own cab
    float levelGain (int amp) const { return juce::Decibels::decibelsToGain (pLevel[(size_t) amp]->load()); }

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pAmp, *pIn, *pOut, *pGateOn, *pGateThr, *pBoost, *pPower, *pLid, *pDrive,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuiteProcessor)
};
