// A plain delay of 4096 samples that reports its latency from the moment it exists and never changes it.
// The probe's own RETARDO role only reports it once chosen, which some hosts may not notice.
#include <juce_audio_utils/juce_audio_utils.h>

static constexpr int kFixed = 4096;

struct FixedDelay : juce::AudioProcessor
{
    FixedDelay() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo())) { setLatencySamples (kFixed); }
    void prepareToPlay (double, int) override { line.setSize (2, kFixed); line.clear(); at = 0; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet() && ! l.getMainInputChannelSet().isDisabled() && l.getMainInputChannels() <= 2;
    }
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        if (line.getNumSamples() < kFixed) return;
        const int ch = juce::jmin (2, b.getNumChannels());
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            for (int c = 0; c < ch; ++c) std::swap (b.getWritePointer (c)[i], line.getWritePointer (c)[at]);
            if (++at == kFixed) at = 0;
        }
    }
    struct Editor : juce::AudioProcessorEditor
    {
        explicit Editor (FixedDelay& p) : AudioProcessorEditor (p) { setSize (460, 160); }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0xff484a4f)); g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (22.0f, juce::Font::bold)); g.drawText ("L4 S4L4 RETARDO", 24, 24, 412, 30, juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (17.0f)); g.drawText ("Retardo fijo de 4096 muestras. No hay nada que tocar.", 24, 78, 412, 30, juce::Justification::centredLeft);
        }
    };
    juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "L4 S4L4 RETARDO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioBuffer<float> line;
    int at = 0;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FixedDelay(); }
