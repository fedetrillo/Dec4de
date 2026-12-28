#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout DenoiseProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "reduction", 1 }, "Reduction",
                                                  NormalisableRange<float> (0.0f, 40.0f, 0.1f), 18.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "threshold", 1 }, "Threshold",
                                                  NormalisableRange<float> (-6.0f, 18.0f, 0.1f), 6.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "smoothing", 1 }, "Smoothing",
                                                  NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tones", 1 }, "Tones",
                                                  NormalisableRange<float> (0.0f, 30.0f, 0.1f), 12.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "learn", 1 }, "Learn", false));
    return l;
}

DenoiseProcessor::DenoiseProcessor()
    : PluginBase (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pReduction = apvts.getRawParameterValue ("reduction");
    pThreshold = apvts.getRawParameterValue ("threshold");
    pSmoothing = apvts.getRawParameterValue ("smoothing");
    pTones     = apvts.getRawParameterValue ("tones");
    pDelta     = apvts.getRawParameterValue ("delta");
    pLearn     = apvts.getRawParameterValue ("learn");
    pOutput    = apvts.getRawParameterValue ("output");
    pendingProfile.reserve ((size_t) casa::SpectralDenoiser::kBins); savedProfile.reserve ((size_t) casa::SpectralDenoiser::kBins);
    setLatencySamples (casa::SpectralDenoiser::latency());
}

bool DenoiseProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void DenoiseProcessor::prepareDsp (double sampleRate, int)
{
    numCh = juce::jmax (1, getTotalNumOutputChannels());
    denoiser.prepare (numCh);
    uiSampleRate.store (sampleRate);
    setLatencySamples (casa::SpectralDenoiser::latency());
}

void DenoiseProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    // Perfil cargado desde la sesión
    if (pendingValid.load())
    {
        const juce::SpinLock::ScopedTryLockType tl (profileLock);
        if (tl.isLocked())
        {
            denoiser.setProfile (pendingProfile);
            pendingValid.store (false);
        }
    }
    if (clearRequested.exchange (false))
    {
        denoiser.clearProfile();
        profileToSave = true;
    }

    casa::Params p;
    p.reductionDb = pReduction->load();
    p.thresholdDb = pThreshold->load();
    p.smoothing   = pSmoothing->load() / 100.0f;
    p.toneExtraDb = pTones->load();
    p.delta       = pDelta->load() > 0.5f;
    p.learning    = pLearn->load() > 0.5f;

    const int nCh = juce::jmin (buffer.getNumChannels(), numCh);
    denoiser.process (buffer.getArrayOfWritePointers(), nCh, buffer.getNumSamples(), p);

    // Ganancia de salida (con rampa para evitar clics)
    const float outGain = juce::Decibels::decibelsToGain (pOutput->load());
    for (int c = 0; c < nCh; ++c)
        buffer.applyGainRamp (c, 0, buffer.getNumSamples(), lastOutGain, outGain);
    lastOutGain = outGain;

    // Al terminar de aprender, guardar copia del perfil para la sesión
    if (lastLearning && ! p.learning && denoiser.hasProfile())
        profileToSave = true;
    if (profileToSave && ! pendingValid.load())
    {   // si la interfaz lo está leyendo, en el siguiente bloque: el hilo de audio no espera
        const juce::SpinLock::ScopedTryLockType tl (profileLock);
        if (tl.isLocked())
        {
            if (denoiser.hasProfile()) savedProfile.assign (denoiser.getProfile().begin(), denoiser.getProfile().end());
            else savedProfile.clear();
            profileToSave = false;
        }
    }
    lastLearning = p.learning;

    uiHasProfile.store (denoiser.hasProfile());
    uiNumTones.store (denoiser.numTones());
    uiLearnedSeconds.store ((float) (denoiser.learnedFrames() * casa::SpectralDenoiser::kHop)
                            / (float) (juce::jmax (1, nCh) * juce::jmax (1.0, getSampleRate())));
}

void DenoiseProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());

    std::vector<float> prof;
    {
        const juce::SpinLock::ScopedLockType sl (profileLock);
        prof = savedProfile;
    }
    if (! prof.empty())
    {
        juce::MemoryBlock mb (prof.data(), prof.size() * sizeof (float));
        auto* e = xml->createNewChildElement ("NoiseProfile");
        e->setAttribute ("bins", (int) prof.size());
        e->setAttribute ("data", mb.toBase64Encoding());
    }
    copyXmlToBinary (*xml, destData);
}

void DenoiseProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr) return;

    if (auto* e = xml->getChildByName ("NoiseProfile"))
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (e->getStringAttribute ("data"))
            && mb.getSize() == (size_t) casa::SpectralDenoiser::kBins * sizeof (float))
        {
            std::vector<float> prof (casa::SpectralDenoiser::kBins);
            std::memcpy (prof.data(), mb.getData(), mb.getSize());
            const juce::SpinLock::ScopedLockType sl (profileLock);
            pendingProfile = prof;
            savedProfile = prof;
            pendingValid.store (true);
        }
        xml->removeChildElement (e, true);
    }

    if (xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));

    // Nunca arrancar la sesión aprendiendo
    if (auto* learn = apvts.getParameter ("learn"))
        learn->setValueNotifyingHost (0.0f);
}

juce::AudioProcessorEditor* DenoiseProcessor::createEditor()
{
    return new DenoiseEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DenoiseProcessor();
}
