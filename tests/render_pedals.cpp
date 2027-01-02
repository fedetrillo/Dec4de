// The pedal board (or a single pedal) offline: every preset, moves of the board while it sounds, cost, and pictures of the window.
// RenderPedalBoard <out dir>   DI=<mono wav>   GUI=1 pictures only
#include "../Source/pedals/PedalEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "suite_checks.h"
#include <chrono>

static juce::AudioBuffer<float> load (const juce::String& path)
{
    juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (juce::File (path)));
    juce::AudioBuffer<float> b (1, r ? (int) r->lengthInSamples : 48000); b.clear(); if (r) r->read (&b, 0, b.getNumSamples(), 0, true, false); return b;
}
static void save (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile(); juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> o (w.createWriterFor (new juce::FileOutputStream (f), 48000, 2, 24, {}, 0)); o->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
struct Result { juce::AudioBuffer<float> out; double seconds; float jump; };
// move: called before each block with the time in seconds
static Result run (PedalProcessor& p, const juce::AudioBuffer<float>& in, std::function<void (double)> move = {})
{
    const int block = 256, n = in.getNumSamples(); juce::AudioBuffer<float> out (2, n), io (2, block); out.clear(); juce::MidiBuffer midi; double t = 0; float jump = 0, last = 0;
    for (int s = 0; s + block <= n; s += block)
    {
        if (move) move (s / 48000.0);
        for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, in, 0, s, block);
        const auto a = std::chrono::steady_clock::now(); p.processBlock (io, midi); t += std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count();
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, block);
        for (int i = 0; i < block; ++i) { const float x = io.getSample (0, i); jump = std::isfinite (x) ? juce::jmax (jump, std::abs (x - last)) : 1e9f; last = x; }
    }
    return { std::move (out), t, jump };
}
static void shot (PedalProcessor& p, const juce::File& f, int scrolled = 0)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); for (auto* c : dynamic_cast<PedalEditor&> (*ed).view.getChildren()) if (auto* v = dynamic_cast<juce::Viewport*> (c)) v->setViewPosition (scrolled, 0);
    if (std::getenv ("GUIDE")) dynamic_cast<PedalEditor&> (*ed).view.setGuide (true);
    if (std::getenv ("MENU")) { ed->setVisible (true); dynamic_cast<PedalEditor&> (*ed).view.openMenu (std::atoi (std::getenv ("MENU")), std::getenv ("OWN") != nullptr); }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}
static void fresh (PedalProcessor& p, int preset) { p.setPlayConfigDetails (2, 2, 48000, 256); p.setCurrentProgram (preset); p.prepareToPlay (48000, 256); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; const juce::File dir (argc > 1 ? argv[1] : "."); dir.createDirectory(); const bool gui = std::getenv ("GUI") != nullptr;
    if (std::getenv ("FIRST")) guide::seenFile().getDefaultFile().deleteFile(); else guide::seen (pedalConfig().name);      // FIRST=1: the guide as the first time
    if (std::getenv ("MATCH"))      // M0=, M1=: from this pedal to that one, alone on the board
    {
        SuiteChecks<PedalProcessor> c; c.model = [] (PedalProcessor& p) { return p.typeOf (0); }; c.volume = [] (PedalProcessor&) { return juce::String ("output"); }; c.knob = "input"; c.advanced = false;
        c.choose = [] (PedalProcessor& p, int t) { for (int s = 1; s < p.config.slots; ++s) if (p.typeOf (s) > 0) p.putPedal (s, 0); if (p.typeOf (0) != t) p.choosePedal (0, t); };
        for (int m = std::getenv ("M0") ? std::atoi (std::getenv ("M0")) : 1; m <= (std::getenv ("M1") ? std::atoi (std::getenv ("M1")) : (int) allPedals().size()); ++m) c.models.push_back (m);
        return c.run();
    }
    const auto di = load (std::getenv ("DI") ? std::getenv ("DI") : ""); const double secs = di.getNumSamples() / 48000.0; const int programs = PedalProcessor().getNumPrograms();
    if (const char* board = std::getenv ("BOARD"))      // a picture of these pedals as they come: BOARD="7 8 9", sounding if there is a DI, MODE=1 or 2 for the coil in slot 1, AT=pixels to scroll
    {
        PedalProcessor p; int s = 0; for (const auto& t : juce::StringArray::fromTokens (board, " ", "")) if (s < p.config.slots) p.putPedal (s++, t.getIntValue());
        while (s < p.config.slots) p.putPedal (s++, 0);
        if (const char* m = std::getenv ("MODE")) p.apvts.getParameter (PedalProcessor::id (0, juce::String (m) == "1" ? "a" : "b"))->setValueNotifyingHost (1.0f);
        p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256); juce::AudioBuffer<float> some (1, juce::jmin (48000, di.getNumSamples())); some.copyFrom (0, 0, di, 0, 0, some.getNumSamples()); run (p, some);
        shot (p, dir.getChildFile ("gui_board.png"), std::getenv ("AT") ? juce::String (std::getenv ("AT")).getIntValue() : 0); return 0;
    }
    if (std::getenv ("OWN") && PedalProcessor().config.fixed == 0)      // every pedal's own presets, the pedal alone and OUTPUT at 0. FROM and TO are pedals. TUNE=-18: also where its volume makes it that loud
    {
        const int from = std::getenv ("FROM") ? std::atoi (std::getenv ("FROM")) : 1, to = std::getenv ("TO") ? std::atoi (std::getenv ("TO")) : (int) allPedals().size() + 1;
        for (int t = from; t < juce::jmin (to, (int) allPedals().size() + 1); ++t) for (int i = 0; i < (int) pedalPresets (t).list.size(); ++i)
        {
            PedalProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); p.putPedal (2, pedalRat); p.putPedal (0, t); const auto other = p.slot (2); p.setSlotPreset (0, i); const int now = p.slotPreset (0); const auto after = p.slot (2); const bool alone = after.type == other.type && std::equal (after.controls.knob, after.controls.knob + kKnobs, other.controls.knob) && std::equal (after.controls.sw, after.controls.sw + kSwitches, other.controls.sw);
            p.putPedal (2, 0); const auto rms = [&] { p.prepareToPlay (48000, 256); const auto r = run (p, di); return std::pair<float, float> { juce::Decibels::gainToDecibels (r.out.getRMSLevel (0, 0, r.out.getNumSamples())), juce::Decibels::gainToDecibels (r.out.getMagnitude (0, r.out.getNumSamples())) }; };
            const auto [level, peak] = rms(); printf ("%-14s %-22s rms %6.1f dB  peak %6.1f dB%s%s", allPedals()[(size_t) t - 1].name, pedalPresets (t).list[(size_t) i].name, level, peak, now == i ? "" : "  SHOWS ANOTHER NAME", alone ? "" : "  MOVED ANOTHER PEDAL");
            if (const int k = pedalPresets (t).loud; k >= 0 && std::getenv ("TUNE"))
            {
                auto* q = p.apvts.getParameter (PedalProcessor::id (0, "k" + juce::String (k + 1))); float lo = 0, hi = 1; const float want = (float) std::atof (std::getenv ("TUNE"));
                for (int n = 0; n < 6; ++n) { const float mid = 0.5f * (lo + hi); q->setValueNotifyingHost (mid); const auto l = rms(); (l.first < want && l.second < -1.0f ? lo : hi) = mid; }
                printf ("  volume %.1f", 10 * hi);
            }
            printf ("\n");
        }
        return 0;
    }
    for (int i = std::getenv ("FROM") ? juce::String (std::getenv ("FROM")).getIntValue() : 0; i < (std::getenv ("TO") ? juce::jmin (programs, std::atoi (std::getenv ("TO"))) : programs); ++i)      // FROM=35: the presets from there on, TO=50: up to there
    {
        PedalProcessor p; fresh (p, i); if (i < 2 || gui) shot (p, dir.getChildFile ("gui_" + juce::String (i) + ".png")); if (gui) continue;
        auto r = run (p, di); const float rms = r.out.getRMSLevel (0, 0, r.out.getNumSamples());
        printf ("%-16s rms %6.1f dB  peak %6.1f dB  biggest step %.3f  cpu %.1f %%\n", p.getProgramName (i).toRawUTF8(), juce::Decibels::gainToDecibels (rms), juce::Decibels::gainToDecibels (r.out.getMagnitude (0, r.out.getNumSamples())), r.jump, 100 * r.seconds / secs);
        save (dir.getChildFile (juce::String (i) + "_" + p.getProgramName (i).replaceCharacter (' ', '_') + ".wav"), r.out);
    }
    if (gui) return 0;
    {   // everything off: the input, only later
        PedalProcessor p; fresh (p, p.config.slots > 1 ? 1 : 0); for (int s = 0; s < p.config.slots; ++s) if (auto* q = p.apvts.getParameter (PedalProcessor::id (s, "on"))) q->setValueNotifyingHost (0.0f);
        p.prepareToPlay (48000, 256); auto r = run (p, di); double e = 0; const int L = p.getLatencySamples();
        for (int i = L; i < r.out.getNumSamples() / 256 * 256; ++i) e = juce::jmax (e, (double) std::abs (r.out.getSample (0, i) - di.getSample (0, i - L)));
        printf ("all off: largest difference from the input %g, latency %d\n", e, L);
    }
    if (PedalProcessor().config.fixed == pedalGold51)
    {   // VOLTS while a note sounds
        juce::AudioBuffer<float> tone (1, 48000 * 3); for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.1f * std::sin (0.0288f * (float) i));
        PedalProcessor p; fresh (p, 0); const auto a = run (p, tone); auto* v = p.apvts.getParameter ("s1a"); const auto b = run (p, tone, [&] (double t) { v->setValueNotifyingHost (std::fmod (t, 1.0) < 0.5 ? 1.0f : 0.0f); });
        printf ("switching VOLTS: peak %.3f, biggest step %.3f (left alone %.3f, %.3f)\n", b.out.getMagnitude (0, b.out.getNumSamples()), b.jump, a.out.getMagnitude (0, a.out.getNumSamples()), a.jump);
    }
    if (PedalProcessor().config.fixed == 0)
    {   // the springs are kicked, at rest and over the playing: only then do they sound by themselves
        const auto kicked = [] (PedalProcessor& p, const juce::AudioBuffer<float>& in, double first)
        {
            auto* pad = p.apvts.getParameter (PedalProcessor::id (0, "c")); double next = first;
            return run (p, in, [pad, next] (double t) mutable { if (t >= next) { pad->setValueNotifyingHost (1.0f - pad->getValue()); next += 2.5; } });
        };
        juce::AudioBuffer<float> hush (1, 48000 * 4); hush.clear(); PedalProcessor p; for (int i = 0; i < programs; ++i) if (p.getProgramName (i) == "Stage Center") fresh (p, i);
        const auto r = kicked (p, hush, 1.0); printf ("kicking the springs: before %.1f dB, after %.1f dB\n", juce::Decibels::gainToDecibels (r.out.getMagnitude (0, 48000)), juce::Decibels::gainToDecibels (r.out.getMagnitude (48000, 48000 * 2)));
        {   // and with the mouse: what is under the middle of the pad is pressed once
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); run (p, hush); juce::Component* pad = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip().startsWith ("KICK")) pad = b; for (auto* k : c.getChildren()) find (*k); }; find (*ed);
            if (pad != nullptr && ed->getComponentAt (ed->getLocalPoint (pad, pad->getLocalBounds().getCentre())) == pad)
            {
                const auto at = pad->getLocalBounds().getCentre().toFloat(); const auto now = juce::Time::getCurrentTime();
                const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, pad, pad, now, at, now, 1, false);
                const auto quiet = run (p, hush).out.getMagnitude (0, 48000 * 4 - 256); pad->mouseDown (e); const auto hit = run (p, hush).out.getMagnitude (0, 48000); pad->mouseUp (e); run (p, hush); const auto up = run (p, hush).out.getMagnitude (0, 48000);
                printf ("clicking the pad: before %.1f dB, pressed %.1f dB, let go %.1f dB\n", juce::Decibels::gainToDecibels (quiet), juce::Decibels::gainToDecibels (hit), juce::Decibels::gainToDecibels (up));
            }
            else printf ("clicking the pad: NO BUTTON THERE\n");
        }
        const auto d = kicked (p, di, 1.2); save (dir.getChildFile ("kicks.wav"), d.out);
    }
    if (PedalProcessor().config.fixed == 0)
    {   // every switch of every pedal has a button where the mouse finds it, and a new board is empty
        PedalProcessor p; bool empty = true; for (int s = 0; s < 5; ++s) empty = empty && p.typeOf (s) == 0; printf ("a new board is empty: %s (%s)\n", empty ? "yes" : "NO", p.getProgramName (p.getCurrentProgram()).toRawUTF8()); int found = 0, all = 0;
        for (size_t t = 0; t < allPedals().size(); ++t)
        {
            p.putPedal (0, (int) t + 1); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true);
            if (allPedals()[t].look.turns.second >= 0) for (int w = 0; w < 2; ++w) p.apvts.getParameter (PedalProcessor::id (0, PedalProcessor::sw (w)))->setValueNotifyingHost (0.0f);      // only there while the two sounds take turns
            for (const auto* name : allPedals()[t].switches)
            {
                bool ok = false; std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip() == name) ok = ok || ed->getComponentAt (ed->getLocalPoint (b, b->getLocalBounds().getCentre())) == b; for (auto* k : c.getChildren()) find (*k); };
                find (*ed); ++all; if (ok) ++found; else printf ("no button: %s, %s\n", allPedals()[t].name, name);
            }
        }
        printf ("switches the mouse can reach: %d of %d\n", found, all);
        int feet = 0, pads = 0, clicked = 0;     // and its footswitch turns it off and on again, clicked anywhere on the pad it is drawn as
        for (size_t t = 0; t < allPedals().size(); ++t)
        {
            const auto& l = allPedals()[t].look; if (l.foot.isOrigin()) continue;
            p.putPedal (0, (int) t + 1); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); juce::Button* foot = nullptr; ++feet;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip() == "Footswitch" && foot == nullptr) foot = b; for (auto* k : c.getChildren()) find (*k); }; find (*ed);
            const auto want = l.footArea(); const auto part = l.part; auto* view = foot != nullptr ? foot->getParentComponent() : nullptr; bool ok = view != nullptr; if (! l.pad.isEmpty()) ++pads;
            for (float u : { 0.04f, 0.5f, 0.96f }) for (float v : { 0.04f, 0.5f, 0.96f }) if (ok)
            {
                const float k = (float) view->getWidth() / part.getWidth(); const auto at = (want.getRelativePoint (u, v) - part.getPosition()) * k; const auto now = juce::Time::getCurrentTime();
                if (ed->getComponentAt (ed->getLocalPoint (view, at.toInt())) != foot) { ok = false; printf ("%s: at %.2f, %.2f of its pad there is something else\n", allPedals()[t].name, u, v); break; }
                const auto in = foot->getLocalPoint (view, at); const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), in, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, foot, foot, now, in, now, 1, false);
                auto* on = p.apvts.getParameter (PedalProcessor::id (0, "on")); const float was = on->getValue(); juce::Component& c = *foot; c.mouseDown (e); c.mouseUp (e); if (std::abs (on->getValue() - was) < 0.5f) { ok = false; printf ("%s: the click does nothing\n", allPedals()[t].name); }
            }
            if (ok)      // and off it is the guitar, on it is not
            {
                juce::AudioBuffer<float> tone (1, 24064); for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.2f * std::sin (0.0288f * (float) i)); float far[2];
                for (int w = 0; w < 2; ++w) { p.apvts.getParameter (PedalProcessor::id (0, "on"))->setValueNotifyingHost ((float) w); p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256); const auto r = run (p, tone); const int L = p.getLatencySamples(); far[w] = 0; for (int i = 4800; i < 24000; ++i) far[w] = juce::jmax (far[w], std::abs (r.out.getSample (0, i) - tone.getSample (0, i - L))); }
                if (far[0] > 1.0e-4f || far[1] < 1.0e-3f) { ok = false; printf ("%s: off it differs from the input by %g, on by %g\n", allPedals()[t].name, far[0], far[1]); }
            }
            clicked += ok;
        }
        printf ("footswitches that work, wherever they are clicked: %d of %d (%d of them pads)\n", clicked, feet, pads);
    }
    if (PedalProcessor().config.fixed == 0)
    {   // the arrows of a slot's own presets, clicked: they change that pedal only, and it keeps the preset when it is moved
        PedalProcessor p; p.putPedal (0, pedalRat); p.putPedal (1, pedalSprings); const int before = p.slotPreset (0), springs = p.slotPreset (1); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); juce::Component* next = nullptr;
        std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c); t != nullptr && next == nullptr && t->getTooltip() == "This pedal's next preset") next = &c; for (auto* k : c.getChildren()) find (*k); }; find (*ed);
        const bool there = next != nullptr && ed->getComponentAt (ed->getLocalPoint (next, next->getLocalBounds().getCentre())) == next; const auto now = juce::Time::getCurrentTime();
        if (there) next->mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), next->getLocalBounds().getCentre().toFloat(), juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, next, next, now, {}, now, 1, false });
        const int after = p.slotPreset (0); p.movePedal (0, 1); printf ("a slot's own presets: %s, from %d to %d, the other pedal %s, moved along with it: %s\n", there ? "the mouse finds the arrow" : "NO ARROW", before, after, p.slotPreset (0) == springs ? "as it was" : "CHANGED", p.typeOf (1) == pedalRat && p.slotPreset (1) == after ? "yes" : "NO");
    }
    if (PedalProcessor().config.fixed == 0)
    {   // two sounds that take turns: with the lever between them the treadle goes from one to the other and leaves the pedal on; off, it turns it on. And how that sounds
        PedalProcessor p; for (int i = 0; i < programs; ++i) if (p.getProgramName (i).startsWith ("Good Twin")) fresh (p, i); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); juce::Button* pad = nullptr;
        std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip() == allPedals()[pedalTwins - 1].switches[2] && b->getHeight() > b->getParentHeight() / 4) pad = b; for (auto* k : c.getChildren()) find (*k); }; find (*ed);
        auto* on = p.apvts.getParameter (PedalProcessor::id (0, "on")); auto* turn = p.apvts.getParameter (PedalProcessor::id (0, "c")); juce::String went; const auto now = juce::Time::getCurrentTime();
        const auto click = [&] { const auto at = pad->getLocalBounds().getCentre().toFloat(); const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, pad, pad, now, at, now, 1, false); juce::Component& c = *pad; c.mouseDown (e); c.mouseUp (e); went << (on->getValue() > 0.5f ? (turn->getValue() > 0.5f ? "B " : "A ") : "off "); };
        const bool there = pad != nullptr && ed->getComponentAt (ed->getLocalPoint (pad, pad->getLocalBounds().getCentre())) == pad;
        if (there) { click(); click(); on->setValueNotifyingHost (0.0f); click(); shot (p, dir.getChildFile ("gui_turns.png")); if (turn->getValue() > 0.5f) click(); }
        double next = 2.4; const auto r = run (p, di, [&] (double t) { if (t >= next) { turn->setValueNotifyingHost (1.0f - turn->getValue()); next += 2.4; } }); save (dir.getChildFile ("turns.wav"), r.out);
        printf ("taking turns: %s, clicked: %s(B A, then from off to on), biggest step %.3f\n", there ? "the mouse finds the treadle" : "NO TREADLE", went.toRawUTF8(), r.jump);
    }
    if (PedalProcessor().config.fixed == 0)
    {   // a slider that goes sideways stays under the mouse: dragged half its way to the right
        PedalProcessor p; p.putPedal (0, pedalClanger); auto* v = p.apvts.getParameter (PedalProcessor::id (0, "k2")); v->setValueNotifyingHost (0.2f); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true); juce::Slider* sl = nullptr;
        std::function<void (juce::Component&)> find = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::Slider*> (&c); b != nullptr && b->getTooltip().startsWith ("PITCH")) sl = b; for (auto* k : c.getChildren()) find (*k); }; find (*ed);
        const auto& n = allPedals()[pedalClanger - 1].look.knobs[1]; const auto now = juce::Time::getCurrentTime(); const auto from = sl->getLocalBounds().getCentre().toFloat(), to = from.translated (0.5f * n.travel * (float) sl->getWidth() / (n.travel + 60.0f), 0);
        auto ev = [&] (juce::Point<float> at, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, sl, sl, now, from, now, 1, moved); };
        sl->setPopupDisplayEnabled (false, false, nullptr);      // no desktop here to show it on
        const bool there = ed->getComponentAt (ed->getLocalPoint (sl, from.toInt())) == sl; sl->mouseDown (ev (from, false)); sl->mouseDrag (ev (to, true)); sl->mouseUp (ev (to, true)); printf ("sideways slider: %s, from 2.0 to %.1f (7.0 wanted)\n", there ? "the mouse finds it" : "NOT THERE", 10.0f * v->getValue());
    }
    {   // the window: any size keeps the shape and is remembered with the session; a pedal is dragged right at 75 %
        PedalProcessor p; fresh (p, p.config.slots > 1 ? 1 : 0); bool ok = true;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = dynamic_cast<PedalEditor&> (*ed); const int w = juce::roundToInt (0.75 * e.view.getWidth());
            juce::Thread::sleep (650);      // a size that comes right after opening is the host's answer, not a choice
            ed->setSize (w, juce::roundToInt (0.75 * e.view.getHeight())); ok = std::abs (e.getScale() - 0.75f) < 2.0e-3f;
            if (p.config.slots > 1)
            {
                std::vector<juce::Component*> slots; for (auto* v : e.view.getChildren()) if (auto* board = dynamic_cast<juce::Viewport*> (v)) for (auto* c : board->getViewedComponent()->getChildren()) slots.push_back (c);
                const int was[2] { p.typeOf (0), p.typeOf (2) }; const auto now = juce::Time::getCurrentTime(); const juce::Point<float> from (60, 415), to (from.x + (float) (slots[2]->getX() - slots[0]->getX()), 415);      // by its body, low down
                auto ev = [&] (juce::Point<float> at, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, slots[0], slots[0], now, from, now, 1, moved); };
                auto* s = slots[0]; const bool body = slots[0]->getComponentAt (from.toInt()) == slots[0]; s->mouseDown (ev (from, false)); s->mouseDrag (ev (to, true)); const float went = s->getTransform().mat02; s->mouseUp (ev (from, true));
                printf ("dragging slot 1 to slot 3: follows the mouse by %.0f of %.0f, pedal there now: %s\n", went, to.x - from.x, body && was[0] > 0 && p.typeOf (2) == was[0] ? "yes" : "NO");
            }
        }
        juce::MemoryBlock st; p.getStateInformation (st); PedalProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> ed (q.createEditor()); ok = ok && std::abs (dynamic_cast<PedalEditor&> (*ed).getScale() - 0.75f) < 2.0e-3f && ed->isResizable();
        juce::PropertiesFile prefs (suite::settingsFile()); prefs.removeValue ("windowScale"); prefs.saveIfNeeded();
        printf ("window scales and is remembered: %s\n", ok ? "yes" : "NO");
    }
    if (PedalProcessor().config.slots > 1)
    {   // with a steady tone: drag, remove, add and switch while it sounds, and the state coming back
        juce::AudioBuffer<float> tone (1, 48000 * 5); for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.1f * std::sin (0.0288f * (float) i));
        PedalProcessor p; fresh (p, 1); const auto still = run (p, tone).jump; int k = 0;
        auto r = run (p, tone, [&] (double t) { if (t > 0.5 * (k + 1)) { switch (k++) { case 0: p.movePedal (0, 2); break; case 1: p.putPedal (3, pedalGold51); break; case 2: p.movePedal (3, 0); break; case 3: p.putPedal (1, 0); break; case 4: p.movePedal (0, 4); break; default: break; } } });
        printf ("moving pedals: biggest step %.3f (standing still %.3f); board now:", r.jump, still); for (int s = 0; s < 5; ++s) printf (" %d", p.typeOf (s)); printf ("\n");
        shot (p, dir.getChildFile ("gui_moved.png"));
        {   // the RAT's lever while it sounds, and by clicking its three positions
            PedalProcessor o; fresh (o, 0); for (int s = 0; s < 5; ++s) o.putPedal (s, s == 0 ? pedalRat : 0); k = 0;
            auto lever = [&o] (int way) { for (int w = 0; w < 2; ++w) o.apvts.getParameter (PedalProcessor::id (0, PedalProcessor::sw (w)))->setValueNotifyingHost (way == w + 1 ? 1.0f : 0.0f); };
            const auto calm = run (o, tone).jump; auto w = run (o, tone, [&] (double t) { if (t > 0.5 * (k + 1)) lever (++k % 3); });
            std::unique_ptr<juce::AudioProcessorEditor> ed (o.createEditor()); std::vector<juce::Button*> at; std::function<void (juce::Component&)> find = [&] (juce::Component& c)
            { if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->onClick && b->getTooltip().contains ("clipping")) at.push_back (b); for (auto* d : c.getChildren()) find (*d); };
            find (*ed); juce::String went; for (int q : { 1, 0, 2, 1 }) if ((int) at.size() == 3) { at[(size_t) q]->onClick(); const auto sl = o.slot (0); went << at[(size_t) q]->getTooltip().upToFirstOccurrenceOf (":", false, false) << "=" << (sl.controls.sw[1] ? "DIRTY" : sl.controls.sw[0] ? "TURBO" : "RAT2") << " "; }
            printf ("clicking the lever: %s\n", went.toRawUTF8());
            lever (1); const auto turbo = run (o, tone).jump; printf ("RAT lever: biggest step %.3f (RAT2 alone %.3f, TURBO alone %.3f)\n", w.jump, calm, turbo);
        }
        juce::MemoryBlock st; p.getStateInformation (st); PedalProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); bool same = true;
        for (int s = 0; s < 5; ++s) { const auto a = p.slot (s), b = q.slot (s); same = same && a.type == b.type && a.on == b.on; for (int j = 0; j < kKnobs; ++j) same = same && std::abs (a.controls.knob[j] - b.controls.knob[j]) < 0.011f; }
        printf ("state comes back: %s\n", same ? "yes" : "NO");
        auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize()); juce::String names;      // sessions from before the empty board came first, and one of now
        for (int old : { 0, 6, 9, -1 }) { if (old >= 0) { xml->removeAttribute ("programName"); xml->setAttribute ("program", old); } else xml->setAttribute ("programName", "Bent Tone"); juce::MemoryBlock b; juce::AudioProcessor::copyXmlToBinary (*xml, b); PedalProcessor o; o.setStateInformation (b.getData(), (int) b.getSize()); names << o.getProgramName (o.getCurrentProgram()) << ", "; }
        printf ("presets of old sessions: %s\n", names.toRawUTF8());
    }
}
