// Offline render (ZURR4 3CH0): a take through every preset, a few checks and pictures of the window.
// RenderEchoSuite <out dir>   DI=<mono 48 kHz wav>   GUI=1 for the pictures only   PRESET=<n> for one   CHECK=1 for the checks only
#include "../Source/echoes/EchoSuiteEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "suite_checks.h"

using Proc = EchoSuiteProcessor;
static constexpr double fs = 48000; static constexpr int block = 256;
static void setP (Proc& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static void start (Proc& p) { p.setPlayConfigDetails (2, 2, fs, block); p.prepareToPlay (fs, block); }
static juce::AudioBuffer<float> run (Proc& p, const juce::AudioBuffer<float>& in, int total, std::function<void (double)> move = {}, double* cpu = nullptr)
{
    juce::AudioBuffer<float> out (2, total); juce::MidiBuffer midi; const double t0 = juce::Time::getMillisecondCounterHiRes();
    for (int s = 0; s < total; s += block)
    {
        const int n = juce::jmin (block, total - s), have = juce::jlimit (0, n, in.getNumSamples() - s); juce::AudioBuffer<float> io (2, n); io.clear();
        if (have > 0) for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, in, 0, s, have);
        if (move) move (s / fs);
        p.processBlock (io, midi); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
    }
    if (cpu) *cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 10.0 / (total / fs);
    return out;
}
static void save (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, (unsigned) b.getNumChannels(), 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static juce::AudioBuffer<float> sine (double hz, float amp, double seconds) { juce::AudioBuffer<float> b (1, (int) (seconds * fs)); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / fs)); return b; }
static void shot (const juce::File& f, std::function<void (Proc&)> prep, float level = 0.25f)
{
    Proc p; start (p); prep (p); run (p, sine (220, level, 0.6), 28800);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; juce::File dir (argc > 1 ? argv[1] : "."); dir.createDirectory();
    if (std::getenv ("MATCH"))      // M0=, M1=: from this machine to that one
    {
        SuiteChecks<Proc> c; c.choose = [] (Proc& p, int m) { p.chooseModel (m); }; c.model = [] (Proc& p) { return p.model(); }; c.volume = [] (Proc&) { return juce::String ("output"); }; c.knob = "input"; c.acts = { "di_finger", "oc_finger", "du_finger" };
        for (int m = std::getenv ("M0") ? std::atoi (std::getenv ("M0")) : 0; m <= (std::getenv ("M1") ? std::atoi (std::getenv ("M1")) : (int) echoes::kModels - 1); ++m) c.models.push_back (m);
        return c.run();
    }
    const bool check = std::getenv ("CHECK") != nullptr; const char* one = std::getenv ("PRESET");
    if (! check && ! one)
    {
        if (std::getenv ("MENU"))      // MENU=1: the list of machines, open
        {
            Proc p; start (p); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); auto* c = ed->getComponentAt (ed->getWidth() / 2, 114 * ed->getWidth() / 1320); const auto at = c->getLocalBounds().getCentre().toFloat(); const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c, now, at, now, 1, false); c->mouseDown (e); c->mouseUp (e);
            const auto f = dir.getChildFile ("gui_menu.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), os); return 0;
        }
        shot (dir.getChildFile ("gui_mini.png"), [] (Proc& p) { p.setCurrentProgram (3); });
        shot (dir.getChildFile ("gui_super.png"), [] (Proc& p) { p.setCurrentProgram (8); });
        shot (dir.getChildFile ("gui_super_reverb_sync.png"), [] (Proc& p) { p.setCurrentProgram (9); setP (p, "sync", 1); }, 0.7f);
        shot (dir.getChildFile ("gui_super_off.png"), [] (Proc& p) { p.setCurrentProgram (8); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_ng4.png"), [] (Proc& p) { p.setCurrentProgram (15); });
        shot (dir.getChildFile ("gui_adv.png"), [] (Proc& p) { p.setCurrentProgram (16); p.apvts.state.setProperty ("advOpen", true, nullptr); });
        shot (dir.getChildFile ("gui_baby.png"), [] (Proc& p) { p.setCurrentProgram (20); });
        shot (dir.getChildFile ("gui_baby_sync.png"), [] (Proc& p) { p.setCurrentProgram (24); });
        shot (dir.getChildFile ("gui_baby_off.png"), [] (Proc& p) { p.setCurrentProgram (22); setP (p, "power", 0); setP (p, "tape", 0); setP (p, "send", 0); });
        shot (dir.getChildFile ("gui_oil.png"), [] (Proc& p) { p.setCurrentProgram (26); });
        shot (dir.getChildFile ("gui_oil_sync.png"), [] (Proc& p) { p.setCurrentProgram (30); });
        shot (dir.getChildFile ("gui_oil_off.png"), [] (Proc& p) { p.setCurrentProgram (27); setP (p, "power", 0); setP (p, "oc_long", 0); });
        shot (dir.getChildFile ("gui_slap.png"), [] (Proc& p) { p.setCurrentProgram (31); });
        shot (dir.getChildFile ("gui_slap_sync.png"), [] (Proc& p) { p.setCurrentProgram (35); });
        shot (dir.getChildFile ("gui_slap_off.png"), [] (Proc& p) { p.setCurrentProgram (33); setP (p, "power", 0); setP (p, "send", 0); });
        shot (dir.getChildFile ("gui_disc.png"), [] (Proc& p) { p.setCurrentProgram (38); });
        shot (dir.getChildFile ("gui_disc_sync.png"), [] (Proc& p) { p.setCurrentProgram (39); setP (p, "sync", 1); });
        shot (dir.getChildFile ("gui_disc_keys.png"), [] (Proc& p) { p.setCurrentProgram (36); setP (p, "tape", 0); });
        shot (dir.getChildFile ("gui_baby_30.png"), [] (Proc& p) { p.setCurrentProgram (20); setP (p, "eb_time", 30); });
        shot (dir.getChildFile ("gui_disc_off.png"), [] (Proc& p) { p.setCurrentProgram (36); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_siren.png"), [] (Proc& p) { p.setCurrentProgram (48); });
        shot (dir.getChildFile ("gui_siren_sync.png"), [] (Proc& p) { p.setCurrentProgram (52); });
        shot (dir.getChildFile ("gui_siren_off.png"), [] (Proc& p) { p.setCurrentProgram (49); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_milan.png"), [] (Proc& p) { p.setCurrentProgram (54); });
        shot (dir.getChildFile ("gui_milan_sync.png"), [] (Proc& p) { p.setCurrentProgram (58); });
        shot (dir.getChildFile ("gui_milan_all.png"), [] (Proc& p) { p.setCurrentProgram (59); });
        shot (dir.getChildFile ("gui_milan_off.png"), [] (Proc& p) { p.setCurrentProgram (57); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_duette.png"), [] (Proc& p) { p.setCurrentProgram (60); });
        shot (dir.getChildFile ("gui_duette_sync.png"), [] (Proc& p) { p.setCurrentProgram (64); });
        shot (dir.getChildFile ("gui_duette_both.png"), [] (Proc& p) { p.setCurrentProgram (62); setP (p, "send", 0); });
        shot (dir.getChildFile ("gui_duette_off.png"), [] (Proc& p) { p.setCurrentProgram (63); setP (p, "power", 0); });
        shot (dir.getChildFile ("gui_duette_finger.png"), [] (Proc& p) { p.setCurrentProgram (60); setP (p, "du_finger", 1); });
        shot (dir.getChildFile ("gui_swiss.png"), [] (Proc& p) { p.setCurrentProgram (42); });
        shot (dir.getChildFile ("gui_swiss_sync.png"), [] (Proc& p) { p.setCurrentProgram (46); });
        shot (dir.getChildFile ("gui_swiss_off.png"), [] (Proc& p) { p.setCurrentProgram (44); setP (p, "power", 0); });
        if (std::getenv ("GUI")) return 0;
    }
    if (! check)
    {
        juce::AudioBuffer<float> di; { juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (juce::File (std::getenv ("DI"))), true)); di.setSize (1, (int) rd->lengthInSamples); rd->read (&di, 0, di.getNumSamples(), 0, true, false); }
        const int total = di.getNumSamples() + (int) (fs * 3);
        const float in = juce::Decibels::gainToDecibels (di.getRMSLevel (0, 0, di.getNumSamples()));
        Proc names;
        for (int i = one ? atoi (one) : 0; i < (one ? atoi (one) + 1 : names.getNumPrograms()); ++i)
        {
            Proc p; p.setCurrentProgram (i); setP (p, "limiton", 0); start (p); double cpu = 0; const char* hold = std::getenv ("HOLD");      // HOLD=a,b: a finger on the disc from second a to second b
            const double from = hold ? atof (hold) : 0, to = hold ? atof (std::strchr (hold, ',') + 1) : 0; std::function<void (double)> press; if (hold) press = [&] (double t) { for (auto* id : { "di_finger", "oc_finger", "du_finger" }) setP (p, id, t > from && t < to ? 1.0f : 0.0f); };
            const auto out = run (p, di, total, press, &cpu); bool finite = true;
            for (int c = 0; c < 2; ++c) for (int s = 0; s < total; ++s) finite = finite && std::isfinite (out.getSample (c, s));
            printf ("%02d %-20s peak %.3f  rms %.1f dB (DI %.1f)  finite %d  cpu %.1f%%\n", i, p.getProgramName (i).toRawUTF8(), out.getMagnitude (0, total), juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, di.getNumSamples())), in, finite, cpu);
            save (dir.getChildFile (juce::String (i).paddedLeft ('0', 2) + "_" + p.getProgramName (i).toLowerCase().replaceCharacters (" -", "__") + ".wav"), out);
        }
        if (one) return 0;
    }

    {   // POWER off is the input
        for (int m = 0; m < echoes::kModels; ++m) { double err = 0; Proc p; setP (p, "model", (float) m); setP (p, "power", 0); setP (p, "limiton", 0); start (p); const auto x = sine (380, 0.2f, 0.5), y = run (p, x, 24000); for (int i = 4000; i < 24000; ++i) err = std::max (err, (double) std::abs (y.getSample (0, i) - x.getSample (0, i - p.getLatencySamples())));
        printf ("power off, machine %d: error %.2g\n", m, err); }
    }
    {   // changing machine while playing: no click, and it works with every one
        Proc p; setP (p, "hiss", 0); start (p); const auto y = run (p, sine (110, 0.2f, 6), 288000, [&] (double t) { setP (p, "model", (float) ((int) (t / 0.7) % echoes::kModels)); });
        float step = 0; for (int i = 1; i < 288000; ++i) step = std::max (step, std::abs (y.getSample (0, i) - y.getSample (0, i - 1))); printf ("machine changes: largest step %.3f, peak %.3f\n", step, y.getMagnitude (0, 288000));
    }
    for (int prog : { 7, 9, 11, 16, 20, 26, 28, 31, 38, 43, 48, 55, 60, 62, 63 })      // where the last echo falls, without and with SYNC (120 bpm)
        for (int sync : { 0, 1 })
        {
            Proc p; p.setCurrentProgram (prog); setP (p, "sync", (float) sync); setP (p, "div", 3); setP (p, "dry", 2); setP (p, "wow", 0); setP (p, "wear", 0); setP (p, "hiss", 0); setP (p, "limiton", 0); setP (p, "su_duration", 0); setP (p, "ng_duration", 0); setP (p, "eb_repeats", 0); setP (p, "oc_reverb", 0); setP (p, "oc_direct", 0); setP (p, "sl_blend", 10); setP (p, "sw_duration", 0); setP (p, "di_selector", 0); setP (p, "sk_sustain", 0); setP (p, "mz_repeat", 0); setP (p, "du_reverb", 0); setP (p, "du_direct", 0); setP (p, "du_echo", 10); start (p);
            auto x = sine (1000, 0.2f, 0.01); const auto y = run (p, x, 60000); int last = 0; const float pk = y.getMagnitude (0, 60000); for (int i = 0; i < 60000; ++i) if (std::abs (y.getSample (0, i)) > 0.3f * pk) last = i;
            printf ("%-16s sync %d: last echo ends at %.0f ms, shown %.0f %.0f %.0f\n", p.getProgramName (prog).toRawUTF8(), sync, last / fs * 1000 - 10, p.headMs[0].load(), p.headMs[1].load(), p.headMs[2].load());
        }
    struct C { const char* id; float x, y, dx, dy; };      // the mouse reaches every control of a front
    const std::pair<int, std::vector<C>> fronts[] {
        { 20, { { "eb_record", 530, 384, 0, -60 }, { "eb_repeats", 690, 384, 0, -60 }, { "eb_echo", 850, 384, 0, -60 }, { "eb_tone", 1010, 384, 0, 60 }, { "eb_time", 300, 340, 60, 10 }, { "power", 72, 334, 0, 0 }, { "tape", 72, 440, 0, 0 }, { "send", 1130, 384, 0, 0 } } },
        { 26, { { "oc_echo", 150, 176, 0, -60 }, { "oc_reverb", 310, 176, 0, 60 }, { "oc_direct", 700, 176, 0, 60 }, { "oc_time", 150, 412, 0, 60 }, { "oc_oil", 310, 412, 0, -60 }, { "oc_long", 460, 160, 0, 0 }, { "oc_short", 550, 160, 0, 0 }, { "power", 822, 168, 0, 0 } } },
        { 31, { { "sl_gain", 270, 136, 0, -60 }, { "sl_blend", 470, 128, 0, 60 }, { "sl_repeats", 670, 136, 0, -60 }, { "sl_time", 830, 105, 0, 0 }, { "sl_time", 830, 150, 0, 0 }, { "sl_filter", 130, 128, 0, 0 }, { "send", 1130, 414, 0, 0 }, { "power", 1220, 128, 0, 0 } } },
        { 36, { { "di_input", 130, 426, 0, -60 }, { "di_length", 296, 426, 0, -60 }, { "di_volume", 462, 426, 0, 60 }, { "di_treble", 858, 426, 0, -60 }, { "di_selector", 1024, 426, 0, -160 }, { "di_switch", 1190, 426, 0, -80 }, { "di_speed", 1112, 122, 0, 60 }, { "tape", 592, 295, 0, 0 }, { "send", 660, 295, 0, 0 }, { "power", 728, 295, 0, 0 } } },
        { 42, { { "sw_modulation", 420, 360, 0, 60 }, { "sw_strength", 560, 360, 0, 60 }, { "sw_duration", 700, 360, 0, -60 }, { "sw_tone", 840, 360, 0, 60 }, { "sw_speed", 980, 360, 0, 60 }, { "sw_echo1", 100, 400, 0, 0 }, { "sw_echo2", 162, 400, 0, 0 }, { "sw_echo3", 224, 400, 0, 0 }, { "sw_headb", 286, 400, 0, 0 }, { "tape", 1112, 386, 0, 0 }, { "power", 1214, 386, 0, 0 } } },
        { 48, { { "sk_sustain", 136, 292, 0, -60 }, { "sk_volume", 318, 292, 0, -60 }, { "sk_level", 500, 292, 0, 60 }, { "sk_time", 290, 104, 90, 0 }, { "sk_time", 200, 104, 0, 0 }, { "tape", 260, 428, 0, 0 }, { "send", 384, 428, 0, 0 }, { "power", 136, 428, 0, 0 } } },
        { 55, { { "mz_micro", 404, 252, 0, 60 }, { "mz_repeat", 514, 252, 0, -60 }, { "mz_speed", 624, 252, 0, 60 }, { "mz_treble", 784, 168, 0, -60 }, { "mz_bass", 898, 168, 0, -60 }, { "mz_volume", 1012, 168, 0, 60 }, { "mz_mix", 790, 364, 0, 60 }, { "mz_meter", 193, 368, 0, -160 },
                { "mz_kecho", 394, 146, 0, 0 }, { "mz_khalo", 474, 146, 0, 0 }, { "mz_kreverb", 554, 146, 0, 0 }, { "mz_krepet", 634, 146, 0, 0 }, { "mz_head1", 394, 388, 0, 0 }, { "mz_head2", 474, 388, 0, 0 }, { "mz_head3", 554, 388, 0, 0 }, { "mz_head4", 634, 388, 0, 0 },
                { "power", 910, 354, 0, 0 }, { "tape", 1012, 354, 0, 0 }, { "send", 1174, 326, 0, 0 } } },
        { 60, { { "du_echo", 224, 236, 0, -60 }, { "du_reverb", 510, 236, 0, -60 }, { "du_delay", 796, 236, 0, -160 }, { "du_direct", 668, 436, 0, -60 }, { "du_speed", 778, 436, 0, 60 }, { "du_oil", 888, 436, 0, -60 }, { "send", 540, 436, 0, 0 }, { "power", 1224, 436, 0, 0 } } } };
    for (const auto& [prog, controls] : fronts)
    {
        Proc p; p.setCurrentProgram (prog); start (p); EchoSuiteView view (p); juce::Component* f = nullptr; for (auto* c : view.getChildren()) if (auto* q = dynamic_cast<EchoFace*> (c); q && q->isVisible()) f = q;
        auto mouse = [&] (float x, float y, float dx, float dy)
        {
            auto* c = f->getComponentAt ((int) x, (int) y); if (c == nullptr || c == f) return; const auto a = c->getLocalPoint (f, juce::Point<float> (x, y)), b = a + juce::Point<float> (dx, dy); const auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto now = juce::Time::getCurrentTime();
            auto ev = [&] (juce::Point<float> at) { return juce::MouseEvent (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c, now, a, now, 1, at != a); };
            c->mouseDown (ev (a)); if (dx != 0 || dy != 0) c->mouseDrag (ev (b)); c->mouseUp (ev (b));
        };
        for (const C& c : controls)
        { const float was = p.apvts.getRawParameterValue (c.id)->load(); mouse (c.x, c.y, c.dx, c.dy); const float is = p.apvts.getRawParameterValue (c.id)->load(); printf ("mouse on %-10s %.2f -> %.2f %s\n", c.id, was, is, std::abs (was - is) > 0.01f ? "ok" : "DEAD"); }
        if (prog == 36 || prog == 26 || prog == 60)
        {   // a finger on the disc: pressed and let go; and with a steady tone in the echo it stops, silent, and comes back
            const char* id = prog == 36 ? "di_finger" : prog == 26 ? "oc_finger" : "du_finger"; const juce::Point<float> at (prog == 36 ? 600.0f : prog == 26 ? 1062.0f : 1096.0f, prog == 36 ? 150.0f : 260.0f); auto* c = f->getComponentAt (at.toInt()); const auto a = c->getLocalPoint (f, at); const auto now = juce::Time::getCurrentTime(); const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), a, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c, now, a, now, 1, false);
            auto* held = p.apvts.getRawParameterValue (id); c->mouseDown (e); const float down = held->load(); c->mouseUp (e); printf ("finger on the disc: %.0f, let go: %.0f\n", down, held->load());
            Proc q; q.setCurrentProgram (prog); setP (q, "di_selector", 0); setP (q, "du_reverb", 0); setP (q, "oc_reverb", 0); setP (q, "dry", 2); setP (q, "hiss", 0); setP (q, "wow", 0); setP (q, "wear", 0); start (q);
            const auto y = run (q, sine (440, 0.1f, 5), 240000, [&] (double t) { setP (q, id, t > 1.5 && t < 3.0 ? 1.0f : 0.0f); }); printf ("  440 Hz through it, level and pitch:"); float step = 0;
            for (int i = 1; i < 240000; ++i) step = std::max (step, std::abs (y.getSample (0, i) - y.getSample (0, i - 1)));
            for (double t : { 1.3, 1.6, 1.7, 1.8, 2.5, 3.2, 3.5, 3.8, 4.5 }) { const int n = (int) (t * fs); int up = 0; for (int i = n; i < n + 4800; ++i) up += y.getSample (0, i) <= 0 && y.getSample (0, i + 1) > 0; printf ("  %.1f s %.3f %d Hz", t, y.getMagnitude (0, n, 4800), up * 10); }
            printf ("; largest step %.3f\n", step);
        }
        if (prog != 20) continue;
        setP (p, "sync", 1); const float was = p.apvts.getRawParameterValue ("div")->load(); mouse (300, 340, 100, 10); printf ("mouse on the needle in SYNC: division %.0f -> %.0f\n", was, p.apvts.getRawParameterValue ("div")->load());
    }
    for (const bool late : { false, true })
    {   // a host that gives less room than asked for, during the call or a moment later (as in render_suite.cpp): all of the window has to be in it, and shutting the drawer gives the size back
        struct Host : juce::Component, juce::Timer
        {
            void childBoundsChanged (juce::Component*) override { if (inside) return; if (late) { startTimer (60); return; } answer (false); }
            void timerCallback() override { stopTimer(); answer (true); }
            void answer (bool tell) { const juce::ScopedValueSetter<bool> guard (inside, true); setSize (juce::jmin (1000, ed->getWidth()), juce::jmin (640, ed->getHeight())); if (tell) ed->setBounds (getLocalBounds()); }
            juce::AudioProcessorEditor* ed = nullptr; bool late = false, inside = false;
        };
        Proc p; Host host; host.late = late; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = dynamic_cast<EchoSuiteEditor&> (*ed);
        e.setScale (0.7f); host.ed = ed.get(); host.setSize (ed->getWidth(), ed->getHeight()); host.addAndMakeVisible (*ed);
        auto wait = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (900); };
        auto tab = [&e] { for (auto* c : e.view.getChildren()) if (auto* b = dynamic_cast<AdvancedTab*> (c)) b->onClick(); };
        auto fits = [&] { const auto v = e.getLocalArea (&e.view, e.view.getLocalBounds()); return host.getLocalBounds().expanded (1).contains (ed->getBounds()) && ed->getLocalBounds().expanded (1).contains (v); };
        wait(); const int w = ed->getWidth(), h = ed->getHeight(); bool ok = fits();
        for (int k = 0; k < 2; ++k) { tab(); wait(); printf ("ADVANCED open in 1000 x 640: window %d x %d, scale %.3f\n", ed->getWidth(), ed->getHeight(), e.getScale()); ok = ok && fits() && e.getScale() > 0.4f; tab(); wait(); ok = ok && fits() && std::abs (ed->getWidth() - w) <= 1 && std::abs (ed->getHeight() - h) <= 1; }
        host.removeChildComponent (ed.get()); ed.reset(); juce::PropertiesFile prefs (suite::settingsFile()); prefs.removeValue ("windowScale"); prefs.saveIfNeeded();
        printf ("the window fits, host answers %s: %s\n", late ? "late" : "at once", ok ? "ok" : "CUT");
    }
    {   // INSTR. 2 of the SUP3R 62 hears the side-chain
        for (int src : { 0, 1 })
        {
            Proc p; auto l = p.getBusesLayout(); l.inputBuses.getReference (1) = juce::AudioChannelSet::stereo(); p.setBusesLayout (l); p.setCurrentProgram (7); setP (p, "su_vol1", 0); setP (p, "su_vol2", 6); setP (p, "in2", 1); setP (p, "hiss", 0); p.setRateAndBufferSizeDetails (fs, block); p.prepareToPlay (fs, block);
            juce::MidiBuffer midi; float mag = 0; for (int k = 0; k < 60; ++k) { juce::AudioBuffer<float> io (4, block); io.clear(); for (int i = 0; i < block; ++i) for (int c = 0; c < 2; ++c) io.setSample (2 * src + c, i, 0.2f * std::sin (0.05f * (float) (k * block + i))); p.processBlock (io, midi); if (k > 30) mag = std::max (mag, io.getMagnitude (0, 0, block)); }
            printf ("INSTR. 2 from the %s: %.4f\n", src ? "side-chain" : "main input", mag);
        }
    }
    {
        Proc p; p.setCurrentProgram (15); setP (p, "ng_head1", 3.5f); juce::MemoryBlock mb; p.getStateInformation (mb); Proc q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        printf ("state %s\n", q.model() == 2 && std::abs (q.apvts.getRawParameterValue ("ng_head1")->load() - 3.5f) < 0.01f && q.getCurrentProgram() == 15 ? "ok" : "LOST");
    }
    for (double rate : { 44100.0, 96000.0, 192000.0 }) { Proc p; p.setPlayConfigDetails (2, 2, rate, 512); for (int m = 0; m < echoes::kModels; ++m) { setP (p, "model", (float) m); p.prepareToPlay (rate, 512); const auto y = run (p, sine (220, 0.2f, 0.3), 14000); printf ("%.0f Hz machine %d: peak %.3f latency %d\n", rate, m, y.getMagnitude (0, 14000), p.getLatencySamples()); } }
    return 0;
}
