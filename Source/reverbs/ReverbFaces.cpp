#include "ReverbFaces.h"
#include "ReverbSuiteImg.h"

using namespace juce;

Image reverbPicture (const char* name) { int n = 0; auto* d = ReverbSuiteImg::getNamedResource (name, n); return d != nullptr ? ImageCache::getFromMemory (d, n) : Image(); }

// ---------------------------------------------------------------------------------------------- SpringWindow
namespace { constexpr int kFrames = 16; }

SpringWindow::SpringWindow (ReverbSuiteProcessor& p, const char* picture, bool frame) : proc (p), framed (frame), film (reverbPicture (picture))
{
    setMouseCursor (MouseCursor::PointingHandCursor); setTooltip ("Hit the springs: they crash. KICK sets how hard. It can be automated: every change of the Kick parameter is one");
}
void SpringWindow::mouseDown (const MouseEvent&) { proc.kickNow(); }
void SpringWindow::tick()
{
    const float d = 0.4375f * jlimit (-1.0f, 1.0f, proc.swing.load()); const int at = roundToInt ((d < 0.0f ? 1.0f + d : d) * kFrames) % kFrames;
    if (at != shown) { shown = at; repaint(); }
}
void SpringWindow::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const auto r = getLocalBounds().toFloat(); const int h = film.getHeight() / kFrames; g.setImageResamplingQuality (Graphics::highResamplingQuality);
    Graphics::ScopedSaveState keep (g);
    if (framed) { Path p; p.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (p); }
    g.drawImage (film.getClippedImage ({ 0, shown * h, film.getWidth(), h }), r);
    if (framed) { g.setColour (Colour (0xff3a3c42)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f); }
}

// ---------------------------------------------------------------------------------------------- BoxFace
BoxFace::BoxFace (ReverbSuiteProcessor& p, const char* picture, Rectangle<int> box) : ReverbFace (p), part (box), panel (reverbPicture (picture).getClippedImage (box * 2).createCopy().convertedToFormat (Image::ARGB))
{
    setSize (box.getWidth(), box.getHeight());
    Image::BitmapData bits (panel, Image::BitmapData::readWrite); const int w = bits.width, h = bits.height; if (box.getWidth() >= kStageW) return; constexpr float fade = 18.0f;      // the ground it was photographed on melts into the stage
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        if (const float in = (float) jmin (x, w - 1 - x, h - 1 - y) / fade; in < 1.0f) bits.setPixelColour (x, y, bits.getPixelColour (x, y).withMultipliedAlpha (in));
}

void BoxFace::knob (const char* id, const char* strip, float x, float y, float cell, const char* tip)
{
    const auto src = reverbPicture (strip); auto* k = knobs.add (new EmKnob (proc.apvts, id)); k->film = fadeCells (src, src.getWidth(), true); k->slider.setTooltip (tip);
    k->setBounds ((Rectangle<float> (cell, cell).withCentre ({ x, y }) - part.getPosition().toFloat()).toNearestInt()); addAndMakeVisible (k);
}
void BoxFace::lamp (const char* picture, Rectangle<int> at, std::function<bool()> lit)
{
    const auto src = reverbPicture (picture); const bool now = lit(); lamps.push_back ({ fadeCells (src, src.getHeight(), false), at - part.getPosition(), std::move (lit), now });
}
void BoxFace::press (Rectangle<int> at, const char* tip, std::function<void()> action)
{
    auto* b = presses.add (new Press); b->act = [this, f = std::move (action)] { f(); tick(); }; b->setTooltip (tip); b->setMouseCursor (MouseCursor::PointingHandCursor);
    b->setBounds (at - part.getPosition()); addAndMakeVisible (b);
}
void BoxFace::tick() { for (auto& l : lamps) if (const bool now = l.lit(); now != l.shown) { l.shown = now; repaint (l.at); } }
void BoxFace::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
    for (auto& l : lamps) if (l.shown) g.drawImage (l.picture, l.at.toFloat());
}

// ---------------------------------------------------------------------------------------------- RoomFace
RoomFace::RoomFace (ReverbSuiteProcessor& p) : ReverbFace (p), body (p.apvts, "vr_", p.roomEngine(), true)
{
    constexpr float k = (float) kW / (float) VrBody::kW;      // what it leaves empty for a bar of its own stays above, out of sight
    body.setBounds (0, 0, VrBody::kW, VrBody::kPagedH); body.setTransform (AffineTransform::scale (k).translated (0.0f, -k * (float) VrBody::kTop));
    addAndMakeVisible (body); setSize (kW, kH);
}

namespace
{
const char* const kFootTip = "Footswitch: off = the untouched input goes through (ADVANCED and OUTPUT stay on)";

class SurfFace : public BoxFace
{
public:
    explicit SurfFace (ReverbSuiteProcessor& p) : BoxFace (p, "solid_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        knob ("sf_gain", "solid_gain_jpg", 172, 306, 144, "Gain: how hard the springs are driven");
        knob ("sf_blend", "solid_blend_jpg", 387, 306, 144, "Blend: from the straight sound to the springs");
        knob ("sf_tone", "solid_tone_jpg", 602, 306, 144, "Tone of the springs");
        lamp ("solid_wet_on_jpg", { 1032, 202, 56, 56 }, [this] { return on ("sf_reverb"); }); lamp ("solid_led_on_jpg", { 815, 398, 60, 60 }, [this] { return on ("power"); });
        press ({ 1005, 279, 110, 110 }, "Reverb: silences the springs, as the original's own footswitch", [this] { toggle ("sf_reverb"); });
        press ({ 1165, 279, 110, 110 }, kFootTip, [this] { toggle ("power"); });
    }
};

class SuitcaseFace : public BoxFace
{
public:
    explicit SuitcaseFace (ReverbSuiteProcessor& p) : BoxFace (p, "trunk_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        knob ("ma_intensity", "trunk_intensity_jpg", 436, 356, 158, "Reverb Intensity: how loud the springs are");
        knob ("ma_normal", "trunk_normal_jpg", 684, 356, 158, "Norm Volume: the straight sound, through the valves");
        knob ("ma_dwell", "trunk_dwell_jpg", 874, 334, 100, "Dwell: how hard the springs are driven. 10 is the original, which has no knob for it");
        lamp ("trunk_reverb_on_jpg", { 1196, 216, 48, 48 }, [this] { return on ("ma_reverb"); }); lamp ("trunk_mike_jpg", { 0, 214, 262, 260 }, [this] { return on ("ma_mike"); });
        lamp ("trunk_led_on_jpg", { 841, 407, 66, 66 }, [this] { return on ("power"); });
        press ({ 1165, 289, 110, 110 }, "Reverb: silences the springs, as the original's own footswitch", [this] { toggle ("ma_reverb"); });
        press ({ 180, 230, 90, 240 }, "Which jack you are plugged into: INSTR. or MIKE, which has more gain", [this] { toggle ("ma_mike"); });
        press ({ 1013, 289, 110, 110 }, kFootTip, [this] { toggle ("power"); });
    }
};

class KickerFace : public BoxFace
{
public:
    explicit KickerFace (ReverbSuiteProcessor& p) : BoxFace (p, "kick_panel_jpg", { 0, 0, kStageW, kStageH }), springs (p, "kick_window_jpg", false)
    {
        struct { const char *id, *tip; } k[] { { "ki_direct", "Direct: the straight sound" }, { "ki_reverb", "Reverb: how loud the springs are" }, { "ki_dwell", "Dwell: how hard the springs are driven" },
                                               { "tension", "Tension of the springs: slack ones are long and slow" }, { "kickamt", "Kick: how hard the pad below hits the springs" } };
        for (int i = 0; i < 5; ++i) knob (k[i].id, "kick_knob_jpg", 127.0f + 172.0f * (float) i, 378, 110, k[i].tip);
        lamp ("kick_1976_jpg", { 1084, 354, 100, 126 }, [this] { return on ("ki_old"); }); lamp ("kick_kill_jpg", { 1196, 354, 110, 126 }, [this] { return on ("ki_kill"); });
        lamp ("kick_led_on_jpg", { 951, 293, 58, 58 }, [this] { return on ("power"); });
        press ({ 1076, 346, 84, 134 }, "1976: the circuit as the magazine printed it", [this] { toggle ("ki_old"); });
        press ({ 1188, 346, 84, 134 }, "Kill: silences the springs", [this] { toggle ("ki_kill"); });
        press ({ 976, 30, 260, 260 }, "Kick the springs", [this] { proc.kickNow(); });
        press ({ 926, 360, 108, 108 }, kFootTip, [this] { toggle ("power"); });
        springs.setBounds (Rectangle<int> (46, 40, 850, 214) - part.getPosition()); addAndMakeVisible (springs);
    }
    void tick() override { BoxFace::tick(); springs.tick(); }
private:
    SpringWindow springs;
};

class FaroFace : public BoxFace
{
public:
    explicit FaroFace (ReverbSuiteProcessor& p) : BoxFace (p, "far_panel_jpg", { 0, 0, 1320, 540 })
    {
        struct { const char *id, *tip; } k[] { { "fa_volume", "Volume: at the way out, after everything else" }, { "fa_bass", "Bass" }, { "fa_treble", "Treble" }, { "fa_reverb", "Reverb: how much of the springs joins the straight sound" } };
        for (int i = 0; i < 4; ++i) knob (k[i].id, "far_knob_jpg", 772.0f + 142.0f * (float) i, 138, 132, k[i].tip);
        lamp ("far_locked_jpg", { 262, 394, 150, 100 }, [this] { return on ("fa_lock"); }); lamp ("far_on_jpg", { 722, 310, 52, 72 }, [this] { return on ("power"); }); lamp ("far_led_jpg", { 1004, 314, 64, 64 }, [this] { return on ("power"); });
        press ({ 180, 394, 296, 100 }, "Locked: the lever that holds the springs still to carry the box. No reverb", [this] { toggle ("fa_lock"); });
        press ({ 716, 286, 64, 120 }, "Off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
};

class NeptuneFace : public BoxFace
{
public:
    explicit NeptuneFace (ReverbSuiteProcessor& p) : BoxFace (p, "nep_panel_jpg", { 0, 0, 1320, 540 })
    {
        knob ("ne_reverb", "nep_knob_jpg", 240, 398, 144, "Reverberation: 0 is only the straight sound, 10 only the springs. There is plenty from 1 on, as in the original");
        lamp ("nep_strong_jpg", { -8, 206, 162, 232 }, [this] { return on ("ne_strong"); }); lamp ("nep_power_on_jpg", { 918, 330, 156, 120 }, [this] { return on ("power"); });
        lamp ("nep_led_on_jpg", { 652, 334, 76, 76 }, [this] { return on ("power"); }); lamp ("nep_wet_on_jpg", { 1188, 334, 44, 44 }, [this] { return on ("ne_foot"); });
        press ({ 1130, 208, 160, 246 }, "Foot switch: silences the springs, as the original's own", [this] { toggle ("ne_foot"); });
        press ({ 40, 216, 112, 206 }, "Which jack you are plugged into: NORMAL, or STRONG for hot signals, which stays cleaner", [this] { toggle ("ne_strong"); });
        press ({ 918, 334, 116, 92 }, "Mains: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
};

class BreakerFace : public BoxFace
{
public:
    explicit BreakerFace (ReverbSuiteProcessor& p) : BoxFace (p, "surf_panel_jpg", { 0, 0, 1320, 540 })
    {
        knob ("fu_dwell", "surf_knob_dwell_jpg", 704, 124, 108, "Dwell: how hard the springs are driven");
        knob ("fu_mixer", "surf_knob_mixer_jpg", 884, 124, 108, "Mixer: from the straight sound to the springs. At 10 the straight sound is still there, duller: the original is like that. DRY OFF takes it away");
        knob ("fu_tone", "surf_knob_tone_jpg", 1064, 124, 108, "Tone of the springs");
        lamp ("surf_led_on_jpg", { 170, 88, 72, 72 }, [this] { return on ("power"); });
        lamp ("surf_power_on_jpg", { 72, 48, 72, 128 }, [this] { return on ("power"); }); lamp ("surf_reverb_on_jpg", { 1176, 48, 72, 128 }, [this] { return on ("fu_reverb"); });
        press ({ 72, 48, 72, 176 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        press ({ 1176, 48, 72, 176 }, "Reverb: silences the springs, as the original's own cut-off pedal", [this] { toggle ("fu_reverb"); });
    }
};

class JoltFace : public BoxFace
{
public:
    explicit JoltFace (ReverbSuiteProcessor& p) : BoxFace (p, "jolt_panel_jpg", { 0, 0, 1320, 540 })
    {
        knob ("sr_range", "jolt_knob_range_jpg", 410, 199, 84, "Range: which notes the springs give back. BASS is dark, NORMAL has them all, TREBLE rings high");
        knob ("sr_intensity", "jolt_knob_intensity_jpg", 620, 199, 134, "Intensity: the springs come up while the straight sound goes down. At OFF the springs are cut off");
        lamp ("jolt_led_on_jpg", { 94, 161, 76, 76 }, [this] { return on ("power"); }); lamp ("jolt_power_on_jpg", { 182, 167, 88, 64 }, [this] { return on ("power"); }); lamp ("jolt_wet_on_jpg", { 1074, 444, 32, 32 }, [this] { return on ("sr_reverb"); });
        press ({ 182, 160, 88, 90 }, kFootTip, [this] { toggle ("power"); });
        press ({ 1036, 346, 108, 176 }, "Reverb: the foot pedal stops feeding the springs, and what is ringing dies away by itself, as in the original", [this] { toggle ("sr_reverb"); });
    }
};

// the two rainbows of the window: apart and sharp when the time is short, long and running together when it is long. The springs shake them
class RainbowWindow : public juce::Component
{
public:
    explicit RainbowWindow (ReverbSuiteProcessor& p) : proc (p), film (reverbPicture ("iris_rainbow_jpg")) { setInterceptsMouseClicks (false, false); }
    void tick (bool on)
    {
        const float t = 0.1f * proc.apvts.getRawParameterValue ("ri_time")->load() + 0.35f * jlimit (-1.0f, 1.0f, proc.swing.load());
        const int at = jlimit (0, kCells - 1, roundToInt (t * (float) (kCells - 1))); const float to = on ? 1.0f : 0.0f, now = std::abs (to - glow) < 0.02f ? to : glow + 0.3f * (to - glow);
        if (at != shown || now != glow) { shown = at; glow = now; repaint(); }
    }
    void light (bool on) { glow = on ? 1.0f : 0.0f; }
    void paint (Graphics& g) override
    {
        if (glow <= 0.0f || ! film.isValid()) return;
        const int h = film.getHeight() / kCells; g.setImageResamplingQuality (Graphics::highResamplingQuality); g.setOpacity (glow); g.drawImage (film.getClippedImage ({ 0, shown * h, film.getWidth(), h }), getLocalBounds().toFloat());
    }
private:
    static constexpr int kCells = 25; ReverbSuiteProcessor& proc; Image film; int shown = 0; float glow = 0.0f;
};

// a rotary switch: its film has a picture for each position, and it says its name instead of a number
struct StepKnob : EmKnob
{
    using EmKnob::EmKnob;
    void paint (Graphics& g) override
    {
        const int cell = film.getWidth(), n = film.getHeight() / cell; g.drawImage (film.getClippedImage ({ 0, jlimit (0, n - 1, roundToInt (slider.getValue())) * cell, cell, cell }), getLocalBounds().toFloat());
    }
};

class RainbowFace : public BoxFace
{
public:
    explicit RainbowFace (ReverbSuiteProcessor& p) : BoxFace (p, "iris_panel_jpg", { 0, 0, 1320, 540 }), window (p), tape (p.apvts, "ri_tape")
    {
        knob ("ri_time", "iris_knob_time_jpg", 1090, 182, 120, "Reverberation Time: how much of the springs is heard, and so how long they last");
        const auto src = reverbPicture ("iris_knob_tape_jpg"); tape.film = fadeCells (src, src.getWidth(), true); tape.setBounds (1040, 352, 100, 100); addAndMakeVisible (tape);
        tape.slider.setTooltip ("Tape Mode. OFF: as the original, a spring for each side. A or B: that spring alone, in the middle. A > B, B > A: what comes out of one goes into the other");
        struct { int x, y, w; } at[] { { 1000, 370, 34 }, { 1026, 330, 34 }, { 1068, 320, 44 }, { 1126, 330, 56 }, { 1150, 370, 56 } };
        for (int i = 0; i < 5; ++i) press ({ at[i].x, at[i].y, at[i].w, 30 }, "Tape Mode", [this, i] { proc.setParam ("ri_tape", (float) i); });
        lamp ("iris_off_jpg", { 580, 360, 220, 70 }, [this] { return mode() == 1; }); lamp ("iris_record_jpg", { 580, 360, 220, 70 }, [this] { return mode() == 2; });
        lamp ("iris_led_jpg", { 272, 376, 40, 40 }, [this] { return on ("power"); });
        const char* tips[] { "On: the springs with the straight sound", "Off: the input goes straight to the output and the rainbow goes out", "Record: the springs alone" };
        for (int i = 0; i < 3; ++i) press ({ 591 + 66 * i, 372, 66, 46 }, tips[i], [this, i] { proc.setParam ("ri_mode", (float) i); });
        press ({ 150, 366, 60, 60 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        window.setBounds (130, 116, 770, 138); addAndMakeVisible (window); window.light (lit());
    }
    void tick() override { BoxFace::tick(); window.tick (lit()); }
private:
    int mode() const { return roundToInt (value ("ri_mode")); }
    bool lit() const { return on ("power") && mode() != 1; }
    RainbowWindow window; StepKnob tape;
};

class FanFace : public BoxFace
{
public:
    explicit FanFace (ReverbSuiteProcessor& p) : BoxFace (p, "fan_panel_jpg", { 0, 0, 1320, 540 }), film (reverbPicture ("fan_film_jpg"))
    {
        knob ("pi_time", "fan_knob_jpg", 615, 413, 124, "Time: how loud the springs are, which is what the original's knob does. The fan of light opens with it. DECAY makes them longer");
        lamp ("fan_on_jpg", { 138, 361, 104, 104 }, [this] { return on ("power"); }); lamp ("fan_mode_jpg", { 783, 361, 104, 104 }, [this] { return on ("pi_mode"); });
        lamp ("fan_two_jpg", { 1028, 361, 104, 104 }, [this] { return on ("pi_two"); }); lamp ("fan_led_jpg", { 163, 144, 34, 34 }, [this] { return on ("power"); });
        press ({ 134, 330, 112, 130 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        press ({ 779, 330, 112, 130 }, "Mode: off silences the springs and puts out the fan", [this] { toggle ("pi_mode"); });
        press ({ 1024, 330, 112, 130 }, "Springs: ONE tank for both sides, as the original, or TWO, one for each", [this] { toggle ("pi_two"); });
        shown = frame();
    }
    void tick() override { BoxFace::tick(); if (const int f = frame(); f != shown) { shown = f; repaint (window); } }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); const int h = film.getHeight() / (kOut + 1); g.drawImage (film.getClippedImage ({ 0, shown * h, film.getWidth(), h }), window.toFloat());
    }
private:
    static constexpr int kOut = 33;                      // 33 openings of the fan, and the window with its lamps out
    int frame() const { return on ("power") && on ("pi_mode") ? roundToInt (value ("pi_time") * 0.1f * (float) (kOut - 1)) : kOut; }
    const Image film; const Rectangle<int> window { 411, 103, 408, 116 }; int shown = 0;
};

// a studio unit with a lizard of light behind a glass. DECAY makes its tail longer, and what is left in the chips runs down it;
// the footswitch puts the lizard out, and the tail goes on alone
class LizardFace : public BoxFace
{
public:
    explicit LizardFace (ReverbSuiteProcessor& p) : BoxFace (p, "liz_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        knob ("lt_mix", "liz_knob_jpg", 916, 306, 192, "Mix: how much of the two echo chips joins the straight sound, which is always at full. The original has no other knob");
        lamp ("liz_led_on_jpg", { 1098, 188, 64, 64 }, [this] { return on ("lt_foot"); });
        press ({ 1080, 322, 100, 100 }, "Tail: step on it and nothing more goes into the reverb, but what is inside rings out", [this] { toggle ("lt_foot"); });
        cut (reverbPicture ("liz_lit_jpg").convertedToFormat (Image::ARGB)); shine = on ("lt_foot") ? 1.0f : 0.0f; tick();
    }
    void tick() override
    {
        BoxFace::tick(); const bool awake = on ("lt_foot"); shine += 0.35f * ((awake ? 1.0f : 0.0f) - shine);
        for (int i = kTail - 1; i > 0; --i) level[i] = level[i - 1];
        level[0] = jmax (proc.swing.load(), level[0] * 0.8f); const float grown = 7.0f + 1.5f * value ("decay"); bool moved = false;      // 7 pieces of 22 with DECAY at 0
        for (int i = 0; i <= kTail; ++i)
        {
            const float there = i == kTail ? 1.0f : jlimit (0.0f, 1.0f, grown - (float) i), want = i == kTail ? shine : there * jmax (0.22f * shine, jmin (1.0f, 1.15f * level[i]));
            if (std::abs (want - drawn[i]) > 0.01f) { drawn[i] = want; moved = true; }
        }
        if (moved) repaint (kGlass);
    }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g);
        for (int i = 0; i <= kTail; ++i) if (drawn[i] > 0.01f && pieces[i].isValid()) { g.setOpacity (drawn[i]); g.drawImage (pieces[i], at[i].toFloat() * 0.5f + kGlass.getPosition().toFloat()); }
    }
private:
    // the lit picture, in pieces: those of the tail, by where they are along its line, and the rest of the animal
    void cut (const Image& lit)
    {
        const int w = lit.getWidth(), h = lit.getHeight(); if (w == 0) return;
        static const float line[][3] {
            { 539.1f, 347.0f, 18.5f }, { 532.8f, 352.1f, 18.6f }, { 523.8f, 359.6f, 18.8f }, { 512.9f, 367.7f, 19.0f }, { 500.9f, 375.0f, 19.0f }, { 487.5f, 381.9f, 18.9f },
            { 472.3f, 389.0f, 18.6f }, { 456.4f, 394.8f, 18.3f }, { 440.8f, 398.0f, 18.0f }, { 425.2f, 398.3f, 17.8f }, { 409.4f, 396.3f, 17.5f }, { 394.0f, 392.2f, 17.2f },
            { 379.6f, 386.0f, 17.0f }, { 366.6f, 377.0f, 16.8f }, { 354.5f, 365.5f, 16.5f }, { 343.0f, 352.7f, 16.2f }, { 331.9f, 340.0f, 16.0f }, { 321.6f, 326.8f, 15.8f },
            { 312.2f, 312.6f, 15.5f }, { 302.6f, 299.2f, 15.3f }, { 291.8f, 288.0f, 15.0f }, { 279.3f, 278.9f, 14.7f }, { 265.6f, 271.2f, 14.3f }, { 251.7f, 266.0f, 13.9f },
            { 238.3f, 264.0f, 13.5f }, { 224.9f, 265.9f, 13.1f }, { 211.3f, 271.0f, 12.8f }, { 198.8f, 278.6f, 12.4f }, { 188.7f, 288.0f, 12.0f }, { 180.7f, 299.8f, 11.5f },
            { 174.4f, 314.2f, 11.0f }, { 170.5f, 329.5f, 10.5f }, { 169.6f, 344.0f, 10.0f }, { 172.1f, 358.3f, 9.5f }, { 177.8f, 372.9f, 9.0f }, { 185.5f, 386.0f, 8.5f },
            { 194.4f, 396.0f, 8.0f }, { 205.0f, 402.3f, 7.5f }, { 217.7f, 405.9f, 7.0f }, { 230.6f, 407.0f, 6.5f }, { 242.1f, 406.0f, 6.0f }, { 252.5f, 401.4f, 5.5f },
            { 262.3f, 393.6f, 4.9f }, { 270.6f, 385.5f, 4.4f }, { 276.5f, 380.0f, 4.0f }
        };
        constexpr int kLine = (int) std::size (line); float along[kLine] {}; for (int i = 1; i < kLine; ++i) along[i] = along[i - 1] + std::hypot (line[i][0] - line[i - 1][0], line[i][1] - line[i - 1][1]);
        std::vector<uint8> whose ((size_t) (w * h), 255), much ((size_t) (w * h), 0); constexpr float glow = 16.0f;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        {
            const Point<float> q (0.5f * (float) x + (float) kGlass.getX(), 0.5f * (float) y + (float) kGlass.getY()); float best = 1.0e9f, place = 0.0f; bool before = false;
            for (int i = 0; i + 1 < kLine; ++i)
            {
                const Point<float> a (line[i][0], line[i][1]), d = Point<float> (line[i + 1][0], line[i + 1][1]) - a; const float raw = (q - a).getDotProduct (d) / d.getDotProduct (d), t = jlimit (0.0f, 1.0f, raw);
                if (const float off = q.getDistanceFrom (a + d * t) - (line[i][2] + t * (line[i + 1][2] - line[i][2])); off < best) { best = off; place = along[i] + t * (along[i + 1] - along[i]); before = i == 0 && raw < 0.0f; }
            }
            const size_t n = (size_t) (y * w + x); int k = -1; float m = 0.0f;
            if (! before && best < glow) { k = jlimit (0, kTail - 1, (int) ((float) kTail * place / along[kLine - 1])); m = jlimit (0.0f, 1.0f, 1.0f - (best - 2.0f) / (glow - 2.0f)); }
            if (q.x > 484.0f && (k < 0 || best > 4.0f)) { k = kTail; m = jlimit (0.0f, 1.0f, (q.x - 484.0f) / 14.0f); }
            if (k < 0) continue;
            whose[n] = (uint8) k; much[n] = (uint8) roundToInt (255.0f * m); at[k] = at[k].isEmpty() ? Rectangle<int> (x, y, 1, 1) : at[k].getUnion ({ x, y, 1, 1 });
        }
        const Image::BitmapData from (lit, Image::BitmapData::readOnly);
        for (int k = 0; k <= kTail; ++k)
        {
            if (at[k].isEmpty()) continue;
            pieces[k] = Image (Image::ARGB, at[k].getWidth(), at[k].getHeight(), true); Image::BitmapData to (pieces[k], Image::BitmapData::readWrite);
            for (int y = 0; y < to.height; ++y) for (int x = 0; x < to.width; ++x)
                if (const int fx = x + at[k].getX(), fy = y + at[k].getY(); whose[(size_t) (fy * w + fx)] == k) to.setPixelColour (x, y, from.getPixelColour (fx, fy).withAlpha (much[(size_t) (fy * w + fx)]));
        }
    }
    static constexpr int kTail = 22; inline static const Rectangle<int> kGlass { 138, 184, 624, 280 };
    Image pieces[kTail + 1]; Rectangle<int> at[kTail + 1]; float level[kTail] {}, drawn[kTail + 1] {}, shine = 0;
};
}

std::unique_ptr<ReverbFace> makeReverbFace (int model, ReverbSuiteProcessor& p)
{
    switch (model)
    {
        case reverbs::surf:     return std::make_unique<SurfFace> (p);
        case reverbs::suitcase: return std::make_unique<SuitcaseFace> (p);
        case reverbs::kicker:   return std::make_unique<KickerFace> (p);
        case reverbs::faro:     return std::make_unique<FaroFace> (p);
        case reverbs::neptune:  return std::make_unique<NeptuneFace> (p);
        case reverbs::breaker:  return std::make_unique<BreakerFace> (p);
        case reverbs::jolt:     return std::make_unique<JoltFace> (p);
        case reverbs::rainbow:  return std::make_unique<RainbowFace> (p);
        case reverbs::fan:      return std::make_unique<FanFace> (p);
        case reverbs::lizard:   return std::make_unique<LizardFace> (p);
        default:                return std::make_unique<RoomFace> (p);
    }
}
