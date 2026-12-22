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
    String joined (const float* ms) { StringArray a; for (int k = 0; k < 3; ++k) if (ms[k] > 0.5f) a.add (String (roundToInt (ms[k]))); return a.joinIntoString (" / "); }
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
    float ms[3]; for (int k = 0; k < 3; ++k) ms[k] = proc.headMs[k].load();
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
        needle.setTooltip ("Head distance: slides the playback head along the tape, 100 to 500 ms. The red mark is our guess of where it stood (263 ms). In SYNC it steps through the divisions");
    }
    int height() const override { return 540; }
    void tick() override
    {
        for (auto* q : keys) q->refresh();
        const float was = eye; eye = jmax (proc.recLevel.load(), eye * 0.88f); if (std::abs (was - eye) > 0.002f) repaint (glass.toNearestInt().expanded (3));
        String d; const auto t = timesText (d); if (t != shownText || d != shownDivision) { shownText = t; shownDivision = d; repaint (plate.toNearestInt()); }
        // the head goes where the needle says; the wheels turn with the tape
        const float ms = proc.headMs[0].load(), at = jlimit (100.0f, 500.0f, on ("sync") || ! on ("long") ? ms : ms / echotime::kLong);
        if (std::abs (at - shownMs) > 0.2f) { shownMs = shownMs == 0.0f || std::abs (at - shownMs) < 0.5f ? at : shownMs + (at - shownMs) * 0.45f; needle.angle = swing (shownMs); needle.repaint(); repaint (240, 60, 390, 70); }
        speed += ((on ("tape") && on ("power") ? 1.0f : 0.0f) - speed) * 0.12f;
        if (speed > 0.01f) { turn = std::fmod (turn + 0.23f * speed, MathConstants<float>::twoPi); for (auto c : wheels) repaint (Rectangle<float> (60, 60).withCentre (c).toNearestInt()); }
        if (on ("power") != powered) { powered = on ("power"); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
        if (! powered) g.drawImage (panelDown.getClippedImage (lamp * 2), lamp.toFloat());
        for (auto c : wheels) g.drawImageTransformed (wheel, AffineTransform::translation (-0.5f * (float) wheel.getWidth(), -0.5f * (float) wheel.getHeight()).scaled (0.5f).rotated (turn).translated (c.x, c.y));
        const auto h = Rectangle<float> ((float) head.getWidth() * 0.5f, (float) head.getHeight() * 0.5f).withCentre ({ 175.0f + 0.8f * shownMs, kHeadY });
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
    static constexpr float kY = 384.0f, kHeadY = 288.5f - 28.0f - 86.0f;
    static float place (float ms) { return std::log (ms / 100.0f) / std::log (5.0f); }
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
            else time.setValueAsPartOfGesture (100.0f * std::pow (5.0f, jlimit (0.0f, 1.0f, at (e) + grab)));
        }
        void mouseUp (const MouseEvent&) override { (synced ? div : time).endGesture(); }
        void mouseDoubleClick (const MouseEvent&) override { if (! face.on ("sync")) time.setValueAsCompleteGesture ((float) decade::EcoBaby::kStockMs); }
        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (! face.on ("sync")) time.setValueAsCompleteGesture (100.0f * std::pow (5.0f, jlimit (0.0f, 1.0f, place (face.value ("eb_time")) + w.deltaY * 0.25f))); }
        static float at (const MouseEvent& e) { const auto d = e.position - pivot(); return (radiansToDegrees (std::atan2 (d.x, jmax (1.0f, -d.y))) + 52.0f) / 104.0f; }
        BabyFace& face; ParameterAttachment time, div; Image arm; float angle = 0.0f, grab = 0.0f; bool synced = false;
    } needle;

    Image wheel, head;
    const Point<float> wheels[3] { { 110, 176 }, { 690, 176 }, { 400, 72 } };
    const Rectangle<float> glass { 818, 62, 22, 142 }, plate { 1096, 166, 160, 46 };
    const Rectangle<int> lamp { 102, 314, 40, 40 };
    float eye = 0.0f, turn = 0.0f, speed = 0.0f, shownMs = 0.0f;
};
}

std::unique_ptr<EchoFace> makeEchoFace (int model, EchoSuiteProcessor& p)
{
    if (model == echoes::super62) return std::make_unique<SuperFace> (p);
    if (model == echoes::ng4) return std::make_unique<Ng4Face> (p);
    if (model == echoes::baby) return std::make_unique<BabyFace> (p);
    return std::make_unique<MiniFace> (p);
}
