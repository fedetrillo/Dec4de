// Drives several copies of the mixer without a DAW: sound, yields, sessions, names, duplicated tracks.
#include "Window.h"
#include <iostream>
using namespace mix;
static int bad = 0;
static void check (bool ok, const juce::String& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; if (! ok) ++bad; }
struct Head : juce::AudioPlayHead { std::int64_t pos = 0; bool on = true; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setTimeInSamples (pos); i.setIsPlaying (on); return i; } };
using Copy = std::unique_ptr<MixerProcessor>;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
struct Band
{
    double sr; int block; Head head; std::vector<Copy> c; std::vector<juce::AudioBuffer<float>> in, out;
    Band (double r, int b) : sr (r), block (b) {}
    MixerProcessor& add (const juce::String& name) { c.push_back (std::make_unique<MixerProcessor>()); auto& p = *c.back(); p.setPlayHead (&head); p.setPlayConfigDetails (2, 2, sr, block); if (name.isNotEmpty()) { juce::AudioProcessor::TrackProperties t; t.name = name; p.updateTrackProperties (t); pump (20); } p.prepareToPlay (sr, block); return p; }
    // the copies agree on what changed on their own timers, which a busy main thread can hold back for a while
    void settle() { const auto t = juce::Time::getMillisecondCounter(); for (;;) { pump (10); bool all = true; for (auto& x : c) all = all && x->upToDate(); if (all) return; if (juce::Time::getMillisecondCounter() - t > 3000) { check (false, "the copies never heard about the change"); return; } } }
    void run (int samples, bool backwards = false)
    {
        juce::MidiBuffer m; out = in;
        for (int at = 0; at + block <= samples; at += block)
        {
            head.pos = at;
            for (size_t k = 0; k < c.size(); ++k) { const size_t i = backwards ? c.size() - 1 - k : k; juce::AudioBuffer<float> b (2, block); for (int ch = 0; ch < 2; ++ch) b.copyFrom (ch, 0, in[i], ch, at, block); c[i]->processBlock (b, m); for (int ch = 0; ch < 2; ++ch) out[i].copyFrom (ch, at, b, ch, 0, block); }
        }
    }
};
static float rms (const juce::AudioBuffer<float>& b, int ch, int from, int n) { return b.getRMSLevel (ch, from, n); }
static float dbOf (float x) { return juce::Decibels::gainToDecibels (x, -140.0f); }
static juce::AudioBuffer<float> tone (double sr, int n, double hz, float a) { juce::AudioBuffer<float> b (2, n); for (int i = 0; i < n; ++i) { const float v = a * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr); b.setSample (0, i, v); b.setSample (1, i, v); } return b; }
static juce::AudioBuffer<float> hits (double sr, int n, double hz, float a, double every, double len) { auto b = tone (sr, n, hz, a); const int e = (int) (every * sr); for (int i = 0; i < n; ++i) { const float g = std::exp (-(float) (i % e) / (float) (len * sr)); b.setSample (0, i, b.getSample (0, i) * g); b.setSample (1, i, b.getSample (1, i) * g); } return b; }
static juce::AudioBuffer<float> noise (int n, float a, int seed) { juce::Random r (seed); juce::AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, a * (r.nextFloat() * 2 - 1)); return b; }

// ---------------------------------------------------------------- the window: clicks on it and keeps pictures
struct Hand
{
    Window& w; juce::File dir; juce::Point<int> at;
    juce::MouseEvent ev (juce::Point<int> p, juce::Point<int> from, bool moved) { const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &w, &w, t, from.toFloat(), t, 1, moved }; }
    void shot (const juce::String& n, float scale = 1) { pump (120); auto i = w.createComponentSnapshot (w.getLocalBounds(), true, scale); if (dir != juce::File()) { auto f = dir.getChildFile (n + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (i, o); } }
    bool press (const juce::String& n, juce::Point<int> off = {}) { at = w.find (n) + off; if (at.x < 0) { check (false, "nothing called " + n); return false; } w.mouseDown (ev (at, at, false)); return true; }
    void click (const juce::String& n) { if (press (n)) w.mouseUp (ev (at, at, false)); w.createComponentSnapshot (w.getLocalBounds()); }
    void drag (const juce::String& n, int dx, int dy, juce::Point<int> off = {}) { if (! press (n, off)) return; for (int i = 1; i <= 8; ++i) { w.mouseDrag (ev (at + juce::Point<int> (dx * i / 8, dy * i / 8), at, true)); w.createComponentSnapshot (w.getLocalBounds()); } w.mouseUp (ev (at + juce::Point<int> (dx, dy), at, true)); w.createComponentSnapshot (w.getLocalBounds()); }
};
static void windows (const juce::File& dir)
{
    std::cout << "window\n"; auto& hub = Hub::get(); hub.look = 0; hub.width = 1600; const double sr = 48000; const int n = 48000 * 4; Band b (sr, 256); int seed = 1;
    { b.add ({}); std::unique_ptr<Window> w (dynamic_cast<Window*> (b.c[0]->createEditor())); Hand h { *w, dir }; h.shot ("01-one-copy"); b.c.clear(); }
    for (auto* w : { "Drums", "Bass", "GTR L", "GTR R", "Synths", "Vox", "BVs", "Drumverb" }) { b.add (w); b.in.push_back (seed == 1 ? hits (sr, n, 62.5, 0.5f, 0.5, 0.12) : noise (n, 0.2f, seed)); ++seed; }
    startRoom ("Rock", false); std::unique_ptr<Window> w (dynamic_cast<Window*> (b.c[1]->createEditor())); Hand h { *w, dir }; auto &drums = *b.c[0], &bass = *b.c[1], &vox = *b.c[5], &verb = *b.c[7], &keys = *b.c[4];
    h.shot ("02-rock"); b.run (n); h.shot ("03-with-sound");
    h.drag ("disc Bass", 200, -60); check (bass.place().x > 0.3f && bass.place().z > 0.55f, "dragging a disc moves the bus"); h.click ("Undo"); check (std::abs (bass.place().x) < 0.001f, "undo puts it back");
    h.drag ("Punch", 0, -60); check (bass.get ("punch") > 2, "the Punch knob turns"); h.click ("Everyone yields to Bass"); check (bass.isLead(), "star"); h.click ("Everyone yields to Bass"); h.click ("Keep level at any distance"); check (bass.get ("keep") < 0.5f, "padlock"); h.click ("Keep level at any distance");
    h.click ("Hold the cut still, like a fixed EQ"); check (bass.duckOf (bass.linkTo (drums.uid())).freeze, "freeze"); h.shot ("04-freeze"); h.click ("Hold the cut still, like a fixed EQ"); h.click ("Mid and sides"); check (bass.duckOf (bass.linkTo (drums.uid())).ms, "M/S"); h.click ("Left and right"); h.drag ("Low cut", 120, 0); check (bass.duckOf (bass.linkTo (drums.uid())).low > 5, "low cut on the graph"); h.drag ("Attack", 0, -30); check (bass.duckOf (bass.linkTo (drums.uid())).attack > 1.5f, "attack knob");
    h.click ("Hear what triggers the cut"); check (hub.listen == Listen::key && hub.source == drums.slot && hub.earLow > 5.0f, "listen"); h.shot ("05-listen"); h.click ("Hear what is taken away"); check (hub.listen == Listen::cut, "cut"); h.click ("Hear what is taken away"); check (hub.listen == Listen::off, "and off again");
    h.click ("Bass yields to Vox"); h.drag ("Amount", 0, -40); check (vox.get ("leadamt") > 4, "the amount everyone gives the voice"); h.shot ("06-under-the-voice");
    h.drag ("disc Synths", -10, 0); h.click ("Change icon or color"); h.shot ("07-icons"); h.click ("Track color 8"); check (keys.busColour() == juce::Colour (0xff2f6fe0), "colour by hand"); h.click ("Organ"); check (keys.iconId() == "organ", "icon by hand"); h.click ("From name"); h.click ("Take the color of the track in the DAW"); check (keys.state.state["colour"].toString().isEmpty(), "back to the DAW's");
    h.click ("Change icon or color"); h.click ("Synths yields to GTR R"); h.click ("Remove GTR R"); check (! keys.linkTo (b.c[3]->uid()).isValid(), "arrow removed"); keys.setPlace (0.8f, 0.42f); h.shot ("08-clash"); h.click ("Make Synths yield"); check (keys.linkTo (b.c[3]->uid()).isValid(), "Fix makes it yield");
    { auto from = w->find ("Drag onto the bus it yields to"), to = w->find ("disc BVs"); h.drag ("Drag onto the bus it yields to", to.x - from.x, to.y - from.y); check (keys.linkTo (b.c[6]->uid()).isValid(), "a new arrow by dragging"); }
    h.drag ("disc Drumverb", 120, -120, { 0, 60 }); check (verb.owners().empty(), "a halo pulled away is loose"); h.shot ("09-loose"); h.click ("Back to Drums"); check (verb.owners().size() == 1, "and back");
    h.drag ("disc BVs", 0, 0); h.drag ("right edge", -80, 0); check (b.c[6]->get ("width") < 75, "the tag closes the band"); h.click ("Rename"); h.shot ("10-rename"); h.click ("Undo");
    h.click ("Mixer module"); h.click ("Table module"); h.shot ("11-table"); h.click ("Mixer module"); h.shot ("11-mixer"); h.click ("Mute Vox"); check (vox.get ("mute") > 0.5f, "mute"); h.click ("Solo Bass"); check (bass.get ("solo") > 0.5f, "solo"); h.shot ("12-solo"); h.click ("Mute Vox"); h.click ("Solo Bass"); h.drag ("Level of Bass", 10, 0); h.click ("Bus module"); h.click ("Table module"); h.shot ("12-mixer-table"); h.click ("Make Drums yield to Synths"); check (drums.linkTo (keys.uid()).isValid(), "a cell of the table");
    h.click ("Turn every yield off"); check (keys.get ("yield") < 0.5f, "Yield off everywhere"); h.shot ("13-yield-off"); h.click ("Turn the yields on");
    h.click ("Start again"); h.shot ("14-menu"); h.click ("Punk"); check (hub.style == "Punk" && ! drums.linkTo (keys.uid()).isValid(), "start again from Punk"); h.click ("Guide"); for (int i = 1; i <= 7; ++i) { h.shot ("15-guide-" + juce::String (i)); h.click ("Next"); } h.click ("Start again"); h.click ("Reset everything");
    b.run (n); for (int i = 1; i < 4; ++i) { h.click ("Color " + juce::String (i + 1)); h.shot ("20-color-" + juce::String (i + 1)); } h.click ("Color 1");
    { const auto t = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 20; ++i) w->createComponentSnapshot (w->getLocalBounds()); std::cout << "  drawing it all: " << (juce::Time::getMillisecondCounterHiRes() - t) / 20 << " ms\n"; }
    {   // drawing only the graph gives the same picture as drawing everything
        h.click ("Yields module"); pump (300); w->createComponentSnapshot (w->getLocalBounds()); const auto a = w->find ("Low cut"), z = w->find ("High cut"); const juce::Rectangle<int> r (a.x + 30, a.y - 60, z.x - a.x - 60, 120); const auto all = w->createComponentSnapshot (w->getLocalBounds()).getClippedImage (r); const auto t = juce::Time::getMillisecondCounterHiRes(); const auto part = w->createComponentSnapshot (r); std::cout << "  only the graph: " << juce::Time::getMillisecondCounterHiRes() - t << " ms\n"; int off = 0;
        for (int y = 0; y < r.getHeight(); ++y) for (int x = 0; x < r.getWidth(); ++x) { const auto c = all.getPixelAt (x, y), d = part.getPixelAt (x, y); off = std::max (off, std::abs (c.getRed() - d.getRed()) + std::abs (c.getGreen() - d.getGreen()) + std::abs (c.getBlue() - d.getBlue())); } check (off < 24, "same picture, off by " + juce::String (off)); check (w->find ("disc Vox").x > 0, "and everything can still be clicked");
    }
    w->setSize (960, 540); h.shot ("21-small"); hub.width = 1360;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; auto& hub = Hub::get();
    if (argc > 1) { windows (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]))); std::cout << (bad ? "FAILED" : "all fine") << std::endl; return bad; }
    std::cout << "names\n";
    const std::pair<const char*, const char*> names[] { { "Drumverb", "verb" }, { "Vox Delay", "delay" }, { "GTR_L", "amp" }, { "GTR R 2", "amp" }, { "BATER\xc3\x8d" "A", "drums" }, { "Voz", "vox" }, { "Coros", "bvs" }, { "sintes", "keys" }, { "Bajo", "bass" }, { "3-Bass", "bass" }, { "Audio 7", "other" }, { "FX", "fx" }, { "voxverb", "verb" }, { "Bombo", "kick" }, { "OH", "cymbals" }, { "gtrl", "amp" }, { "Bateri\xcc\x81" "a", "drums" } };
    for (auto& n : names) { const juce::String t (juce::CharPointer_UTF8 (n.first)); check (juce::String (kindId (kindOf (t))) == n.second, t + " -> " + kindId (kindOf (t))); }

    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int block : { 32, 512, 1024, 2048 })
    {
        std::cout << "a copy left alone, " << sr << " / " << block << "\n"; Band b (sr, block); auto& p = b.add ({}); const int n = (int) sr; b.in = { noise (n, 0.3f, 1) };
        b.run (n); float worst = 0; for (int i = kLatency + 2000; i < n - block; ++i) for (int c = 0; c < 2; ++c) worst = std::max (worst, std::abs (b.out[0].getSample (c, i) - b.in[0].getSample (c, i - kLatency)));
        check (p.getLatencySamples() == kLatency && worst < 1.0e-5f, "same sound, 2048 later: " + juce::String (worst, 8));
    }
    {
        std::cout << "bypass\n"; Band b (48000, 512); auto& p = b.add ({}); juce::MidiBuffer m; auto x = noise (48000, 0.3f, 2); float worst = 0;
        for (int at = 0; at + 512 <= 48000; at += 512) { juce::AudioBuffer<float> y (2, 512); for (int c = 0; c < 2; ++c) y.copyFrom (c, 0, x, c, at, 512); p.processBlockBypassed (y, m); for (int i = 0; i < 512; ++i) if (at + i >= kLatency) worst = std::max (worst, std::abs (y.getSample (1, i) - x.getSample (1, at + i - kLatency))); }
        check (worst < 1.0e-7f, "the same delay: " + juce::String (worst, 8));
    }
    {
        std::cout << "place\n"; Band b (48000, 512); auto& p = b.add ({}); b.in = { tone (48000, 96000, 500, 0.25f) };
        p.set ("pan", 100); p.set ("width", 0); b.settle(); b.run (96000); const float l = dbOf (rms (b.out[0], 0, 48000, 40000)), r = dbOf (rms (b.out[0], 1, 48000, 40000)), dry = dbOf (rms (b.in[0], 0, 48000, 40000)); check (l < -90, "hard right: left " + juce::String (l, 1) + ", right " + juce::String (r - dry, 1));
        p.set ("pan", 0); p.set ("width", 100); p.set ("distance", 50); b.settle(); b.run (96000); check (std::abs (dbOf (rms (b.out[0], 0, 48000, 40000)) - dry + 7.0f) < 1.6f, "half way back: " + juce::String (dbOf (rms (b.out[0], 0, 48000, 40000)) - dry, 1) + " dB");
        p.set ("keep", 1); b.settle(); b.run (96000); check (std::abs (dbOf (rms (b.out[0], 0, 48000, 40000)) - dry) < 1.6f, "with keep level: " + juce::String (dbOf (rms (b.out[0], 0, 48000, 40000)) - dry, 1) + " dB");
        p.set ("mute", 1); b.settle(); b.run (96000); check (dbOf (rms (b.out[0], 0, 48000, 40000)) < -90, "mute");
    }
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int block : { 32, 512, 1024 }) for (bool back : { false, true })
    {
        std::cout << "bass under drums, " << sr << " / " << block << (back ? ", bass first\n" : ", drums first\n"); const int n = (int) (sr * 6); Band b (sr, block); auto& d = b.add ({}); auto& s = b.add ({});
        b.in = { hits (sr, n, 62.5, 0.5f, 0.5, 0.12), tone (sr, n, 62.5, 0.2f) }; auto k = Duck::forHits (true); k.amount = 6; s.makeLink (d, k); b.settle(); b.run (n, back);
        // how loud the bass is just after each hit, and just before the next one
        double in = 0, off = 0; int cnt = 0; for (int h = 4; h < 11; ++h) { const int at = (int) (h * 0.5 * sr) + kLatency; in += dbOf (rms (b.out[1], 0, at, (int) (0.032 * sr))) - dbOf (rms (b.in[1], 0, at, (int) (0.032 * sr))); off += dbOf (rms (b.out[1], 0, at + (int) (0.40 * sr), (int) (0.064 * sr))) - dbOf (rms (b.in[1], 0, at, (int) (0.064 * sr))); ++cnt; }
        check (in / cnt < -4.0 && in / cnt > -7.0 && off / cnt > -1.5, "on the hit " + juce::String (in / cnt, 1) + " dB, before the next " + juce::String (off / cnt, 1) + " dB");
        check (std::abs (dbOf (rms (b.out[0], 0, (int) sr, (int) sr * 4)) - dbOf (rms (b.in[0], 0, (int) sr, (int) sr * 4))) < 0.3f, "the drums stay as they are");
    }
    {
        std::cout << "everyone under the voice\n"; const double sr = 48000; const int n = 48000 * 5; Band b (sr, 256); auto& v = b.add ({}); auto& g = b.add ({}); auto& h = b.add ({}); b.in = { noise (n, 0.1f, 5), noise (n, 0.2f, 6), noise (n, 0.2f, 7) };
        v.set ("lead", 1); v.set ("leadamt", 5); b.settle(); b.run (n); for (size_t i = 1; i < 3; ++i) { const float c = dbOf (rms (b.out[i], 0, 96000, 96000)) - dbOf (rms (b.in[i], 0, 96000, 96000)); check (c < -2 && c > -5.5f, "gives way " + juce::String (c, 1) + " dB"); }
        g.set ("sum", 1); b.settle(); b.run (n); const float c = dbOf (rms (b.out[1], 0, 96000, 96000)) - dbOf (rms (b.in[1], 0, 96000, 96000)); check (c > -1.3f && c < -0.5f, "stops at the max sum: " + juce::String (c, 1) + " dB");
        for (auto& x : b.c) x->set ("yield", 0); b.settle(); b.run (n); check (std::abs (dbOf (rms (b.out[2], 0, 96000, 96000)) - dbOf (rms (b.in[2], 0, 96000, 96000))) < 0.1f, "nothing with Yield off");
        for (auto& x : b.c) x->set ("yield", 1); v.set ("mute", 1); b.settle(); b.run (n); check (std::abs (dbOf (rms (b.out[2], 0, 96000, 96000)) - dbOf (rms (b.in[2], 0, 96000, 96000))) < 0.2f, "nothing with the voice muted"); v.set ("mute", 0);
        h.set ("solo", 1); b.settle(); b.run (n); check (dbOf (rms (b.out[1], 0, 96000, 96000)) < -90 && dbOf (rms (b.out[2], 0, 96000, 96000)) > -40, "solo silences the others"); h.set ("solo", 0);
        hub.listen = Listen::key; hub.ear = g.slot; hub.source = v.slot; b.settle(); b.run (n); check (dbOf (rms (b.out[2], 0, 96000, 96000)) < -90 && std::abs (dbOf (rms (b.out[1], 0, 96000, 96000)) - dbOf (rms (b.in[0], 0, 96000, 96000))) < 0.5f, "listen plays the voice through the bus");
        float w = 0; for (int i = 96000; i < 100000; ++i) w = std::max (w, std::abs (b.out[1].getSample (0, i) - b.in[0].getSample (0, i - kLatency))); check (w < 1.0e-4f, "and in time: " + juce::String (w, 6));
        hub.stopListening();
    }
    {
        std::cout << "session\n"; Band b (48000, 512); auto& d = b.add ("Drums"); auto& s = b.add ("Bass"); auto& v = b.add ("Drumverb"); auto& g = b.add ("GTR L"); auto& g2 = b.add ("GTR R");
        check (d.get ("limit") == 85.0f && d.get ("keep") > 0.5f && std::abs (d.get ("punch") - 4) < 0.01f, "the drums place themselves"); check (v.owners().size() == 1 && v.owners()[0] == &d, "drumverb is the halo of the drums"); check (std::abs (g.place().x - g2.place().x) > 0.1f, "two guitars don't fall on top of each other");
        startRoom ("Punk", false); check (std::abs (g.place().x + 0.855f) < 0.01f && std::abs (g2.place().x - 0.855f) < 0.01f && s.linkTo (d.uid()).isValid() && g.linkTo (d.uid()).isValid(), "Punk sends the guitars to the sides, under the drums");
        d.setPlace (0.3f, 0.4f); b.settle(); check (std::abs (v.place().x - 0.3f) < 0.001f && std::abs (v.place().z - 0.52f) < 0.001f, "the halo follows");
        check (hub.undo() && s.linkTo (d.uid()).isValid() == false, "undo"); check (hub.redo() && s.linkTo (d.uid()).isValid(), "redo");
        auto k = s.duckOf (s.linkTo (d.uid())); k.freeze = true; for (auto& x : k.held) x = 0.5f; k.low = 6; k.ms = true; s.setDuck (s.linkTo (d.uid()), k); s.note ("colour", "ff112233"); s.note ("name", "Bajo gordo");
        std::vector<juce::MemoryBlock> saved (b.c.size()); for (size_t i = 0; i < b.c.size(); ++i) b.c[i]->getStateInformation (saved[i]);
        Band q (48000, 512); juce::StringArray ids; for (auto& x : b.c) ids.add (x->uid());
        auto& dup = q.add ({}); dup.setStateInformation (saved[1].getData(), (int) saved[1].getSize()); check (dup.uid() != s.uid() && dup.linkTo (d.uid()).isValid(), "a duplicated track gets its own name tag and keeps its yields"); q.c.clear();
        b.c.clear(); for (size_t i = 0; i < saved.size(); ++i) { auto& x = q.add ({}); x.setStateInformation (saved[i].getData(), (int) saved[i].getSize()); }
        auto& s2 = *q.c[1]; const auto k2 = s2.duckOf (s2.linkTo (ids[0])); check (s2.uid() == ids[1] && k2.freeze && k2.ms && k2.low == 6 && std::abs (k2.held[3] - 0.5f) < 0.01f && s2.busName() == "Bajo gordo" && s2.busColour() == juce::Colour (0xff112233), "everything back after reopening");
        check (q.c[2]->owners().size() == 1 && std::abs (q.c[3]->place().x + 0.855f) < 0.01f, "places and halo too");
    }
    {
        std::cout << "loop, jump, garbage\n"; const double sr = 48000; Band b (sr, 480); auto& d = b.add ({}); auto& s = b.add ({}); s.makeLink (d, {}); d.set ("lead", 1); s.set ("distance", 60); b.settle(); juce::MidiBuffer m; juce::Random r (4); float peak = 0; bool fine = true;
        for (int i = 0; i < 3000; ++i) { b.head.pos = (i % 170) * 480 + (i / 170) * 33; b.head.on = i % 700 < 600; if (i % 400 == 399) pump (60);
            for (auto& p : b.c) { const int n = 1 + r.nextInt (480); juce::AudioBuffer<float> x (2, n); for (int c = 0; c < 2; ++c) for (int k = 0; k < n; ++k) x.setSample (c, k, r.nextInt (4000) == 0 ? std::numeric_limits<float>::quiet_NaN() : 0.3f * (r.nextFloat() - 0.5f)); p->processBlock (x, m); for (int c = 0; c < 2; ++c) for (int k = 0; k < n; ++k) { const float v = x.getSample (c, k); fine = fine && std::isfinite (v); peak = std::max (peak, std::abs (v)); } } }
        check (fine && peak < 1.0f, "stays sane, peak " + juce::String (peak, 2));
    }
    {
        std::cout << "cost\n"; const double sr = 48000; const int n = 48000 * 10; Band b (sr, 256); for (auto* w : { "Drums", "Bass", "GTR L", "GTR R", "Synths", "Vox", "BVs", "Drumverb" }) { b.add (w); b.in.push_back (noise (n, 0.2f, (int) b.in.size())); }
        startRoom ("Rock", false); hub.windows = 1; hub.touch(); b.settle(); const auto t = juce::Time::getMillisecondCounterHiRes(); b.run (n); const auto ms = juce::Time::getMillisecondCounterHiRes() - t; hub.windows = 0; std::cout << "  8 buses with the window open: " << ms / 100.0 << " % of one core\n";
        float over = 0; for (auto& o : b.out) over = std::max (over, o.getMagnitude (96000, n - 96000 - 256)); check (over < 1.0f && over > 0.05f, "levels " + juce::String (over, 2));
    }
    windows ({});
    std::cout << (bad ? juce::String (bad) + " FAILED" : juce::String ("all fine")) << std::endl; return bad;
}
