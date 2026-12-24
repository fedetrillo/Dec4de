#include "PedalRow.h"
#include <algorithm>
#include <cmath>
#include "../dsp/ChampDelay.h"

using namespace juce;

namespace fx
{
static const double kEchoBeats[] { 0.0, 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5 };
static const double kSweepBeats[] { 0.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25 };       // one whole sweep, there and back

// Z4P4T34D0 without its treadle: the fuzz by itself
struct FuzzHalf : PedalVoice
{
    std::unique_ptr<PedalVoice> whole = allPedals()[(size_t) pedalDoubleBeat - 1].make();
    static Controls all (const Controls& k) { return { { 4.0f, k.knob[0], k.knob[1], 0.0f }, { true, false, k.sw[0], k.sw[1] } }; }
    std::unique_ptr<PedalVoice> clone() const override { auto c = std::make_unique<FuzzHalf>(); c->whole = whole->clone(); return c; }
    void prepare (double rate, const Controls& k) override { whole->prepare (rate, all (k)); }
    void reset() override { whole->reset(); }
    void set (const Controls& k) override { whole->set (all (k)); }
    void process (float* x, int n) override { whole->process (x, n); }
};

const std::vector<PedalDef>& pedals()
{
    static const std::vector<PedalDef> v = []
    {
        std::vector<PedalDef> p; for (auto id : { pedalRat, pedalBigFoot, pedalChainSaw, pedalDoubleBeat, pedalMistress, pedalTide, pedalChampion, pedalSolidSurf }) p.push_back (allPedals()[(size_t) id - 1]);
        // volumes at which each gives about what it gets from this synth
        p[rat].defaults.knob[2] = 3.5f; p[foot].defaults.knob[0] = 3.0f; p[saw].defaults.knob[0] = 3.5f;
        p[tide].defaults.knob[1] = 2.5f; p[champ].defaults = { { 6, 4, 5 }, {} }; p[surf].defaults = { { 5, 4, 5 }, { true } };
        auto& b = p[beat]; b.blurb = "Fuzz of the seventies"; b.knobs = { b.knobs[1], b.knobs[2] }; b.switches = { b.switches[2], b.switches[3] }; b.defaults = { { 7, 4 }, {} };
        b.make = [] () -> std::unique_ptr<PedalVoice> { return std::make_unique<FuzzHalf>(); };
        auto& l = b.look; l.panel = l.boardPanel = "beatbox_panel_jpg"; l.knobs = { { 200, 118, "beat_knob_jpg" }, { 360, 118, "beat_knob_jpg" } }; l.part = { 86, 0, 388, 700 };
        l.switches = { { { 244, 229, 72, 62 }, "beatbox_sine_jpg", true }, { { 244, 229, 72, 62 }, "beatbox_spikes_jpg", true } }; l.switchHit = { { 200, 216, 56, 48 }, { 304, 216, 56, 48 } }; l.levers[0].first = 0; l.levers[0].off = { 256, 190, 48, 90 };
        l.led = { { 370, 562, 32, 32 }, "beatbox_led_on_jpg", true }; l.foot = { 280, 578 };
        return p;
    }();
    return v;
}

float echoKnob (double seconds)
{
    static const std::vector<double> at = [] { std::vector<double> t; for (int i = 0; i <= 100; ++i) { decade::ChampDelay d; d.set ({ i / 100.0, 0.3, 0.5, false }); d.prepare (96000.0); t.push_back (d.seconds()); } return t; }();
    for (size_t i = 1; i < at.size(); ++i) if (at[i] >= seconds) return (float) (((double) i - 1.0 + (seconds - at[i - 1]) / std::max (1.0e-9, at[i] - at[i - 1])) / 10.0);
    return 10.0f;
}

// BucketFlanger: a triangle between 4.38 and 8.74 V, as steep as its pot and 16.5 u let it
float loverKnob (double seconds)
{
    const double ohms = seconds / (2.0 * 4.36 / 6.56 * 16.5e-6), pot = jlimit (0.0, 1.0, (ohms - 3.9e3) / 1.0e6);
    return (float) (10.0 * (1.0 - std::log (1.0 + 29.0 * pot) / std::log (30.0)));
}
// TidePhaser: measured from SPEED 0 to 10, every half
float tideKnob (double seconds)
{
    static constexpr double at[] { 7.5659, 6.0040, 4.7671, 3.7874, 3.0113, 2.3963, 1.9088, 1.5223, 1.2158, 0.9725, 0.7794, 0.6259, 0.5038, 0.4066, 0.3291, 0.2673, 0.2179, 0.1782, 0.1464, 0.1208, 0.1002 };
    if (seconds >= at[0]) return 0.0f;
    for (int i = 1; i < 21; ++i) if (seconds >= at[i]) return (float) (0.5 * (i - std::log (seconds / at[i]) / std::log (at[i - 1] / at[i])));
    return 10.0f;
}
const char* syncParam (int pedal) { return pedal == champ ? "echosync" : pedal == lover ? "loversync" : pedal == tide ? "tidesync" : nullptr; }

// ------------------------------------------------------------------ parameters, order and presets
void PedalRow::addParameters (std::vector<std::unique_ptr<RangedAudioParameter>>& p)
{
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "echosync", 1 }, "Echo Sync", StringArray { "Free", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8" }, 3));
    for (auto& [id, name] : { std::pair { "loversync", "Flanger Sync" }, std::pair { "tidesync", "Phaser Sync" } }) p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, StringArray { "Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" }, 0));
    auto label = [] (const char* t) { return String::fromUTF8 (t).upToFirstOccurrenceOf (":", false, false); };
    auto onoff = [&p] (const String& id, const String& name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    for (int i = 0; i < kPedals; ++i)
    {
        const auto& d = pedals()[(size_t) i]; const String n = String::fromUTF8 (d.name) + " "; onoff (slotParam (i, "on"), n + "On", false);
        for (size_t k = 0; k < d.knobs.size(); ++k) p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { slotParam (i, "k" + String (k + 1)), 1 }, n + label (d.knobs[k]), NormalisableRange<float> (0.0f, 10.0f, 0.01f), d.defaults.knob[k]));
        for (size_t k = 0; k < d.switches.size(); ++k) onoff (slotParam (i, switchParam ((int) k)), n + String::fromUTF8 (d.switches[k]), d.defaults.sw[k]);
    }
}
void PedalRow::bind (AudioProcessorValueTreeState& s, AudioProcessor& p)
{
    apvts = &s; owner = &p; auto value = [&s] (const String& id) { auto* v = s.getRawParameterValue (id); jassert (v != nullptr); return v; }; echo = value ("echosync"); loverSync = value ("loversync"); tideSync = value ("tidesync");
    for (int i = 0; i < kPedals; ++i)
    {
        auto& sl = slots[(size_t) i]; const auto& d = pedals()[(size_t) i]; sl.on = value (slotParam (i, "on"));
        for (size_t k = 0; k < d.knobs.size(); ++k) sl.knob.push_back (value (slotParam (i, "k" + String (k + 1))));
        for (size_t k = 0; k < d.switches.size(); ++k) sl.sw.push_back (value (slotParam (i, switchParam ((int) k))));
    }
    echoKnob (0.1);        // measured here, not while it plays
}
void PedalRow::setOrder (const Order& o)
{
    int seen = 0; for (int v : o) if (isPositiveAndBelow (v, kPedals)) seen |= 1 << v;
    if (seen != (1 << kPedals) - 1) return;
    for (size_t i = 0; i < o.size(); ++i) order[i] = o[i];
    if (owner != nullptr) owner->updateHostDisplay (AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}
void PedalRow::move (int from, int to)
{
    auto o = getOrder(); const int v = o[(size_t) from], d = to > from ? 1 : -1; for (int i = from; i != to; i += d) o[(size_t) i] = o[(size_t) (i + d)];
    o[(size_t) to] = v; setOrder (o);
}
String PedalRow::orderText() const { String t; for (auto& o : order) t << o.load(); return t; }
void PedalRow::orderFrom (const String& t) { Order o; if (t.length() != kPedals) return; for (int i = 0; i < kPedals; ++i) o[(size_t) i] = t[i] - '0'; setOrder (o); }
void PedalRow::apply (const std::vector<On>& list, const std::vector<int>& w)
{
    auto one = [this] (const String& id, float x) { if (auto* q = apvts->getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (x)); };
    Order o; for (int k = 0; k < kPedals; ++k) o[(size_t) k] = k;
    if (w.size() == o.size()) std::copy (w.begin(), w.end(), o.begin());
    setOrder (o); one ("loversync", 0); one ("tidesync", 0);
    for (int k = 0; k < kPedals; ++k)
    {
        const auto& d = pedals()[(size_t) k]; const On* on = nullptr; for (auto& q : list) if (q.pedal == k) on = &q;
        for (size_t n = 0; n < d.knobs.size(); ++n) one (slotParam (k, "k" + String (n + 1)), on ? on->knobs[n] : d.defaults.knob[n]);
        for (size_t n = 0; n < d.switches.size(); ++n) one (slotParam (k, switchParam ((int) n)), (on ? std::count (on->down.begin(), on->down.end(), (int) n) > 0 : d.defaults.sw[n]) ? 1.0f : 0.0f);
        one (slotParam (k, "on"), on ? 1.0f : 0.0f);
    }
}

// ------------------------------------------------------------------ audio
void PedalRow::prepare (double r)
{
    rate = r; for (int i = 0; i < kPedals; ++i) { auto& sl = slots[(size_t) i]; const auto& d = pedals()[(size_t) i]; sl.voice = d.make(); sl.voice->prepare (rate, d.defaults); sl.gain = 0.0f; }
    orderNow = getOrder(); orderFade = 1.0f;
}
void PedalRow::run (int i, float* x, int n, float glide, double bpm)
{
    auto& s = slots[(size_t) i]; const bool on = s.on->load() > 0.5f; if (! on && s.gain <= 0.0f) return;
    PedalVoice::Controls want; for (size_t k = 0; k < s.knob.size(); ++k) want.knob[k] = s.knob[k]->load(); for (size_t k = 0; k < s.sw.size(); ++k) want.sw[k] = s.sw[k]->load() > 0.5f;
    if (const int e = (int) echo->load(); i == champ && e > 0) { double t = kEchoBeats[e] * 60.0 / bpm; while (t > 0.3) t *= 0.5; want.knob[0] = echoKnob (t); }      // what does not fit in its chip goes at half
    if (const int e = (int) loverSync->load(); i == lover && e > 0) { double t = kSweepBeats[e] * 60.0 / bpm; while (t > 21.0) t *= 0.5; while (t < 0.09) t *= 2.0; want.knob[2] = loverKnob (t); }
    if (const int e = (int) tideSync->load(); i == tide && e > 0) { double t = kSweepBeats[e] * 60.0 / bpm; while (t > 7.56) t *= 0.5; while (t < 0.101) t *= 2.0; want.knob[1] = tideKnob (t); }
    if (s.gain <= 0.0f) { s.now = want; s.voice->set (s.now); s.voice->reset(); s.still = 0.0; s.asleep = false; }
    const auto steady = [x, n] (float about, float by) { const auto r = FloatVectorOperations::findMinAndMax (x, n); return r.getStart() > about - by && r.getEnd() < about + by; };
    const bool same = on && s.gain >= 1.0f && std::equal (want.knob, want.knob + kKnobs, s.now.knob) && std::equal (want.sw, want.sw + kSwitches, s.now.sw), quietIn = same && i != lover && i != tide && steady (s.in, 1.0e-8f); const float in = x[n - 1];      // those two go on sweeping
    if (s.asleep && quietIn) { std::fill (x, x + n, s.out); return; }
    s.asleep = false;
    for (int k = 0; k < kKnobs; ++k) { const float d = want.knob[k] - s.now.knob[k]; s.now.knob[k] = std::abs (d) < 0.002f ? want.knob[k] : s.now.knob[k] + glide * d; }
    for (int k = 0; k < kSwitches; ++k) s.now.sw[k] = want.sw[k];
    s.voice->set (s.now); float before[kMost]; const bool fades = ! on || s.gain < 1.0f; if (fades) std::copy (x, x + n, before);
    s.voice->process (x, n); turn[(size_t) i].store (s.voice->turn());
    if (fades) { const float step = (on ? 1.0f : -1.0f) / (0.012f * (float) rate); for (int k = 0; k < n; ++k) { s.gain = jlimit (0.0f, 1.0f, s.gain + step); x[k] = before[k] + s.gain * (x[k] - before[k]); } }
    if (quietIn && steady (s.out, 2.0e-5f)) { s.still += n; s.asleep = s.still > rate; } else { s.still = 0.0; s.in = in; s.out = x[n - 1]; }
}
void PedalRow::process (float* x, int n, double bpm)
{
    jassert (n <= kMost); const auto want = getOrder(); const float glide = 1.0f - std::exp (-(float) n / (0.02f * (float) rate));
    if (want != orderNow && orderFade <= 0.0f) orderNow = want;
    for (int p : orderNow) run (p, x, n, glide, bpm);
    // another order: out and in again, 4 ms each way
    if (want != orderNow || orderFade < 1.0f) { const float step = (want != orderNow ? -1.0f : 1.0f) / (0.004f * (float) rate); for (int i = 0; i < n; ++i) { orderFade = jlimit (0.0f, 1.0f, orderFade + step); x[i] *= orderFade; } }
}

} // namespace fx
