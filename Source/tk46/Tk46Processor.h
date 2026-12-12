#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/Tk46.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"

// TK4G: the Grundig TK46 valve tape recorder as a stereo track processor.
// in -> INPUT -> PREAMP (2x / 4x: EF86 -> record level -> ECC81 a / b, BOOST in front, BIAS, then TONE and LEVEL)
//    -> TAPE (speed, head, bias, wow, flutter, hiss) -> ECHO (synced or ms; feedback through the tape,
//    low / high cut in the loop; mono / stereo / ping-pong) -> OUTPUT -> ADVANCED (cuts, EQ, limiter)
class Tk46Processor : public juce::AudioProcessor
{
public:
    Tk46Processor();
    ~Tk46Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static const juce::StringArray& divisionNames();
    static double divisionBeats (int index);

    // meters for the editor: input / output peaks, record amp level (1 = the point where it starts to
    // clip, for the curve screen), echo time in use, host tempo (0 = none), sync lamp
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, recLevel { 0.0f },
                       echoMs { 375.0f }, hostBpm { 0.0f };
    std::atomic<bool> synced { false };

    decade::Advanced adv;

private:
    static constexpr int kChunk = 32;

    struct Amp { decade::Tk46Preamp ch[2]; void prepare (double fs) { for (auto& c : ch) c.prepare (fs); } void reset() { for (auto& c : ch) c.reset(); } } amp[2];   // [quality]: 2x, 4x
    decade::Tk46Tone tone[2];
    decade::Tk46Tape tape;
    decade::Tk46Echo echo;
    decade::tape::Delay tapeBypass[2];
    decade::OnePole dcBlock[2];
    int lastQ = -1, padSamples[2] { 0, 0 }, latMax = 0, echoTail = 0;
    float preGain = 0.0f, tapeGain = 0.0f, echoGain = 0.0f;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> latPad { 256 };
    juce::dsp::Oversampling<float> os2 { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> os4 { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::AudioBuffer<float> work, preBuf;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sInGain, sOutGain, sLevel, sMix, sDrive, sBoost;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pLimit, *pHQ,
                       *pPreOn, *pInput, *pDrive, *pTone, *pBoost, *pBias, *pLevel,
                       *pTapeOn, *pSpeed, *pHead, *pTapeBias, *pWow, *pFlutter, *pHiss,
                       *pEchoOn, *pEchoMode, *pEchoDiv, *pEchoMs, *pFeedback, *pSpread, *pWear, *pLowCut, *pHighCut, *pEchoMix, *pEchoOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tk46Processor)
};
