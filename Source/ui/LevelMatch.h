#pragma once
// LevelMatch.h - a suite sounds as loud after changing amp, pedal or machine as it did before.
//
// The audio thread listens to the input and the output (K-weighted, in cells of 100 ms). When the model changes, what the
// old one gave for what went in is the target; while the new one plays, its volume knob is moved until it gives the same,
// and after a few seconds of playing it is left alone. Nothing is hidden: it is the knob on the screen that moves, and
// touching it ends the matching. Without anything playing it waits.
//
//   audio thread:    begin (volume in dB, does that volume act now);  push (in, left, right) ...;  end (gain reduction 0..1)
//   message thread:  change ([this] { ...set the model... });  forget() when something else changes the sound (a preset, A/B)
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <map>
#include "../dsp/Filters.h"

namespace suite
{

class LevelMatch : private juce::Timer
{
public:
    struct Setup
    {
        std::function<juce::String()> volume;     // id of the parameter that makes up the difference, in dB, now
        std::function<juce::String()> model;      // names what is playing now: what each one measured is remembered by it
        int skip = 1, first = 2, enough = 30;     // cells left out after a change, needed for the first move, and for the last
    };
    LevelMatch (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, Setup how) : proc (p), apvts (s), setup (std::move (how)) {}
    ~LevelMatch() override { stopTimer(); }

    bool isOn() const { return (bool) apvts.state.getProperty ("matchLevel", true); }
    void setOn (bool on) { apvts.state.setProperty ("matchLevel", on, nullptr); if (! on) pending = false; }
    bool isWorking() const { return pending; }

    // ---------------------------------------------------------------- audio thread
    void prepare (double fs)
    {
        span = juce::jmax (1, (int) (0.1 * fs)); blank(); volume.reset (fs, 0.03);
        for (auto& f : filters) { f[0].setHighShelf (fs, 1700.0, 4.0); f[1].setHighPass (fs, 38.0, 0.5); f[0].reset(); f[1].reset(); }
    }
    void begin (float volumeDb, bool acts)
    {
        volume.setTargetValue (juce::Decibels::decibelsToGain (volumeDb, -100.0f)); acting = acts; works = works && acts;
    }
    inline void push (float in, float l, float r)
    {
        auto weigh = [this] (int c, float x) { const double y = filters[(size_t) c][1].process (filters[(size_t) c][0].process (x)); return y * y; };
        const float g = std::max (1.0e-3f, volume.getNextValue()), high = std::max (std::abs (l), std::abs (r));      // it glides as the suites' own do
        const double out = 0.5 * (weigh (1, l) + weigh (2, r));
        eIn += weigh (0, in); eOut += out; ePlain += out / (g * g); top = std::max (top, high); topPlain = std::max (topPlain, high / g);
        if (++count >= span) close();
    }
    void end (float reduction) { held = std::max (held, reduction); }

    // ---------------------------------------------------------------- message thread
    template <typename Fn> void change (Fn&& setModel)
    {
        const bool ready = listen(); const auto before = setup.volume();
        ++epoch; setModel();
        pending = ready && isOn();
        if (! pending) return;
        start = written.load() + (unsigned) setup.skip + 1;      // + 1: the cell that is half way
        id = setup.volume(); name = setup.model(); left = read();
        if (const auto m = known.find (name); m != known.end()) move (target - m->second);      // heard before: a good first guess
        else if (id == before && left > 0.0f) move (0.0f);      // not with what a quiet one needed: up from here if it has to
        began = read(); startTimer (100);
    }
    void forget() { ++epoch; pending = false; kept = false; }

    void poll()       // ten times a second; the tests call it themselves
    {
        if (! pending) { stopTimer(); return; }
        if (proc.isNonRealtime()) return;
        if (! isOn() || std::abs (read() - left) > 0.05f) { pending = false; kept = false; return; }      // somebody moved the volume: it is theirs
        auto sum = gather (start, setup.enough + kWake, true);
        if (sum.cells < setup.first) return;
        const bool last = sum.cells >= setup.enough + kWake; if (last) sum = gather (0, setup.enough, true);      // without its first second: some circuits take that long to settle
        const float gives = ratio (sum); known[name] = gives;
        const float most = juce::Decibels::gainToDecibels (std::max (1.0f, targetPeak) / std::max (1.0e-6f, sum.peak));      // never into the limiter to get there
        const float early = sum.cells < 12 ? began + 6.0f : 100.0f;      // down at once, but not far up on so little: some models wake up slowly
        const float want = std::min ({ target - gives, most, early });
        if (std::abs (want - read()) > (last ? 0.05f : 0.3f)) move (want);
        if (last) { untouched = settings(); pending = false; kept = true; }
    }

private:
    struct Cell { std::atomic<float> in { 0 }, out { 0 }, peak { 0 }, plain { 0 }, plainPeak { 0 };      // plain: as if the volume were at 0 dB
        std::atomic<int> epoch { -1 }; std::atomic<bool> works { false }; };
    struct Sum { double in = 0, out = 0; float peak = 0; int cells = 0; };
    static constexpr unsigned kCells = 128;
    static constexpr int kWake = 10;
    static constexpr double kQuiet = 1.0e-6;     // -60 dBFS: nobody is playing

    void timerCallback() override { poll(); }
    void blank() { eIn = eOut = ePlain = 0.0; top = topPlain = held = 0.0f; works = acting; born = epoch.load(); count = 0; }
    void close()
    {
        const unsigned w = written.load (std::memory_order_relaxed); auto& c = cells[w % kCells];
        c.in = (float) (eIn / span); c.out = (float) (eOut / span); c.peak = top; c.plain = (float) (ePlain / span); c.plainPeak = topPlain / (1.0f - std::min (0.99f, held)); c.works = works;
        c.epoch = born == epoch.load() ? born : -1;
        written.store (w + 1, std::memory_order_release); blank();
    }

    // the cells with somebody playing: the first `most` of them from `from` on, or the last ones (from 0). As they were heard, or plain
    Sum gather (unsigned from, int most, bool plain) const
    {
        Sum s; const unsigned w = written.load (std::memory_order_acquire); const int now = epoch.load();
        const unsigned oldest = w > kCells - 4 ? w - (kCells - 4) : 0; const bool last = from == 0; if ((int) (from - oldest) < 0) from = oldest;
        for (unsigned k = 0; (int) (w - from - k) > 0 && s.cells < most; ++k)
        {
            const auto& c = cells[(last ? w - 1 - k : from + k) % kCells];
            if (c.epoch != now || c.in < kQuiet || (plain && ! c.works)) continue;
            s.in += c.in; s.out += plain ? c.plain : c.out; s.peak = std::max (s.peak, (plain ? c.plainPeak : c.peak).load()); ++s.cells;
        }
        return s;
    }
    static float ratio (const Sum& s) { return (float) (10.0 * std::log10 (std::max (1.0e-12, s.out) / std::max (1.0e-12, s.in))); }

    // what is playing now becomes the target. While the last change is still being matched, its target stays: going fast through the list compares with the first
    bool listen()
    {
        if (pending) return true;
        const auto heard = gather (0, setup.enough, false);      // as much as the new one will be heard
        if (heard.cells < 5) return kept && settings() == untouched;
        if (const auto plain = gather (0, setup.enough, true); plain.cells >= 5) known[setup.model()] = ratio (plain);
        const float now = ratio (heard);
        if (kept && settings() == untouched) return true;      // nobody has touched a knob since: the same target, no drifting away change by change
        target = now; targetPeak = heard.peak;
        return true;
    }
    size_t settings() const { size_t h = 17; for (auto* p : proc.getParameters()) h = h * 31 + std::hash<float>() (p->getValue()); return h; }
    float read() const { return apvts.getRawParameterValue (id)->load(); }
    void move (float db)
    {
        auto* p = apvts.getParameter (id); const auto& range = p->getNormalisableRange();
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (range.start, range.end, db))); p->endChangeGesture(); left = read();
    }

    juce::AudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    const Setup setup;

    std::array<Cell, kCells> cells;
    std::atomic<unsigned> written { 0 };
    std::atomic<int> epoch { 0 };
    std::atomic<bool> pending { false }, kept { false };      // matching now; the target of the last matching still holds

    // audio thread
    std::array<std::array<decade::Biquad, 2>, 3> filters;
    double eIn = 0, eOut = 0, ePlain = 0; float top = 0, topPlain = 0, held = 0; juce::SmoothedValue<float> volume { 1.0f }; int span = 4800, count = 0, born = 0; bool acting = true, works = true;

    // message thread
    std::map<juce::String, float> known;      // dB each model gives with its volume at 0
    juce::String id, name; float target = 0, targetPeak = 1, left = 0, began = 0; unsigned start = 0; size_t untouched = 0;      // began: where the volume was
};

} // namespace suite
