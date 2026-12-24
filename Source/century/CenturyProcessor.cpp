#include "CenturyProcessor.h"
#include "CenturyEditor.h"
#include "../dsp/PowerAmp.h"
#include "../ui/IrLoader.h"

using namespace centurykit;

juce::AudioProcessorValueTreeState::ParameterLayout CenturyProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "injack", 1 }, "Input Jack", StringArray { "High Gain", "Low Gain" }, 0));
    onoff ("gateon", "Gate", true);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);

    centurykit::addAmpParameters (p);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("poweramp", "Power Amp", true);
    onoff ("hq", "HQ", false);
    {   // final LOW CUT / HIGH CUT (12 dB/oct), OFF at the extremes
        juce::NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? juce::String ("OFF") : juce::String (juce::roundToInt (v)) + " Hz"; })));
        juce::NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19500.0f ? juce::String ("OFF") : juce::String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper

    centurykit::addDeckParameters (p);

    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
        StringArray { "1x15", "2x10", "4x10", "8x10", "IR" }, 2));

    return { p.begin(), p.end() };
}

CenturyProcessor::CenturyProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pInJack = P ("injack"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pPre = P ("pre"); pSat = P ("sat"); pPost = P ("post"); pLow = P ("low"); pMid = P ("paramid"); pFreq = P ("freq"); pHigh = P ("high");
    pCompOn = P ("compon"); pSqueeze = P ("squeeze"); pAttack = P ("attack");
    pOctOn = P ("octon"); pOctPos = P ("octpos"); pDry = P ("dry"); pUp = P ("up"); pD1 = P ("down1");
    pFzOn = P ("fuzzon"); pFzRoute = P ("fuzzroute"); pFzDrive = P ("fuzzdrive"); pFzGate = P ("fuzzgate"); pFzStab = P ("fuzzstab"); pFzMix = P ("fuzzmix");
    pBlendOn = P ("blendon"); pBlend = P ("blend"); pXover = P ("dicut");
    pCabOn = P ("cabon"); pCabType = P ("cabtype"); pLimit = P ("limiton"); pPowerAmp = P ("poweramp"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int CenturyProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String CenturyProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}

void CenturyProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool CenturyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void CenturyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    tunerFeed.prepare (sampleRate);
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);

    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    preamps[0].prepare (sampleRate);
    preamps[1].prepare (osRate);
    fuzzes[0].prepare (sampleRate);
    fuzzes[1].prepare (osRate);
    comp.prepare (sampleRate);
    eqs[0].prepare (sampleRate);
    eqs[1].prepare (osRate);          // EQ, POST and power amp run with the circuit
    xover.prepare (sampleRate);
    octaver.prepare (sampleRate, 28.0);
    octaver.setTracking (260.0);
    octaver.setTone (900.0);
    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 12.0); dcBlock.reset();
    envClean.prepare (sampleRate, 5.0, 150.0);
    envAmp.prepare (sampleRate, 5.0, 150.0);
    matchGain = 0.0;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    diDelay.prepare (spec);
    diDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));   // ECO keeps the HQ latency

    mono.setSize (1, maxBlock);
    postOct.allocate ((size_t) maxBlock, true);
    fzPar.allocate ((size_t) maxBlock, true);
    fzChunk.allocate ((size_t) kChunk, true);
    diBuf.allocate ((size_t) maxBlock, true);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    cleanBuf.allocate ((size_t) kChunk, true);

    for (auto* s : { &sPre, &sSat, &sLow, &sMid, &sFreq, &sHigh, &sPost }) s->reset (sampleRate, 0.05);
    for (auto* s : { &sInGain, &sOutGain, &sDry, &sUp, &sD1, &sFzMix, &sFzOn, &sOctGain, &sCabGain, &sBlend }) s->reset (sampleRate, 0.03);
    sPre.setCurrentAndTargetValue (pPre->load() / 10.0f);
    sSat.setCurrentAndTargetValue (pSat->load() / 10.0f);
    sLow.setCurrentAndTargetValue (pLow->load() / 10.0f);
    sMid.setCurrentAndTargetValue (pMid->load() / 10.0f);
    sFreq.setCurrentAndTargetValue (pFreq->load() / 10.0f);
    sHigh.setCurrentAndTargetValue (pHigh->load() / 10.0f);
    sPost.setCurrentAndTargetValue (pPost->load() / 10.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setCurrentAndTargetValue (pDry->load());
    sUp.setCurrentAndTargetValue (pUp->load());
    sD1.setCurrentAndTargetValue (pD1->load());
    sFzMix.setCurrentAndTargetValue (pFzMix->load());
    sFzOn.setCurrentAndTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f);
    sOctGain.setCurrentAndTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sBlend.setCurrentAndTargetValue (pBlendOn->load() > 0.5f ? pBlend->load() : 0.0f);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
}

void CenturyProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void CenturyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    tunerFeed.push (buffer, numIn);
    if (numSamples > mono.getNumSamples())
    {
        mono.setSize (1, numSamples);
        postOct.allocate ((size_t) numSamples, true);
        fzPar.allocate ((size_t) numSamples, true);
        diBuf.allocate ((size_t) numSamples, true);
        irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true);
    }

    // ---- targets ----
    sPre.setTargetValue (pPre->load() / 10.0f);
    sSat.setTargetValue (pSat->load() / 10.0f);
    sLow.setTargetValue (pLow->load() / 10.0f);
    sMid.setTargetValue (pMid->load() / 10.0f);
    sFreq.setTargetValue (pFreq->load() / 10.0f);
    sHigh.setTargetValue (pHigh->load() / 10.0f);
    sPost.setTargetValue (pPost->load() / 10.0f);
    const float jackGain = pInJack->load() > 0.5f ? 0.5f : 1.0f;     // LOW GAIN jack: -6 dB pad
    sInGain.setTargetValue (jackGain * juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setTargetValue (pDry->load());
    sUp.setTargetValue (pUp->load());
    sD1.setTargetValue (pD1->load());
    sFzMix.setTargetValue (pFzMix->load());
    sFzOn.setTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f);
    // HQ (oversampled) when asked for, and always when the host renders offline
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    auto& preamp = preamps[q];
    auto& fuzz = fuzzes[q];
    auto& eq = eqs[q];
    fuzz.setParams ({ pFzDrive->load(), pFzGate->load(), pFzStab->load() });
    const bool fuzzParallel = pFzRoute->load() > 0.5f;    sOctGain.setTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sBlend.setTargetValue (pBlendOn->load() > 0.5f ? pBlend->load() : 0.0f);

    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const bool compOn = pCompOn->load() > 0.5f;
    comp.setSqueeze (pSqueeze->load());
    comp.setAttackMs (pAttack->load());
    const float diCut = pXover->load();
    const bool diFull = diCut >= 19000.0f;
    if (! diFull) xover.setXover (diCut);
    const bool octPost = pOctPos->load() > 0.5f;
    const int cabType = (int) pCabType->load();
    cab.setSize (juce::jlimit (0, 3, cabType));

    // ---- mono input ----
    float* m = mono.getWritePointer (0);
    float inPeak = 0.0f, grMax = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < numIn; ++c) s += buffer.getReadPointer (c)[i];
        m[i] = numIn > 0 ? s / (float) numIn : 0.0f;
    }
    if (autoSamplesLeft.load() > 0)
    {
        float pk = autoPeak.load();
        for (int i = 0; i < numSamples; ++i) pk = juce::jmax (pk, std::abs (m[i]));
        autoPeak.store (pk);
        if (autoSamplesLeft.fetch_sub (numSamples) <= numSamples)
        {
            autoSamplesLeft.store (0);
            if (pk > 1.0e-4f)
            {
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -6.0f - juce::Decibels::gainToDecibels (pk * jackGain)));
                autoReady.store (true);
            }
        }
    }

    // ---- chunks: gate -> comp -> octaver -> 4x (preamp -> EQ -> POST -> power amp) -> post octaves ----
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        sPre.skip (n - 1); sSat.skip (n - 1); sLow.skip (n - 1); sMid.skip (n - 1); sFreq.skip (n - 1); sHigh.skip (n - 1);
        const double sat = sSat.getNextValue();
        preamp.setParams ({ sPre.getNextValue(), sat });
        eq.setParams ({ sLow.getNextValue(), sMid.getNextValue(), sFreq.getNextValue(), sHigh.getNextValue() });
        const double scale = ampScale (sat);
        sPost.skip (n - 1);
        const double post = postGain (sPost.getNextValue());
        const bool powerAmpOn = pPowerAmp->load() > 0.5f;
        // preamp volts -> EQ -> POST -> power amp, all at 4x
        auto ampPath = [&] (double vpre)
        {
            double a = eq.process (scale * vpre) * post;
            return powerAmpOn ? decade::solidStatePowerAmp (a, kPowerAmpClip) : a;
        };

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double clean = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (clean));
            inTap[start + i] = (float) clean;
            if (gateOn) clean = gate.process (clean);
            diBuf[start + i] = (float) clean;   // DI split first: untouched clean signal (no comp / octaves / fuzz / amp)
            if (compOn) { clean = comp.process (clean); grMax = juce::jmax (grMax, (float) comp.gainReductionDb()); }
            const double og = sOctGain.getNextValue();
            // the octaver only runs while it is switched on (or fading out)
            const auto v = (og > 0.0 || sOctGain.isSmoothing()) ? octaver.process (clean) : decade::Octaver::Voices {};
            const double oct = og * (sUp.getNextValue() * v.up + sD1.getNextValue() * v.down1);
            const double dry = 1.0 - og * (1.0 - sDry.getNextValue());
            cleanBuf[i] = (float) clean;
            if (octPost) { x[i] = (float) clean; postOct[start + i] = (float) oct; }
            else         { x[i] = (float) (dry * clean + oct); postOct[start + i] = 0.0f; }
        }

        std::memcpy (fzChunk.get(), x, sizeof (float) * (size_t) n);
        float* chans[] = { x, fzChunk.get() };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        float* uf = up.getChannelPointer (1);
        // fuzz wet amount for this chunk (on/off crossfade x MIX)
        sFzOn.skip (n - 1); sFzMix.skip (n - 1);
        const double wet = sFzOn.getNextValue() * sFzMix.getNextValue();
        const bool fuzzActive = wet > 1.0e-4;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double vin = u[i] * kVoltsPerFS_in;
            uf[i] = 0.0f;
            if (! fuzzActive) { u[i] = (float) ampPath (preamp.process (vin)); continue; }
            const double fz = fuzz.process (vin);
            if (fuzzParallel)
            {
                // fuzz branch leaves before the amp and rejoins at the output (no EQ, no cab);
                // MIX crossfades amp path <-> fuzz branch
                u[i]  = (float) ((1.0 - wet) * ampPath (preamp.process (vin)));
                uf[i] = (float) (wet * kFuzzParallel * fz);
            }
            else                // classic pedal in front: dry/wet into the PRE stage
                u[i] = (float) ampPath (preamp.process ((1.0 - wet) * vin + wet * kFuzzSeries * fz));
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else
            for (int i = 0; i < n; ++i)
            {
                ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0);
                ecoDelay.pushSample (1, fzChunk[i]); fzChunk[i] = ecoDelay.popSample (1);
            }
        std::memcpy (fzPar.get() + start, fzChunk.get(), sizeof (float) * (size_t) n);

        const double dryOct = 1.0 - sOctGain.getCurrentValue() * (1.0 - sDry.getCurrentValue());
        for (int i = 0; i < n; ++i)
        {
            double y = x[i];
            if (octPost)
            {
                // octaves added after the amp, level-matched to its envelope
                const double ec = envClean.process (cleanBuf[i]);
                const double ea = envAmp.process (y);
                const double target = ec > 2e-3 ? juce::jlimit (0.0, 12.0, ea / ec) : matchGain;
                matchGain += 0.0002 * (target - matchGain);
                const double o = matchGain * postOct[start + i];
                y = dryOct * y + 0.6 * std::tanh (o / 0.6);
            }
            x[i] = (float) dcBlock.highPass (y);
        }
    }
    inLevel.store (inPeak);
    compGR.store (compOn ? grMax : 0.0f);

    // ---- cabinet (crossfaded on/off) ----
    const bool useIR = (cabType == cabIR) && irLoaded;
    if (useIR)
    {
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = sCabGain.getNextValue();
            m[i] = g * tmp[i] + (1.0f - g) * m[i];
        }
    }
    else
    {
        const bool noCab = (cabType == cabIR);
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const float c = (float) cab.process (m[i]);
            m[i] = g * c + (1.0f - g) * m[i];
        }
    }

    // ---- DI blend + output + limiter ----
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        m[i] += fzPar[i];      // parallel fuzz rejoins here, after the cab
        diDelay.pushSample (0, diBuf[i]);
        const double dRaw = diDelay.popSample (0);
        const double di = diFull ? dRaw : xover.process (dRaw);
        const double b = sBlend.getNextValue();
        const double y = adv.cut ((1.0 - b) * m[i] + b * kDiGain * di, 0);
        float l = (float) (sOutGain.getNextValue() * y), r = l;
        adv.finish (l, r, limitOn, inTap[i]);   // EQ -> limiter / clipper, analyser taps
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = l;
        peak = juce::jmax (peak, std::abs (l));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void CenturyProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void CenturyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    auto child = state.getChildWithProperty ("id", rp->paramID);
                    if (! child.isValid()) continue;
                    const float target = rp->convertTo0to1 ((float) child.getProperty ("value"));
                    if (std::abs (rp->getValue() - target) > 1.0e-4f)
                        rp->setValueNotifyingHost (target);
                }
            currentProgram = (int) state.getProperty ("program", 0);
            const juce::String path = state.getProperty ("irPath").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* CenturyProcessor::createEditor() { return new CenturyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CenturyProcessor(); }
