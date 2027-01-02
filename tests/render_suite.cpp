// Offline checks of the suites (RenderSuite: guitar, RenderBassSuite: bass).
//   RenderSuite outDir            GUI shots of every amp, plus the checks below
//   RenderSuite outDir thumbs     the pictures of the gallery (Resources/suite)
//   RenderSuite outDir presets    every preset of every amp through DI=mono48k.wav, to compare with the single plugins
// Checks: idle amps cost nothing, no clicks when switching amp or speaker, state round trip, prepare time.
#include "../Source/suite/SuiteProcessor.h"
#include "../Source/suite/SuiteEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "suite_checks.h"
#include <cstdio>
#include <cstring>
#include "limiter_shot.h"

static const double fs = 48000; static const int block = 256;
static int bad = 0;
static void check (bool ok, const char* what) { std::printf ("%-6s %s\n", ok ? "ok" : "FAIL", what); if (! ok) ++bad; }

// DRIVE=0.5: with the meter of the amp at work
static void showDrive (AmpFace& face)
{
    const char* d = std::getenv ("DRIVE"); if (d == nullptr) return;
    std::atomic<float> v { (float) std::atof (d) }; auto* keep = face.drive;
    face.drive = &v; for (int k = 0; k < 60; ++k) face.tick(); face.drive = keep;
}
static void shot (SuiteProcessor& p, const juce::File& f, bool adv, bool gallery = false)
{
    p.apvts.state.setProperty ("advOpen", adv, nullptr);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    if (std::getenv ("GUIDE")) dynamic_cast<SuiteEditor&> (*ed).view.setGuide (true);
    if (gallery) dynamic_cast<SuiteEditor&> (*ed).view.setGallery (true);
    for (auto* c : dynamic_cast<SuiteEditor&> (*ed).view.getChildren()) if (auto* face = dynamic_cast<AmpFace*> (c)) showDrive (*face);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}
static void run (SuiteProcessor& p, const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out)
{
    juce::MidiBuffer midi; out.setSize (2, in.getNumSamples());
    for (int s = 0; s < in.getNumSamples(); s += block)
    {
        const int n = juce::jmin (block, in.getNumSamples() - s);
        juce::AudioBuffer<float> io (2, n); io.clear(); io.copyFrom (0, 0, in, 0, s, n);
        p.processBlock (io, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? argv[1] : "."); outDir.createDirectory();
    juce::WavAudioFormat wav;
    if (std::getenv ("FIRST"))      // the first time it is opened: the guide, closed by a click, does not come back
    {
        guide::seenFile().getDefaultFile().deleteFile();
        SuiteProcessor p; p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block); shot (p, outDir.getChildFile ("first.png"), false);
        check (guide::firstTime (p.config.name), "a window that is only opened and closed leaves the guide for the next time");
        auto shown = [&p] (bool click)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& v = dynamic_cast<SuiteEditor&> (*ed).view;
            for (auto* c : v.getChildren()) if (auto* g = dynamic_cast<GuidePanel*> (c)) { const bool was = g->isVisible(); if (click && g->onClose) g->onClose(); return was && ! (click && g->isVisible()); }
            return false;
        };
        check (shown (true), "the guide is open, and a click closes it"); check (! shown (false), "the second time it stays closed");
        return bad;
    }
    guide::seen (suiteConfig().name);
    if (std::getenv ("LIMITER")) return limiterShots<SuiteProcessor> (outDir, 1);
    if (std::getenv ("MATCH"))      // M0=, M1=: from this amp to that one
    {
        SuiteChecks<SuiteProcessor> c; c.choose = [] (SuiteProcessor& p, int i) { p.chooseAmp (i); }; c.model = [] (SuiteProcessor& p) { return p.ampIndex(); }; c.knob = "boost";
        c.volume = [] (SuiteProcessor& p) { return juce::String (p.config.amps[(size_t) p.ampIndex()].prefix) + "level"; };
        for (int m = std::getenv ("M0") ? std::atoi (std::getenv ("M0")) : 0; m <= (std::getenv ("M1") ? std::atoi (std::getenv ("M1")) : (int) suiteConfig().amps.size() - 1); ++m) c.models.push_back (m);
        return c.run();
    }

    if (argc > 2 && juce::String (argv[2]) == "thumbs")
    {
        SuiteProcessor p;
        for (size_t i = 0; i < p.config.amps.size(); ++i)
        {
            const auto& def = p.config.amps[i];
            p.loadPreset ((int) i, 0);
            auto face = def.makeFace (p.apvts, def.prefix, p.supplyOf ((int) i));
            DecadeLookAndFeel lnf; face->setLookAndFeel (&lnf);
            face->setSize (1320, face->height()); face->tick();
            showDrive (*face);
            auto img = face->createComponentSnapshot (face->getLocalBounds().withHeight (face->pictureHeight()), true, 0.6f).convertedToFormat (juce::Image::RGB);
            auto f = outDir.getChildFile (juce::String (def.prefix).removeCharacters ("_") + ".jpg"); f.deleteFile();
            juce::FileOutputStream os (f); juce::JPEGImageFormat jpg; jpg.setQuality (0.88f); jpg.writeImageToStream (img, os);
            face->setLookAndFeel (nullptr);
        }
        return 0;
    }
    if (argc > 2 && juce::String (argv[2]) == "show")      // RenderSuite outDir show "AMP" 3: the window with the third preset of an amp
    {
        for (int i = 0; i < (int) suiteConfig().amps.size(); ++i)
            if (argc > 4 && std::strcmp (argv[3], suiteConfig().amps[(size_t) i].name) == 0)
            {
                SuiteProcessor p; p.selectAmp (i); p.loadPreset (i, std::atoi (argv[4]) - 1); p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block);
                shot (p, outDir.getChildFile ("show.png"), false, std::getenv ("GALLERY") != nullptr);
            }
        return 0;
    }
    if (argc > 2)
    {
        juce::AudioBuffer<float> di;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::FileInputStream (juce::File (std::getenv ("DI"))), true));
        di.setSize (1, (int) r->lengthInSamples); r->read (&di, 0, di.getNumSamples(), 0, true, false);
        const std::string only = std::getenv ("AMP") != nullptr ? std::getenv ("AMP") : "";
        std::vector<const char*> owner;      // of each program, so that AMP= does not build the ones it skips
        for (const auto& d : suiteConfig().amps) owner.insert (owner.end(), d.presets().size(), d.name);
        const char* preset = std::getenv ("PRESET");      // PRESET=3: only the third of each amp
        for (int i = 0, k = 0; i < (int) owner.size(); ++i)
        {
            k = i > 0 && owner[(size_t) i] == owner[(size_t) i - 1] ? k + 1 : 1;
            if ((! only.empty() && only != owner[(size_t) i]) || (preset != nullptr && k != std::atoi (preset))) continue;
            SuiteProcessor p; p.setCurrentProgram (i);
            const auto& def = p.config.amps[(size_t) p.ampIndex()];
            if (const char* cab = std::getenv ("CAB")) p.set ("cabmodel", (float) std::atoi (cab));
            if (std::getenv ("ASPLUGIN")) p.set (juce::String (def.prefix) + "level", 0.0f);
            for (const auto& kv : juce::StringArray::fromTokens (juce::String (std::getenv ("SET")), " ", {}))      // SET="id=value id=value"
                p.set (kv.upToFirstOccurrenceOf ("=", false, false), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
            p.setNonRealtime (std::getenv ("OFFLINE") != nullptr);
            p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block);
            juce::AudioBuffer<float> out; const double t0 = juce::Time::getMillisecondCounterHiRes();
            run (p, di, out);
            const double cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 10.0 / (di.getNumSamples() / fs);
            const auto name = juce::String::fromUTF8 (def.name).toLowerCase() + "_" + juce::String (p.presetIndex() + 1).paddedLeft ('0', 2) + "_"
                + juce::String (def.presets()[(size_t) p.presetIndex()].name).toLowerCase().replaceCharacter (' ', '_').removeCharacters ("\"");
            std::printf ("%-40s peak=%.3f rms=%.4f cpu=%.1f%% latency=%d\n", name.toRawUTF8(), out.getMagnitude (0, out.getNumSamples()), out.getRMSLevel (0, 0, out.getNumSamples()), cpu, p.getLatencySamples());
            auto f = outDir.getChildFile (name + ".wav"); f.deleteFile();
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
        return 0;
    }

    {
        SuiteProcessor p; p.setPlayConfigDetails (1, 2, fs, block);
        const double t0 = juce::Time::getMillisecondCounterHiRes(); p.prepareToPlay (fs, block);
        std::printf ("prepareToPlay: %.0f ms with %d amps\n", juce::Time::getMillisecondCounterHiRes() - t0, (int) p.config.amps.size());
    }
    {   // a steady low tone while switching: the largest jump between samples must stay near that of the amps themselves
        SuiteProcessor p; p.set ("roomon", 0); p.set ("limiton", 0); p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block);
        juce::MidiBuffer midi; long n = 0; float last = 0, steady = 0, sw = 0; bool finite = true;
        double took[SuiteProcessor::kAmpSlots] {};
        const int amps = (int) p.config.amps.size(), cabs = decade::SpeakerBank::kCount;
        for (int k = 0; k < 6000; ++k)
        {
            const int since = k % 60;
            if (since == 0 && k >= 600)
            {
                if (k < 3000) p.selectAmp ((k / 60) % amps);
                else p.set ("cabmodel", (float) ((k / 60) % cabs));
            }
            juce::AudioBuffer<float> io (2, block); io.clear();
            for (int i = 0; i < block; ++i, ++n) io.setSample (0, i, 0.02f * (float) std::sin (n * 6.283185307 * 110.0 / fs));
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            p.processBlock (io, midi);
            if (const double ms = juce::Time::getMillisecondCounterHiRes() - t0; k >= 600 && k < 3000 && since < 20) took[p.ampIndex()] = juce::jmax (took[p.ampIndex()], ms);
            for (int i = 0; i < block; ++i)
            {
                const float v = io.getSample (0, i), d = std::abs (v - last); last = v; finite = finite && std::isfinite (v);
                if (k < 60) continue;
                if (k >= 600 && since < 20) sw = juce::jmax (sw, d); else steady = juce::jmax (steady, d);
            }
        }
        std::printf ("longest block when an amp comes in (of %.1f ms):", 1000.0 * block / fs);
        for (int a = 0; a < amps; ++a) std::printf (" %s %.1f", p.config.amps[(size_t) a].name, took[a]);
        std::printf ("\n");
        std::printf ("largest step: %.4f playing, %.4f around the switches\n", steady, sw);
        check (finite && sw < 1.3f * steady, "no clicks when changing amp or speaker");
    }
    {   // every amp keeps its own knobs, and all of it survives a save
        SuiteProcessor a; const int other = 2, last = (int) a.config.amps[(size_t) other].presets().size() - 1;
        a.loadPreset (0, 3); a.selectAmp (other); a.loadPreset (other, last); a.set ("output", 3.0f); a.set ("cabmodel", (float) decade::SpeakerBank::thunder15);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        SuiteProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = b.ampIndex() == other && b.presetIndex() == last;
        for (auto* q : a.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
            same = same && std::abs (r->getValue() - b.apvts.getParameter (r->paramID)->getValue()) < 1.0e-4f;
        b.selectAmp (0); same = same && b.presetIndex() == 3 && std::abs (b.apvts.getRawParameterValue ("output")->load() - 3.0f) < 0.01f;
        check (same, "state round trip, one preset per amp, OUTPUT untouched by the presets");
    }
    {   // YOUR IR: a single click as the IR must sound like no cab at all; POWER off must be the input, delayed
        juce::AudioBuffer<float> click (1, 256), in (1, 48000), got, want, off; click.clear(); click.setSample (0, 0, 0.5f);
        auto f = juce::File::createTempFile (".wav");
        { std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0)); w->writeFromAudioSampleBuffer (click, 0, 256); }
        for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (0, i, 0.1f * (float) std::sin (i * 6.283185307 * 330.0 / fs));
        for (int k = 0; k < 3; ++k)
        {
            SuiteProcessor p; p.set ("roomon", 0); p.set ("cabmodel", (float) decade::SpeakerBank::ir); if (k == 1) p.set ("cabon", 0); if (k == 2) p.set ("power", 0);
            p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block); p.loadImpulseResponse (f);
            juce::AudioBuffer<float> hush (1, 24000), sink; hush.clear(); juce::Thread::sleep (300); run (p, hush, sink); juce::Thread::sleep (100); run (p, hush, sink);
            run (p, in, k == 0 ? got : k == 1 ? want : off);
            if (k == 2) { float e = 0; const int d = p.getLatencySamples(); for (int i = 2000; i < 48000; ++i) e = juce::jmax (e, std::abs (off.getSample (0, i) - in.getSample (0, i - d))); check (e < 1.0e-4f, "POWER off = the input, in time"); }
        }
        float e = 0; for (int i = 4800; i < 48000; ++i) e = juce::jmax (e, std::abs (got.getSample (0, i) - want.getSample (0, i)));
        std::printf ("IR: peak %.3f, off by %.5f\n", got.getMagnitude (0, 48000), e);
        check (got.getMagnitude (0, 48000) > 0.05f && e < 0.02f, "IR loads and plays"); f.deleteFile();
    }
    {   // SPEAKER DRIVE follows the amp, not AMP LEVEL: 6 dB more there and 6 less at the output must change nothing
        juce::AudioBuffer<float> in (1, 48000), out[2];
        for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (0, i, 0.2f * (float) std::sin (i * 6.283185307 * 98.0 / fs));
        for (int k = 0; k < 2; ++k)
        {
            SuiteProcessor p; p.loadPreset (0, 2); p.set ("limiton", 0); p.set ("spkdrive", 8);
            if (k == 1) { p.set (juce::String (p.config.amps[0].prefix) + "level", p.config.amps[0].presetLevels[2] + 6.0f); p.set ("output", -6.0f); }
            p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block); run (p, in, out[k]);
        }
        float e = 0; for (int i = 0; i < 48000; ++i) e = juce::jmax (e, std::abs (out[0].getSample (0, i) - out[1].getSample (0, i)));
        std::printf ("speaker drive against level: peak %.3f, off by %.6f\n", out[0].getMagnitude (0, 48000), e);
        check (e < 1.0e-3f, "SPEAKER DRIVE does not depend on AMP LEVEL");
    }
    {   // the window: any size keeps the shape, the drawer keeps the scale, and the session remembers it
        SuiteProcessor p; bool ok = true;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = dynamic_cast<SuiteEditor&> (*ed);
            const double shape = (double) e.view.getWidth() / e.view.getHeight();
            juce::Thread::sleep (650);                                   // a size that comes right after opening is the host's answer, not a choice
            ed->setSize (990, juce::roundToInt (990 / shape));           // what dragging the corner does
            ok = ok && std::abs (e.getScale() - 0.75f) < 1.0e-3f && std::abs (e.view.getTransform().mat00 - 0.75f) < 1.0e-3f;
            const int shut = ed->getHeight();
            for (auto* c : e.view.getChildren()) if (auto* b = dynamic_cast<AdvancedTab*> (c)) b->onClick();
            ok = ok && ed->getWidth() == 990 && std::abs (ed->getHeight() - shut - 328) <= 1;
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("gui_scaled75.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            for (auto* c : e.view.getChildren()) if (auto* b = dynamic_cast<AdvancedTab*> (c)) b->onClick();
            ok = ok && std::abs (ed->getHeight() - shut) <= 1;
        }
        juce::MemoryBlock mb; p.getStateInformation (mb); SuiteProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> ed (q.createEditor());
        ok = ok && ed->getWidth() == 990 && ed->isResizable();
        juce::PropertiesFile prefs (suite::settingsFile());
        ok = ok && std::abs (prefs.getDoubleValue ("windowScale") - 0.75) < 1.0e-3;
        auto above = [&q] (int a) { const auto& d = q.config.amps[(size_t) a]; return juce::jmax (0, d.makeFace (q.apvts, d.prefix, q.supplyOf (a))->height() - 300); };
        auto& e = dynamic_cast<SuiteEditor&> (*ed); q.selectAmp (0); e.view.showAmp(); const int low = ed->getHeight();
        for (int a = 0; a < (int) q.config.amps.size(); ++a)       // the taller fronts take the room they need, and give it back
        {
            q.selectAmp (a); e.view.showAmp();
            const int extra = above (a) - above (0);
            ok = ok && ed->getWidth() == 990 && std::abs (ed->getHeight() - low - juce::roundToInt (0.75 * extra)) <= 1;
        }
        prefs.removeValue ("windowScale"); prefs.saveIfNeeded();
        check (ok, "the window scales, keeps its shape and is remembered");
    }
    for (const bool late : { false, true })
    {   // a host that gives less room than asked for (Ableton Live clamps to the screen, during the call or a moment later):
        // the whole window has to be in it with the drawer open, and shutting the drawer gives the size back
        struct Host : juce::Component, juce::Timer
        {
            // the JUCE wrapper: what the host answers during the call reaches the wrapper but not the editor
            void childBoundsChanged (juce::Component*) override { if (inside) return; if (late) { startTimer (60); return; } answer (false); }
            void timerCallback() override { stopTimer(); answer (true); }
            void answer (bool tellEditor)
            {
                const juce::ScopedValueSetter<bool> guard (inside, true);
                setSize (juce::jmin (maxW, ed->getWidth()), juce::jmin (maxH, ed->getHeight()));
                if (tellEditor) ed->setBounds (getLocalBounds());
            }
            juce::AudioProcessorEditor* ed = nullptr; int maxW = 1000, maxH = 600; bool late = false, inside = false;
        };
        SuiteProcessor p; Host host; host.late = late;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = dynamic_cast<SuiteEditor&> (*ed);
        e.setScale (0.75f); host.ed = ed.get(); host.setSize (ed->getWidth(), ed->getHeight()); host.addAndMakeVisible (*ed);
        auto wait = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (900); };
        auto tab = [&e] { for (auto* c : e.view.getChildren()) if (auto* b = dynamic_cast<AdvancedTab*> (c)) b->onClick(); };
        auto fits = [&] { const auto v = e.getLocalArea (&e.view, e.view.getLocalBounds()); return host.getLocalBounds().expanded (1).contains (ed->getBounds()) && ed->getLocalBounds().expanded (1).contains (v); };
        wait(); const int w = ed->getWidth(), h = ed->getHeight(); bool ok = fits();
        for (int k = 0; k < 2; ++k)
        {
            tab(); wait(); std::printf ("host with room for %dx%d, drawer open: window %dx%d, scale %.3f\n", host.maxW, host.maxH, ed->getWidth(), ed->getHeight(), e.getScale()); ok = ok && fits() && e.getScale() > 0.4f;
            tab(); wait(); ok = ok && fits() && std::abs (ed->getWidth() - w) <= 1 && std::abs (ed->getHeight() - h) <= 1;
        }
        host.removeChildComponent (ed.get()); ed.reset();
        juce::PropertiesFile prefs (suite::settingsFile()); prefs.removeValue ("windowScale"); prefs.saveIfNeeded();
        check (ok, late ? "ADVANCED fits in a host that answers late" : "ADVANCED fits in a host that gives less room");
    }
    {   // a star survives closing the window, and is seen from another one
        Favourites a, b; const bool was = a.has ("dc_"); a.toggle ("dc_"); b.reload();
        const bool ok = b.has ("dc_") == ! was && Favourites().has ("dc_") == ! was; b.toggle ("dc_");
        check (ok && Favourites().has ("dc_") == was, "favourites are kept and shared");
    }
    for (int i = 0; i < (int) suiteConfig().amps.size(); ++i)
    {
        SuiteProcessor p; p.selectAmp (i); p.loadPreset (i, juce::String (p.config.amps[(size_t) i].prefix) == "dc_" ? 4 : 0);
        for (const auto& kv : juce::StringArray::fromTokens (juce::String (std::getenv ("SET")), " ", {})) p.set (kv.upToFirstOccurrenceOf ("=", false, false), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); p.setPlayConfigDetails (1, 2, fs, block); p.prepareToPlay (fs, block);
        shot (p, outDir.getChildFile ("gui_" + juce::String::fromUTF8 (p.config.amps[(size_t) i].name).toLowerCase() + ".png"), false);
        if (i == 0 || std::getenv ("ADVANCED")) shot (p, outDir.getChildFile ("gui_advanced" + (i == 0 ? juce::String() : "_" + juce::String (p.config.amps[(size_t) i].prefix)) + ".png"), true);      // ADVANCED=1: the drawer under every amp
        if (i == 0) shot (p, outDir.getChildFile ("gui_gallery.png"), false, true);
    }
    return bad;
}
