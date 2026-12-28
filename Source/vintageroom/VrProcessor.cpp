#include "VrProcessor.h"
#include "VrEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout VrProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto flt = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, std::function<String (float)> txt, const char* label = "")
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction ([txt] (float v, int) { return txt (v); })));
    };
    auto skew = [] (float lo, float hi, float step, float centre) { NormalisableRange<float> r (lo, hi, step); r.setSkewForCentre (centre); return r; };
    auto dbTxt = [] (float v) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def) { flt (id, name, NormalisableRange<float> (lo, hi, 0.1f), def, dbTxt, "dB"); };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        flt (id, name, skew (lo, hi, 1.0f, centre), def, [] (float v)
        { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; }, "Hz");
    };

    // top bar + output (shared ids)
    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    hz ("lowcut", "Low Cut", 20.0f, 400.0f, 80.0f, 20.0f);
    hz ("highcut", "High Cut", 1500.0f, 20000.0f, 6000.0f, 20000.0f);

    VrEngine::addParameters (p, {}, {});
    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

VrProcessor::VrProcessor()
    : PluginBase (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()), engine (apvts, {})
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pIn = P ("input"); pOut = P ("output"); pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
}

int VrProcessor::getNumPrograms() { return (int) VrEngine::presets().size(); }
const juce::String VrProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) VrEngine::presets().size()) ? juce::String (VrEngine::presets()[(size_t) i].name) : juce::String();
}
void VrProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) VrEngine::presets().size())) return;
    currentProgram = index;
    for (auto* id : VrEngine::sectionIds())
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());
    for (auto& [id, value] : VrEngine::presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool VrProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void VrProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    for (auto [s, p] : { std::pair { &sInGain, pIn }, std::pair { &sOutGain, pOut } }) { s->reset (sampleRate, 0.03); s->setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p->load())); }
    adv.prepare (sampleRate);
    work.setSize (3, juce::jmax (1, samplesPerBlock));
    setLatencySamples (engine.latency() + adv.latency());
}

void VrProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > work.getNumSamples()) work.setSize (3, numSamples);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));

    float *L = work.getWritePointer (0), *R = work.getWritePointer (1), *pre = work.getWritePointer (2);
    float inPeak = 0.0f, peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = sInGain.getNextValue();
        const float rawL = numIn > 0 ? buffer.getReadPointer (0)[i] : 0.0f;
        const float rawR = numIn > 1 ? buffer.getReadPointer (1)[i] : rawL;
        L[i] = rawL * g; R[i] = rawR * g; pre[i] = 0.5f * (L[i] + R[i]);
        inPeak = juce::jmax (inPeak, std::abs (L[i]), std::abs (R[i]));
    }
    engine.process (L, R, numSamples, isNonRealtime() || pHQ->load() > 0.5f);

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    for (int i = 0; i < numSamples; ++i)
    {
        const double g = sOutGain.getNextValue();
        float l = (float) (g * adv.cut (L[i], 0));
        float r = (float) (g * adv.cut (R[i], 1));
        adv.finish (l, r, limitOn, pre[i]);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    adv.endBlock();
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);

    auto keepMax = [] (std::atomic<float>& a, float v) { float c = a.load(); while (v > c && ! a.compare_exchange_weak (c, v)) {} };
    keepMax (inLevel, inPeak);
    keepMax (outLevel, peak);
    limitGR.store (adv.gainReduction());
}

void VrProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VrProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
        }
}

juce::AudioProcessorEditor* VrProcessor::createEditor() { return new VrEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VrProcessor(); }
