#include "EchoFaces.h"
#include "EchoSuiteImg.h"
#include "EchoMiniImg.h"

using namespace juce;

namespace
{
    template <typename Get> Image load (Get&& get, const char* name) { int n = 0; auto* d = get (name, n); return d != nullptr ? ImageCache::getFromMemory (d, n) : Image(); }
    Image picture (const char* name) { return load (EchoSuiteImg::getNamedResource, name); }
    Image miniPicture (const char* name) { return load (EchoMiniImg::getNamedResource, name); }
    Image film (const Image& strip) { return fadeCells (strip, strip.getWidth(), true); }
    void glow (Graphics& g, Point<float> c)      // a head at work
    {
        g.setGradientFill (ColourGradient (Colour (0x90ffa820), c, Colour (0x00ffa820), c.translated (17, 0), true)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
        g.setColour (Colour (0xffffd070)); g.fillEllipse (Rectangle<float> (9, 9).withCentre (c));
    }
    // a finger on the disc: down it stops, up it runs again
    struct Finger : Component, SettableTooltipClient
    {
        Finger (EchoSuiteProcessor& p, const char* id, Point<float> centre, float radius) : c (centre), r (radius), hold (*p.apvts.getParameter (id), [] (float) {})
        {
            setMouseCursor (MouseCursor::DraggingHandCursor); setTooltip ("Put a finger on the disc: hold it and it stops, let go and the motor pulls it back up. It can be automated");
        }
        bool hitTest (int x, int y) override { return Point<int> (x, y).toFloat().getDistanceFrom (c) < r; }
        void mouseDown (const MouseEvent&) override { hold.beginGesture(); hold.setValueAsPartOfGesture (1.0f); }
        void mouseUp (const MouseEvent&) override { hold.setValueAsPartOfGesture (0.0f); hold.endGesture(); }
        const Point<float> c; const float r; ParameterAttachment hold;
    };
    String joined (const float* ms) { StringArray a; for (int k = 0; k < 6; ++k) if (ms[k] > 0.5f) a.add (String (roundToInt (ms[k]))); return a.joinIntoString (" / "); }
}

void EchoFace::Key::paint (Graphics& g) { if (shown && pressed.isValid()) { g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (pressed, getLocalBounds().toFloat()); } }

EmKnob& EchoFace::knob (const char* id, const Image& strip, float x, float y, float cell, const char* tip)
{
    auto* k = knobs.add (new EmKnob (proc.apvts, id)); k->film = strip; k->slider.setTooltip (tip);
    k->setBounds (Rectangle<float> (cell, cell).withCentre ({ x, y }).toNearestInt()); addAndMakeVisible (k); return *k;
}
EchoFace::Key& EchoFace::key (Rectangle<float> at, const char* tip, std::function<bool()> isDown, std::function<void()> press)
{
    auto* k = keys.add (new Key (std::move (isDown), std::move (press))); const auto r = at.toNearestInt(); k->setBounds (r); k->setTooltip (tip);
    if (panelDown.isValid()) k->pressed = panelDown.getClippedImage (r * 2);
    addAndMakeVisible (k); return *k;
}
String EchoFace::timesText (String& division) const
{
    float ms[6]; for (int k = 0; k < 6; ++k) ms[k] = proc.headMs[k].load();
    division = on ("sync") ? echotime::divisionNames()[(int) value ("div")] : String();
    const auto t = joined (ms); return t.isEmpty() ? String ("OFF") : t + " ms";
}

namespace
{
// ------------------------------------------------------------------------------- 3CH0 M1N1
class MiniFace : public EchoFace
{
public:
    explicit MiniFace (EchoSuiteProcessor& p) : EchoFace (p), slider (p.apvts, p.hostBpm, "mi_time"), tape (p.apvts, "tape"), power (p.apvts, "power")
    {
        panel = miniPicture ("panel_jpg");
        const auto black = film (miniPicture ("knob_black_jpg")), silver = film (miniPicture ("knob_silver_jpg")), kg = miniPicture ("key_grey_jpg"), kr = miniPicture ("key_red_jpg");
        const float y = 306 - 86;
        knob ("mi_vol1", black, 224, y, 72, "Volume I: gain of the first input. Past 6 the transistors and the tape start to break up");
        knob ("mi_tone", black, 336, y, 72, "Tone of the original sound, and of what goes to tape. As on the machine, the middle is not flat but scooped around 1 kHz");
        knob ("mi_strength", silver, 448, y, 72, "Echo: how loud the echo is");
        knob ("mi_duration", silver, 872, y, 72, "Repeats: about 10 echoes at 5, 20 at 7. Past 8.5 it feeds on itself, held by the tape");
        knob ("mi_echotone", black, 984, y, 72, "Tone of the echo alone: darker to the left. It does not change the repeats inside the loop");
        knob ("mi_vol2", black, 1096, y, 72, "Volume II: gain of the second input. It takes the same signal as input I (more drive) or the side-chain, see INPUT II below");
        tape.film = fadeCells (kg, kg.getHeight() / 2, false); power.film = fadeCells (kr, kr.getHeight() / 2, false);
        tape.setTooltip ("Tape motor: pressed in, the tape runs down and the echo dies with it"); power.setTooltip ("Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)");
        tape.setBounds (600, 190, 56, 60); power.setBounds (664, 190, 56, 60);
        slider.handle = miniPicture ("slider_png"); slider.setBounds (430 - EmTape::kMargin, 214 + 8 - 60 - 86, EmTape::kTravel + 2 * EmTape::kMargin, 120);
        slider.setTooltip ("Slides the record head along the tape: the echo time. Move it while playing and the next echo bends in pitch. In SYNC it steps through the divisions");
        for (Component* c : std::initializer_list<Component*> { &tape, &power, &slider }) addAndMakeVisible (c);
    }
    int height() const override { return 330; }
    void tick() override
    {
        slider.refresh(); rec = jmax (proc.recLevel.load(), rec * 0.88f); repaint (150, 74, 180, 24);
        String d; auto t = timesText (d); if (d.isNotEmpty()) t << "   " << d;
        if (t != shownText) { shownText = t; repaint (readout.toNearestInt()); }
        if (power.isOn() != powered) { powered = power.isOn(); repaint(); }
    }
    void paint (Graphics& g) override
    {
        auto& F = ui::Fonts::get(); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        const Rectangle<float> area (160, 52, 1000, 230);
        if (powered) for (float x : { 380.0f, 940.0f }) { g.setGradientFill (ColourGradient (Colour (0x12ffe2b0), x, 86.0f, Colour (0x00ffe2b0), x + 330.0f, 86.0f, true)); g.fillRect (area); }
        else { g.setColour (Colours::black.withAlpha (0.42f)); g.fillRect (area); }
        paintBrand (g, { 980, 20, 180, 28 }, "3CH0 M1N1", 24.0f);
        const float a = powered ? 1.0f : 0.35f; const Colour amber (0xffffb547);
        g.setColour (amber.withAlpha (a)); g.setFont (F.interBold (21.0f)); g.drawText (shownText, readout, Justification::centredRight);
        g.setFont (F.interBold (9.5f)); g.setColour (Colours::white.withAlpha (0.75f * a)); g.drawText ("REC", Rectangle<int> (170, 78, 34, 16), Justification::centredRight);
        const float db = Decibels::gainToDecibels (rec, -60.0f);
        for (int i = 0; i < 11; ++i)
        {
            const Colour c = i < 7 ? Colour (0xff5fd36a) : i < 9 ? amber : Colour (0xffff4a2e);
            g.setColour (powered && db > -27.0f + 2.8f * (float) i ? c : c.withMultipliedBrightness (0.28f).withAlpha (0.8f)); g.fillRect (210.0f + 10.0f * (float) i, 82.0f, 7.5f, 8.0f);
        }
    }
private:
    EmTape slider; EmKey tape, power; float rec = 0.0f;
    const Rectangle<float> readout { 900, 72, 242, 28 };
};

// ------------------------------------------------------------------------------- SUP3R 62
class SuperFace : public EchoFace
{
public:
    static constexpr float k = 1.535f;                   // the script's PX() and PY()
    explicit SuperFace (EchoSuiteProcessor& p) : EchoFace (p)
    {
        panel = picture ("super_panel_jpg"); panelDown = picture ("super_down_jpg");
        const auto small = film (picture ("super_small_jpg")), big = film (picture ("super_big_jpg"));
        struct K { const char* id; float x, y; const char* tip; };
        for (const K& s : { K { "su_vol1", 77, 58, "Instr. 1, volume: how hard the input valve and the tape are driven. Watch the magic band: when it closes, the tape is full" }, K { "su_tone1", 168, 58, "Instr. 1, tone: bass to the left, treble to the right" },
                            K { "su_vol2", 77, 136, "Instr. 2, volume: a second channel. It takes the same signal as the first or the side-chain, see INPUT II below" }, K { "su_tone2", 168, 136, "Instr. 2, tone" },
                            K { "su_original", 77, 217, "Original: how much of the direct sound comes out, through the machine's valves. 6 = as it left the factory" }, K { "su_rev12", 168, 217, "Level of the first pair of echoes when REVERB is down" },
                            K { "su_rev34", 77, 297, "Level of the second pair of echoes when REVERB is down" }, K { "su_rev56", 168, 297, "Level of the last pair of echoes when REVERB is down" } })
            knob (s.id, small, s.x * k, s.y * k, 56, s.tip);
        for (const K& s : { K { "su_strength", 288, 290, "Reverb control: how loud the echo is" }, K { "su_duration", 426, 290, "Reverb duration: how many times it repeats" }, K { "su_echotone", 565, 290, "Tone of the echo alone: darker to the left" } })
            knob (s.id, big, s.x * k, s.y * k, 116, s.tip);
        for (int i = 0; i < 3; ++i)
        {
            const char* id = i == 0 ? "su_echo1" : i == 1 ? "su_echo2" : "su_echo3";
            push (i, i == 0 ? "Echo 1: the nearest record head. Several of them can be down at once" : i == 1 ? "Echo 2: the middle record head" : "Echo 3: the farthest record head",
                  [this, id] { return on (id) && ! on ("su_reverb"); },
                  [this, id] { if (on ("su_reverb")) { proc.setParam ("su_reverb", 0); proc.setParam (id, 1); } else toggle (id); });
        }
        push (3, "Reverb: all three record heads and both playback heads, six echoes in a row", [this] { return on ("su_reverb"); }, [this] { toggle ("su_reverb"); });
        push (4, "Adagio: 22 cm of tape per second, long echoes", [this] { return ! on ("su_speed"); }, [this] { proc.setParam ("su_speed", 0); });
        push (5, "Presto: 44 cm of tape per second, short echoes", [this] { return on ("su_speed"); }, [this] { proc.setParam ("su_speed", 1); });
        push (6, "Echo off: nothing more goes to tape, the last echo rings out (the footswitch, SEND below)", [this] { return ! on ("send"); }, [this] { toggle ("send"); });
        push (7, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        const float was = eye; eye = jmax (proc.recLevel.load(), eye * 0.86f); if (std::abs (was - eye) > 0.002f) repaint (glass.toNearestInt().expanded (3));
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (! powered) g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat());        // the lamp is out in that one
        else
        {   // the magic band: two bars that grow until they meet; over that, the middle burns brighter
            const float half = glass.getWidth() * 0.5f, w = half * jlimit (0.0f, 1.0f, 0.42f + 0.58f * eye);
            for (int s = 0; s < 2; ++s)
            {
                const auto bar = s == 0 ? glass.withWidth (w) : glass.withLeft (glass.getRight() - w);
                g.setColour (Colour (0xff35d98a).withAlpha (0.16f)); g.fillRect (bar.expanded (2.5f)); g.setColour (Colour (0xff8df7b8)); g.fillRect (bar);
            }
            if (eye > 1.0f) { g.setColour (Colour (0xffe9fff2)); g.fillRect (glass.withSizeKeepingCentre (jmin (half, 26.0f * (eye - 1.0f) + 6.0f), glass.getHeight())); }
        }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xff2a2015).withAlpha (powered ? 1.0f : 0.5f));
        auto r = plate; if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (15.0f)); g.drawText (shownDivision, r.removeFromTop (28).withTrimmedTop (8), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 ? 22.0f : 15.5f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    void push (int i, const char* tip, std::function<bool()> d, std::function<void()> c) { key (Rectangle<float> (72, 46).withCentre ({ (257.0f + 48.2f * (float) i) * k, 145.5f * k + 22.5f }), tip, std::move (d), std::move (c)); }
    const Rectangle<float> glass { 592, 89, 127, 17 }, plate { 1065, 184, 144, 66 };
    const Rectangle<int> lamp { 1097, 262, 68, 68 };
    float eye = 0.0f;
};

// ------------------------------------------------------------------------------- NG4
class Ng4Face : public EchoFace
{
public:
    explicit Ng4Face (EchoSuiteProcessor& p) : EchoFace (p)
    {
        panel = picture ("ng4_panel_jpg"); panelDown = picture ("ng4_down_jpg");
        const auto top = film (picture ("ng4_top_jpg")), bottom = film (picture ("ng4_bottom_jpg"));
        knob ("ng_head1", top, 445, 114, 96, "Head 1: level of the first echo"); knob ("ng_head2", top, 653, 114, 96, "Head 2: level of the second echo, three times as late"); knob ("ng_head3", top, 861, 114, 96, "Head 3: level of the third echo, five times as late");
        knob ("ng_strength", bottom, 445, 426, 120, "Reverb control: how loud the echo is. As on the machine, less of it also means fewer repeats");
        knob ("ng_duration", bottom, 653, 426, 120, "Reverb duration: how many times it repeats"); knob ("ng_echotone", bottom, 861, 426, 120, "Tone of the echo alone: darker to the left");
        const char* tips[] { "0: no echo, the machine is a preamp", "1: slow tape, 22 cm per second", "2: fast tape, 44 cm per second" };
        for (int i = 0; i < 3; ++i) push (i, tips[i], [this, i] { return (int) value ("ng_speed") == i; }, [this, i] { proc.setParam ("ng_speed", (float) i); });
        push (3, "Off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        String d; auto t = timesText (d); if (t != shownText || d != shownDivision || on ("power") != powered) { shownText = t; shownDivision = d; powered = on ("power"); repaint (plate.toNearestInt()); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffe9b750).withAlpha (powered ? 1.0f : 0.35f)); auto r = plate.reduced (2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (12.0f)); g.drawText (shownDivision, r.removeFromTop (17).withTrimmedTop (4), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 ? 19.0f : 12.5f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    void push (int i, const char* tip, std::function<bool()> d, std::function<void()> c) { key (Rectangle<float> (68, 42).withCentre ({ 548.0f + 70.0f * (float) i, 236.0f }), tip, std::move (d), std::move (c)); }
    const Rectangle<float> plate { 962, 128, 116, 42 };
};

// ------------------------------------------------------------------------------- 3C0 B4BY
class BabyFace : public EchoFace
{
public:
    explicit BabyFace (EchoSuiteProcessor& p) : EchoFace (p), needle (*this)
    {
        panel = picture ("baby_panel_jpg"); panelDown = picture ("baby_off_jpg"); wheel = picture ("baby_wheel_png"); head = picture ("baby_head_png");
        const auto strip = film (picture ("baby_knob_jpg"));
        knob ("eb_record", strip, 530, kY, 92, "Record: how much goes to tape. When the magic eye closes the record valve and the tape are full");
        knob ("eb_repeats", strip, 690, kY, 92, "Repeats: how many times it comes back. Past 7.5 it feeds on itself, held by the valves");
        knob ("eb_echo", strip, 850, kY, 92, "Echo: how loud the echo is");
        knob ("eb_tone", strip, 1010, kY, 92, "Tone: darker to the left. It acts on the echo and takes a little edge off the original");
        lever (72, 334, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", "power"); lever (72, 440, "Tape motor (MOTOR below): off, the tape runs down and the echo dies with it", "tape");
        lever (1130, kY, "The machine's pedal (SEND below): off = no echo", "send");
        needle.arm = picture ("baby_needle_png"); needle.setBounds (Rectangle<int> (340, 216).withPosition (130, 294)); addAndMakeVisible (needle);
        needle.setTooltip ("Head distance: slides the playback head along the tape, 30 to 500 ms. The red mark is our guess of where it stood (263 ms). In SYNC it steps through the divisions");
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        const float was = eye; eye = jmax (proc.recLevel.load(), eye * 0.88f); if (std::abs (was - eye) > 0.002f) repaint (glass.toNearestInt().expanded (3));
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        // the head goes where the needle says; the wheels turn with the tape
        const float ms = proc.headMs[0].load(), at = jlimit (kMin, kMax, on ("sync") || ! on ("long") ? ms : ms / echotime::kLong);
        if (std::abs (at - shownMs) > 0.2f) { shownMs = shownMs == 0.0f || std::abs (at - shownMs) < 0.5f ? at : shownMs + (at - shownMs) * 0.45f; needle.angle = swing (shownMs); needle.repaint(); repaint (190, 60, 440, 70); }
        speed += ((on ("tape") && on ("power") ? 1.0f : 0.0f) - speed) * 0.12f;
        if (speed > 0.01f) { turn = std::fmod (turn + 0.23f * speed, MathConstants<float>::twoPi); for (auto c : wheels) repaint (Rectangle<float> (60, 60).withCentre (c).toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (! powered) g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat());
        for (auto c : wheels) g.drawImageTransformed (wheel, AffineTransform::translation (-0.5f * (float) wheel.getWidth(), -0.5f * (float) wheel.getHeight()).scaled (0.5f).rotated (turn).translated (c.x, c.y));
        const auto h = Rectangle<float> ((float) head.getWidth() * 0.5f, (float) head.getHeight() * 0.5f).withCentre ({ 221.0f + 0.753f * (shownMs - kMin), kHeadY });
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (h.reduced (9, 12).translated (4, 5), 4.0f); g.setOpacity (1.0f); g.drawImage (head, h);
        if (powered)
        {   // the magic eye: two bars that grow until they meet
            const float half = glass.getHeight() * 0.5f, w = half * jlimit (0.0f, 1.0f, 0.30f + 0.70f * eye);
            for (int s = 0; s < 2; ++s)
            {
                const auto bar = s == 0 ? glass.withHeight (w) : glass.withTop (glass.getBottom() - w);
                g.setColour (Colour (0xff35d98a).withAlpha (0.16f)); g.fillRect (bar.expanded (2.5f)); g.setColour (Colour (0xff8df7b8)); g.fillRect (bar);
            }
            if (eye > 1.0f) { g.setColour (Colour (0xffe9fff2)); g.fillRect (glass.withSizeKeepingCentre (glass.getWidth(), jmin (half, 30.0f * (eye - 1.0f) + 6.0f))); }
        }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xff2a2015).withAlpha (powered ? 1.0f : 0.5f));
        auto r = plate.reduced (3, 2); if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownDivision.isEmpty() ? 24.0f : 18.0f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    static constexpr float kY = 384.0f, kMin = (float) decade::EcoBaby::kMinMs, kMax = (float) decade::EcoBaby::kMaxMs, kHeadY = 288.5f - 28.0f - 86.0f;
    static float place (float ms) { return std::log (ms / kMin) / std::log (kMax / kMin); }
    static float msAt (float p) { return kMin * std::pow (kMax / kMin, jlimit (0.0f, 1.0f, p)); }
    static float swing (float ms) { return degreesToRadians (-52.0f + 104.0f * place (ms)); }
    void lever (float x, float y, const char* tip, const char* id) { key (Rectangle<float> (x > 1000 ? 110.0f : 48.0f, 78).withCentre ({ x, y }), tip, [this, id] { return ! on (id); }, [this, id] { toggle (id); }); }

    struct Needle : Component, SettableTooltipClient
    {
        explicit Needle (BabyFace& f) : face (f), time (*f.proc.apvts.getParameter ("eb_time"), [] (float) {}), div (*f.proc.apvts.getParameter ("div"), [] (float) {}) { setMouseCursor (MouseCursor::PointingHandCursor); }
        static Point<float> pivot() { return { 170, 186 }; }
        void paint (Graphics& g) override
        {
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            auto put = [&] (Point<float> c, float alpha, bool shade)
            {
                g.setColour (Colours::black.withAlpha (alpha));
                g.drawImageTransformed (arm, AffineTransform::translation (-0.5f * (float) arm.getWidth(), -0.5f * (float) arm.getHeight()).scaled (0.5f).rotated (angle).translated (c.x, c.y), shade);
            };
            put (pivot() + Point<float> (5, 7), 0.28f, true); put (pivot(), 1.0f, false);
        }
        bool hitTest (int x, int y) override { const auto d = Point<int> (x, y).toFloat() - pivot(); return d.getDistanceFromOrigin() < 172.0f && d.y < 14.0f; }
        void mouseDown (const MouseEvent& e) override { synced = face.on ("sync"); (synced ? div : time).beginGesture(); if (! synced) grab = place (face.value ("eb_time")) - at (e); mouseDrag (e); }
        void mouseDrag (const MouseEvent& e) override
        {
            if (synced) div.setValueAsPartOfGesture ((float) roundToInt (jlimit (0.0f, 1.0f, at (e)) * (float) (echotime::kDivs - 1)));
            else time.setValueAsPartOfGesture (msAt (at (e) + grab));
        }
        void mouseUp (const MouseEvent&) override { (synced ? div : time).endGesture(); }
        void mouseDoubleClick (const MouseEvent&) override { if (! face.on ("sync")) time.setValueAsCompleteGesture ((float) decade::EcoBaby::kStockMs); }
        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (! face.on ("sync")) time.setValueAsCompleteGesture (msAt (place (face.value ("eb_time")) + w.deltaY * 0.25f)); }
        static float at (const MouseEvent& e) { const auto d = e.position - pivot(); return (radiansToDegrees (std::atan2 (d.x, jmax (1.0f, -d.y))) + 52.0f) / 104.0f; }
        BabyFace& face; ParameterAttachment time, div; Image arm; float angle = 0.0f, grab = 0.0f; bool synced = false;
    } needle;

    Image wheel, head;
    const Point<float> wheels[3] { { 110, 176 }, { 690, 176 }, { 400, 72 } };
    const Rectangle<float> glass { 818, 62, 22, 142 }, plate { 1096, 166, 160, 46 };
    const Rectangle<int> lamp { 102, 314, 40, 40 };
    float eye = 0.0f, turn = 0.0f, speed = 0.0f, shownMs = 0.0f;
};

// ------------------------------------------------------------------------------- 01L C4N
class OilFace : public EchoFace
{
public:
    explicit OilFace (EchoSuiteProcessor& p) : EchoFace (p), finger (p, "oc_finger", { 170.0f, 170.0f }, 168.0f)
    {
        panel = picture ("oil_panel_jpg"); panelDown = picture ("oil_down_jpg"); can = picture ("oil_can_jpg");
        const auto night = film (picture ("oil_knob_jpg")), aqua = film (picture ("oil_knob_aqua_jpg"));
        knob ("oc_echo", night, 150, 176, 108, "Echo level: how loud the echo is"); knob ("oc_reverb", night, 310, 176, 108, "Reverb level: the echo back into the can. Past 8 it feeds on itself");
        knob ("oc_direct", night, 700, 176, 108, "Direct: the original sound, through the valve");
        knob ("oc_time", aqua, 150, 412, 108, "Time: how fast the disc turns. The middle is the real one (120 ms with LONG, 70 with SHORT); the machine had a single speed"); knob ("oc_oil", aqua, 310, 412, 108, "Oil: cold is thick, steady and dull; hot is thin, clearer, and it sways");
        key ({ 432, 98, 56, 106 }, "Long: the far writing wiper, 120 ms", [this] { return on ("oc_long"); }, [this] { toggle ("oc_long"); });
        key ({ 522, 98, 56, 106 }, "Short: the near writing wiper, 70 ms. Both at once can be down; with neither, no echo", [this] { return on ("oc_short"); }, [this] { toggle ("oc_short"); });
        key ({ 794, 126, 56, 84 }, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
        finger.setBounds (window.toNearestInt()); addAndMakeVisible (finger);
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const bool held = on ("oc_finger"); speed += ((on ("tape") && on ("power") && ! held ? 1.0f : 0.0f) - speed) * (held ? 0.4f : 0.08f);
        if (const float ms = jmax (proc.headMs[0].load() * 120.0f / 70.0f, proc.headMs[1].load()); ms > 1.0f) rate = jlimit (0.25f, 2.0f, std::sqrt (120.0f / ms));
        turn = std::fmod (turn + 0.035f * speed * rate, 1.0f);      // slower than the real five turns a second, so that the eye can follow
        if (const int f = (int) (turn * 16.0f) % 16; f != frame) { frame = f; repaint (window.toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        const int cell = can.getWidth(); g.drawImage (can.getClippedImage ({ 0, frame * cell, cell, cell }), window);
        if (! powered) { g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat()); g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (window.withSizeKeepingCentre (336, 336)); }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xff9fe6e6).withAlpha (powered ? 1.0f : 0.35f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 && shownDivision.isEmpty() ? 23.0f : 17.0f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    Finger finger; Image can; int frame = 0; float turn = 0.0f, speed = 0.0f, rate = 1.0f;
    const Rectangle<float> window { 892, 100, 340, 340 }, plate { 697, 415, 148, 48 }; const Rectangle<int> lamp { 798, 74, 48, 48 };
};

// ------------------------------------------------------------------------------- SL4P B4CK
class SlapFace : public EchoFace
{
public:
    explicit SlapFace (EchoSuiteProcessor& p) : EchoFace (p), slide (*this)
    {
        panel = picture ("slap_panel_jpg"); panelDown = picture ("slap_down_jpg"); const auto small = film (picture ("slap_knob_small_jpg")), big = film (picture ("slap_knob_blend_jpg"));
        knob ("sl_gain", small, 270, 136, 74, "Gain: up to 20 dB more into the chip, until it clips. 0 = as the machine was drawn"); knob ("sl_blend", big, 470, 128, 114, "Blend: from the straight sound to the echo alone");
        knob ("sl_repeats", small, 670, 136, 74, "Repeats: an addition. 0 = one echo, as the machine; past 9 it feeds on itself");
        key ({ 109, 84, 42, 88 }, "Filter: on, the dark echo of the drawing (1 kHz); off, brighter, and the grain of the chip comes out", [this] { return on ("sl_filter"); }, [this] { toggle ("sl_filter"); });
        key ({ 1199, 84, 42, 88 }, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
        key ({ 1088, 372, 84, 84 }, "The footswitch (SEND below): off = nothing more goes into the chip", [] { return false; }, [this] { toggle ("send"); });
        slide.pictures[0] = panelDown.getClippedImage (time * 2); slide.pictures[2] = picture ("slap_45_jpg"); slide.setBounds (time); addAndMakeVisible (slide);
        slide.setTooltip ("Time: 100, 65 or 45 ms. The shorter, the faster the clock and the clearer the echo. In SYNC and LONG it goes further, as if there were more chips");
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        if (const int p = (int) value ("sl_time"); p != slide.place) { slide.place = p; slide.repaint(); }
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        if (on ("send") != sending) { sending = on ("send"); repaint (sendLamp); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (! powered) g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat());
        if (! powered || ! sending) g.drawImage (panelDown.getClippedImage (sendLamp * 2), sendLamp.toFloat());
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffff4a36).withAlpha (powered ? 1.0f : 0.25f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownDivision.isEmpty() ? 23.0f : 18.0f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    struct Slide : Component, SettableTooltipClient
    {
        explicit Slide (SlapFace& f) : face (f) { setMouseCursor (MouseCursor::PointingHandCursor); }
        void paint (Graphics& g) override { if (const auto& im = pictures[jlimit (0, 2, place)]; im.isValid()) { g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (im, getLocalBounds().toFloat()); } }
        void mouseDown (const MouseEvent& e) override { mouseDrag (e); }
        void mouseDrag (const MouseEvent& e) override { face.proc.setParam ("sl_time", (float) jlimit (0, 2, (int) std::floor ((e.position.y - 21.0f) / 22.0f))); }
        SlapFace& face; Image pictures[3]; int place = 1;
    } slide;
    bool sending = true;
    const Rectangle<float> plate { 936, 102, 138, 48 }; const Rectangle<int> time { 808, 74, 44, 108 }, lamp { 1126, 104, 48, 48 }, sendLamp { 1044, 392, 44, 44 };
};

// ------------------------------------------------------------------------------- G1R4 D1SC0
class DiscFace : public EchoFace
{
public:
    explicit DiscFace (EchoSuiteProcessor& p) : EchoFace (p), finger (p, "di_finger", { 184.0f, 184.0f }, 178.0f)
    {
        panel = picture ("disc_panel_jpg"); panelDown = picture ("disc_down_jpg"); disc = picture ("disc_spin_jpg"); const auto black = film (picture ("disc_knob_jpg"));
        knob ("di_input", black, 130, kY, 108, "Input control: how much goes to the disc. Up until the green fan is almost shut"); knob ("di_length", black, 296, kY, 108, "Length of swell: how many times it comes back, with the SELECTOR on REPEAT or SWELL. From 9 it feeds on itself");
        knob ("di_volume", black, 462, kY, 108, "Volume: how loud the echo is"); knob ("di_treble", black, 858, kY, 108, "Bass / treble of the echo; the repeats inside keep theirs");
        knob ("di_selector", black, 1024, kY, 108, "Selector. ECHO: each head once. REPEAT: the heads of the SWITCH, and back again. SWELL: those go back, and all four heads are heard");
        knob ("di_switch", black, 1190, kY, 108, "Switch: which of the four heads play. 1 to 4 alone, 5 to 9 in pairs, 10 and 11 three, 12 all. The lights on the heads show them");
        knob ("di_speed", black, 1112, 122, 108, "Disc speed: an addition, from half to double. The middle is the machine, 71 turns a minute. SYNC takes its place");
        auto white = [this] (int k, const char* tip, const char* id) { key ({ 559.0f + 68.0f * (float) k, 272, 66, 46 }, tip, [this, id] { return on (id); }, [this, id] { toggle (id); }); };
        white (0, "Disc motor (MOTOR below): out, the disc runs down and the echo dies with it", "tape"); white (1, "Send: out = nothing more goes to the disc", "send"); white (2, "Power: out = the untouched input goes through (ADVANCED and OUTPUT stay on)", "power");
        finger.setBounds (window.toNearestInt()); addAndMakeVisible (finger);
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        const float was = eye; eye = jmax (proc.recLevel.load(), eye * 0.88f); if (std::abs (was - eye) > 0.002f) repaint (glass.toNearestInt());
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const bool runs = on ("tape") && on ("power"), held = on ("di_finger"); speed += ((runs && ! held ? 1.0f : 0.0f) - speed) * (held ? 0.4f : 0.08f); float fast = 1.0f; int now = 0;
        for (int k = 0; k < 4; ++k) if (const float ms = proc.headMs[k].load(); ms > 0.5f) { now |= 1 << k; fast = jlimit (0.25f, 2.0f, (float) decade::DiscEcho::timeMs (k) / ms); }
        turn = std::fmod (turn + 0.118f * speed * fast, 1.0f);      // a third of a turn: the disc looks the same three times round
        if (const int f = (int) (turn * 16.0f) % 16; f != frame) { frame = f; repaint (window.toNearestInt()); }
        if (now != lit) { lit = now; repaint (440, 20, 440, 230); }
        if (const int in = (on ("tape") ? 1 : 0) | (on ("send") ? 2 : 0) | (on ("power") ? 4 : 0); in != working) { working = in; repaint (550, 262, 220, 60); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        const int h = disc.getHeight() / 16; g.drawImage (disc.getClippedImage ({ 0, frame * h, disc.getWidth(), h }), window);
        for (int k = 0; k < 4; ++k) if (powered && ((lit >> k) & 1) != 0)
        {   // the heads that are heard
            const float a = degreesToRadians (32.5f * (float) (k - 1)); glow (g, { 660.0f + 200.0f * std::sin (a), 252.0f - 200.0f * std::cos (a) });
        }
        if (powered)
        {   // the magic eye: a green fan that closes from the top
            const float open = 1.05f * jlimit (0.0f, 1.0f, 1.0f - eye), pi = MathConstants<float>::pi; Path fan; fan.addPieSegment (glass.reduced (3), open, 2.0f * pi - open, 0.34f);
            g.setGradientFill (ColourGradient (Colour (0xffa6ffc8), glass.getCentre(), Colour (0xff27b56c), glass.getCentre().translated (32, 0), true)); g.fillPath (fan);
            if (eye > 1.0f) { Path over; const float w = jmin (0.5f, 0.6f * (eye - 1.0f) + 0.1f); over.addPieSegment (glass.reduced (3), -w, w, 0.34f); g.setColour (Colour (0xffeafff0)); g.fillPath (over); }
        }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffffd98a).withAlpha (powered ? 1.0f : 0.3f)); auto r = plate.reduced (2, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 && shownDivision.isEmpty() ? 23.0f : shownText.length() < 18 ? 15.0f : 12.0f)); g.drawText (shownText, r, Justification::centred);
    }
    // the three keys are lamps too: lit while what they switch is on, dark while it is not
    void paintOverChildren (Graphics& g) override
    {
        for (int k = 0; k < 3; ++k)
        {
            const auto cap = Rectangle<float> (59, 39).withCentre ({ 592.0f + 68.0f * (float) k, 295.0f });
            if (powered && ((working >> k) & 1) != 0)
            {
                g.setGradientFill (ColourGradient (Colour (0xd0ffb52e), cap.getCentre(), Colour (0x90ff8a10), cap.getTopLeft(), true)); g.fillRoundedRectangle (cap, 3.0f);
                g.setGradientFill (ColourGradient (Colour (0x90fff2c0), cap.getCentre(), Colour (0x00fff2c0), cap.getCentre().translated (24, 0), true)); g.fillRoundedRectangle (cap, 3.0f);
                g.setColour (Colour (0x30ffa820)); g.drawRoundedRectangle (cap.expanded (2.5f), 5.0f, 4.0f);
            }
            else { g.setColour (Colours::black.withAlpha (0.62f)); g.fillRoundedRectangle (cap.expanded (1.0f), 3.0f); }
        }
    }
private:
    Finger finger;
    static constexpr float kY = 426.0f; Image disc; int frame = 0, lit = 0, working = -1; float turn = 0.0f, speed = 0.0f, eye = 0.0f;
    const Rectangle<float> window { 476, 68, 368, 180 }, glass { 626, 372, 68, 68 }, plate { 126, 102, 158, 48 };
};

// ------------------------------------------------------------------------------- 4LP3N 3CH0
class SwissFace : public EchoFace
{
public:
    explicit SwissFace (EchoSuiteProcessor& p) : EchoFace (p)
    {
        panel = picture ("swiss_panel_jpg"); panelDown = picture ("swiss_down_jpg"); reel = picture ("swiss_reel_jpg"); const auto grey = film (picture ("swiss_knob_jpg"));
        knob ("sw_modulation", grey, 420, kY, 108, "Modulation: how much goes to tape. The manual: up until the two bars of the eye touch, no further");
        knob ("sw_strength", grey, 560, kY, 108, "Strength: how loud the echo is"); knob ("sw_duration", grey, 700, kY, 108, "Duration: how many times it comes back. Close to 10 it feeds on itself");
        knob ("sw_tone", grey, 840, kY, 108, "Tone of the echo and of its repeats: darker to the left"); knob ("sw_speed", grey, 980, kY, 108, "Tape speed: an addition, from half to double. 1 = the machine, 19 cm/s. SYNC takes its place");
        static const char* ids[4] { "sw_echo1", "sw_echo2", "sw_echo3", "sw_headb" };
        static const char* tips[4] { "Echo 1: the nearest record head, 218 ms", "Echo 2: the middle record head, 437 ms. The keys can be combined", "Echo 3: the far record head, 528 ms", "Playback head: out = A, in = B, 90 ms further for every echo" };
        for (int k = 0; k < 4; ++k) key ({ 69.0f + 62.0f * (float) k, 362, 62, 78 }, tips[k], [this, id = ids[k]] { return on (id); }, [this, id = ids[k]] { toggle (id); });
        key ({ 1082, 368, 60, 36 }, "Tape (MOTOR below): off, the tape runs down and the echo dies with it", [this] { return ! on ("tape"); }, [this] { toggle ("tape"); });
        key ({ 1184, 368, 60, 36 }, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        const float was = eye; eye = jmax (proc.recLevel.load(), eye * 0.88f); if (std::abs (was - eye) > 0.002f) repaint (glass.toNearestInt().expanded (4));
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const bool runs = on ("tape") && on ("power"); speed += ((runs ? 1.0f : 0.0f) - speed) * 0.12f; turn = std::fmod (turn + 0.05f * speed, 1.0f);
        if (const int f = (int) (turn * 16.0f) % 16; f != frame) { frame = f; repaint (window.toNearestInt()); }
        if (runs != running) { running = runs; repaint (red); }
        if (const int now = (on ("sw_echo1") ? 1 : 0) | (on ("sw_echo2") ? 2 : 0) | (on ("sw_echo3") ? 4 : 0) | (on ("sw_headb") ? 8 : 0); now != lit) { lit = now; repaint (340, 90, 340, 50); repaint (66, 356, 260, 12); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (powered)
        {   // the heads at work, and the keys that are in
            const bool b = (lit & 8) != 0; for (int k = 0; k < 3; ++k) if (((lit >> k) & 1) != 0) glow (g, { 368.0f + 68.0f * (float) k, 116.0f }); glow (g, { b ? 652.0f : 584.0f, 116.0f });
            g.setColour (Colour (0xffffc860)); for (int k = 0; k < 4; ++k) if (((lit >> k) & 1) != 0) g.fillRoundedRectangle (89.0f + 62.0f * (float) k, 361.0f, 22.0f, 3.0f, 1.5f);
        }
        const int cell = reel.getWidth(); g.drawImage (reel.getClippedImage ({ 0, frame * cell, cell, cell }), window);
        if (! running) g.drawImage (panelDown.getClippedImage (red * 2), red.toFloat());
        if (! powered) g.drawImage (panelDown.getClippedImage (white * 2), white.toFloat());
        if (powered)
        {   // the magic band: two bars that grow until they touch
            const float half = glass.getWidth() * 0.5f, w = half * jlimit (0.0f, 1.0f, 0.25f + 0.75f * eye);
            for (int s = 0; s < 2; ++s) { const auto bar = s == 0 ? glass.withWidth (w) : glass.withLeft (glass.getRight() - w); g.setColour (Colour (0xff35d98a).withAlpha (0.18f)); g.fillRect (bar.expanded (2.5f)); g.setColour (Colour (0xff8df7c4)); g.fillRect (bar); }
            if (eye > 1.0f) { g.setColour (Colour (0xffeafff4)); g.fillRect (glass.withSizeKeepingCentre (jmin (half, 30.0f * (eye - 1.0f) + 6.0f), glass.getHeight())); }
        }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffcfe6ff).withAlpha (powered ? 1.0f : 0.3f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 && shownDivision.isEmpty() ? 23.0f : 15.0f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    static constexpr float kY = 360.0f; Image reel; int frame = 0, lit = -1; float turn = 0.0f, speed = 0.0f, eye = 0.0f; bool running = true;
    const Rectangle<float> window { 126, 89, 100, 100 }, glass { 137, 282, 112, 18 }, plate { 991, 162, 150, 48 }; const Rectangle<int> red { 1086, 280, 52, 52 }, white { 1188, 280, 52, 52 };
};

// ------------------------------------------------------------------------------- S1R3N4
class SirenFace : public EchoFace
{
public:
    explicit SirenFace (EchoSuiteProcessor& p) : EchoFace (p), slide (*this)
    {
        panel = picture ("siren_panel_jpg"); panelDown = picture ("siren_down_jpg"); tape = picture ("siren_tape_jpg"); slide.handle = picture ("siren_slide_png"); const auto strip = film (picture ("siren_knob_jpg"));
        knob ("sk_sustain", strip, 136, 292, 92, "Sustain: how many times it comes back. At the very end it feeds on itself"); knob ("sk_volume", strip, 318, 292, 92, "Echo volume: a balance. To the left the original alone, to the right the echo alone");
        knob ("sk_level", strip, 500, 292, 92, "Record level: the screw behind the plug of the real one. More gain for the original and for the tape: past 8 both break up");
        lever (136, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", "power"); lever (260, "Tape motor (MOTOR below): off, the tape runs down and the echo dies with it", "tape"); lever (384, "The footswitch, ECHO OFF (SEND below): down = no echo and no repeats", "send");
        slide.setBounds ((int) kX0 - 44, 60, (int) kTravel + 88, 88); addAndMakeVisible (slide); slide.setTooltip ("Echo delay: slides the record head along the tape, 80 to 700 ms. Move it while playing and the echo bends. In SYNC it steps through the divisions");
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const float ms = proc.headMs[0].load(), at = place (on ("sync") || ! on ("long") ? ms : ms / echotime::kLong);
        if (std::abs (at - slide.shown) > 0.0005f) { slide.shown += (at - slide.shown) * (slide.held ? 1.0f : 0.45f); slide.repaint(); }
        // the folds creep towards the way out, a hair at a time
        speed += ((on ("tape") && on ("power") ? 1.0f : 0.0f) - speed) * 0.10f; if (speed > 0.01f) { creep = std::fmod (creep + 0.22f * speed, 640.0f); repaint (window.toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        {
            Graphics::ScopedSaveState keep (g); g.reduceClipRegion (window.toNearestInt());
            for (float x = window.getX() + creep - 640.0f; x < window.getRight(); x += 640.0f) g.drawImage (tape, Rectangle<float> (x, window.getY() - 12.0f, 640.0f, 250.0f));
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.75f), 0, window.getY(), Colours::transparentBlack, 0, window.getY() + 46.0f, false)); g.fillRect (window);      // under the lid
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), window.getX(), 0, Colours::transparentBlack, window.getX() + 16.0f, 0, false)); g.fillRect (window);
            Path glint; glint.addQuadrilateral (790, 240, 880, 240, 800, 470, 710, 470); glint.addQuadrilateral (905, 240, 925, 240, 845, 470, 825, 470); g.setColour (Colours::white.withAlpha (0.10f)); g.fillPath (glint);
        }
        const auto screw = Rectangle<int> (642, 436, 34, 32); g.reduceClipRegion (getLocalBounds()); { Graphics::ScopedSaveState keep (g); Path p; p.addEllipse (screw.toFloat().withSizeKeepingCentre (28, 28)); g.reduceClipRegion (p); g.drawImage (panel.getClippedImage (screw * 2), screw.toFloat()); }
        if (! powered) { g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat()); g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (window); }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffffb84d).withAlpha (powered ? 1.0f : 0.3f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (12.0f)); g.drawText (shownDivision, r.removeFromTop (15), Justification::centred); }
        g.setFont (F.interBold (shownDivision.isEmpty() ? 21.0f : 16.0f)); g.drawText (shownText, r, Justification::centred);
    }
private:
    static constexpr float kX0 = 116.0f, kTravel = 400.0f, kMin = (float) decade::Sireko::kMinMs, kMax = (float) decade::Sireko::kMaxMs;
    static float place (float ms) { return jlimit (0.0f, 1.0f, (ms - kMin) / (kMax - kMin)); }
    void lever (float x, const char* tip, const char* id) { key (Rectangle<float> (60, 82).withCentre ({ x, 428 }), tip, [this, id] { return ! on (id); }, [this, id] { toggle (id); }); }

    struct Slide : Component, SettableTooltipClient
    {
        explicit Slide (SirenFace& f) : face (f), time (*f.proc.apvts.getParameter ("sk_time"), [] (float) {}), div (*f.proc.apvts.getParameter ("div"), [] (float) {}) { setMouseCursor (MouseCursor::PointingHandCursor); }
        void paint (Graphics& g) override
        {
            const auto r = Rectangle<float> (96, 96).withCentre ({ 44.0f + shown * kTravel, 44.0f }); g.setColour (Colours::black.withAlpha (0.30f)); g.fillEllipse (r.withSizeKeepingCentre (66, 66).translated (5, 8)); g.setOpacity (1.0f); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (handle, r);
        }
        bool hitTest (int x, int y) override { return std::abs ((float) x - 44.0f - shown * kTravel) < 36.0f || std::abs (y - 44) < 14; }
        void mouseDown (const MouseEvent& e) override { synced = face.on ("sync"); held = true; (synced ? div : time).beginGesture(); const float x = (e.position.x - 44.0f) / kTravel; grab = ! synced && std::abs (x - shown) * kTravel < 36.0f ? shown - x : 0.0f; mouseDrag (e); }
        void mouseDrag (const MouseEvent& e) override
        {
            const float x = jlimit (0.0f, 1.0f, (e.position.x - 44.0f) / kTravel + grab);
            if (synced) div.setValueAsPartOfGesture ((float) roundToInt (x * (float) (echotime::kDivs - 1))); else time.setValueAsPartOfGesture (kMin + x * (kMax - kMin));
        }
        void mouseUp (const MouseEvent&) override { held = false; (synced ? div : time).endGesture(); }
        void mouseDoubleClick (const MouseEvent&) override { if (! face.on ("sync")) time.setValueAsCompleteGesture (350.0f); }
        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (! face.on ("sync")) time.setValueAsCompleteGesture (jlimit (kMin, kMax, face.value ("sk_time") + w.deltaY * 80.0f)); }
        SirenFace& face; ParameterAttachment time, div; Image handle; float shown = 0.4f, grab = 0.0f; bool held = false, synced = false;
    } slide;

    Image tape; float creep = 0.0f, speed = 0.0f;
    const Rectangle<float> window { 646, 248, 520, 214 }, plate { 448, 408, 110, 44 }; const Rectangle<int> lamp { 58, 414, 36, 36 };
};

// ------------------------------------------------------------------------------- M1L4N0
class MilanoFace : public EchoFace
{
public:
    explicit MilanoFace (EchoSuiteProcessor& p) : EchoFace (p)
    {
        panel = picture ("milan_panel_jpg"); panelDown = picture ("milan_down_jpg"); const auto ivory = film (picture ("milan_knob_jpg"));
        knob ("mz_micro", ivory, 404, 252, 88, "Micro: gain of the input, for the original and for the tape. Past 6 the tape fills up, and then the valves");
        knob ("mz_repeat", ivory, 514, 252, 88, "Repeats: a trimmer inside the real one. It needs the REVERB. key. Past 7 it feeds on itself");
        knob ("mz_speed", ivory, 624, 252, 88, "Tape speed: an addition, from half to double. 5 = the machine. SYNC takes its place");
        knob ("mz_treble", ivory, 784, 168, 88, "Treble of everything that comes out"); knob ("mz_bass", ivory, 898, 168, 88, "Bass of everything that comes out"); knob ("mz_volume", ivory, 1012, 168, 88, "Volume of everything that comes out");
        knob ("mz_mix", ivory, 790, 364, 88, "Echo: full echo to the left, none to the right. The original stays where it is"); knob ("mz_meter", ivory, 193, 368, 88, "What the meter reads: how full the tape is (stay out of the red), the echo, or the output");
        static const char* ids[4] { "mz_kecho", "mz_khalo", "mz_kreverb", "mz_krepet" };
        static const char* tips[4] { "Echo: the sixth head, 603 ms. The keys can be combined", "Halo: heads 1 to 4 at once. The four switches below pick which ones", "Reverb: lets the echoes back onto the tape, so that they repeat (REPEATS says how much). Out = each echo once", "Repet.: the fifth head, 503 ms. With REVERB. in, it alone does the repeating" };
        for (int k = 0; k < 4; ++k) key ({ 355.0f + 80.0f * (float) k, 122, 78, 48 }, tips[k], [this, id = ids[k]] { return on (id); }, [this, id = ids[k]] { toggle (id); });
        static const char* heads[4] { "mz_head1", "mz_head2", "mz_head3", "mz_head4" };
        for (int k = 0; k < 4; ++k) lever (394.0f + 80.0f * (float) k, 388, "One of the four heads of HALO: switched inside the real one, one by one", heads[k]);
        lever (910, 354, "Power off: the untouched input goes through (ADVANCED and OUTPUT stay on)", "power"); lever (1012, 354, "Tape motor (MOTOR below): off, the tape runs down and the echo dies with it", "tape"); lever (1174, 326, "Remote control, the footswitch of the real one (SEND below): down = no echo", "send");
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const float to = powered ? jlimit (0.0f, 1.08f, 0.78f * std::pow (jmax (0.0f, proc.recLevel.load()), 0.6f)) : 0.0f, was = needle;       // the red begins where the tape is full
        needle += (to - needle) * (to > needle ? 0.45f : 0.14f); if (std::abs (needle - was) > 0.0008f) repaint (dial.toNearestInt());
        int now = 0; if (on ("tape") && on ("power")) for (int k = 0; k < 6; ++k) if (proc.headMs[k].load() > 0.5f) now |= 1 << k;
        if (now != lit) { lit = now; repaint (876, 424, 204, 52); }
        if (const int in = (on ("mz_kecho") ? 1 : 0) | (on ("mz_khalo") ? 2 : 0) | (on ("mz_kreverb") ? 4 : 0) | (on ("mz_krepet") ? 8 : 0); in != pressed) { pressed = in; repaint (350, 114, 330, 10); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (! powered) { for (const auto& r : { pilot, dial.toNearestInt() }) g.drawImage (panelDown.getClippedImage (r * 2), r.toFloat()); }
        {
            Graphics::ScopedSaveState keep (g); Path clip; clip.addRectangle (dial.withTrimmedBottom (1)); g.reduceClipRegion (clip);
            const float a = degreesToRadians (-46.0f + 92.0f * needle); const Point<float> c (193, 230), tip = c + Point<float> (std::sin (a), -std::cos (a)) * 124.0f, from = c + Point<float> (std::sin (a), -std::cos (a)) * 27.0f;
            g.setColour (Colours::black.withAlpha (0.20f)); g.drawLine ({ from.translated (4, 5), tip.translated (4, 5) }, 2.0f); g.setColour (Colour (0xff16130f)); g.drawLine ({ from, tip }, 1.7f);
        }
        g.setColour (Colour (0xffffb84d).withAlpha (powered ? 1.0f : 0.35f)); for (int k = 0; k < 4; ++k) if (((pressed >> k) & 1) != 0) g.fillRoundedRectangle (379.0f + 80.0f * (float) k, 117.5f, 30.0f, 3.0f, 1.5f);      // the keys that are in
        for (int k = 0; k < 6; ++k) if (((lit >> k) & 1) != 0) { Graphics::ScopedSaveState keep (g); g.addTransform (AffineTransform::scale (0.8f, 0.8f, 900.0f + 31.0f * (float) k, 444.0f)); glow (g, { 900.0f + 31.0f * (float) k, 444.0f }); }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffffb84d).withAlpha (powered ? 1.0f : 0.3f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (13.0f)); g.drawText (shownDivision, r.removeFromTop (17), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 ? (shownDivision.isEmpty() ? 23.0f : 16.0f) : shownText.length() < 20 ? 14.0f : 11.5f)); g.drawFittedText (shownText, r.toNearestInt(), Justification::centred, shownDivision.isEmpty() ? 2 : 1, 0.7f);
    }
private:
    void lever (float x, float y, const char* tip, const char* id) { key (Rectangle<float> (60, 82).withCentre ({ x, y }), tip, [this, id] { return ! on (id); }, [this, id] { toggle (id); }); }
    float needle = 0.0f; int lit = -1, pressed = -1;
    const Rectangle<float> dial { 80, 72, 226, 158 }, plate { 1106, 405, 136, 46 }; const Rectangle<int> pilot { 416, 58, 136, 28 };
};

// ------------------------------------------------------------------------------- DU3T0 II
class DuetteFace : public EchoFace
{
public:
    explicit DuetteFace (EchoSuiteProcessor& p) : EchoFace (p), finger (p, "du_finger", { 87.0f, 87.0f }, 87.0f)
    {
        panel = picture ("duette_panel_jpg"); panelDown = picture ("duette_down_jpg"); can = picture ("oil_can_jpg");      // the disc is that of 01L C4N, seen through a porthole
        const auto strip = turned (picture ("duette_knob_jpg")), places = turned (picture ("duette_delay_jpg"));
        knob ("du_echo", strip, 224, 236, 120, "Echo volume: how loud the echo is. As on the machine, it also pushes the original aside: at the end there is hardly anything but echo");
        knob ("du_reverb", strip, 510, 236, 120, "Reverberation: the echo back onto the drum. Close to the end it feeds on itself");
        knob ("du_delay", places, 796, 236, 120, "Echo delay: which wiper writes on the drum. 1 = the near one (70 ms), 2 = the far one (120 ms), 3 = both");
        knob ("du_direct", strip, 668, 436, 60, "Direct: the original sound. On the machine it is a trimmer inside the box");
        knob ("du_speed", strip, 778, 436, 60, "Disc speed: an addition, from half to double. The middle is the machine. SYNC takes its place");
        knob ("du_oil", strip, 888, 436, 60, "Oil: cold is thick, steady and dull; hot is thin, clearer, and it sways");
        key ({ 502, 408, 98, 56 }, "Remote switch (SEND below): with the light out nothing more goes to the drum", [this] { return ! on ("send"); }, [this] { toggle ("send"); });
        key ({ 1136, 408, 114, 56 }, "Power: with the light out the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { return ! on ("power"); }, [this] { toggle ("power"); });
        finger.setBounds (window.toNearestInt()); addAndMakeVisible (finger);
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        const bool held = on ("du_finger"); speed += ((on ("tape") && on ("power") && ! held ? 1.0f : 0.0f) - speed) * (held ? 0.4f : 0.08f);
        if (const float ms = jmax (proc.headMs[0].load() * 120.0f / 70.0f, proc.headMs[1].load()); ms > 1.0f) rate = jlimit (0.25f, 2.0f, std::sqrt (120.0f / ms));
        turn = std::fmod (turn + 0.035f * speed * rate, 1.0f); if (const int f = (int) (turn * 16.0f) % 16; f != frame) { frame = f; repaint (window.toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        {
            Graphics::ScopedSaveState keep (g); Path hole; hole.addEllipse (window); g.reduceClipRegion (hole); const int cell = can.getWidth(); g.drawImage (can.getClippedImage ({ 0, frame * cell, cell, cell }), window);
            if (! powered) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillEllipse (window); }
            g.setGradientFill (ColourGradient (Colours::transparentBlack, window.getCentre(), Colours::black.withAlpha (0.55f), window.getCentre().translated (0, -window.getHeight() * 0.5f), true)); g.fillEllipse (window);      // it sits deep behind the plate
        }
        auto& F = ui::Fonts::get(); g.setColour (Colour (0xffffb84d).withAlpha (powered ? 1.0f : 0.3f)); auto r = plate.reduced (3, 2);
        if (shownDivision.isNotEmpty()) { g.setFont (F.interBold (12.0f)); g.drawText (shownDivision, r.removeFromTop (15), Justification::centred); }
        g.setFont (F.interBold (shownText.length() < 9 && shownDivision.isEmpty() ? 21.0f : 15.0f)); g.drawFittedText (shownText, r.toNearestInt(), Justification::centred, 1, 0.8f);
    }
private:
    static Image turned (const Image& src)      // only the knob itself: its shadow is in the picture of the plate
    {
        if (! src.isValid()) return {};
        const int w = src.getWidth(); const float c = (float) w * 0.5f, edge = c * 47.0f / 60.0f; Image im (Image::ARGB, w, src.getHeight(), true); { Graphics g (im); g.drawImageAt (src, 0, 0); } Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < w; ++x) { const float t = jlimit (0.0f, 1.0f, (edge - std::hypot ((float) x + 0.5f - c, (float) (y % w) + 0.5f - c)) / 2.5f); if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t)); }
        return im;
    }
    Finger finger; Image can; int frame = 0; float turn = 0.0f, speed = 0.0f, rate = 1.0f;
    const Rectangle<float> window { 1009, 143, 174, 174 }, plate { 961, 415, 122, 42 };
};
}

std::unique_ptr<EchoFace> makeEchoFace (int model, EchoSuiteProcessor& p)
{
    if (model == echoes::duette) return std::make_unique<DuetteFace> (p);
    if (model == echoes::super62) return std::make_unique<SuperFace> (p);
    if (model == echoes::ng4) return std::make_unique<Ng4Face> (p);
    if (model == echoes::oilcan) return std::make_unique<OilFace> (p);
    if (model == echoes::disc) return std::make_unique<DiscFace> (p);
    if (model == echoes::milano) return std::make_unique<MilanoFace> (p);
    if (model == echoes::siren) return std::make_unique<SirenFace> (p);
    if (model == echoes::swiss) return std::make_unique<SwissFace> (p);
    if (model == echoes::slapback) return std::make_unique<SlapFace> (p);
    if (model == echoes::baby) return std::make_unique<BabyFace> (p);
    return std::make_unique<MiniFace> (p);
}
