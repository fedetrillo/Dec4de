#include "PedalProcessor.h"
#include "PedalEditor.h"
#include "../shared/AllAtOnce.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout PedalProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto db = [&] (const char* pid, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pid, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "gateon", 1 }, "Gate", false));
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    db ("output", "Output", -24.0f, 24.0f, pedalConfig().presets.front().output);
    const auto& c = pedalConfig();
    const auto& first = c.presets.front().slots;
    for (int s = 0; s < c.slots; ++s)
    {
        const auto def = s < (int) first.size() ? first[(size_t) s] : SlotSetting {};
        const PedalDef* own = c.fixed > 0 ? &allPedals()[(size_t) c.fixed - 1] : nullptr;
        const String pre = own ? String() : "Slot " + String (s + 1) + " ";
        if (own == nullptr)
            p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id (s, "type"), 1 }, pre + "Pedal", 0, 127, def.type, AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                { return v <= 0 ? String ("Empty") : v <= (int) allPedals().size() ? String (allPedals()[(size_t) v - 1].name) : String ("-"); })));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id (s, "on"), 1 }, pre + "Footswitch", def.on));
        for (int k = 0; k < (own ? (int) own->knobs.size() : kFirstKnobs); ++k)
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id (s, "k" + String (k + 1)), 1 }, own ? String (own->knobs[(size_t) k]) : pre + "Knob " + String (k + 1),
                NormalisableRange<float> (0.0f, 10.0f, 0.01f), def.controls.knob[k]));
        for (int k = 0; k < (own ? (int) own->switches.size() : kSwitches); ++k)
            p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id (s, sw (k)), 1 }, own ? String (own->switches[(size_t) k]) : pre + "Switch " + String (k + 1), def.controls.sw[k]));
    }
    if (c.fixed == 0)       // at the end, so that the ones from before the wide pedals keep their place in the host's list
        for (int s = 0; s < c.slots; ++s) for (int k = kFirstKnobs; k < kKnobs; ++k)
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id (s, "k" + String (k + 1)), 1 }, "Slot " + String (s + 1) + " Knob " + String (k + 1), NormalisableRange<float> (0.0f, 10.0f, 0.01f),
                s < (int) first.size() ? first[(size_t) s].controls.knob[k] : 0.0f));
    return { p.begin(), p.end() };
}

static int lastingSwitches (int type) { return (int) allPedals()[(size_t) type - 1].look.switches.size(); }      // the ones after them are pads: they act, they are not set

PedalProcessor::PedalProcessor()
    : PluginBase (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      config (pedalConfig()), apvts (*this, nullptr, "PARAMS", createLayout()), slots ((size_t) config.slots)
{
    auto P = [this] (const String& pid) { return apvts.getRawParameterValue (pid); };
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    for (int s = 0; s < config.slots; ++s)
    {
        auto& sl = slots[(size_t) s];
        sl.type = P (id (s, "type")); sl.on = P (id (s, "on")); for (int k = 0; k < kSwitches; ++k) sl.sw[k] = P (id (s, sw (k)));
        for (int k = 0; k < kKnobs; ++k) sl.knob[k] = P (id (s, "k" + String (k + 1)));
    }
    compare.before = [this] { match.forget(); };
    compare.save = [this] (ValueTree& t) { t.setProperty ("program", program, nullptr); };
    compare.load = [this] (const ValueTree& t) { program = jlimit (0, getNumPrograms() - 1, (int) t["program"]); };
    compare.leave = [this] (const String& pid)       // the pads of the pedals act, they are not set (but the one that says which of two sounds has its turn is)
    {
        for (int s = 0; s < config.slots; ++s) for (int k = 0; k < kSwitches; ++k) if (pid == id (s, sw (k)))
        { const int t = typeOf (s); return t > 0 && k >= lastingSwitches (t) && k != allPedals()[(size_t) t - 1].look.turns.second; }
        return false;
    };
}

bool PedalProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    for (const auto& set : { l.getMainInputChannelSet(), l.getMainOutputChannelSet() })
        if (set != AudioChannelSet::mono() && set != AudioChannelSet::stereo()) return false;
    return true;
}

// ---------------------------------------------------------------- the board, from the message thread
static void moveTo (AudioProcessorValueTreeState& a, const String& pid, float v)
{
    if (auto* p = a.getParameter (pid)) if (const float x = p->convertTo0to1 (v); std::abs (x - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (x); p->endChangeGesture(); }
}
SlotSetting PedalProcessor::slot (int s) const { const auto& sl = slots[(size_t) s]; return { typeOf (s), sl.on->load() > 0.5f, target (sl) }; }
void PedalProcessor::setSlot (int s, const SlotSetting& v)
{
    moveTo (apvts, id (s, "type"), (float) v.type); moveTo (apvts, id (s, "on"), v.on ? 1.0f : 0.0f);
    for (int k = 0; k < kKnobs; ++k) moveTo (apvts, id (s, "k" + String (k + 1)), v.controls.knob[k]);
    for (int k = 0; k < kSwitches; ++k) moveTo (apvts, id (s, sw (k)), v.controls.sw[k] ? 1.0f : 0.0f);
}
void PedalProcessor::putPedal (int s, int type)
{
    SlotSetting v; v.type = type; if (type > 0) v.controls = allPedals()[(size_t) type - 1].defaults;
    setSlot (s, v);
}
String PedalProcessor::boardName() const
{
    String n; for (int s = 0; s < config.slots; ++s) n << (slots[(size_t) s].on->load() > 0.5f ? typeOf (s) : 0) << " ";
    return n;
}
void PedalProcessor::choosePedal (int s, int type)
{
    if (type > 0 && typeOf (s) > 0 && slots[(size_t) s].on->load() > 0.5f) match.change ([this, s, type] { putPedal (s, type); });
    else { match.forget(); putPedal (s, type); }      // one more, or one less, on the board: that is meant to be heard
}
void PedalProcessor::setSlotPreset (int s, int i)
{
    auto v = slot (s); const auto& p = pedalPresets (v.type); if (! isPositiveAndBelow (i, (int) p.list.size())) return;
    match.forget(); const auto was = v.controls; v.controls = p.list[(size_t) i].controls;
    for (int k = lastingSwitches (v.type); k < kSwitches; ++k) v.controls.sw[k] = was.sw[k];
    setSlot (s, v);
}
int PedalProcessor::slotPreset (int s) const
{
    const auto v = slot (s); const auto& p = pedalPresets (v.type); if (v.type <= 0) return -1;
    const int knobs = (int) allPedals()[(size_t) v.type - 1].knobs.size(), sws = lastingSwitches (v.type);
    for (size_t i = 0; i < p.list.size(); ++i)
    {
        const auto& c = p.list[i].controls; bool same = true;
        for (int k = 0; k < knobs; ++k) same = same && (k == p.loud || std::abs (c.knob[k] - v.controls.knob[k]) < 0.011f);
        for (int k = 0; k < sws; ++k) same = same && c.sw[k] == v.controls.sw[k];
        if (same) return (int) i;
    }
    return -1;
}
void PedalProcessor::movePedal (int from, int to)
{
    std::vector<SlotSetting> v; for (int s = 0; s < config.slots; ++s) v.push_back (slot (s));
    const auto moved = v[(size_t) from]; v.erase (v.begin() + from); v.insert (v.begin() + to, moved);
    for (int s = 0; s < config.slots; ++s) setSlot (s, v[(size_t) s]);
}
void PedalProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return;
    match.forget(); program = i; const auto& v = config.presets[(size_t) i].slots;
    for (int s = 0; s < config.slots; ++s) setSlot (s, s < (int) v.size() ? v[(size_t) s] : SlotSetting {});
    moveTo (apvts, "output", config.presets[(size_t) i].output);
}

// ---------------------------------------------------------------- sound
PedalVoice::Controls PedalProcessor::target (const Slot& s) const
{
    PedalVoice::Controls c;
    for (int k = 0; k < kKnobs; ++k) c.knob[k] = s.knob[k] ? s.knob[k]->load() : 0.0f;
    for (int k = 0; k < kSwitches; ++k) c.sw[k] = s.sw[k] && s.sw[k]->load() > 0.5f;
    return c;
}

void PedalProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; const int maxBlock = jmax (samplesPerBlock, kChunk); int lat[2] {}; double rate[2] {};
    for (int q = 0; q < 2; ++q)
    {
        over[q] = std::make_unique<dsp::Oversampling<float>> ((size_t) 1, (size_t) order (q), dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        over[q]->initProcessing ((size_t) kChunk); lat[q] = roundToInt (over[q]->getLatencyInSamples()); rate[q] = sampleRate * (double) over[q]->getOversamplingFactor();
    }
    const int total = jmax (lat[0], lat[1]); for (int q = 0; q < 2; ++q) pad[q] = total - lat[q];

    // one of each kind finds its rest point; every slot gets a copy
    const int kinds = (int) allPedals().size(); std::vector<std::unique_ptr<PedalVoice>> proto[2]; for (auto& p : proto) p.resize ((size_t) kinds);
    zurra::allAtOnce (2 * kinds, [&] (int job)
    {
        const int q = job / kinds, k = job % kinds; if (config.fixed != 0 && config.fixed != k + 1) return;
        const auto& d = allPedals()[(size_t) k]; proto[q][(size_t) k] = d.make(); proto[q][(size_t) k]->prepare (rate[q], d.defaults);
    });
    for (int s = 0; s < config.slots; ++s)
    {
        auto& sl = slots[(size_t) s];
        for (int q = 0; q < 2; ++q) { sl.voice[q].clear(); for (auto& v : proto[q]) sl.voice[q].push_back (v ? v->clone() : nullptr); }
        sl.twice = std::make_unique<dsp::Oversampling<float>> ((size_t) 1, (size_t) 1, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); sl.twice->initProcessing ((size_t) (kChunk * 2));
        sl.loaded = typeOf (s); sl.now = target (sl); sl.gain = 0.0f;      // fades in from rest
    }
    lastQ = -1;
    for (auto* d : { &dryDelay, &padDelay }) d->prepare ({ sampleRate, (uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) total);
    for (auto* v : { &sIn, &sOut, &sWet }) v->reset (sampleRate, 0.02);
    sIn.setCurrentAndTargetValue (Decibels::decibelsToGain (pIn->load())); sOut.setCurrentAndTargetValue (Decibels::decibelsToGain (pOut->load()));
    bool any = false; for (auto& s : slots) any = any || (s.loaded > 0 && s.on->load() > 0.5f); sWet.setCurrentAndTargetValue (any ? 1.0f : 0.0f);
    match.prepare (sampleRate); gate.prepare (sampleRate); dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock); dry.setSize (1, maxBlock);
    setLatencySamples (total);
}

void PedalProcessor::runSlot (Slot& s, int index, int q, float* x, int n, double rate, float glide)
{
    const int wanted = typeOf (index); const bool on = wanted > 0 && wanted == s.loaded && s.on->load() > 0.5f;
    auto want = target (s);
    if (s.gain <= 0.0f)
    {
        if (wanted != s.loaded) s.loaded = wanted;                     // the old pedal is silent: the new one starts next time round
        if (! on) return;
        s.now = want; auto& v = *s.voice[voiceOf (s, q)][(size_t) s.loaded - 1]; v.set (s.now); v.reset(); s.twice->reset();
    }
    if (wanted == s.loaded) { for (int k = 0; k < kKnobs; ++k) { const float d = want.knob[k] - s.now.knob[k]; s.now.knob[k] = std::abs (d) < 0.002f ? want.knob[k] : s.now.knob[k] + glide * d; } for (int k = 0; k < kSwitches; ++k) s.now.sw[k] = want.sw[k]; }
    const int vq = voiceOf (s, q); auto& v = *s.voice[vq][(size_t) s.loaded - 1]; v.set (s.now);
    auto through = [&]
    {
        if (vq == q) { v.process (x, n); return; }
        float* chans[] = { x }; dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = s.twice->processSamplesUp (block); v.process (up.getChannelPointer (0), (int) up.getNumSamples()); s.twice->processSamplesDown (block);
    };
    if (on && s.gain >= 1.0f) { through(); turn[(size_t) index].store (v.turn()); return; }
    float before[kChunk * 4]; std::copy (x, x + n, before); through();
    const float step = (on ? 1.0f : -1.0f) / (0.012f * (float) rate);
    for (int i = 0; i < n; ++i) { s.gain = jlimit (0.0f, 1.0f, s.gain + step); x[i] = before[i] + s.gain * (x[i] - before[i]); }
}

void PedalProcessor::render (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples(), numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (num > mono.getNumSamples()) { mono.setSize (1, num); dry.setSize (1, num); }
    sIn.setTargetValue (Decibels::decibelsToGain (pIn->load())); sOut.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    gate.setThresholdDb (pGateThr->load()); const bool gateOn = pGateOn->load() > 0.5f;
    float* m = mono.getWritePointer (0); float* d = dry.getWritePointer (0); float pk = 0.0f;
    for (int i = 0; i < num; ++i)
    {
        float s = 0.0f; for (int c = 0; c < numIn; ++c) s += buffer.getReadPointer (c)[i];
        m[i] = numIn > 0 ? s / (float) numIn : 0.0f; pk = jmax (pk, std::abs (m[i]));
        dryDelay.pushSample (0, m[i]); d[i] = dryDelay.popSample (0);
    }
    if (autoSamplesLeft.load() > 0)
    {
        autoPeak.store (jmax (pk, autoPeak.load()));
        if (autoSamplesLeft.fetch_sub (num) <= num)
        {
            autoSamplesLeft.store (0);
            if (const float top = autoPeak.load(); top > 1.0e-4f) { autoResultDb.store (jlimit (-24.0f, 24.0f, -10.0f - Decibels::gainToDecibels (top))); autoReady.store (true); }
        }
    }
    const int q = isNonRealtime() ? 1 : 0; auto& os = *over[q];
    if (q != lastQ) { if (lastQ >= 0) { os.reset(); for (auto& s : slots) if (s.loaded > 0) { auto& v = *s.voice[voiceOf (s, q)][(size_t) s.loaded - 1]; v.set (s.now); v.reset(); s.twice->reset(); } } lastQ = q; padDelay.setDelay ((float) pad[q]); }
    const double rate = sr * (double) os.getOversamplingFactor(); const float glide = 1.0f - std::exp (-(float) kChunk / (0.02f * (float) sr));
    float inPeak = 0.0f; bool any = false;
    for (int start = 0; start < num; start += kChunk)
    {
        const int n = jmin (kChunk, num - start); float* x = m + start;
        for (int i = 0; i < n; ++i) { double v = x[i] * sIn.getNextValue(); inPeak = jmax (inPeak, (float) std::abs (v)); if (gateOn) v = gate.process (v); x[i] = (float) v; }
        float* chans[] = { x }; dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os.processSamplesUp (block); any = false;
        for (int s = 0; s < config.slots; ++s) { runSlot (slots[(size_t) s], s, q, up.getChannelPointer (0), (int) up.getNumSamples(), rate, glide); any = any || slots[(size_t) s].gain > 0.0f; }
        os.processSamplesDown (block);
        for (int i = 0; i < n; ++i) { padDelay.pushSample (0, x[i]); x[i] = padDelay.popSample (0); }
    }
    bool wanted = false; for (int s = 0; s < config.slots; ++s) wanted = wanted || (typeOf (s) > 0 && slots[(size_t) s].on->load() > 0.5f);
    sWet.setTargetValue (wanted || any ? 1.0f : 0.0f); match.begin (pOut->load(), wanted);
    float peak = 0.0f;
    for (int i = 0; i < num; ++i)
    {
        const float w = sWet.getNextValue(), y = (float) dcBlock.highPass (m[i]) * sOut.getNextValue(), o = w * y + (1.0f - w) * d[i];
        for (int c = 0; c < jmin (2, numOut); ++c) buffer.getWritePointer (c)[i] = o;
        peak = jmax (peak, std::abs (o)); match.push (d[i], o, o);
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, num);
    inLevel.store (inPeak); outLevel.store (peak);
}

void PedalProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr); state.setProperty ("program", program, nullptr); state.setProperty ("programName", getProgramName (program), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void PedalProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = ValueTree::fromXml (*xml); apvts.replaceState (state); match.forget();
            program = jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
            if (state.hasProperty ("programName")) { for (int i = 0; i < getNumPrograms(); ++i) if (getProgramName (i) == state.getProperty ("programName").toString()) { program = i; break; } }
            else if (config.fixed == 0 && program <= 6) program = program == 6 ? 0 : program + 1;      // saved when the empty board was the seventh
        }
}
AudioProcessorEditor* PedalProcessor::createEditor() { return new PedalEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PedalProcessor(); }
