// Offline render (ZURR4 R3V3RB): a take through every preset, checks and pictures of the window.
// RenderReverbSuite <out dir>   DI=<mono 48 kHz wav>   GUI=1 for the pictures only   PRESET=<n> for one (FALL=1: 4B1SM0 falls at the end)   CHECK=1 for the checks only, all of them, or with MACHINE=<n> those of one and with MACHINE=-1 what is common, to run them side by side
#include "../Source/reverbs/ReverbSuiteEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "suite_checks.h"
#include <iostream>

using Proc = ReverbSuiteProcessor; using Buffer = juce::AudioBuffer<float>;
static constexpr double fs = 48000; static constexpr int block = 256;
static int failures = 0;
static void expect (bool ok, const juce::String& what) { std::cout << (ok ? "PASS  " : "FAIL  ") << what << std::endl; failures += ! ok; }
static void setP (Proc& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float getP (Proc& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static void start (Proc& p, double rate = fs) { p.setPlayConfigDetails (2, 2, rate, block); p.prepareToPlay (rate, block); }
static Buffer run (Proc& p, const Buffer& in, int total, std::function<void (int)> move = {}, double* cpu = nullptr)      // move: before each block, with its first sample
{
    Buffer out (2, total); juce::MidiBuffer midi; const double t0 = juce::Time::getMillisecondCounterHiRes();
    for (int s = 0; s < total; s += block)
    {
        const int n = juce::jmin (block, total - s), have = juce::jlimit (0, n, in.getNumSamples() - s); Buffer io (2, n); io.clear();
        if (have > 0) for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, in, juce::jmin (c, in.getNumChannels() - 1), s, have);
        if (move) move (s);
        p.processBlock (io, midi); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
    }
    if (cpu) *cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 10.0 / (total / p.getSampleRate());
    return out;
}
static void save (const juce::File& f, const Buffer& b)
{
    f.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static Buffer sine (double hz, float amp, double seconds, double rate = fs) { Buffer b (1, (int) (seconds * rate)); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate)); return b; }
static Buffer noise (float amp, double seconds, double rate = fs) { Buffer b (1, (int) (seconds * rate)); juce::Random r (7); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, amp * (2.0f * r.nextFloat() - 1.0f)); return b; }
static float dB (const Buffer& b, double from, double to, int c = 0, double rate = fs) { return juce::Decibels::gainToDecibels (b.getRMSLevel (c, (int) (from * rate), (int) ((to - from) * rate)), -200.0f); }
static bool finite (const Buffer& b) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static float difference (const Buffer& b) { Buffer d (1, b.getNumSamples()); d.copyFrom (0, 0, b, 0, 0, b.getNumSamples()); d.addFrom (0, 0, b, 1, 0, b.getNumSamples(), -1.0f); return d.getMagnitude (0, b.getNumSamples()); }
static float steepest (const Buffer& b, int from, int to) { float s = 0; for (int i = from + 1; i < to; ++i) s = std::max (s, std::abs (b.getSample (0, i) - b.getSample (0, i - 1))); return s; }
static int firstOf (Proc& p, int model) { for (int i = 0; i < p.getNumPrograms(); ++i) if (p.programModel (i) == model) return i; return 0; }
static void picture (const juce::File& f, juce::Component& c) { f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f), os); }
static void shot (const juce::File& f, std::function<void (Proc&)> prep)
{
    Proc p; start (p); prep (p); run (p, sine (220, 0.25f, 0.6), 28800); ReverbSuiteView v (p); picture (f, v);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; juce::File dir (argc > 1 ? argv[1] : "."); dir.createDirectory();
    if (std::getenv ("MATCH"))      // M0=, M1=: from this machine to that one
    {
        SuiteChecks<Proc> c; c.choose = [] (Proc& p, int m) { p.chooseModel (m); }; c.model = [] (Proc& p) { return p.model(); }; c.volume = [] (Proc&) { return juce::String ("output"); }; c.knob = "input"; c.acts = { "kick" };
        for (int m = std::getenv ("M0") ? std::atoi (std::getenv ("M0")) : 0; m <= (std::getenv ("M1") ? std::atoi (std::getenv ("M1")) : (int) reverbs::kModels - 1); ++m) c.models.push_back (m);
        return c.run();
    }
    const bool check = std::getenv ("CHECK") != nullptr; const char* one = std::getenv ("PRESET");
    using namespace reverbs;
    if (! check && ! one)
    {
        auto on = [] (int model) { return [model] (Proc& p) { p.setCurrentProgram (firstOf (p, model)); }; };
        shot (dir.getChildFile ("gui_room.png"), on (room));
        for (int i = 1; i < 12; ++i) shot (dir.getChildFile ("gui_room_" + juce::String (i + 1) + ".png"), [i] (Proc& p) { p.setCurrentProgram (firstOf (p, room) + i); });
        shot (dir.getChildFile ("gui_room_off.png"), [&] (Proc& p) { on (room) (p); for (auto* id : { "vr_spkon", "vr_roomon", "vr_micon", "vr_preon", "vr_compon" }) setP (p, id, 0); p.apvts.state.setProperty ("advOpen", true, nullptr); });
        shot (dir.getChildFile ("gui_surf.png"), on (surf)); shot (dir.getChildFile ("gui_suitcase.png"), on (suitcase)); shot (dir.getChildFile ("gui_kicker.png"), on (kicker));
        shot (dir.getChildFile ("gui_surf_off.png"), [&] (Proc& p) { on (surf) (p); setP (p, "power", 0); setP (p, "sf_reverb", 0); });
        shot (dir.getChildFile ("gui_suitcase_mike.png"), [&] (Proc& p) { on (suitcase) (p); setP (p, "ma_mike", 1); setP (p, "outmode", 1); setP (p, "ma_reverb", 0); });
        shot (dir.getChildFile ("gui_kicker_1976.png"), [&] (Proc& p) { on (kicker) (p); setP (p, "ki_old", 1); setP (p, "ki_kill", 1); });
        shot (dir.getChildFile ("gui_rainbow.png"), on (rainbow));
        shot (dir.getChildFile ("gui_rainbow_record.png"), [&] (Proc& p) { on (rainbow) (p); setP (p, "ri_time", 10); setP (p, "ri_mode", 2); setP (p, "ri_tape", 4); });
        shot (dir.getChildFile ("gui_rainbow_off.png"), [&] (Proc& p) { on (rainbow) (p); setP (p, "ri_time", 0); setP (p, "ri_mode", 1); setP (p, "ri_tape", 0); });
        shot (dir.getChildFile ("gui_adv.png"), [&] (Proc& p) { on (surf) (p); p.apvts.state.setProperty ("advOpen", true, nullptr); });
        shot (dir.getChildFile ("gui_faro.png"), on (faro));
        shot (dir.getChildFile ("gui_faro_locked.png"), [&] (Proc& p) { on (faro) (p); setP (p, "power", 0); setP (p, "fa_lock", 1); });
        shot (dir.getChildFile ("gui_neptune.png"), on (neptune));
        shot (dir.getChildFile ("gui_neptune_strong.png"), [&] (Proc& p) { on (neptune) (p); setP (p, "ne_strong", 1); setP (p, "ne_foot", 0); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_breaker.png"), on (breaker));
        shot (dir.getChildFile ("gui_jolt.png"), on (jolt));
        shot (dir.getChildFile ("gui_jolt_off.png"), [&] (Proc& p) { on (jolt) (p); setP (p, "power", 0); setP (p, "sr_reverb", 0); setP (p, "sr_range", 2); setP (p, "sr_intensity", 8); });
        shot (dir.getChildFile ("gui_fan.png"), on (fan)); shot (dir.getChildFile ("gui_fan_off.png"), [&] (Proc& p) { on (fan) (p); setP (p, "power", 0); setP (p, "pi_mode", 0); setP (p, "pi_two", 0); });
        shot (dir.getChildFile ("gui_well.png"), on (well)); shot (dir.getChildFile ("gui_well_off.png"), [&] (Proc& p) { on (well) (p); setP (p, "power", 0); setP (p, "we_delay", 0); });
        shot (dir.getChildFile ("gui_lizard.png"), on (lizard));
        for (int i = 0; i < 8; ++i) shot (dir.getChildFile ("gui_cathedral_" + juce::String (i + 1) + ".png"), [&] (Proc& p) { on (cathedral) (p); if (i) { setP (p, "ca_prog", (float) i); setP (p, "ca_a", 5); setP (p, "ca_b", 5); setP (p, "ca_c", 5); } });
        for (int f = 0; f < 2; ++f)
        {   // while it rings, and while it falls
            Proc p; start (p); p.setCurrentProgram (firstOf (p, abyss)); if (f) { setP (p, "bk_fall", 1); setP (p, "bk_endless", 1); setP (p, "bk_decay", 7); } ReverbSuiteView v (p); run (p, noise (0.3f, 0.8), f ? 90000 : 50000);
            for (auto* c : v.getChildren()) if (auto* q = dynamic_cast<ReverbFace*> (c)) for (int i = 0; i < 40; ++i) q->tick();
            picture (dir.getChildFile (f ? "gui_abyss_fall.png" : "gui_abyss.png"), v);
        }
        for (int r = 0; r < 4; ++r)
        {   // each room, playing; then with the lights out
            Proc p; start (p); p.setCurrentProgram (firstOf (p, baths)); setP (p, "az_room", (float) std::min (r, 2)); if (r == 3) setP (p, "power", 0); ReverbSuiteView v (p); run (p, noise (0.4f, 0.8), 38400);
            for (auto* c : v.getChildren()) if (auto* f = dynamic_cast<ReverbFace*> (c)) for (int i = 0; i < 40; ++i) f->tick(); picture (dir.getChildFile ("gui_baths_" + juce::String (r) + ".png"), v);
        }
        { Proc p; start (p); p.setCurrentProgram (firstOf (p, fog)); ReverbSuiteView v (p); run (p, noise (0.4f, 0.8), 38400); for (auto* c : v.getChildren()) if (auto* f = dynamic_cast<ReverbFace*> (c)) for (int i = 0; i < 9; ++i) { run (p, Buffer (1, 0), 1600); f->tick(); } picture (dir.getChildFile ("gui_fog.png"), v); } shot (dir.getChildFile ("gui_fog_off.png"), [&] (Proc& p) { on (fog) (p); setP (p, "power", 0); setP (p, "ni_bloom", 1); setP (p, "ni_foot", 0); });
        { Proc p; start (p); p.setCurrentProgram (firstOf (p, cathedral)); setP (p, "ca_comp", 6); setP (p, "ca_low", 180); setP (p, "ca_high", 7000); run (p, noise (0.5f, 1), 40000); ReverbSuiteView v (p); picture (dir.getChildFile ("gui_cathedral_comp.png"), v); }
        shot (dir.getChildFile ("gui_slam.png"), [&] (Proc& p) { on (slam) (p); p.gateOpen = 1; }); shot (dir.getChildFile ("gui_slam_off.png"), [&] (Proc& p) { on (slam) (p); setP (p, "power", 0); setP (p, "lm_gate", 0); });
        shot (dir.getChildFile ("gui_sheet.png"), on (sheet)); shot (dir.getChildFile ("gui_sheet_off.png"), [&] (Proc& p) { on (sheet) (p); setP (p, "power", 0); setP (p, "pl_comp", 0); setP (p, "pl_bass", 3); });
        shot (dir.getChildFile ("gui_cathedral_off.png"), [&] (Proc& p) { on (cathedral) (p); setP (p, "power", 0); });
        {   // stepped on, a moment later: the eyes are out and the tail still glows
            Proc p; start (p); p.setCurrentProgram (firstOf (p, lizard)); ReverbSuiteView v (p); run (p, noise (0.4f, 0.8), 38400, [&] (int s) { if (s > 33000) setP (p, "lt_foot", 0); });
            for (auto* c : v.getChildren()) if (auto* f = dynamic_cast<ReverbFace*> (c)) for (int i = 0; i < 9; ++i) { run (p, Buffer (1, 0), 1600); f->tick(); }
            picture (dir.getChildFile ("gui_lizard_cut.png"), v);
        }
        if (std::getenv ("GUI")) return 0;
    }
    if (! check)
    {
        Buffer di; { juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (juce::File (std::getenv ("DI"))), true)); di.setSize (1, (int) rd->lengthInSamples); rd->read (&di, 0, di.getNumSamples(), 0, true, false); }
        const int total = di.getNumSamples() + (int) (fs * 4); const double end = di.getNumSamples() / fs; Proc names;
        for (int i = one ? atoi (one) : 0; i < (one ? atoi (one) + 1 : names.getNumPrograms()); ++i)
        {
            Proc p; p.setCurrentProgram (i); setP (p, "limiton", 0); start (p); double cpu = 0; const bool fall = std::getenv ("FALL") != nullptr; const auto out = run (p, di, total, [&] (int s) { if (fall) setP (p, "bk_fall", s > di.getNumSamples() - 48000 && s < total - 72000); }, &cpu);
            printf ("%02d %-20s peak %.3f  rms %.1f dB  output %.1f  finite %d  cpu %.1f%%\n", i, p.getProgramName (i).toRawUTF8(), out.getMagnitude (0, total), dB (out, 0, end), getP (p, "output"), (int) finite (out), cpu);
            save (dir.getChildFile (juce::String (i).paddedLeft ('0', 2) + "_" + p.getProgramName (i).toLowerCase().replaceCharacters (" -/", "___") + ".wav"), out);
        }
        return 0;
    }

    const char* machine = std::getenv ("MACHINE"); const int part = machine ? atoi (machine) : -2;
    for (int m = 0; m < kModels; ++m)
    {
        if (part != -2 && part != m) continue;
        const auto name = modelNames()[m] + ": ";
        {   // POWER off is the input, later
            Proc p; p.setCurrentProgram (firstOf (p, m)); setP (p, "output", 0); setP (p, "power", 0); setP (p, "limiton", 0); start (p); const auto x = sine (380, 0.2f, 0.5), y = run (p, x, 24000); double err = 0;
            for (int i = 4000; i < 24000; ++i) err = std::max (err, (double) std::abs (y.getSample (0, i) - x.getSample (0, i - p.getLatencySamples()))); expect (err < 1.0e-4, name + "POWER off is the input, error " + juce::String (err, 7));
        }
        if (m == room)
        {   // every control of its front is there and moves its parameter, and nothing else: turned, or pressed on both ends
            Proc p; start (p); p.setCurrentProgram (firstOf (p, room)); ReverbSuiteView v (p); juce::StringArray reached; bool single = true, drawer = false;
            juce::StringArray ids; for (auto* id : VrEngine::sectionIds()) ids.add ("vr_" + juce::String (id)); ids.add ("vr_meter");
            auto moved = [&] (std::function<void()> act) { std::vector<float> was; for (auto& id : ids) was.push_back (getP (p, id.toRawUTF8())); act(); drawer = drawer || (bool) p.apvts.state.getProperty ("advOpen", false); int n = 0; for (int i = 0; i < ids.size(); ++i) if (getP (p, ids[i].toRawUTF8()) != was[(size_t) i]) { reached.addIfNotAlreadyThere (ids[i]); ++n; } single = single && n <= 1; };
            auto turn = [&] (juce::Slider& s) { for (double at : { 0.9, 0.1 }) moved ([&] { s.setValue (s.proportionOfLengthToValue (at), juce::sendNotificationSync); }); };
            auto press = [&] (juce::Component& c) { for (float x : { (float) c.getWidth() - 3.0f, 3.0f }) moved ([&] { const auto now = juce::Time::getCurrentTime(); c.mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), { x, 5.0f }, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, now, { x, 5.0f }, now, 1, false }); }); };
            for (auto* f : v.getChildren()) if (dynamic_cast<RoomFace*> (f)) for (auto* c : f->getChildren())
                if (auto* k = dynamic_cast<EmKnob*> (c)) turn (k->slider); else if (auto* s = dynamic_cast<juce::Slider*> (c)) turn (*s); else if (dynamic_cast<juce::SettableTooltipClient*> (c)) press (*c);
            for (auto& id : reached) ids.removeString (id);
            expect (single && ids.joinIntoString (" ") == "vr_modes", name + juce::String (reached.size()) + " parameters on its front, one per control; not on it: " + ids.joinIntoString (" "));
            expect (drawer, name + "its ADVANCED key opens the drawer");
        }
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {   // loud, in stereo, at every rate; then it dies away
            Proc p; p.setCurrentProgram (firstOf (p, m)); setP (p, "outmode", 1); setP (p, "limiton", 0); setP (p, "decay", 10); start (p, rate); double cpu = 0;
            const auto y = run (p, noise (0.9f, 1.0, rate), (int) (12 * rate), {}, &cpu); const float loud = dB (y, 0.3, 1, 0, rate), late = dB (y, 11, 12, 0, rate);
            expect (finite (y) && y.getMagnitude (0, y.getNumSamples()) < 20.0f && late < loud - 40.0f, name + juce::String (rate, 0) + " Hz: " + juce::String (loud, 1) + " dB, after 10 s " + juce::String (late, 1) + ", CPU " + juce::String (cpu, 1) + " %, latency " + juce::String (p.getLatencySamples()));
        }
        if (hasChip (m))
        {
            auto fresh = [m] (Proc& p, int program = 0) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "predelay", 0); setP (p, "dry", 2); setP (p, "ca_mix", 10); setP (p, "ca_prog", (float) program); }; const auto x = noise (0.2f, 0.5);
            {   // straight sound, at once: there or not
                float level[2]; for (int d = 0; d < 2; ++d) { Proc p; fresh (p); setP (p, "dry", d ? 2.0f : 0.0f); setP (p, "ca_mix", 5); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                expect (level[1] < level[0] - 30.0f, name + "dry on / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " dB");
            }
            {   // mono is mono; WIDTH 0 brings it back
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // PRE-DELAY
                int at[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p, 1); setP (p, "predelay", k ? 100.0f : 0.0f); start (p); const auto y = run (p, noise (0.8f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.2f * top) ++at[k]; }
                expect (std::abs (at[1] - at[0] - 4800) < 200, name + "PRE-DELAY 100 ms: " + juce::String ((at[1] - at[0]) / 48.0, 1));
            }
            {   // DRY off and MIX at the top: only the reverb. PITCH ECHO a fifth up has next to nothing left of the note that came in
                auto at = [] (const Buffer& y, double hz) { double re = 0, im = 0; for (int i = 24000; i < 72000; ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / fs, v = y.getSample (0, i) * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - 24000) / 48000.0)); re += v * std::cos (w); im += v * std::sin (w); } return 10.0f * (float) std::log10 (1.0e-20 + re * re + im * im); };
                float left[2]; for (int d = 0; d < 2; ++d) { Proc p; fresh (p, 5); setP (p, "dry", d ? 1.0f : 2.0f); setP (p, "ca_a", 7.917f); start (p); const auto y = run (p, sine (440, 0.3f, 2), 96000); left[d] = at (y, 440) - at (y, 659.26); }
                expect (left[0] < -30, name + "PITCH ECHO +7, MIX 10: the note that came in against the fifth, DRY OFF " + juce::String (left[0], 1) + " dB, DRY CLEAN " + juce::String (left[1], 1) + " dB");
            }
            {   // the time of the big hall is what the window says
                float t[2]; for (int k = 0; k < 2; ++k)      // eight notes: one alone goes up and down as it dies
                {
                    float now = 0, later = 0; const double span = k ? 3.5 : 1.5;
                    for (int note = 0; note < 8; ++note) { Proc p; fresh (p); setP (p, "ca_a", k ? 7.0f : 2.0f); setP (p, "ca_c", 10); start (p); const auto y = run (p, sine (400 + 28 * note, 0.5f, 1), 48000 * 6); now += std::pow (10.0f, 0.1f * dB (y, 1.2, 1.7)); later += std::pow (10.0f, 0.1f * dB (y, 1.2 + span, 1.7 + span)); }
                    t[k] = 6.0f * (float) span / std::log10 (now / later);
                }
                expect (std::abs (t[0] / 2.90f - 1) < 0.2f && std::abs (t[1] / 9.17f - 1) < 0.2f, name + "HALL, A 2 and A 7, seconds to fall 60 dB: " + juce::String (t[0], 2) + " (2.9) and " + juce::String (t[1], 2) + " (9.2)");
            }
            for (int program = 0; program < 8; ++program)
            {   // EFFECT off lets it ring out; HOLD keeps it, where there is something to keep
                Proc p; fresh (p, program); start (p); const auto y = run (p, noise (0.4f, 12), 48000 * 12, [&] (int s) { if (s / fs > 2.0) setP (p, "ca_effect", 0); });
                expect (dB (y, 1, 2) > -45 && dB (y, 11, 12) < dB (y, 1, 2) - 40, name + "program " + juce::String (program + 1) + ": " + juce::String (dB (y, 1, 2), 1) + " dB, 9 s after EFFECT off " + juce::String (dB (y, 11, 12), 1));
            }
            {
                Proc p; fresh (p); start (p); const auto y = run (p, noise (0.4f, 1), 48000 * 10, [&] (int s) { if (s / fs > 0.9) setP (p, "ca_hold", 1); });
                expect (std::abs (dB (y, 9, 10) - dB (y, 2, 3)) < 5, name + "HOLD: " + juce::String (dB (y, 2, 3), 1) + " dB, 7 s later " + juce::String (dB (y, 9, 10), 1));
            }
        }
        if (hasChip (m))
        {   // what is on the reverb: the filters, the compressor, and that none of it touches the straight sound
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "predelay", 0); setP (p, "dry", 2); setP (p, "ca_mix", 10); };
            float cut[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); if (k & 1) { setP (p, "ca_low", 400); setP (p, "ca_high", 2000); } start (p); cut[k] = dB (run (p, sine (k < 2 ? 100.0f : 8000.0f, 0.3f, 2), 96000), 1, 2); }
            expect (cut[0] - cut[1] > 18 && cut[2] - cut[3] > 18, name + "LOW CUT 400 Hz at 100 Hz -" + juce::String (cut[0] - cut[1], 1) + " dB, HIGH CUT 2 kHz at 8 kHz -" + juce::String (cut[2] - cut[3], 1) + " dB");
            float loud[3], quiet[3], down[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "ca_comp", 5.0f * (float) k); start (p); down[k] = 0; const auto y = run (p, noise (0.2f, 1), 192000, [&] (int) { down[k] = juce::jmax (down[k], p.squeeze.load()); }); loud[k] = dB (y, 0.6, 1); quiet[k] = dB (y, 3, 4); }
            expect (down[0] == 0.0f && down[1] > 3 && down[2] > down[1] && loud[2] - quiet[2] < loud[0] - quiet[0] - 6 && std::abs (loud[2] - loud[0]) < 4, name + "COMP 0 / 5 / 10 takes off " + juce::String (down[0], 1) + " / " + juce::String (down[1], 1) + " / " + juce::String (down[2], 1) + " dB; loud " + juce::String (loud[0], 1) + " / " + juce::String (loud[1], 1) + " / " + juce::String (loud[2], 1) + ", tail " + juce::String (quiet[0], 1) + " / " + juce::String (quiet[1], 1) + " / " + juce::String (quiet[2], 1));
            float straight[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p); setP (p, "dry", 0); setP (p, "ca_mix", 0); if (k) { setP (p, "ca_comp", 10); setP (p, "ca_low", 1000); setP (p, "ca_high", 1000); } start (p); straight[k] = dB (run (p, noise (0.3f, 1), 48000), 0.2, 0.9); }
            expect (std::abs (straight[0] - straight[1]) < 0.01f, name + "the straight sound with all of it on: " + juce::String (straight[1] - straight[0], 3) + " dB");
            Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 0.5f + 0.5f * (float) std::sin (s / 9000.0); setP (p, "ca_comp", 10 * a); setP (p, "ca_low", 20 + 900 * a); setP (p, "ca_high", 20000 - 18000 * a); });
            expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "moving the filters and COMP: largest step " + juce::String (steepest (y, 4000, 190000), 3));
        }
        if (hasFog (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "predelay", 0); setP (p, "dry", 2); setP (p, "ni_mix", 10); }; const auto x = noise (0.2f, 0.5);
            {
                float level[2]; for (int d = 0; d < 2; ++d) { Proc p; fresh (p); setP (p, "dry", d ? 2.0f : 0.0f); setP (p, "ni_mix", 5); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                expect (level[1] < level[0] - 30.0f, name + "dry on / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " dB");
            }
            {
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // when the first echo comes: in the middle, with PRE-DELAY, small, large
                int at[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); setP (p, "predelay", k == 1 ? 100.0f : 0.0f); setP (p, "ni_size", k == 2 ? 0.0f : k == 3 ? 10.0f : 5.0f); start (p); const auto y = run (p, sine (600, 0.8f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.3f * top) ++at[k]; }
                expect (std::abs (at[0] / 48.0 - 46) < 4 && std::abs (at[1] - at[0] - 4800) < 60 && std::abs (at[2] / 48.0 - 32) < 4 && std::abs (at[3] / 48.0 - 118) < 6, name + "first echo " + juce::String (at[0] / 48.0, 1) + " ms, PRE-DELAY 100 " + juce::String (at[1] / 48.0, 1) + ", SIZE 0 " + juce::String (at[2] / 48.0, 1) + ", SIZE 10 " + juce::String (at[3] / 48.0, 1));
            }
            {   // DRY off and MIX at the top: nothing at all before the first echo
                Proc p; fresh (p); start (p); const auto y = run (p, noise (0.8f, 0.5), 24000); const float early = y.getMagnitude (0, 1900), later = y.getMagnitude (4000, 20000);
                expect (early < 0.003f * later, name + "DRY OFF, MIX 10: in the first 40 ms " + juce::String (juce::Decibels::gainToDecibels (early / later), 1) + " dB under the reverb");
            }
            {   // the modulation on and off: a note stays where it is
                float wide[2]; for (int k = 0; k < 2; ++k)
                {
                    Proc p; fresh (p); setP (p, "outmode", 0); setP (p, "ni_speed", 7); setP (p, "ni_depth", 8); setP (p, "ni_sway", (float) k); start (p); const auto y = run (p, sine (1000, 0.3f, 4), 192000);
                    float least = 100, most = 0; for (int i = 96000; i < 190000; i += 2400) { const float v = y.getRMSLevel (0, i, 2400); least = juce::jmin (least, v); most = juce::jmax (most, v); } wide[k] = juce::Decibels::gainToDecibels (most / least);
                }
                expect (wide[0] < 1.5f && wide[1] > 4, name + "a held note goes up and down by, modulation off / on: " + juce::String (wide[0], 1) + " / " + juce::String (wide[1], 1) + " dB");
            }
            for (int bloom = 0; bloom < 2; ++bloom)
            {   // the footswitch: the tail rings out, no click; BLOOM comes in later
                Proc p; fresh (p); setP (p, "ni_bloom", (float) bloom); start (p); const auto y = run (p, noise (0.4f, 6), 288000, [&] (int s) { if (s / fs > 2.0) setP (p, "ni_foot", 0); });
                expect (dB (y, 2.1, 2.3) > dB (y, 1, 2) - 10 && dB (y, 5, 6) < dB (y, 1, 2) - 38, name + (bloom ? "BLOOM, " : "") + "footswitch: " + juce::String (dB (y, 1, 2), 1) + ", 0.2 s later " + juce::String (dB (y, 2.1, 2.3), 1) + ", 3.5 s later " + juce::String (dB (y, 5, 6), 1) + " dB");
            }
            {
                Proc c; fresh (c); start (c); const auto v = run (c, sine (110, 0.2f, 3), 144000, [&] (int s) { setP (c, "ni_foot", (float) ((int) (s / fs / 0.3) % 2)); }); expect (steepest (v, 4000, 143000) < 0.05f, name + "stepping on it: largest step " + juce::String (steepest (v, 4000, 143000), 3));
                Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); for (auto* id : { "ni_size", "ni_time", "ni_tone", "ni_speed", "ni_depth", "ni_mix" }) setP (p, id, a); });
                expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "moving every knob: largest step " + juce::String (steepest (y, 4000, 190000), 3));
            }
            {
                Proc p; fresh (p); start (p); const auto y = run (p, Buffer (1, 0), 96000); expect (dB (y, 1, 2) < -60, name + "its hiss alone: " + juce::String (dB (y, 1, 2), 1) + " dB");
            }
        }
        if (hasTail (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); }; const auto x = noise (0.2f, 0.5);
            {   // straight sound: the mixer's (its 1n takes 2 dB off white noise), the input's, none; before the first echo
                float level[3]; for (int d = 0; d < 3; ++d) { Proc p; fresh (p); setP (p, "dry", (float) d); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                expect (std::abs (level[0] - level[1]) < 3.0f && level[2] < level[1] - 30.0f, name + "dry PREAMP / CLEAN / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " / " + juce::String (level[2], 1) + " dB");
            }
            {   // mono is mono; stereo is two units; WIDTH 0 brings it back
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // when the first echo comes: as the original, with PRE-DELAY, small, large
                int at[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "lt_mix", 10); setP (p, "predelay", k == 1 ? 100.0f : 0.0f); setP (p, "lt_size", k == 2 ? 0.0f : k == 3 ? 10.0f : 5.0f); start (p); const auto y = run (p, sine (600, 0.8f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.3f * top) ++at[k]; }
                expect (std::abs (at[0] / 48.0 - 85) < 5 && std::abs (at[1] - at[0] - 4800) < 60 && std::abs (at[2] / 48.0 - 45) < 5 && std::abs (at[3] / 48.0 - 160) < 6, name + "first echo " + juce::String (at[0] / 48.0, 1) + " ms, PRE-DELAY 100 " + juce::String (at[1] / 48.0, 1) + ", SIZE 0 " + juce::String (at[2] / 48.0, 1) + ", SIZE 10 " + juce::String (at[3] / 48.0, 1));
            }
            {   // DECAY
                float tail[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "lt_mix", 10); setP (p, "decay", 5.0f * (float) k); start (p); const auto y = run (p, noise (0.8f, 0.5), 96000); tail[k] = dB (y, 0.9, 1.2) - dB (y, 0.3, 0.5); }
                expect (tail[0] < tail[1] - 3 && tail[1] < tail[2] - 1, name + "DECAY 0 / 5 / 10, tail 0.5 s later " + juce::String (tail[0], 1) + " / " + juce::String (tail[1], 1) + " / " + juce::String (tail[2], 1) + " dB");
            }
            {   // the footswitch: the straight sound stays, the tail rings out, nothing new comes in, no click
                Proc p; fresh (p); setP (p, "dry", 2); setP (p, "lt_mix", 10); start (p); const auto y = run (p, noise (0.6f, 4), 192000, [&] (int s) { if (s / fs > 1.0) setP (p, "lt_foot", 0); });
                expect (dB (y, 1.1, 1.3) > dB (y, 0.5, 1.0) - 12 && dB (y, 3, 4) < dB (y, 0.5, 1.0) - 24, name + "footswitch: " + juce::String (dB (y, 0.5, 1.0), 1) + ", 0.2 s later " + juce::String (dB (y, 1.1, 1.3), 1) + ", 2.5 s later " + juce::String (dB (y, 3, 4), 1) + " dB");
                Proc q; fresh (q); setP (q, "lt_foot", 0); start (q); const auto z = run (q, x, 24000); Proc r; fresh (r); setP (r, "lt_mix", 0); start (r); const auto w = run (r, x, 24000); expect (std::abs (dB (z, 0.1, 0.4) - dB (w, 0.1, 0.4)) < 0.3f, name + "straight sound with the tail cut " + juce::String (dB (z, 0.1, 0.4), 2) + ", with MIX at 0 " + juce::String (dB (w, 0.1, 0.4), 2) + " dB");
                Proc c; fresh (c); start (c); const auto v = run (c, sine (110, 0.2f, 3), 144000, [&] (int s) { setP (c, "lt_foot", (float) ((int) (s / fs / 0.3) % 2)); }); expect (steepest (v, 4000, 143000) < 0.03f, name + "stepping on it: largest step " + juce::String (steepest (v, 4000, 143000), 4));
            }
            {   // its knobs moving while it plays
                Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); setP (p, "lt_size", a); setP (p, "lt_tone", 10 - a); setP (p, "lt_mix", a); setP (p, "decay", a); setP (p, "lt_wobble", a); });
                expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "all its knobs moving: largest step " + juce::String (steepest (y, 4000, 190000), 4));
            }
        }
        if (hasModule (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "output", 0); setP (p, "dry", 2); setP (p, "bk_mix", 10); }; const auto x = noise (0.2f, 0.5);
            {   // straight sound: with MIX at 0, or stepped on, it is the input
                float level[4]; for (int d = 0; d < 4; ++d) { Proc p; fresh (p); setP (p, "dry", d == 2 ? 2.0f : 0.0f); setP (p, "bk_mix", d == 0 ? 0.0f : 5.0f); setP (p, "bk_foot", d == 3 ? 0.0f : 1.0f); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                const float in = dB (x, 0.05, 0.2); expect (std::abs (level[0] - in) < 0.5f && std::abs (level[1] - in) < 0.5f && level[2] < in - 30 && std::abs (level[3] - in) < 0.5f, name + "in " + juce::String (in, 1) + ", MIX 0 " + juce::String (level[0], 1) + ", MIX 5 " + juce::String (level[1], 1) + ", DRY OFF " + juce::String (level[2], 1) + ", stepped on " + juce::String (level[3], 1) + " dB");
            }
            {
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // when the first echo comes: as the module, with PRE-DELAY, small, large
                int at[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); setP (p, "predelay", k == 1 ? 100.0f : 0.0f); setP (p, "bk_size", k == 2 ? 0.0f : k == 3 ? 10.0f : 5.0f); start (p); const auto y = run (p, sine (600, 0.8f, 0.01), 14400); const float top = y.getMagnitude (0, 14400); at[k] = 0; while (at[k] < 14399 && std::abs (y.getSample (0, at[k])) < 0.2f * top) ++at[k]; }
                expect (std::abs (at[0] / 48.0 - 33) < 4 && std::abs (at[1] - at[0] - 4800) < 60 && std::abs (at[2] / 48.0 - 19) < 4 && std::abs (at[3] / 48.0 - 58) < 5, name + "first echo " + juce::String (at[0] / 48.0, 1) + " ms, PRE-DELAY 100 " + juce::String (at[1] / 48.0, 1) + ", SIZE 0 " + juce::String (at[2] / 48.0, 1) + ", SIZE 10 " + juce::String (at[3] / 48.0, 1));
            }
            {   // DEEP dies away even with DECAY at the top; ENDLESS sings there, and stays within bounds
                float tail[3], top = 0; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "bk_decay", k ? 10.0f : 0.0f); setP (p, "bk_endless", k == 2); start (p); const auto y = run (p, noise (0.8f, 0.5), 48000 * 12); tail[k] = dB (y, 11, 12) - dB (y, 0.2, 0.5); top = y.getMagnitude (0, y.getNumSamples()); }
                expect (tail[0] < -36 && tail[1] < -20 && tail[2] > 0 && top < 4.5f, name + "11 s later: DECAY 0 " + juce::String (tail[0], 1) + ", DEEP 10 " + juce::String (tail[1], 1) + ", ENDLESS 10 " + juce::String (tail[2], 1) + " dB, never over " + juce::String (top, 2));
            }
            {   // FALL: a note inside goes down an octave, and comes back; then the tail dies
                Proc p; fresh (p); setP (p, "bk_damp", 10); start (p); const auto y = run (p, sine (440, 0.3f, 1), 48000 * 16, [&] (int s) { setP (p, "bk_fall", s / fs > 1 && s / fs < 7); });
                auto hz = [&] (double from, double to) { int n = 0; for (int i = (int) (from * fs); i < (int) (to * fs); ++i) n += (y.getSample (0, i) > 0) != (y.getSample (0, i - 1) > 0); return 0.5 * n / (to - from); }; const double before = hz (0.7, 1), down = hz (6, 7);
                expect (std::abs (before - 440) < 8 && down < 250 && down > 200 && dB (y, 15, 16) < dB (y, 6, 7) - 30, name + "FALL: " + juce::String (before, 0) + " Hz goes down to " + juce::String (down, 0) + "; " + juce::String (dB (y, 6, 7), 1) + " dB, 8 s after letting go " + juce::String (dB (y, 15, 16), 1));
            }
            {   // no clicks
                Proc c; fresh (c); setP (c, "dry", 0); setP (c, "bk_mix", 5); start (c); const auto v = run (c, sine (110, 0.2f, 3), 144000, [&] (int s) { setP (c, "bk_foot", (float) ((int) (s / fs / 0.3) % 2)); setP (c, "bk_endless", (float) ((int) (s / fs / 0.5) % 2)); }); expect (steepest (v, 4000, 143000) < 0.05f, name + "stepping on it: largest step " + juce::String (steepest (v, 4000, 143000), 3));
                Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); for (auto* id : { "bk_mix", "bk_damp", "bk_decay", "bk_volume", "bk_size", "bk_drift", "bk_lows" }) setP (p, id, a); });
                expect (finite (y) && steepest (y, 4000, 190000) < 0.12f, name + "moving every knob: largest step " + juce::String (steepest (y, 4000, 190000), 3));
                Proc q; fresh (q); start (q); const auto z = run (q, Buffer (1, 0), 96000); expect (dB (z, 1, 2) < -56, name + "its hiss alone: " + juce::String (dB (z, 1, 2), 1) + " dB");
            }
        }
        if (hasTiles (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "output", 0); setP (p, "predelay", 0); setP (p, "dry", 2); setP (p, "az_mix", 10); }; const auto x = noise (0.2f, 0.5);
            {
                float level[3]; for (int d = 0; d < 3; ++d) { Proc p; fresh (p); setP (p, "dry", (float) d); setP (p, "az_mix", 5); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                expect (std::abs (level[0] - level[1]) < 0.5f && level[2] < level[1] - 40.0f, name + "dry PREAMP / CLEAN / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " / " + juce::String (level[2], 1) + " dB");
            }
            {
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // the way from the loudspeaker to the microphones, and the tape before it
                int at[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); setP (p, "az_room", k == 3 ? 2.0f : 0.0f); setP (p, "predelay", k == 1 ? 100.0f : 0.0f); setP (p, "az_mics", k == 2 ? 10.0f : 0.0f); start (p); const auto y = run (p, noise (0.5f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.1f * top) ++at[k]; }
                expect (std::abs (at[1] - at[0] - 4800) < 60 && at[2] > at[0] + 150 && at[3] > at[0] + 200, name + "first sound: beside it " + juce::String (at[0] / 48.0, 1) + " ms, PRE-DELAY 100 " + juce::String (at[1] / 48.0, 1) + ", far end " + juce::String (at[2] / 48.0, 1) + ", in the pool " + juce::String (at[3] / 48.0, 1));
            }
            for (int r = 0; r < 3; ++r)
            {   // how long each room lasts, against what its own formula says, and DECAY
                float t[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "az_room", (float) r); setP (p, "decay", 5.0f * (float) k); start (p); Buffer band (1, 48000); band.clear(); for (int q = 0; q < 24; ++q) band.addFrom (0, 0, sine (830.0 + 14.3 * q, 0.04f, 1), 0, 0, 48000); const auto y = run (p, band, 48000 * 4); const double a = 1.1, b = k ? 2.6 : 1.35; t[k] = 60.0f * (float) (b - a) / (dB (y, a, a + 0.2) - dB (y, b, b + 0.2)); }
                decade::TiledChamber::Params q; q.room = r; const double want = decade::TiledChamber::seconds (q, 1); expect (std::abs (t[1] / want - 1.0) < 0.25 && t[0] < 0.45f * t[1] && t[2] > 1.5f * t[1], name + "room " + juce::String (r) + ", DECAY 0 / 5 / 10: " + juce::String (t[0], 2) + " / " + juce::String (t[1], 2) + " / " + juce::String (t[2], 2) + " s, by the formula " + juce::String (want, 2));
            }
            {   // from room to room and every knob, while it plays
                Proc c; fresh (c); start (c); const auto v = run (c, sine (110, 0.2f, 3), 144000, [&] (int s) { setP (c, "az_room", (float) ((int) (s / fs / 0.4) % 3)); }); expect (steepest (v, 4000, 143000) < 0.06f, name + "from room to room: largest step " + juce::String (steepest (v, 4000, 143000), 3));
                Proc p; fresh (p); start (p); double cpu = 0; const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); for (auto* id : { "az_send", "az_bass", "az_top", "az_mics", "az_steam", "az_tiles", "az_ripple", "decay" }) setP (p, id, a); }, &cpu);
                expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "moving every knob: largest step " + juce::String (steepest (y, 4000, 190000), 3) + ", CPU " + juce::String (cpu, 1) + " %");
            }
        }
        if (hasBuckets (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "output", 0); }; const auto x = noise (0.2f, 0.5);
            {   // straight sound: the pot's (half way, so 6 dB down), the input's, none; before the first echo
                float level[3]; for (int d = 0; d < 3; ++d) { Proc p; fresh (p); setP (p, "we_hiss", 0); setP (p, "dry", (float) d); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
                expect (std::abs (level[0] - level[1] + 6.0f) < 0.5f && level[2] < level[1] - 40.0f, name + "dry PREAMP / CLEAN / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " / " + juce::String (level[2], 1) + " dB");
            }
            {   // mono is mono; stereo is two units; WIDTH 0 brings it back
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // when the first echo comes: DELAY at the end, with PRE-DELAY, with SIZE
                int at[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "we_hiss", 0); setP (p, "we_reverb", 10); setP (p, "we_delay", 10); setP (p, "predelay", k == 1 ? 100.0f : 0.0f); setP (p, "we_size", k == 2 ? 10.0f : 5.0f); start (p); const auto y = run (p, sine (600, 0.8f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.3f * top) ++at[k]; }
                expect (std::abs (at[0] / 48.0 - 13.5) < 1.5 && std::abs (at[1] - at[0] - 4800) < 60 && std::abs (at[2] / 48.0 - 26.5) < 2, name + "first echo " + juce::String (at[0] / 48.0, 1) + " ms, PRE-DELAY 100 " + juce::String (at[1] / 48.0, 1) + ", SIZE 10 " + juce::String (at[2] / 48.0, 1));
            }
            {   // its knobs moving while it plays; HISS at rest
                Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); for (auto* id : { "we_reverb", "we_decay", "we_delay", "we_size", "we_tone", "we_drift" }) setP (p, id, a); });
                expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "all its knobs moving: largest step " + juce::String (steepest (y, 4000, 190000), 4));
                float h[3]; for (int k = 0; k < 3; ++k) { Proc q; fresh (q); setP (q, "we_hiss", 5.0f * (float) k); start (q); h[k] = dB (run (q, Buffer (1, 0), 96000), 1, 2); } expect (h[0] < -120 && h[1] < -60 && h[2] < -48, name + "hiss at 0 / 5 / 10: " + juce::String (h[0], 1) + " / " + juce::String (h[1], 1) + " / " + juce::String (h[2], 1) + " dB");
            }
        }
        if (hasPlate (m))
        {
            auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "output", 0); setP (p, "predelay", 0); setP (p, "dry", 2); setP (p, "pl_mix", 10); }; const auto x = noise (0.1f, 0.5);
            {   // straight sound: there or not; before the plate answers
                float level[2]; for (int d = 0; d < 2; ++d) { Proc p; fresh (p); setP (p, "dry", d ? 2.0f : 0.0f); setP (p, "pl_mix", 5); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.15); }
                expect (level[1] < level[0] - 40.0f, name + "dry on / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " dB");
            }
            {   // mono is mono; WIDTH 0 brings it back
                float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
            }
            {   // PRE-DELAY
                int at[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p); setP (p, "predelay", k * 100.0f); start (p); const auto y = run (p, noise (0.5f, 0.005), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.2f * top) ++at[k]; }
                expect (std::abs (at[1] - at[0] - 4800) < 60, name + "PRE-DELAY 100 ms: " + juce::String ((at[1] - at[0]) / 48.0, 1));
            }
            {   // REVERB TIME is what the meter says, at 500 Hz
                float t[3]; const float meant[] { 0.9f, 2.08f, 4.8f }; bool ok = true; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "pl_time", 5.0f * (float) k); start (p); auto in = noise (0.3f, 0.6); juce::IIRFilter f; for (int i = 0; i < 4; ++i) { f.setCoefficients (juce::IIRCoefficients::makeBandPass (fs, 500, 3)); f.reset(); f.processSamples (in.getWritePointer (0), in.getNumSamples()); } in.applyGain (6);
                    const auto y = run (p, in, 48000 * 5); const float span = 0.5f * meant[k]; t[k] = 60.0f * span / (dB (y, 0.7, 0.7 + 0.3 * meant[k]) - dB (y, 0.7 + span, 0.7 + span + 0.3 * meant[k])); ok = ok && std::abs (t[k] / meant[k] - 1) < 0.2f; }
                expect (ok, name + "TIME 0 / 5 / 10, seconds at 500 Hz: " + juce::String (t[0], 2) + " / " + juce::String (t[1], 2) + " / " + juce::String (t[2], 2));
            }
            {   // the bass cut takes off at 100 Hz what is printed on it
                float l[4]; for (int k = 0; k < 4; ++k) { Proc p; fresh (p); setP (p, "pl_time", 0); setP (p, "pl_comp", 0); setP (p, "pl_bass", (float) k); start (p); l[k] = dB (run (p, sine (100, 0.05f, 3), 144000), 1.5, 3); }
                expect (std::abs (l[0] - l[1] - 4) < 1.5f && std::abs (l[0] - l[2] - 10) < 1.5f && std::abs (l[0] - l[3] - 16) < 2, name + "BASS CUT at 100 Hz: -" + juce::String (l[0] - l[1], 1) + " / -" + juce::String (l[0] - l[2], 1) + " / -" + juce::String (l[0] - l[3], 1) + " dB");
            }
            {   // the compressor leaves the quiet alone and holds the loud
                float g[2]; for (int k = 0; k < 2; ++k) { float l[2]; for (int c = 0; c < 2; ++c) { Proc p; fresh (p); setP (p, "pl_comp", (float) c); start (p); l[c] = dB (run (p, sine (500, k ? 0.9f : 0.01f, 2), 96000), 1, 2); } g[k] = l[1] - l[0]; }
                expect (std::abs (g[0]) < 0.3f && g[1] < -2, name + "COMP on something quiet / loud: " + juce::String (g[0], 1) + " / " + juce::String (g[1], 1) + " dB");
            }
            {   // two coils: a sound on the left is not the same thing as one on the right; one coil cannot tell
                float d[2]; for (int two = 0; two < 2; ++two) { Buffer y[2]; for (int side = 0; side < 2; ++side) { Proc p; fresh (p); setP (p, "pl_coils", (float) two); start (p); Buffer in (2, 9600); in.clear(); in.copyFrom (side, 0, x, 0, 0, 9600); y[side] = run (p, in, 24000); } for (int i = 0; i < 24000; ++i) y[0].addSample (0, i, -y[1].getSample (0, i)); d[two] = y[0].getMagnitude (0, 0, 24000); }
                expect (d[0] < 1.0e-5f && d[1] > 0.005f, name + "left against right, one coil / two: " + juce::String (d[0], 6) + " / " + juce::String (d[1], 3));
            }
            {   // SEND off: it rings out. The knock is heard, and not too much
                Proc p; fresh (p); start (p); const auto y = run (p, noise (0.3f, 8), 384000, [&] (int s) { if (s / fs > 2.0) setP (p, "send", 0); }); expect (dB (y, 2.1, 2.3) > dB (y, 1, 2) - 14 && dB (y, 7, 8) < dB (y, 1, 2) - 50, name + "SEND off: " + juce::String (dB (y, 1, 2), 1) + ", 0.2 s later " + juce::String (dB (y, 2.1, 2.3), 1) + ", 5 s later " + juce::String (dB (y, 7, 8), 1) + " dB");
                float k[2]; for (int i = 0; i < 2; ++i) { Proc q; fresh (q); setP (q, "kickamt", i ? 10.0f : 3.0f); start (q); bool done = false; const auto z = run (q, Buffer (1, 0), 48000, [&] (int s) { if (! done && s > 4800) { q.kickNow(); done = true; } }); k[i] = z.getMagnitude (0, 48000); } expect (k[0] > 0.03f && k[1] > k[0] && k[1] < 1.5f, name + "hit softly / hard, peak " + juce::String (k[0], 3) + " / " + juce::String (k[1], 3));
            }
            {   // its knobs moving while it plays
                Proc p; fresh (p); start (p); const auto y = run (p, sine (110, 0.2f, 4), 192000, [&] (int s) { const float a = 5 + 5 * (float) std::sin (s / 9000.0); setP (p, "pl_time", a); setP (p, "pl_mix", 10 - a); setP (p, "pl_bass", (float) ((int) (s / fs / 0.4) % 4)); setP (p, "pl_comp", (float) ((int) (s / fs / 0.3) % 2)); setP (p, "pl_coils", (float) ((int) (s / fs / 0.5) % 2)); });
                expect (finite (y) && steepest (y, 4000, 190000) < 0.08f, name + "all its knobs moving: largest step " + juce::String (steepest (y, 4000, 190000), 4));
            }
        }
        if (! hasSprings (m)) continue;
        auto fresh = [m] (Proc& p) { p.setCurrentProgram (firstOf (p, m)); setP (p, "limiton", 0); setP (p, "lm_gate", 0); };
        const auto x = noise (0.2f, 0.5);
        {   // straight sound: the preamp's, the input's, none. Measured before the springs answer
            float level[3]; for (int d = 0; d < 3; ++d) { Proc p; fresh (p); setP (p, "dry", (float) d); setP (p, "predelay", 200); start (p); level[d] = dB (run (p, x, 48000), 0.05, 0.2); }
            expect (std::abs (level[0] - level[1]) < 12.0f && level[2] < level[1] - 40.0f, name + "dry PREAMP / CLEAN / OFF " + juce::String (level[0], 1) + " / " + juce::String (level[1], 1) + " / " + juce::String (level[2], 1) + " dB");
        }
        {   // mono is mono; stereo is two tanks; WIDTH 0 brings it back
            float d[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "outmode", k > 0); setP (p, "width", k == 2 ? 0.0f : 1.0f); start (p); d[k] = difference (run (p, x, 72000)); }
            expect (d[0] < 1.0e-5f && d[1] > 0.005f && d[2] < 1.0e-5f, name + "left - right: mono " + juce::String (d[0], 6) + ", stereo " + juce::String (d[1], 3) + ", WIDTH 0 " + juce::String (d[2], 6));
        }
        {   // pre-delay
            int at[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "predelay", k * 100.0f); start (p); const auto y = run (p, sine (800, 0.5f, 0.01), 48000); const float top = y.getMagnitude (0, 48000); at[k] = 0; while (at[k] < 47999 && std::abs (y.getSample (0, at[k])) < 0.2f * top) ++at[k]; }
            expect (std::abs (at[1] - at[0] - 4800) < 240, name + "PRE-DELAY 100 ms moves the springs " + juce::String ((at[1] - at[0]) / 48.0, 1) + " ms");
        }
        {   // decay, tension
            float tail[3]; for (int k = 0; k < 3; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "decay", 5.0f * (float) k); start (p); const auto y = run (p, x, 120000); tail[k] = dB (y, 1.5, 2.0) - dB (y, 0.2, 0.5); }
            expect (tail[0] < tail[1] - 3 && tail[1] < tail[2] - 2, name + "DECAY 0 / 5 / 10, tail after 1 s " + juce::String (tail[0], 1) + " / " + juce::String (tail[1], 1) + " / " + juce::String (tail[2], 1) + " dB");
            Buffer a[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p); setP (p, "dry", 2); setP (p, "tension", 10.0f * (float) k); start (p); a[k] = run (p, sine (800, 0.5f, 0.01), 48000); }
            int first[2] { 0, 0 }; for (int k = 0; k < 2; ++k) while (first[k] < 47999 && std::abs (a[k].getSample (0, first[k])) < 0.2f * a[k].getMagnitude (0, 48000)) ++first[k];
            expect (first[0] > first[1], name + "first echo, slack " + juce::String (first[0] / 48.0, 1) + " ms, tight " + juce::String (first[1] / 48.0, 1) + " ms");
        }
        {   // SEND off: the tail rings out, and nothing new comes in
            Proc p; fresh (p); setP (p, "dry", 2); start (p); const auto y = run (p, noise (0.2f, 6), 288000, [&] (int s) { if (s / fs > 1.0) setP (p, "send", 0); });
            expect (dB (y, 1.2, 1.4) > dB (y, 0.5, 1.0) - 25 && dB (y, 5, 6) < dB (y, 0.5, 1.0) - 30, name + "SEND off: " + juce::String (dB (y, 0.5, 1.0), 1) + ", 0.3 s later " + juce::String (dB (y, 1.2, 1.4), 1) + ", 4 s later " + juce::String (dB (y, 5, 6), 1) + " dB");
        }
        {   // a kick is heard, more or less hard
            float pk[2]; for (int k = 0; k < 2; ++k) { Proc p; fresh (p); setP (p, "kickamt", k ? 10.0f : 2.0f); start (p); const auto y = run (p, Buffer (1, 0), 96000, [&, done = false] (int s) mutable { if (s > 20000 && ! done) { done = true; p.kickNow(); } }); pk[k] = y.getMagnitude (20000, 70000); }
            expect (pk[1] > 0.1f && pk[1] < 3.0f && pk[1] > 1.3f * pk[0], name + "kick, peak at 2 and at 10: " + juce::String (pk[0], 3) + ", " + juce::String (pk[1], 3));
        }
    }
    if (part >= 0) { printf ("%d failures\n", failures); return failures != 0; }
    expect (modelNames().size() == kModels && modelNotes().size() == kModels, "one name and one note for each machine: " + juce::String (modelNames().size()) + ", " + juce::String (modelNotes().size()));
    {   // P0RT4Z0's gate: what is left of the tail after each HOLD, with both sides cut together, and nothing cut while it plays; what SATURATION adds
        auto with = [] (bool gate, float hold, float sat, const Buffer& x, float* apart = nullptr) { Proc p; p.setCurrentProgram (firstOf (p, slam)); setP (p, "limiton", 0); setP (p, "output", 0); setP (p, "dry", 2); setP (p, "lm_gate", gate); setP (p, "lm_hold", hold); setP (p, "lm_release", 1); setP (p, "lm_sat", sat); start (p); const auto y = run (p, x, 144000); if (apart) *apart = dB (y, 0.1, 0.5, 0) - dB (y, 0.1, 0.5, 1); return y; };
        const auto x = noise (0.2f, 0.5); juce::String d; bool ok = true; const double expected[] { 0.02, 0.173, 1.5 };
        for (int k = 0; k < 3; ++k) { const auto y = with (true, 5.0f * (float) k, 4, x); int last = 143999; while (last > 0 && std::abs (y.getSample (0, last)) < 0.0003f) --last; const double t = last / fs - 0.5; ok = ok && t > expected[k] && t < expected[k] + 0.17; d << juce::String (1000 * t, 0) << " ms  "; }
        expect (ok, "P0RT4Z0: the tail ends after the last note, HOLD 20, 173, 1500 ms: " + d);
        const auto a = with (true, 5, 4, x), b = with (false, 5, 4, x); expect (std::abs (dB (a, 0.1, 0.5) - dB (b, 0.1, 0.5)) < 0.1f && dB (a, 0.9, 1.4) < dB (b, 0.9, 1.4) - 40, "P0RT4Z0: gate on and off, playing " + juce::String (dB (a, 0.1, 0.5), 1) + " / " + juce::String (dB (b, 0.1, 0.5), 1) + ", 0.4 s later " + juce::String (dB (a, 0.9, 1.4), 1) + " / " + juce::String (dB (b, 0.9, 1.4), 1) + " dB");
        d.clear(); ok = true; float first = 0; for (float q : { 0.0f, 0.5f, 2.0f, 5.0f, 8.0f, 10.0f }) { const auto y = with (false, 5, q, x); const float now = dB (y, 0.1, 0.5); if (q == 0) first = now; ok = ok && std::abs (now - first) < 9; d << juce::String (now, 1) << " (tail " << juce::String (dB (y, 1.0, 1.5) - now, 1) << ")  "; }
        expect (ok, "P0RT4Z0: SATURATION 0, 0.5, 2, 5, 8, 10: " + d + "dB");
        Proc c; c.setCurrentProgram (firstOf (c, slam)); setP (c, "limiton", 0); setP (c, "dry", 2); start (c); const auto v = run (c, sine (110, 0.2f, 4), 192000, [&] (int s) { const float k = 5 + 5 * (float) std::sin (s / 9000.0); setP (c, "lm_sat", k); setP (c, "lm_mix", 10 - k); setP (c, "lm_dwell", k); setP (c, "lm_gate", (float) ((int) (s / fs / 0.3) % 2)); });
        expect (finite (v) && steepest (v, 4000, 190000) < 0.12f, "P0RT4Z0: everything moving: largest step " + juce::String (steepest (v, 4000, 190000), 4));
    }
    {   // the suite is stereo: every preset gives two different sides from a mono take, and keeps what comes in on one side on its side
        juce::String same, spilt;
        for (int i = 0; i < Proc().getNumPrograms(); ++i)
        {
            const auto x = noise (0.2f, 0.4); Proc p; p.setCurrentProgram (i); setP (p, "limiton", 0); start (p); if (p.getProgramName (i) != "Mono Room Mic" /* one microphone, on purpose; its dry sound is stereo */ && difference (run (p, x, 24000)) < 0.01f) same << p.getProgramName (i) << ", ";
            Buffer left (2, x.getNumSamples()); left.clear(); left.copyFrom (0, 0, x, 0, 0, x.getNumSamples()); Proc q; q.setCurrentProgram (i); setP (q, "limiton", 0); start (q); const auto y = run (q, left, 24000); if (q.getProgramName (i) != "Record Button" /* only the springs of 4RC0 1R1S, whose one coil hears both sides together */ && q.getProgramName (i) != "Steel On A Send" /* only the plate, whose one coil does the same */ && q.getProgramName (i) != "Down The Pipe" /* only the far end of the pool, where both microphones hear both loudspeakers */ && dB (y, 0.1, 0.4, 0) < dB (y, 0.1, 0.4, 1) + 2) spilt << q.getProgramName (i) << " " << juce::String (dB (y, 0.1, 0.4, 0) - dB (y, 0.1, 0.4, 1), 1) << " dB, ";
        }
        expect (same.isEmpty(), "every preset is stereo " + same); expect (spilt.isEmpty(), "left stays on the left " + spilt);
    }
    {   // changing machine and output while playing: no click
        Proc p; p.setCurrentProgram (firstOf (p, surf)); start (p);
        const auto y = run (p, sine (110, 0.2f, 8), 384000, [&] (int s) { setP (p, "model", (float) ((int) (s / fs / 0.9) % kModels)); setP (p, "outmode", (float) ((int) (s / fs / 0.35) % 2)); });
        expect (finite (y) && steepest (y, 4000, 384000) < 0.12f, "changes of machine and output: largest step " + juce::String (steepest (y, 4000, 384000), 3) + ", peak " + juce::String (y.getMagnitude (0, 384000), 3));
    }
    {   // 4RC0 1R1S: OFF is the input, RECORD has no straight sound, TAPE MODE says who hears which spring
        auto with = [] (float mode, float tape, float pre, const Buffer& x) { Proc p; p.setCurrentProgram (firstOf (p, rainbow)); setP (p, "limiton", 0); setP (p, "output", 0); setP (p, "ri_mode", mode); setP (p, "ri_tape", tape); setP (p, "predelay", pre); start (p); auto y = run (p, x, 72000); return y; };
        const auto x = noise (0.2f, 0.5); const float in = dB (x, 0.1, 0.4), offLevel = dB (with (1, 2, 0, x), 0.1, 0.4), offTail = dB (with (1, 2, 0, x), 0.6, 1.0), straight = dB (with (0, 2, 200, x), 0.05, 0.2), record = dB (with (2, 2, 200, x), 0.05, 0.2);
        expect (std::abs (offLevel - in) < 0.5f && offTail < -80 && std::abs (straight - in) < 0.5f && record < in - 60, "4RC0 1R1S: input " + juce::String (in, 1) + ", OFF " + juce::String (offLevel, 1) + " (tail " + juce::String (offTail, 1) + "), ON before the springs " + juce::String (straight, 1) + ", RECORD " + juce::String (record, 1) + " dB");
        juce::String d; bool ok = true; for (int t = 0; t < 5; ++t) { const auto y = with (2, (float) t, 0, x); const float m = difference (y); ok = ok && (t < 2 ? m < 1.0e-3f : m > 0.02f); d << juce::String (m, 4) << " (" << juce::String (dB (y, 0.2, 0.5, 0), 1) << " / " << juce::String (dB (y, 0.2, 0.5, 1), 1) << " dB)  "; }
        expect (ok, "4RC0 1R1S, left - right in B, A, OFF, A > B, B > A: " + d);
    }
    {   // the state comes back
        Proc p; p.setCurrentProgram (firstOf (p, kicker) + 1); setP (p, "ki_direct", 3.3f); setP (p, "predelay", 77); setP (p, "vr_decay", 2.0f); juce::MemoryBlock mb; p.getStateInformation (mb); Proc q; q.setStateInformation (mb.getData(), (int) mb.getSize()); bool same = q.getCurrentProgram() == p.getCurrentProgram();
        for (auto* a : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (a)) same = same && std::abs (r->getValue() - q.apvts.getParameter (r->paramID)->getValue()) < 1.0e-3f;
        expect (same, "the state comes back");
    }
    {   // a mono track
        Proc p; p.setPlayConfigDetails (1, 2, fs, block); p.setCurrentProgram (firstOf (p, surf)); p.prepareToPlay (fs, block); Buffer io (2, block); juce::MidiBuffer midi; float mag = 0; const auto x = sine (300, 0.2f, 1);
        for (int s = 0; s + block <= 48000; s += block) { io.clear(); io.copyFrom (0, 0, x, 0, s, block); p.processBlock (io, midi); mag = std::max (mag, io.getMagnitude (1, 0, block)); }
        expect (mag > 0.02f && finite (io), "mono in, stereo out: " + juce::String (mag, 3));
    }
    // the mouse reaches every control of a box, in the coordinates of its picture
    struct C { const char* id; int x, y, dy; }; struct F { int model, left; std::vector<C> controls; };
    for (const F& f : std::vector<F> { { surf, 0, { { "sf_gain", 172, 306, -60 }, { "sf_blend", 387, 306, 60 }, { "sf_tone", 602, 306, 60 }, { "sf_reverb", 1060, 334, 0 }, { "power", 1220, 334, 0 } } },
                                       { suitcase, 0, { { "ma_intensity", 436, 356, -60 }, { "ma_normal", 684, 356, 60 }, { "ma_dwell", 874, 334, 60 }, { "ma_reverb", 1220, 344, 0 }, { "ma_mike", 222, 270, 0 }, { "power", 1068, 344, 0 } } },
                                       { kicker, 0, { { "ki_direct", 127, 378, -60 }, { "ki_reverb", 299, 378, 60 }, { "ki_dwell", 471, 378, 60 }, { "tension", 643, 378, 60 }, { "kickamt", 815, 378, 60 }, { "ki_old", 1118, 414, 0 }, { "ki_kill", 1230, 414, 0 }, { "kick", 1106, 160, 0 }, { "kick", 471, 146, 0 }, { "power", 980, 414, 0 } } },
                                       { faro, 0, { { "fa_volume", 772, 138, 60 }, { "fa_bass", 914, 138, -60 }, { "fa_treble", 1056, 138, 60 }, { "fa_reverb", 1198, 138, -60 }, { "fa_lock", 337, 444, 0 }, { "power", 748, 346, 0 } } },
                                       { neptune, 0, { { "ne_reverb", 240, 398, -60 }, { "ne_foot", 1210, 284, 0 }, { "ne_strong", 92, 246, 0 }, { "power", 980, 372, 0 } } },
                                       { breaker, 0, { { "fu_dwell", 704, 124, 60 }, { "fu_mixer", 884, 124, 60 }, { "fu_tone", 1064, 124, 60 }, { "fu_reverb", 1212, 124, 0 }, { "power", 108, 124, 0 } } },
                                       { jolt, 0, { { "sr_range", 410, 199, -80 }, { "sr_intensity", 620, 199, -60 }, { "sr_reverb", 1090, 430, 0 }, { "power", 226, 199, 0 } } },
                                       { rainbow, 0, { { "ri_time", 1090, 182, -60 }, { "ri_tape", 1150, 346, 0 }, { "ri_tape", 1090, 402, 80 }, { "ri_mode", 756, 395, 0 }, { "power", 180, 396, 0 } } },
                                       { fan, 0, { { "pi_time", 615, 413, 60 }, { "pi_mode", 835, 400, 0 }, { "pi_two", 1080, 400, 0 }, { "power", 190, 400, 0 } } },
                                       { lizard, 0, { { "lt_mix", 916, 306, 60 }, { "lt_foot", 1130, 372, 0 } } },
                                       { cathedral, 0, { { "ca_prog", 141, 377, 0 }, { "ca_prog", 240, 366, -80 }, { "ca_a", 462, 354, 60 }, { "ca_b", 626, 354, -60 }, { "ca_c", 790, 354, 60 }, { "ca_mix", 972, 354, -60 }, { "ca_effect", 1114, 339, 0 }, { "power", 1114, 438, 0 } } },
                                       { fog, 0, { { "ni_size", 150, 360, 60 }, { "ni_time", 298, 360, 60 }, { "ni_tone", 446, 360, -60 }, { "ni_speed", 604, 360, -60 }, { "ni_depth", 752, 360, -60 }, { "ni_mix", 906, 360, 60 }, { "ni_sway", 776, 260, 0 }, { "ni_bloom", 1034, 360, 0 }, { "ni_foot", 1116, 360, 0 }, { "power", 1195, 360, 0 } } },
                                       { well, 0, { { "we_reverb", 1068, 190, 60 }, { "we_decay", 964, 412, 60 }, { "we_delay", 1172, 412, 60 }, { "power", 118, 457, 0 } } },
                                       { slam, 0, { { "lm_dwell", 232, 390, 60 }, { "lm_mix", 392, 390, 60 }, { "lm_sat", 558, 390, -60 }, { "lm_thresh", 846, 390, -60 }, { "lm_hold", 988, 390, -60 }, { "lm_release", 1130, 390, -60 }, { "lm_gate", 714, 390, 0 }, { "power", 112, 390, 0 } } },
                                       { abyss, 0, { { "bk_mix", 590, 214, 60 }, { "bk_damp", 746, 214, -60 }, { "bk_decay", 902, 214, -60 }, { "bk_volume", 1058, 214, 60 }, { "bk_endless", 1206, 214, 0 }, { "bk_fall", 772, 414, 0 }, { "bk_foot", 1076, 414, 0 } } },
                                       { baths, 0, { { "az_room", 958, 185, 0 }, { "az_room", 886, 232, 80 }, { "az_send", 1036, 230, 60 }, { "az_mix", 1186, 230, 60 }, { "az_bass", 862, 392, 60 }, { "az_top", 980, 392, 60 }, { "az_mics", 1098, 392, 60 }, { "az_steam", 1212, 392, 60 }, { "power", 838, 90, 0 } } },
                                     })
    {
        Proc p; p.setCurrentProgram (firstOf (p, f.model)); start (p); ReverbSuiteView view (p); view.setVisible (true); ReverbFace* face = nullptr; for (auto* c : view.getChildren()) if (auto* q = dynamic_cast<ReverbFace*> (c); q && q->isVisible()) face = q;
        for (const C& c : f.controls)
        {
            const float was = getP (p, c.id); auto* at = face->getComponentAt (juce::Point<int> (c.x - f.left, c.y)); const auto a = at->getLocalPoint (face, juce::Point<int> (c.x - f.left, c.y).toFloat()), b = a.translated (0, (float) c.dy); const auto now = juce::Time::getCurrentTime();
            auto ev = [&] (juce::Point<float> q) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, at, at, now, a, now, 1, q != a); };
            at->mouseDown (ev (a)); if (c.dy) at->mouseDrag (ev (b)); at->mouseUp (ev (b)); expect (std::abs (getP (p, c.id) - was) > 0.01f, juce::String ("mouse on ") + c.id);
        }
    }
    printf ("%d failures\n", failures);
    return failures != 0;
}
