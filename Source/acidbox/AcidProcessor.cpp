#include "AcidProcessor.h"
#include "AcidEditor.h"

using namespace juce;

namespace
{
constexpr float kMakeup = 2.0f;                                           // after everything: VOLUME at 0 leaves the bare box near the top
constexpr double kOut = 0.30;                                             // the box's volts to full scale
const double kLfoBeats[] { 16, 8, 4, 2, 1, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };       // one whole turn
const double kRateBeats[] { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };      // 1/8 1/8T 1/16 1/16T 1/32

using Values = std::vector<std::pair<const char*, float>>;
struct Preset { const char* name; Values values; std::vector<fx::PedalRow::On> pedals {}; std::vector<int> order {}; };
const Values& rest()        // the box as it left the factory, and everything else asleep
{
    static const Values v { { "wave", 0 }, { "tune", 0 }, { "cutoff", 5 }, { "reso", 6 }, { "envmod", 5 }, { "decay", 4 }, { "accent", 6 }, { "volume", 0 },
        { "sub", 0 }, { "suboct", 0 }, { "push", 0 }, { "scream", 0 }, { "range", 0 }, { "fm", 0 }, { "lfo", 0 }, { "lforate", 2 }, { "attack", 0 }, { "track", 0 }, { "accdecay", 0 }, { "slide", 22 },
        { "drvtype", 0 }, { "drive", 4 }, { "drvtone", 5 }, { "echosync", 3 } };
    return v;
}
const std::vector<Preset>& presets()
{
    using namespace fx;
    static const std::vector<Preset> p {
        { "Straight From The Box", {} },
        { "Square Deal", { { "volume", 5 }, { "wave", 1 }, { "cutoff", 5.5f }, { "reso", 7 }, { "envmod", 4.5f } } },
        { "Chewing Gum", { { "cutoff", 4 }, { "reso", 9 }, { "envmod", 7 }, { "decay", 3 }, { "accent", 8 } } },
        { "Warehouse 1988", { { "cutoff", 3 }, { "reso", 9.5f }, { "envmod", 6.5f }, { "decay", 5 }, { "accent", 9 } }, { { champ, { 6, 4.5f, 5 } }, { surf, { 5, 3, 5 }, { 0 } } } },
        { "Rubber Sole", { { "volume", -3.5f }, { "wave", 1 }, { "cutoff", 2 }, { "reso", 4 }, { "envmod", 4 }, { "decay", 2 }, { "sub", 5 } } },
        { "Pink Rat", { { "volume", 2 }, { "cutoff", 4 }, { "reso", 8 }, { "envmod", 6 } }, { { rat, { 5, 4, 3.5f } } } },
        { "Bigfoot At The Rave", { { "volume", -3 }, { "cutoff", 3.5f }, { "reso", 7 }, { "envmod", 6 }, { "sub", 3 } }, { { foot, { 3, 7, 10 } } } },
        { "Chainsaw Disco", { { "volume", 3.5f }, { "wave", 1 }, { "cutoff", 4.5f }, { "reso", 8 }, { "envmod", 5 } }, { { saw, { 3.5f, 7, 5, 6 } }, { champ, { 6, 3, 4 } } } },
        { "Tacones", { { "volume", 1.5f }, { "cutoff", 4 }, { "reso", 8.5f }, { "envmod", 7 }, { "decay", 2.5f }, { "accent", 8 } }, { { beat, { 7, 4 } } } },
        { "Low Rent", { { "volume", -4.5f }, { "cutoff", 1.5f }, { "reso", 3 }, { "envmod", 3 }, { "decay", 3 }, { "sub", 8 }, { "push", 3 } } },
        { "Two Floors Down", { { "wave", 1 }, { "cutoff", 3 }, { "reso", 7 }, { "envmod", 5 }, { "sub", 7 }, { "suboct", 1 }, { "drvtype", 1 }, { "drive", 3 } } },
        { "Kettle", { { "volume", -5.5f }, { "cutoff", 5 }, { "reso", 10 }, { "envmod", 6 }, { "decay", 6 }, { "scream", 7 }, { "range", 3 } }, { { surf, { 5, 4, 5 }, { 0 } } } },
        { "Punk Haircut", { { "volume", -6 }, { "cutoff", 5 }, { "reso", 9 }, { "envmod", 7 }, { "accent", 10 }, { "push", 7 }, { "scream", 4 }, { "drvtype", 1 }, { "drive", 4 } }, { { rat, { 7, 3.5f, 3 }, { 0 } } } },
        { "Metal Mouth", { { "volume", -0.5f }, { "cutoff", 5 }, { "reso", 7 }, { "envmod", 5 }, { "fm", 6 }, { "range", 5 }, { "drvtype", 1 }, { "drive", 4 }, { "drvtone", 6 } } },
        { "My Dear Acid", { { "volume", -0.5f }, { "cutoff", 4.5f }, { "reso", 7 }, { "envmod", 6 }, { "drvtype", 1 }, { "drive", 3 } }, { { lover, { 7, 7, 2.5f } } } },
        { "Tide Comes In", { { "volume", 5 }, { "wave", 1 }, { "cutoff", 6 }, { "reso", 5 }, { "envmod", 4 } }, { { tide, { 9, 2, 5 } }, { champ, { 6, 5, 5 } } } },
        { "Slow Chew", { { "volume", 5 }, { "cutoff", 2.5f }, { "reso", 8 }, { "envmod", 8 }, { "decay", 9 }, { "attack", 30 }, { "slide", 90 } }, { { tide, { 7, 1, 5 } }, { champ, { 8, 6, 6 } }, { surf, { 6, 6, 5 }, { 0 } } } },
        { "Echo Eats The Fuzz", { { "volume", -3 }, { "cutoff", 3 }, { "reso", 8 }, { "envmod", 7 } }, { { champ, { 6, 6, 6 } }, { foot, { 3, 6, 10 } } }, { champ, foot, rat, saw, beat, lover, tide, surf } },
        { "Stuck To The Floor", { { "volume", 3 }, { "cutoff", 3 }, { "reso", 8 }, { "envmod", 6 }, { "sub", 5 }, { "push", 5 } }, { { beat, { 9, 4 } }, { lover, { 5, 6, 1.5f } }, { champ, { 6, 5, 5 } }, { surf, { 5, 3, 4 }, { 0 } } } },
        { "Seasick In Ibiza", { { "volume", 2 }, { "cutoff", 4 }, { "reso", 8 }, { "envmod", 4 }, { "lfo", 6 }, { "lforate", 1 }, { "slide", 120 } }, { { champ, { 6, 4, 4 } } } },
        { "Wah For Nothing", { { "volume", -3.5f }, { "wave", 1 }, { "cutoff", 4 }, { "reso", 8 }, { "envmod", 3 }, { "lfo", 7 }, { "lforate", 7 }, { "drvtype", 2 }, { "drive", 4 } } },
        { "Fuzzy Slippers", { { "volume", -4.5f }, { "cutoff", 3.5f }, { "reso", 7 }, { "envmod", 6 }, { "drvtype", 3 }, { "drive", 6 }, { "drvtone", 4.5f } } },
        { "Origami", { { "volume", -4 }, { "cutoff", 3 }, { "reso", 7 }, { "envmod", 7 }, { "drvtype", 4 }, { "drive", 5 }, { "drvtone", 5.5f } } },
    };
    return p;
}
}

AudioProcessorValueTreeState::ParameterLayout AcidProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto unit = [&] (const char* id, const char* name, float lo, float hi, float centre, float def, const char* u, int decimals)
    {
        NormalisableRange<float> r (lo, hi, 0.0f); if (centre > lo) r.setSkewForCentre (centre); const String s (u);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel (s).withStringFromValueFunction ([s, decimals] (float v, int) { return ((s == "dB" || s == "st") && v > 0 ? "+" : "") + String (v, decimals) + " " + s; })));
    };
    // ---- the box
    choice ("wave", "Waveform", { "Saw", "Square" }, 0);
    unit ("tune", "Tuning", -7.0f, 7.0f, 0, 0.0f, "st", 2);
    knob ("cutoff", "Cut Off Freq", 5); knob ("reso", "Resonance", 6); knob ("envmod", "Env Mod", 5); knob ("decay", "Decay", 4); knob ("accent", "Accent", 6);
    unit ("volume", "Volume", -40.0f, 12.0f, 0, 0.0f, "dB", 1);
    // ---- steroids
    knob ("sub", "Sub", 0); choice ("suboct", "Sub Octave", { "-1", "-2" }, 0);
    knob ("push", "Push", 0); knob ("scream", "Scream", 0); knob ("range", "Range", 0); knob ("fm", "Filter FM", 0); knob ("lfo", "Filter LFO", 0); choice ("lforate", "Filter LFO Rate", { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2);
    unit ("attack", "Attack", 0.0f, 300.0f, 40.0f, 0.0f, "ms", 1); knob ("track", "Key Tracking", 0); knob ("accdecay", "Accent Decay", 0); unit ("slide", "Slide Time", 5.0f, 1000.0f, 80.0f, 22.0f, "ms", 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "unit", 1 }, "Serial Number", 0, 999, 0));       // 0: the machine of the service notes
    // ---- sequencer
    choice ("mode", "Mode", { "Keys", "Sequencer" }, 1); onoff ("run", "Run", false); onoff ("sync", "Host Sync", true);
    unit ("tempo", "Tempo", 40.0f, 300.0f, 0, 125.0f, "bpm", 1);
    choice ("rate", "Step", { "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2);
    unit ("swing", "Swing", 0.0f, 60.0f, 0, 0.0f, "%", 0); unit ("gate", "Gate", 10.0f, 95.0f, 0, 50.0f, "%", 0);
    StringArray names; for (int i = 0; i < acid::kPatterns; ++i) names.add ((i < 8 ? "A" : "B") + String (i % 8 + 1));
    choice ("pattern", "Pattern", names, 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "chain", 1 }, "Chain", 1, 8, 1));
    StringArray sc; for (auto& s : acid::scales()) sc.add (s.name);
    choice ("scale", "Random Scale", sc, 0); knob ("density", "Random Density", 7.5f); knob ("rndacc", "Random Accents", 3.5f); knob ("rndslide", "Random Slides", 3);
    // ---- its own distortion and the pedals
    choice ("drvtype", "Distortion", { "Off", "Soft", "Hard", "Fuzz", "Fold" }, 0); knob ("drive", "Drive", 4); knob ("drvtone", "Drive Tone", 5);
    fx::PedalRow::addParameters (p);
    // ---- ADVANCED
    onoff ("limiton", "Limiter", true);
    NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

AcidProcessor::AcidProcessor()
    : PluginBase (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "PARAMS", createLayout())
{
    pWave = P ("wave"); pTune = P ("tune"); pCut = P ("cutoff"); pRes = P ("reso"); pEnv = P ("envmod"); pDec = P ("decay"); pAcc = P ("accent"); pVol = P ("volume");
    pSub = P ("sub"); pSubOct = P ("suboct"); pPush = P ("push"); pScream = P ("scream"); pRange = P ("range"); pFm = P ("fm"); pLfo = P ("lfo"); pLfoRate = P ("lforate"); pUnit = P ("unit"); pAtt = P ("attack"); pTrack = P ("track"); pAccDec = P ("accdecay"); pSlide = P ("slide");
    pMode = P ("mode"); pRun = P ("run"); pSync = P ("sync"); pTempo = P ("tempo"); pRate = P ("rate"); pSwing = P ("swing"); pGate = P ("gate"); pPattern = P ("pattern"); pChain = P ("chain");
    pDrvType = P ("drvtype"); pDrive = P ("drive"); pDrvTone = P ("drvtone"); pLimit = P ("limiton");
    adv.bind (apvts); held.reserve (32);
    for (int i = 0; i < acid::kPatterns; ++i) bank[(size_t) i] = acid::Pattern::parse (acid::factory()[(size_t) i]);
    live = bank;
    row.bind (apvts, *this);
    compare.save = [this] (ValueTree& t) { t.setProperty ("bank", bankText(), nullptr); t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", program, nullptr); };
    compare.load = [this] (const ValueTree& t) { bankFrom (t["bank"].toString()); row.orderFrom (t["order"].toString()); program = t.getProperty ("program", 0); };
    compare.leave = [] (const String& id) { return id == "run"; };       // A / B while it plays
}

// ------------------------------------------------------------------ programs, patterns and state
int AcidProcessor::getNumPrograms() { return (int) presets().size(); }
const String AcidProcessor::getProgramName (int i) { return isPositiveAndBelow (i, getNumPrograms()) ? presets()[(size_t) i].name : ""; }
void AcidProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return;
    program = i; auto put = [this] (const Values& v) { for (auto& [id, x] : v) if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (x)); };
    auto v = rest();
    for (auto& [id, x] : presets()[(size_t) i].values) for (auto& [id2, x2] : v) if (std::strcmp (id, id2) == 0) x2 = x;
    put (v);
    row.apply (presets()[(size_t) i].pedals, presets()[(size_t) i].order);
}

void AcidProcessor::setPattern (int i, const acid::Pattern& p)
{
    { const SpinLock::ScopedLockType l (bankLock); bank[(size_t) i] = p; }
    ++bankVersion; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
acid::Dice AcidProcessor::dice() const
{
    auto v = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    return { (int) v ("scale"), v ("density") / 10.0, v ("rndacc") / 10.0, v ("rndslide") / 10.0 };
}
void AcidProcessor::randomise() { auto p = pattern (chosen()); acid::randomise (p, Random::getSystemRandom(), dice()); setPattern (chosen(), p); }
void AcidProcessor::mutate() { auto p = pattern (chosen()); acid::mutate (p, Random::getSystemRandom(), dice()); setPattern (chosen(), p); }

String AcidProcessor::bankText() const { StringArray t; for (int i = 0; i < acid::kPatterns; ++i) t.add (pattern (i).toText()); return t.joinIntoString ("|"); }
void AcidProcessor::bankFrom (const String& text)
{
    auto t = StringArray::fromTokens (text, "|", ""); if (t.size() != acid::kPatterns) return;
    { const SpinLock::ScopedLockType l (bankLock); for (int i = 0; i < acid::kPatterns; ++i) bank[(size_t) i] = acid::Pattern::fromText (t[i]); }
    ++bankVersion;
}
void AcidProcessor::getStateInformation (MemoryBlock& mb)
{
    auto s = apvts.copyState(); s.setProperty ("stateVersion", zurra::kStateVersion, nullptr); s.setProperty ("program", program, nullptr); s.setProperty ("bank", bankText(), nullptr); s.setProperty ("order", row.orderText(), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, mb);
}
void AcidProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType()))
    { auto s = ValueTree::fromXml (*xml); apvts.replaceState (s); program = s.getProperty ("program", 0); bankFrom (s["bank"].toString()); row.orderFrom (s["order"].toString()); }
}

File AcidProcessor::exportMidi (int i) const
{
    const auto p = pattern (i); MidiMessageSequence seq; const double step = 480.0 * kRateBeats[(int) pRate->load()], gate = 0.01 * pGate->load();
    for (int n = 0; n < p.length; ++n)
    {
        const auto& s = p.steps[(size_t) n]; if (s.kind != acid::Step::play) continue;
        int end = n + 1; while (end < p.length && p.steps[(size_t) end].kind == acid::Step::tie) ++end;
        const auto& last = p.steps[(size_t) end - 1]; const double hit = step / s.hits;
        for (int h = 0; h < s.hits; ++h)
        {
            const double on = n * step + h * hit; double off = on + hit * gate;
            if (h == s.hits - 1) off = last.slide || s.slide ? end * step + step * 0.1 : end * step - (1.0 - gate) * (end > n + 1 ? step : hit);      // a slide overlaps the next one, as KEYS mode reads it
            const int key = jlimit (0, 127, 36 + s.pitch()); seq.addEvent (MidiMessage::noteOn (1, key, (uint8) (s.accent ? 120 : 80)), on); seq.addEvent (MidiMessage::noteOff (1, key), off);
        }
    }
    seq.sort(); seq.updateMatchedPairs(); seq.addEvent (MidiMessage::endOfTrack(), p.length * step);
    MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (seq);
    auto file = File::getSpecialLocation (File::tempDirectory).getChildFile ("CH1CL3 " + String (i < 8 ? "A" : "B") + String (i % 8 + 1) + ".mid"); file.deleteFile();
    if (FileOutputStream o (file); o.openedOk()) f.writeTo (o);
    return file;
}

// what the audio thread asked for
void AcidProcessor::handleAsyncUpdate()
{
    auto put = [this] (const char* id, float v) { auto* q = apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); };
    if (stopRun.exchange (false)) { put ("run", 0.0f); runHeld = false; }
    if (const int n = askedByKey.load(); n >= 0) { put ("pattern", (float) n); int same = n; askedByKey.compare_exchange_strong (same, -1); }
}

// ------------------------------------------------------------------ audio
bool AcidProcessor::isBusesLayoutSupported (const BusesLayout& l) const { return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono(); }

void AcidProcessor::prepareDsp (double rate, int)
{
    sr = rate; 
    os = std::make_unique<dsp::Oversampling<float>> (1, kOrder, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); os->initProcessing (kChunk);
    osRate = rate * (double) os->getOversamplingFactor(); box.prepare (osRate); own.prepare (osRate);
    row.prepare (osRate);
    driveGain = 0.0f; ownType = 0; heard = -1; hostWas = false; runHeld = false; lastPattern = wanted = (int) pPattern->load(); lfoBeat = 0.0;
    adv.prepare (rate); mono.setSize (1, kChunk); sVol.reset (rate, 0.03); sVol.setCurrentAndTargetValue (Decibels::decibelsToGain (pVol->load(), -40.0f));
    held.clear(); lastCount = -1; freeBeat = 0.0; offIn = hitIn = -1.0; hitsLeft = 0; prevSlide = wasRunning = false; root = 36; keyboard.reset();
    setLatencySamples (roundToInt (os->getLatencyInSamples()) + adv.latency());
}

void AcidProcessor::keyOn (int note, float vel)
{
    held.erase (std::remove (held.begin(), held.end(), note), held.end()); const bool legato = ! held.empty(); if (held.size() < 32) held.push_back (note);
    if (wasSeq && note >= kPatternKeys && note < kPatternKeys + acid::kPatterns) { held.pop_back(); wanted = note - kPatternKeys; askedByKey = wanted; triggerAsyncUpdate(); }
    else if (wasSeq) root = note; else box.noteOn (note, vel >= 0.78f, legato);
}
void AcidProcessor::keyOff (int note)
{
    const bool top = ! held.empty() && held.back() == note; held.erase (std::remove (held.begin(), held.end(), note), held.end());
    if (wasSeq || ! top) return;
    if (held.empty()) box.noteOff(); else box.noteOn (held.back(), false, true);
}
void AcidProcessor::handle (const MidiMessage& m)
{
    if (m.isNoteOn()) keyOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) keyOff (m.getNoteNumber());
    else if (m.isPitchWheel()) box.setBend (2.0 * (m.getPitchWheelValue() - 8192) / 8192.0);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { held.clear(); box.noteOff(); }
}

int AcidProcessor::chainLength() const { int n = 0; for (int i = 0, c = (int) pChain->load(); i < c; ++i) n += live[(size_t) ((playing + i) % acid::kPatterns)].length; return n; }
acid::Step AcidProcessor::stepAt (int64 count, int& pat, int& index) const
{
    const int64 total = jmax (1, chainLength()); int64 at = (count - cycleStart) % total; if (at < 0) at += total;
    pat = playing; while (at >= live[(size_t) pat].length) { at -= live[(size_t) pat].length; pat = (pat + 1) % acid::kPatterns; }
    index = (int) at; return live[(size_t) pat].steps[(size_t) at];
}

void AcidProcessor::hit()
{
    box.noteOn (jlimit (0, 127, root + current.pitch()), current.accent, prevSlide); prevSlide = false;
    offIn = hitGap * 0.01 * pGate->load();
}

void AcidProcessor::tick (int64 count)
{
    const int want = wanted; int pat = 0, index = 0;
    if (count != lastCount + 1) { playing = want; cycleStart = 0; }                                  // it starts, or the song jumped
    else if (const int64 total = jmax (1, chainLength()); (count - cycleStart) % total == 0) { playing = want; cycleStart = count; }      // another pattern waits for the end of this one
    else if (want != playing && (count - cycleStart) % total == 1) playing = want;                    // but a change drawn on the bar line may come a hair late: it still goes in
    lastCount = count;
    const auto s = stepAt (count, pat, index); int p2 = 0, i2 = 0; const auto next = stepAt (count + 1, p2, i2);
    nowStep.store (index); nowPattern.store (pat); hitsLeft = 0; hitIn = -1.0;
    const bool holds = next.kind == acid::Step::tie;
    if (s.kind == acid::Step::tie)
    {
        prevSlide = box.isOn() && s.slide; offIn = holds || s.slide || ! box.isOn() ? -1.0 : stepSamples * 0.01 * pGate->load(); return;
    }
    if (s.kind == acid::Step::rest || rng.nextInt (10) >= s.chance) { box.noteOff(); prevSlide = false; offIn = -1.0; return; }
    current = s; hitGap = stepSamples / s.hits; hitsLeft = s.hits - 1; hit();
    if (hitsLeft > 0) hitIn = hitGap; else if (s.slide || holds) offIn = -1.0;
    prevSlide = s.slide;
}

// it comes in and goes out in 10 ms, also between one kind and another, and with the first bit of DRIVE
void AcidProcessor::drivePart (float* x, int n)
{
    const int type = (int) pDrvType->load(); if (driveGain <= 0.0f && type > 0) ownType = type;
    const float amt = pDrive->load(), want = type > 0 && type == ownType ? jmin (1.0f, 2.0f * amt) : 0.0f, step = (float) (1.0 / (0.01 * osRate));
    if (want <= 0.0f && driveGain <= 0.0f) return;
    own.set ((decade::AcidDrive::Type) (ownType - 1), 0.085 * amt, 0.1 * pDrvTone->load());
    for (int i = 0; i < n; ++i) { driveGain += jlimit (-step, step, want - driveGain); x[i] += driveGain * (0.75f * (float) own.process (x[i]) - x[i]); }
}

void AcidProcessor::render (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd; const int total = buffer.getNumSamples(), outs = getTotalNumOutputChannels();
    keyboard.processNextMidiBuffer (midi, 0, total, true);
    if (bankVersion.load() != liveVersion) { const SpinLock::ScopedTryLockType l (bankLock); if (l.isLocked()) { liveVersion = bankVersion.load(); live = bank; } }

    if (const int now = (int) pPattern->load(); now != lastPattern) { lastPattern = now; if (askedByKey.load() < 0) wanted = now; }      // automation, the window

    // ---- the clock
    const bool sync = pSync->load() > 0.5f, seq = pMode->load() > 0.5f; double bpm = pTempo->load(), ppq = 0.0; bool host = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    {
        const bool plays = pos->getIsPlaying(); if (hostWas && ! plays && pRun->load() > 0.5f) { runHeld = true; stopRun = true; triggerAsyncUpdate(); }      // the DAW stops, and so does RUN
        hostWas = plays; if (sync) { if (auto b = pos->getBpm()) bpm = jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) { ppq = *q; host = plays; } }
    }
    if (pRun->load() <= 0.5f) runHeld = false;
    const double beats = kRateBeats[(int) pRate->load()], perSample = bpm / 60.0 / sr, swing = 0.005 * pSwing->load(); stepSamples = beats / perSample;
    const bool runs = seq && (host || (pRun->load() > 0.5f && ! runHeld));
    if (seq != wasSeq) { box.noteOff(); held.clear(); wasSeq = seq; root = 36; }
    if (runs != wasRunning) { if (runs) { if (offIn > 0.0) box.noteOff(); offIn = -1.0; freeBeat = 0.0; lastCount = -2; } else { box.noteOff(); offIn = hitIn = -1.0; nowStep.store (-1); } prevSlide = false; wasRunning = runs; }
    running.store (runs);
    if (const int a = heard.exchange (-1); a >= 0 && seq && ! runs) { box.noteOn (a & 127, a > 127, false); offIn = 0.22 * sr; }

    // ---- the knobs
    decade::AcidBox::Params b; auto k = [] (std::atomic<float>* v) { return v->load() * 0.1; };
    b.square = pWave->load() > 0.5f; b.tune = pTune->load(); b.cutoff = k (pCut); b.reso = k (pRes); b.envMod = k (pEnv); b.decay = k (pDec); b.accent = k (pAcc);
    b.sub = k (pSub); b.subOct = 1 + (int) pSubOct->load(); b.push = k (pPush); b.scream = k (pScream); b.range = k (pRange); b.fm = k (pFm);
    b.attackMs = pAtt->load(); b.track = k (pTrack); b.accDecay = k (pAccDec); b.slideMs = pSlide->load(); box.setUnit ((int) pUnit->load()); const double lfoTurn = 1.0 / kLfoBeats[(int) pLfoRate->load()], lfoWant = k (pLfo);
    const int factor = (int) os->getOversamplingFactor();
    sVol.setTargetValue (pVol->load() <= -39.9f ? 0.0f : Decibels::decibelsToGain (pVol->load())); const bool limit = pLimit->load() > 0.5f; adv.update();

    auto it = midi.cbegin(); float peak = 0.0f;
    for (int start = 0; start < total; start += kChunk)
    {
        const int n = jmin (kChunk, total - start); auto* m = mono.getWritePointer (0); std::fill (m, m + n, 0.0f);
        const double glide = 1.0 - std::exp (-n / (0.006 * sr));
        auto near = [glide] (double& now, double want) { now = now < -100.0 ? want : now + glide * (want - now); };
        near (smooth.tune, b.tune); near (smooth.cutoff, b.cutoff); near (smooth.reso, b.reso); near (smooth.envMod, b.envMod); near (smooth.accent, b.accent); near (smooth.sub, b.sub); near (smooth.push, b.push); near (smooth.scream, b.scream); near (smooth.range, b.range); near (smooth.fm, b.fm); near (smooth.lfo, lfoWant); const double lfoDepth = 2.6 * smooth.lfo * (0.3 + 0.7 * smooth.lfo);
        auto q = smooth; q.square = b.square; q.decay = b.decay; q.subOct = b.subOct; q.attackMs = b.attackMs; q.track = b.track; q.accDecay = b.accDecay; q.slideMs = b.slideMs; box.set (q);
        float* one[] { m }; dsp::AudioBlock<float> block (one, 1, (size_t) n); auto up = os->processSamplesUp (block); float* u = up.getChannelPointer (0);
        for (int i = 0; i < n; ++i)
        {
            const int pos = start + i;
            for (; it != midi.cend() && (*it).samplePosition <= pos; ++it) handle ((*it).getMessage());
            if (! runs && offIn > 0.0 && (offIn -= 1.0) <= 0.0) { box.noteOff(); offIn = -1.0; }
            if (runs)
            {
                if (offIn > 0.0 && (offIn -= 1.0) <= 0.0) { box.noteOff(); offIn = -1.0; }
                if (hitIn > 0.0 && (hitIn -= 1.0) <= 0.0)
                {
                    const bool slides = current.slide; prevSlide = false; hit();
                    if (--hitsLeft > 0) hitIn = hitGap; else { hitIn = -1.0; if (slides) { offIn = -1.0; prevSlide = true; } }
                }
                const double beat = host ? ppq + pos * perSample : freeBeat; if (! host) freeBeat += perSample;
                const double at = beat / beats; const auto count = (int64) std::floor (at + 1.0e-9);
                if (count != lastCount && at - (double) count >= ((count & 1) ? swing : 0.0)) tick (count);
            }
            lfoBeat = host ? ppq + pos * perSample : runs ? freeBeat : lfoBeat + perSample; if (lfoDepth > 0.0) box.setLfo (lfoDepth * std::sin (MathConstants<double>::twoPi * std::fmod (lfoBeat * lfoTurn, 1.0))); else box.setLfo (0.0);
            for (int j = 0; j < factor; ++j) u[i * factor + j] = (float) (kOut * box.process());
        }
        drivePart (u, n * factor); row.process (u, n * factor, bpm);
        os->processSamplesDown (block);
        for (int i = 0; i < n; ++i)
        {
            const double v = m[i];
            const double g = kMakeup * sVol.getNextValue(); float fl = (float) (g * adv.cut (v, 0)), fr = (float) (g * adv.cut (v, 1)); adv.finish (fl, fr, limit, (float) v);
            if (outs >= 2) { buffer.setSample (0, start + i, fl); buffer.setSample (1, start + i, fr); } else if (outs == 1) buffer.setSample (0, start + i, 0.5f * (fl + fr));
            peak = jmax (peak, std::abs (fl), std::abs (fr));
        }
    }
    for (; it != midi.cend(); ++it) handle ((*it).getMessage());
    adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction()); envMeter.store ((float) box.envelope()); cutMeter.store ((float) box.cutoffHz());
}

AudioProcessorEditor* AcidProcessor::createEditor() { return new AcidEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AcidProcessor(); }
