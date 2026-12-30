#pragma once
// Bank.h - sixteen patterns of steps for a synth of the house, with what a window and a DAW need of them. First in CU4SIT0N3;
// 2VC0 and CH1CL3 have the same inside their processors. The steps are those of acidbox/Sequencer.h, here two octaves each way.
//   message thread:  get, set, randomise, mutate, text (for the state and A / B), exportMidi
//   audio thread:    refresh() at the start of a block, then live
#include <juce_audio_basics/juce_audio_basics.h>
#include "../acidbox/Sequencer.h"

namespace steps
{
class Bank
{
public:
    acid::Pattern get (int i) const { const juce::SpinLock::ScopedLockType l (lock); return bank[(size_t) i]; }
    void set (int i, const acid::Pattern& p) { { const juce::SpinLock::ScopedLockType l (lock); bank[(size_t) i] = p; } ++version; }
    std::atomic<int> version { 0 };
    void randomise (int i, const acid::Dice& d) { auto p = get (i); acid::randomise (p, juce::Random::getSystemRandom(), d); set (i, p); }
    void mutate (int i, const acid::Dice& d) { auto p = get (i); acid::mutate (p, juce::Random::getSystemRandom(), d); set (i, p); }

    juce::String text() const { juce::StringArray t; for (int i = 0; i < acid::kPatterns; ++i) t.add (get (i).toText()); return t.joinIntoString ("|"); }
    void fromText (const juce::String& text)
    {
        const auto t = juce::StringArray::fromTokens (text, "|", ""); if (t.size() != acid::kPatterns) return;
        for (int i = 0; i < acid::kPatterns; ++i)
        {
            auto p = acid::Pattern::fromText (t[i]); const auto s = juce::StringArray::fromTokens (t[i], " ", "");
            for (int k = 1; k < s.size() && k <= acid::kSteps; ++k) if (const auto v = juce::StringArray::fromTokens (s[k], ",", ""); v.size() >= 6) p.steps[(size_t) k - 1].octave = (juce::int8) juce::jlimit (-2, 2, v[2].getIntValue());
            set (i, p);
        }
    }
    static acid::Pattern written (const char* text)      // as acid's, with '' for two octaves up
    {
        auto p = acid::Pattern::parse (text); auto t = juce::StringArray::fromTokens (text, " ", ""); t.removeEmptyStrings();
        for (int i = 0; i < p.length; ++i) if (t[i].contains ("''")) p.steps[(size_t) i].octave = 2;
        return p;
    }
    static juce::String name (int i) { return juce::String (i < 8 ? "A" : "B") + juce::String (i % 8 + 1); }
    // the pattern as a .mid in the temporary folder, to drag out. Its C is the note 48
    juce::File exportMidi (int i, const juce::String& plugin, double stepBeats, double gate) const
    {
        const auto p = get (i); juce::MidiMessageSequence seq; const double step = 480.0 * stepBeats;
        for (int n = 0; n < p.length; ++n)
        {
            const auto& s = p.steps[(size_t) n]; if (s.kind != acid::Step::play) continue;
            int end = n + 1; while (end < p.length && p.steps[(size_t) end].kind == acid::Step::tie) ++end;
            const bool slides = p.steps[(size_t) end - 1].slide; const double hit = step / s.hits;
            for (int h = 0; h < s.hits; ++h)
            {
                const double on = n * step + h * hit; double off = on + hit * gate;
                if (h == s.hits - 1) off = slides ? end * step + step * 0.1 : end * step - (1.0 - gate) * (end > n + 1 ? step : hit);      // a slide overlaps the next one: legato
                const int key = juce::jlimit (0, 127, 48 + s.pitch()); seq.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) (s.accent ? 120 : 80)), on); seq.addEvent (juce::MidiMessage::noteOff (1, key), off);
            }
        }
        seq.sort(); seq.updateMatchedPairs(); seq.addEvent (juce::MidiMessage::endOfTrack(), p.length * step);
        juce::MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (seq);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (plugin + " " + name (i) + ".mid"); file.deleteFile();
        if (juce::FileOutputStream o (file); o.openedOk()) f.writeTo (o);
        return file;
    }

    // ---- audio thread
    void refresh() { if (const int v = version.load(); v != liveVersion) { const juce::SpinLock::ScopedTryLockType l (lock); if (l.isLocked()) { live = bank; liveVersion = v; } } }
    std::array<acid::Pattern, acid::kPatterns> live;
    std::atomic<int> nowStep { -1 }, nowPattern { 0 }; std::atomic<bool> running { false };      // for the grid
private:
    std::array<acid::Pattern, acid::kPatterns> bank; mutable juce::SpinLock lock; int liveVersion = -1;
};
}
