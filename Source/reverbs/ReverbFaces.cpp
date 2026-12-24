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
            { 548.7f, 341.9f, 14.2f }, { 542.6f, 346.2f, 14.2f }, { 534.1f, 352.2f, 14.2f }, { 523.4f, 359.0f, 14.2f }, { 510.7f, 365.7f, 14.1f }, { 495.3f, 373.0f, 13.9f },
            { 477.3f, 381.1f, 13.7f }, { 458.5f, 388.1f, 13.5f }, { 440.4f, 392.3f, 13.3f }, { 423.1f, 393.2f, 13.1f }, { 405.7f, 391.8f, 12.8f }, { 389.1f, 388.3f, 12.6f },
            { 373.9f, 382.8f, 12.3f }, { 360.5f, 374.7f, 12.1f }, { 348.5f, 364.2f, 11.8f }, { 337.3f, 352.5f, 11.5f }, { 326.4f, 341.0f, 11.2f }, { 316.2f, 329.3f, 10.9f },
            { 306.7f, 316.9f, 10.7f }, { 297.1f, 305.2f, 10.4f }, { 286.5f, 295.4f, 10.1f }, { 274.4f, 287.5f, 9.8f }, { 261.3f, 280.9f, 9.4f }, { 248.0f, 276.3f, 9.1f },
            { 235.2f, 274.5f, 8.7f }, { 222.4f, 275.8f, 8.4f }, { 209.4f, 279.7f, 8.0f }, { 197.5f, 285.8f, 7.6f }, { 187.7f, 293.5f, 7.2f }, { 180.0f, 303.4f, 6.8f },
            { 173.9f, 315.6f, 6.4f }, { 170.0f, 328.6f, 6.1f }, { 168.7f, 341.0f, 5.7f }, { 170.5f, 353.3f, 5.3f }, { 175.1f, 366.1f, 5.0f }, { 181.7f, 377.6f, 4.7f },
            { 189.6f, 386.6f, 4.4f }, { 199.5f, 392.7f, 4.1f }, { 211.4f, 396.7f, 3.8f }, { 223.9f, 398.5f, 3.5f }, { 235.2f, 398.0f, 3.2f }, { 245.7f, 393.8f, 2.9f },
            { 256.1f, 386.4f, 2.5f }, { 265.0f, 378.6f, 2.1f }, { 271.3f, 373.3f, 1.9f }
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
    static constexpr int kTail = 22; inline static const Rectangle<int> kGlass { 136, 180, 632, 284 };
    Image pieces[kTail + 1]; Rectangle<int> at[kTail + 1]; float level[kTail] {}, drawn[kTail + 1] {}, shine = 0;
};

// the window of the digital rack: a liquid crystal display of four rows of characters, each of 5 x 7 dots, as those of the racks of its time. The program,
// what its three knobs do and say, and what the compressor takes off
class ChipDisplay : public juce::Component
{
public:
    explicit ChipDisplay (ReverbSuiteProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); tick(); }
    void tick()
    {
        using Chip = decade::ChipReverb; auto get = [this] (const char* id) { return (double) proc.apvts.getRawParameterValue (id)->load(); };
        const int now = roundToInt (get ("ca_prog")); const double k[] { 0.1 * get ("ca_a"), 0.1 * get ("ca_b"), 0.1 * get ("ca_c") }, slower = Chip::kCrystal / Chip::clockAt (0.1 * get ("ca_clock"));      // a slow clock stretches every time
        static const char* const names[][3] { { "TIME", "HIGHS", "LOWS" }, { "TIME", "HIGHS", "LOWS" }, { "REVERB", "RATE", "DEPTH" }, { "REVERB", "RATE", "DEPTH" }, { "REVERB", "RATE", "DEPTH" }, { "PITCH", "TIME", "ECHO" }, { "TIME", "SHINE", "TONE" }, { "LENGTH", "TONE", "REPEAT" } };
        Screen next {}; next.lit = get ("power") > 0.5;
        write (next, 0, 0, String (now + 1) + " " + proc.apvts.getParameter ("ca_prog")->getCurrentValueAsText().toUpperCase());
        if (get ("ca_comp") >= 0.005) { write (next, 0, 14, "COMP"); bar (next, 0, 19, 8, jmin (1.0f, proc.squeeze.load() / 15.0f)); }      // the whole bar is 15 dB
        else { const String s = get ("ca_hold") > 0.5 ? "HOLD" : String (Chip::clockAt (0.1 * get ("ca_clock")) / 1000.0, 1) + "kHz"; write (next, 0, kColumns - s.length(), s); }
        for (int i = 0; i < 3; ++i)
        {
            const String is (names[now][i]); auto seconds = [slower] (double s) { s *= slower; return s < 0.9995 ? String (roundToInt (1000.0 * s)) + " ms" : String (s, 1) + " s"; };
            write (next, 1, 9 * i, String::charToString ((juce_wchar) ('A' + i)) + " " + is);
            write (next, 2, 9 * i + 2, is == "TIME" ? seconds (now == Chip::plate ? Chip::plateSeconds (k[i]) : now == Chip::pitchEcho ? Chip::echoSeconds (k[i]) : now == Chip::shimmer ? jmin (Chip::hallSeconds (k[i]), -0.63 / std::log10 (0.93 - 0.08 * k[1])) : Chip::hallSeconds (k[i])) : is == "LENGTH" ? seconds (Chip::reverseSeconds (k[i]))
                                     : is == "RATE" ? String (Chip::rateAt (k[i]), 2) + "Hz" : is == "PITCH" ? (Chip::semitones (k[i]) > 0 ? "+" : "") + String (Chip::semitones (k[i])) + " st" : String (10.0 * k[i], 1));
            bar (next, 3, 9 * i, 8, (float) k[i]);
        }
        if (next.differs (shown)) { shown = next; repaint(); }
    }
    void paint (Graphics& g) override
    {
        const Colour glow (0xff7df5dc); const auto area = getLocalBounds().toFloat(); constexpr float dot = 3.2f, line = 9.4f * dot; const Point<float> from (0.5f * (area.getWidth() - (6 * kColumns - 1) * dot), 0.5f * (area.getHeight() - (3 * line + 7 * dot)));
        if (shown.lit) { g.setGradientFill (ColourGradient (glow.withAlpha (0.10f), area.getCentre(), glow.withAlpha (0.03f), area.getTopLeft(), true)); g.fillRoundedRectangle (area.reduced (1.0f), 6.0f); }
        RectangleList<float> dark, light;
        for (int r = 0; r < kRows; ++r) for (int c = 0; c < kColumns; ++c) for (int y = 0; y < 7; ++y) for (int x = 0; x < 5; ++x)
            ((shown.lit && (shown.cell[r][c][y] >> (4 - x) & 1)) ? light : dark).addWithoutMerging ({ from.x + (float) (6 * c + x) * dot, from.y + (float) r * line + (float) y * dot, dot - 0.5f, dot - 0.5f });
        g.setColour (glow.withAlpha (shown.lit ? 0.055f : 0.03f)); g.fillRectList (dark); g.setColour (glow); g.fillRectList (light);
    }
private:
    static constexpr int kRows = 4, kColumns = 27;
    struct Screen { uint8 cell[kRows][kColumns][7]; bool lit; bool differs (const Screen& o) const { return lit != o.lit || std::memcmp (cell, o.cell, sizeof (cell)) != 0; } };
    static const uint8* dots (juce_wchar c)
    {
        struct Letter { char c; uint8 row[7]; }; static const Letter all[] {
        { 'A', { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 } }, { 'B', { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e } }, { 'C', { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e } }, { 'D', { 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e } },
        { 'E', { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f } }, { 'F', { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 } }, { 'G', { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0e } }, { 'H', { 0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 } },
        { 'I', { 0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e } }, { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c } }, { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f } },
        { 'M', { 0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11 } }, { 'N', { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } }, { 'O', { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e } }, { 'P', { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 } },
        { 'Q', { 0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d } }, { 'R', { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 } }, { 'S', { 0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e } }, { 'T', { 0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
        { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e } }, { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04 } }, { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a } }, { 'X', { 0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11 } },
        { 'Y', { 0x11, 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04 } }, { 'Z', { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f } }, { '0', { 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e } }, { '1', { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e } },
        { '2', { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f } }, { '3', { 0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e } }, { '4', { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 } }, { '5', { 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e } },
        { '6', { 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e } }, { '7', { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } }, { '8', { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e } }, { '9', { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c } },
        { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c } }, { '-', { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 } }, { '+', { 0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00 } }, { 's', { 0x00, 0x00, 0x0e, 0x10, 0x0e, 0x01, 0x1e } },
        { 'm', { 0x00, 0x00, 0x1a, 0x15, 0x15, 0x11, 0x11 } }, { 'z', { 0x00, 0x00, 0x1f, 0x02, 0x04, 0x08, 0x1f } }, { 'k', { 0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12 } }, { 't', { 0x08, 0x08, 0x1c, 0x08, 0x08, 0x09, 0x06 } } };
        for (const auto& l : all) if ((juce_wchar) l.c == c) return l.row;
        static const uint8 none[7] {}; return none;
    }
    static void write (Screen& s, int row, int column, const String& text) { for (int i = 0; i < text.length() && column + i < kColumns; ++i) std::memcpy (s.cell[row][column + i], dots (text[i]), 7); }
    static void bar (Screen& s, int row, int column, int cells, float level)      // it grows by columns of dots, with its end always marked
    {
        const int n = roundToInt (jlimit (0.0f, 1.0f, level) * (float) (5 * cells));
        for (int i = 0; i < 5 * cells; ++i) for (int y = 1; y < 6; ++y) if (i < n || ((i == 0 || i == 5 * cells - 1) && y == 3)) s.cell[row][column + i / 5][y] |= (uint8) (1 << (4 - i % 5));
    }
    ReverbSuiteProcessor& proc; Screen shown {};
};

class CathedralFace : public BoxFace
{
public:
    explicit CathedralFace (ReverbSuiteProcessor& p) : BoxFace (p, "cat_panel_jpg", { 0, 0, kStageW, kStageH }), display (p), program (p.apvts, "ca_prog")
    {
        const auto src = reverbPicture ("cat_prog_jpg"); program.film = fadeCells (src, src.getWidth(), true); program.setBounds (240 - 72, 366 - 72, 144, 144); addAndMakeVisible (program); program.slider.setTooltip ("Program: which of the eight the chip is running. The window says what A, B and C do in it");
        struct { const char *id, *tip; float x; } k[] { { "ca_a", "Knob A of the program: the window says what it does", 462 }, { "ca_b", "Knob B of the program: the window says what it does", 626 }, { "ca_c", "Knob C of the program: the window says what it does", 790 }, { "ca_mix", "Mix: from the straight sound to the chip. In the middle, both at full", 972 } };
        for (const auto& q : k) knob (q.id, "cat_knob_jpg", q.x, 354, 128, q.tip);
        for (int i = 0; i < 8; ++i) { const float t = degreesToRadians (-135.0f + 270.0f * (float) i / 7.0f); press (Rectangle<int> (30, 30).withCentre ({ roundToInt (240 + 99 * std::sin (t)), roundToInt (366 - 99 * std::cos (t)) }), "Program", [this, i] { proc.setParam ("ca_prog", (float) i); }); }
        lamp ("cat_led_on_jpg", { 1154, 321, 36, 36 }, [this] { return on ("power") && on ("ca_effect"); }); lamp ("cat_clip_on_jpg", { 1064, 262, 48, 48 }, [this] { return on ("power") && proc.swing.load() > 0.5f; }); lamp ("cat_power_on_jpg", { 1064, 406, 100, 64 }, [this] { return on ("power"); });
        press ({ 1070, 316, 88, 46 }, "Effect: off = nothing more goes into the chip, and what is inside rings out", [this] { toggle ("ca_effect"); });
        press ({ 1070, 412, 88, 52 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        display.setBounds (592, 52, 562, 140); addAndMakeVisible (display);
    }
    void tick() override { BoxFace::tick(); display.tick(); }
private:
    ChipDisplay display; StepKnob program;
};

// down the shaft: nine frames of light, one inside the other. The tail lights them from the edge inwards; as it falls, the light goes down with it
class AbyssFace : public BoxFace
{
public:
    explicit AbyssFace (ReverbSuiteProcessor& p) : BoxFace (p, "aby_panel_jpg", { 0, 0, kStageW, kStageH }), lit (reverbPicture ("aby_lit_jpg"))
    {
        struct { const char *id, *tip; float x; } k[] { { "bk_mix", "Mix: from the straight sound to the module. In the middle, both at full", 590 }, { "bk_damp", "Damp: how much treble the reverb has, and keeps on every turn of the loop", 746 }, { "bk_decay", "Decay: how much of the reverb goes back into the module. With the lever at ENDLESS it holds, and in the red it sings by itself", 902 }, { "bk_volume", "Volume of everything. 5 = as it came in", 1058 } };
        for (const auto& q : k) knob (q.id, "aby_knob_jpg", q.x, 214, 116, q.tip);
        lamp ("aby_endless_jpg", { 1166, 160, 80, 108 }, [this] { return on ("bk_endless"); }); lamp ("aby_fall_jpg", { 648, 382, 64, 64 }, [this] { return on ("bk_fall"); }); lamp ("aby_on_jpg", { 952, 382, 64, 64 }, [this] { return on ("bk_foot"); });
        press ({ 1162, 140, 88, 148 }, "Loop: DEEP rings long and always dies away. ENDLESS lets DECAY hold it for ever: watch your level", [this] { toggle ("bk_endless"); });
        press ({ 724, 366, 96, 96 }, "Fall: the loop opens over the edge and everything inside slides down an octave. Press it again and it climbs back", [this] { toggle ("bk_fall"); });
        press ({ 1028, 366, 96, 96 }, "On: step on it and nothing more goes into the reverb, but what is inside rings out", [this] { toggle ("bk_foot"); });
    }
    void tick() override
    {
        BoxFace::tick(); heard = jmax (proc.swing.load(), heard * 0.85f); sunk += 0.04f * ((on ("bk_fall") ? 1.0f : 0.0f) - sunk); at = std::fmod (at + 0.22f * sunk, 3.0f); bool moved = false;
        for (int i = 0; i < kRings; ++i)
        {
            const float reach = jlimit (0.0f, 1.0f, heard * ((float) kRings + 0.5f) - (float) i), wave = 0.5f + 0.5f * std::cos (MathConstants<float>::twoPi * ((float) i - at) / 3.0f);      // three frames apart, going down
            const float want = jmax (on ("bk_foot") && i == 0 ? 0.25f : 0.0f, reach * (1.0f - 0.8f * sunk * (1.0f - wave))); if (std::abs (want - drawn[i]) > 0.01f) { drawn[i] = want; moved = true; }
        }
        if (moved) repaint (kGlass);
    }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); if (! lit.isValid()) return;
        for (int i = 0; i < kRings; ++i) if (drawn[i] > 0.01f)
        {   // each frame with its own glow: from halfway to the one outside it to halfway to the one inside
            Path p; p.addRectangle (i == 0 ? kGlass.toFloat() : between (i - 1)); if (i < kRings - 1) p.addRectangle (between (i));
            p.setUsingNonZeroWinding (false); Graphics::ScopedSaveState keep (g); g.reduceClipRegion (p); g.setOpacity (drawn[i]); g.drawImage (lit, kGlass.toFloat());
        }
    }
private:
    static constexpr int kRings = 9; inline static const Rectangle<int> kGlass { 92, 166, 380, 296 };
    static float narrow (int k) { return std::pow (0.765f, (float) k); }      // the frames, as abyss_front.py draws them
    static Rectangle<float> frame (int k) { const float d = narrow (k); return Rectangle<float> (344.0f * d, 260.0f * d).withCentre ({ 282.0f, 314.0f + 26.0f * (1.0f - d) }); }
    static Rectangle<float> between (int k)
    {
        const auto a = frame (k).reduced (6.4f * std::pow (narrow (k), 0.62f)), b = frame (k + 1);
        return Rectangle<float>::leftTopRightBottom (0.5f * (a.getX() + b.getX()), 0.5f * (a.getY() + b.getY()), 0.5f * (a.getRight() + b.getRight()), 0.5f * (a.getBottom() + b.getBottom()));
    }
    Image lit; float drawn[kRings] {}, heard = 0, sunk = 0, at = 0;
};

// four echo chips in a grey box: behind the frosted glass there is a lamp for each, and they glow with the tail, one after the other
class FogFace : public BoxFace
{
public:
    explicit FogFace (ReverbSuiteProcessor& p) : BoxFace (p, "fog_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        const auto all = reverbPicture ("fog_lit_jpg").convertedToFormat (Image::ARGB);
        for (int i = 0; i < 4 && all.isValid(); ++i)      // each lamp melts into the next
        {
            const auto r = window (i); lit[i] = all.getClippedImage ((r - kWindow.getPosition()) * 2).createCopy(); Image::BitmapData bits (lit[i], Image::BitmapData::readWrite); const float ramp = 4.0f * kMelt;
            for (int x = 0; x < bits.width; ++x) { const float in = jmin (i > 0 ? ((float) x + 0.5f) / ramp : 1.0f, i < 3 ? ((float) (bits.width - x) - 0.5f) / ramp : 1.0f, 1.0f); if (in < 1.0f) for (int y = 0; y < bits.height; ++y) bits.setPixelColour (x, y, bits.getPixelColour (x, y).withAlpha (in)); }
        }
        struct { const char *id, *tip; float x; } k[] { { "ni_size", "Size: how far apart the echoes of the four chips are, 31 to 229 ms", 150 }, { "ni_time", "Time: how long the tail is, from half a second to twelve", 298 }, { "ni_tone", "Tone of the tail", 446 }, { "ni_speed", "Speed of the modulation, 0.08 to 7 Hz", 604 }, { "ni_depth", "Depth of the modulation: how far the four chips bend the pitch, each its own way", 752 }, { "ni_mix", "Mix: from the straight sound to the fog. In the middle, both at full", 906 } };
        for (const auto& q : k) knob (q.id, "fog_knob_jpg", q.x, 360, 140, q.tip);
        lamp ("fog_bloom_jpg", { 994, 310, 80, 94 }, [this] { return on ("ni_bloom"); }); lamp ("fog_tail_on_jpg", { 1094, 276, 44, 44 }, [this] { return on ("power") && on ("ni_foot"); }); lamp ("fog_power_on_jpg", { 1162, 312, 66, 96 }, [this] { return on ("power"); });
        press ({ 999, 290, 70, 126 }, "Bloom: the sound goes into two of the chips and is heard at the other two. It comes in slowly", [this] { toggle ("ni_bloom"); });
        press ({ 1076, 320, 80, 80 }, "Tail: off = nothing more goes into the fog, and what is inside rings out", [this] { toggle ("ni_foot"); });
        press ({ 1170, 320, 50, 80 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
    void tick() override
    {
        BoxFace::tick(); for (int i = 3 * kLater; i > 0; --i) level[i] = level[i - 1];
        level[0] = on ("power") ? jmax (proc.swing.load(), level[0] * 0.85f) : 0.0f; for (int i = 0; i < 4; ++i) if (const float now = level[i * kLater]; std::abs (now - drawn[i]) > 0.01f) { drawn[i] = now; repaint (window (i)); }
    }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); for (int i = 0; i < 4; ++i) if (drawn[i] > 0.01f && lit[i].isValid()) { g.setOpacity (drawn[i]); g.drawImage (lit[i], window (i).toFloat()); }
    }
private:
    static constexpr int kLater = 2, kMelt = 26; inline static const Rectangle<int> kWindow { 656, 42, 558, 164 };
    static Rectangle<int> window (int i) { const int a[] { 674, 810, 945, 1080, 1196 }; const int from = a[i] - (i > 0 ? kMelt : 0), to = a[i + 1] + (i < 3 ? kMelt : 0); return { from, 60, to - from, 128 }; }
    Image lit[4]; float level[3 * kLater + 1] {}, drawn[4] {};
};

// a fluorescent window: six bars standing where each output of the chip is along the row, and how many milliseconds behind it comes
class WellFace : public BoxFace
{
public:
    explicit WellFace (ReverbSuiteProcessor& p) : BoxFace (p, "well_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        knob ("we_reverb", "well_knob_jpg", 1068, 190, 156, "Reverb: from the straight sound alone, at 0, to the reverb alone, at 10");
        knob ("we_decay", "well_knob_jpg", 964, 412, 106, "Decay: how much of the last output goes back in, and so how long it goes on");
        knob ("we_delay", "well_knob_jpg", 1172, 412, 106, "Delay: how slowly the buckets are passed on. Low is a pipe, high is a room. Turned while it rings, the pitch bends");
        lamp ("well_power_on_jpg", { 60, 426, 160, 62 }, [this] { return on ("power"); });
        press ({ 60, 426, 160, 62 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        read();
    }
    void tick() override { BoxFace::tick(); if (read()) repaint (kWindow); }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); const float foot = 326.0f;
        for (int t = 0; t < kTaps; ++t)
        {
            const float x = at (t);
            for (int s = 0; s < kSteps; ++s) lit (g, Rectangle<float> (34.0f, 6.5f).withCentre ({ x, foot - 9.0f - 9.6f * (float) s }), s < bars[t], s >= kSteps - 2);
            const String n (ms[t]); const float w = 10.0f, gap = 4.0f, all = (float) n.length() * (w + gap) - gap;
            for (int i = 0; i < n.length(); ++i) digit (g, { x - 0.5f * all + (float) i * (w + gap), 344.0f, w, 18.0f }, n[i] - '0');
        }
        const auto c = kGlow.withAlpha (shining ? 0.45f : 0.08f); g.setColour (c); g.fillRect (at (0) - 40.0f, foot, at (5) - at (0) + 64.0f, 1.2f);
        for (int t = 0; t < kTaps; ++t) g.fillRect (at (t) - 0.6f, foot, 1.2f, 7.0f);
        g.setFont (ui::Fonts::get().interBold (11.0f)); g.drawText ("ms", Rectangle<float> (758, 346, 30, 16), Justification::centred);
    }
private:
    static constexpr int kTaps = decade::BucketReverb::kTaps, kSteps = 13;
    inline static const Rectangle<int> kWindow { 74, 172, 724, 214 }; inline static const Colour kGlow { 0xff5ff5d8 }, kHot { 0xffff7a3c };
    static float at (int t) { return 88.0f + 646.0f * (float) decade::BucketRow::stages (t) / 3328.0f; }
    static void lit (Graphics& g, Rectangle<float> r, bool on, bool hot)
    {
        const auto c = hot ? kHot : kGlow; if (on) { g.setColour (c.withAlpha (0.10f)); g.fillRoundedRectangle (r.expanded (4.0f), 4.0f); g.setColour (c.withAlpha (0.16f)); g.fillRoundedRectangle (r.expanded (1.8f), 2.5f); }
        g.setColour (c.withAlpha (on ? 0.78f : 0.07f)); g.fillRoundedRectangle (r, 1.0f);
    }
    void digit (Graphics& g, Rectangle<float> r, int n) const
    {
        static constexpr int on[10] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f }; const float h = 0.5f * r.getHeight(), t = 2.2f, s = 0.12f;      // leaning a little, as they did
        const Point<float> p[6] { { 0, 0 }, { r.getWidth(), 0 }, { r.getWidth(), h }, { r.getWidth(), 2 * h }, { 0, 2 * h }, { 0, h } }; const int ends[7][2] { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 0 }, { 5, 2 } };
        for (int k = 0; k < 7; ++k)
        {
            auto a = p[ends[k][0]], b = p[ends[k][1]]; const auto d = (b - a) / a.getDistanceFrom (b); a += d * 1.5f; b -= d * 1.5f; auto put = [&] (Point<float> q) { return Point<float> (r.getX() + q.x + s * (2 * h - q.y), r.getY() + q.y); };
            const Line<float> l (put (a), put (b)); const bool yes = shining && (on[n] >> k & 1); if (yes) { g.setColour (kGlow.withAlpha (0.14f)); g.drawLine (l, t + 4.0f); } g.setColour (kGlow.withAlpha (yes ? 0.78f : 0.05f)); g.drawLine (l, t);
        }
    }
    bool read()
    {
        const bool was = shining; shining = on ("power"); bool moved = was != shining; const auto& w = proc.well();
        const double hz = decade::BucketReverb::clockAt (0.1 * value ("we_delay"), 0.1 * value ("we_size"));      // what the knobs say; it drifts a little when it is played
        for (int t = 0; t < kTaps; ++t)
        {
            const float db = Decibels::gainToDecibels (w.level[(size_t) t].load() / (float) decade::BucketRow::kRoom, -90.0f); const int b = shining ? jlimit (0, kSteps, (int) std::ceil ((float) kSteps + db / 3.5f)) : 0;
            const int m = jmax (1, roundToInt (1000.0 * decade::BucketReverb::secondsAt (t, hz))); moved = moved || b != bars[t] || m != ms[t]; bars[t] = b; ms[t] = m;
        }
        return moved;
    }
    int bars[kTaps] {}, ms[kTaps] {}; bool shining = false;
};

// the valves glow while it is on, and more the more SATURATION there is
class SlamFace : public BoxFace
{
public:
    explicit SlamFace (ReverbSuiteProcessor& p) : BoxFace (p, "slam_panel_jpg", { 0, 0, kStageW, kStageH }), hot (reverbPicture ("slam_hot_jpg"))
    {
        struct { const char *id, *tip; float x; } k[] { { "lm_dwell", "Dwell: how hard the springs are driven. High up, the valve that pushes them breaks up", 232 }, { "lm_mix", "Mix: from the straight sound to the springs. At 10 some of the straight sound is still there, as in the original. DRY OFF takes it away", 392 },
                                                        { "lm_sat", "Saturation: one more valve after the springs, for them alone. At 0 it is out of the way", 558 }, { "lm_thresh", "Threshold: how loud you have to play to open the gate. It listens to what comes in, not to the springs", 846 },
                                                        { "lm_hold", "Hold: how long the springs go on once you stop, from 20 ms to 1.5 seconds", 988 }, { "lm_release", "Release: how the door shuts, from a slam of 4 ms to 0.8 seconds", 1130 } };
        for (const auto& q : k) knob (q.id, q.x < 660 ? "slam_knob_left_jpg" : "slam_knob_right_jpg", q.x, 390, 116, q.tip);
        lamp ("slam_power_on_jpg", { 60, 338, 110, 156 }, [this] { return on ("power"); }); lamp ("slam_gate_on_jpg", { 660, 338, 110, 156 }, [this] { return on ("lm_gate"); });
        lamp ("slam_open_jpg", { 1203, 366, 48, 48 }, [this] { return on ("power") && on ("lm_gate") && proc.gateOpen.load() > 0.5f; });
        press ({ 76, 324, 72, 140 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        press ({ 678, 324, 72, 140 }, "Gate: cuts the springs a while after you stop playing. Off = they ring out", [this] { toggle ("lm_gate"); });
        glow = heat();
    }
    void tick() override
    {
        BoxFace::tick(); const float to = heat(), now = std::abs (to - glow) < 0.01f ? to : glow + 0.12f * (to - glow);
        if (now != glow) { glow = now; repaint (kWindow); }
    }
    void paint (Graphics& g) override { BoxFace::paint (g); if (glow > 0.0f) { g.setOpacity (glow); g.drawImage (hot, kWindow.toFloat()); } }
private:
    float heat() const { return on ("power") ? 0.55f + 0.045f * value ("lm_sat") : 0.0f; }
    inline static const Rectangle<int> kWindow { 56, 42, 482, 208 }; const Image hot; float glow = 0.0f;
};

// a wall of tiles, a plate with the knobs and a window onto the room that is chosen. It mists over with STEAM, and the lamps flare with what rings
class BathsFace : public BoxFace
{
public:
    explicit BathsFace (ReverbSuiteProcessor& p) : BoxFace (p, "az_panel_jpg", { 0, 0, kStageW, kStageH })
    {
        const char* rooms[] { "az_bath_jpg", "az_chamber_jpg", "az_pool_jpg" }; for (int i = 0; i < 3; ++i) { view[i] = reverbPicture (rooms[i]); seen[i] = wanted (i); }
        const char* names[] { "Bath: a tiled bathroom, 24 cubic metres", "Chamber: a studio's echo chamber, 69 cubic metres, with drain pipes standing in it", "Pool: a swimming bath of 25 metres" };
        for (int i = 0; i < 3; ++i) press (juce::Rectangle<int> (i == 1 ? 80 : 56, 26).withCentre ({ 886 + 72 * (i - 1), i == 1 ? 156 : 185 }), names[i], [this, i] { proc.setParam ("az_room", (float) i); });
        knob ("az_room", "az_room_jpg", 886, 232, 100, "Room: bathroom, echo chamber or swimming pool");
        knob ("az_send", "az_dial_jpg", 1036, 230, 100, "Send: how loud the loudspeaker plays in the room. From 7 on its amplifier begins to clip");
        knob ("az_mix", "az_dial_jpg", 1186, 230, 100, "Mix: from the straight sound to the room. In the middle, both at full");
        struct { const char *id, *tip; float x; } k[] { { "az_bass", "Bass cut before the loudspeaker, 24 dB per octave, 30 to 800 Hz. It keeps the room from booming", 862 }, { "az_top", "Top cut before the loudspeaker, 24 dB per octave. 10 = open, 0 = from 2 kHz", 980 },
                                                        { "az_mics", "Mics: from beside the loudspeaker to the far end of the room", 1098 }, { "az_steam", "Steam: how damp the air is. Dry air eats the treble of a long tail; damp air lets it ring", 1212 } };
        for (const auto& q : k) knob (q.id, "az_dial_jpg", q.x, 392, 79, q.tip);
        lamp ("az_power_on_jpg", { 808, 60, 60, 60 }, [this] { return on ("power"); }); press ({ 812, 64, 52, 66 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
    void tick() override
    {
        BoxFace::tick(); bool changed = false; auto go = [&changed] (float& v, float to, float k) { if (std::abs (to - v) < 0.005f) { if (! juce::exactlyEqual (v, to)) { v = to; changed = true; } } else { v += k * (to - v); changed = true; } };
        for (int i = 0; i < 3; ++i) go (seen[i], wanted (i), 0.25f);
        go (mist, on ("power") ? 0.1f * value ("az_steam") : 0.0f, 0.2f); go (flare, on ("power") ? proc.swing.load() : 0.0f, 0.3f); if (changed) repaint (kWindow);
    }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); Graphics::ScopedSaveState keep (g); const auto w = kWindow.toFloat(); Path pane; pane.addRoundedRectangle (w, 21.0f); g.reduceClipRegion (pane);
        float under = 0.0f;      // each over the last, so that they add up to one
        for (int i = 0; i < 3; ++i) if (seen[i] > 0.004f) { under += seen[i]; g.setOpacity (jmin (1.0f, on ("power") ? seen[i] / under : seen[i])); g.drawImage (view[i], kPicture.toFloat()); }
        if (flare > 0.01f) { g.setGradientFill (ColourGradient (Colour (0xffffe9c0).withAlpha (0.30f * flare), w.getCentreX(), w.getY() + 40.0f, Colour (0x00ffe9c0), w.getCentreX(), w.getY() + 330.0f, true)); g.fillRect (w); }
        if (mist > 0.01f) { ColourGradient c (Colour (0xffdfe8e8).withAlpha (0.10f * mist), 0, w.getY(), Colour (0xffdfe8e8).withAlpha (0.42f * mist * mist), 0, w.getBottom(), false); g.setGradientFill (c); g.fillRect (w); }
    }
private:
    float wanted (int i) const { return on ("power") && roundToInt (value ("az_room")) == i ? 1.0f : 0.0f; }
    inline static const Rectangle<int> kPicture { 62, 58, 672, 424 }, kWindow { 77, 73, 642, 394 }; Image view[3]; float seen[3] {}, mist = 0.0f, flare = 0.0f;
};
}

// the case with its door off: the sheet of steel in its frame, and the amplifier beside it. Its meter says how long it rings; hitting the steel is heard
class SheetFace : public BoxFace
{
public:
    explicit SheetFace (ReverbSuiteProcessor& p) : BoxFace (p, "sheet_panel_jpg", { 0, 0, kStageW, kStageH }), bass (p.apvts, "pl_bass")
    {
        press (kSteel, "The steel, two metres by one. Press it: it is hit, and it rings. KICK sets how hard. It can be automated: every change of the Kick parameter is one", [this] { proc.kickNow(); });
        knob ("pl_time", "sheet_knob_jpg", 1130, 226, 136, "Reverberation time: how close the damper is to the steel, from 0.9 to 4.8 seconds at 500 Hz. The bass rings longer the further it is");
        const auto src = reverbPicture ("sheet_bass_jpg"); bass.film = fadeCells (src, src.getWidth(), true); bass.setBounds (1053 - 46, 372 - 46, 92, 92); addAndMakeVisible (bass); bass.slider.setTooltip ("Bass cut, before the steel: what it takes off at 100 Hz, as printed on the original");
        knob ("pl_mix", "sheet_small_jpg", 1207, 372, 92, "Mix: from the straight sound to the plate. In the middle, both at full");
        lamp ("sheet_comp_on_jpg", { 1028, 455, 50, 46 }, [this] { return on ("pl_comp"); }); lamp ("sheet_power_on_jpg", { 1182, 455, 50, 46 }, [this] { return on ("power"); }); lamp ("sheet_led_on_jpg", { 1111, 459, 38, 38 }, [this] { return on ("power"); });
        press ({ 1022, 450, 62, 62 }, "Compressor: a lamp that holds the drive when it gets loud, 2:1, so that the coil is not overloaded", [this] { toggle ("pl_comp"); });
        press ({ 1176, 450, 62, 62 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        needle = want();
    }
    void tick() override { BoxFace::tick(); if (const float to = want(); std::abs (to - needle) > 0.0005f) { needle += 0.35f * (to - needle); repaint (kMeter); } }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); const float a = degreesToRadians (-42.0f + 84.0f * needle); const Point<float> pivot { 1130.0f, 150.0f };
        Graphics::ScopedSaveState keep (g); g.reduceClipRegion (kMeter); const auto tip = [&] (float r, float dx) { return Point<float> (pivot.x + dx + r * std::sin (a), pivot.y + dx - r * std::cos (a)); };
        g.setColour (Colours::black.withAlpha (0.22f)); g.drawLine ({ tip (20, 1.6f), tip (84, 1.6f) }, 2.0f); g.setColour (Colour (0xffa01c14)); g.drawLine ({ tip (20, 0), tip (84, 0) }, 1.7f);
    }
private:
    inline static const Rectangle<int> kSteel { 96, 92, 768, 356 }, kMeter { 1050, 44, 160, 88 };
    float want() const { return on ("power") ? value ("pl_time") * 0.1f : 0.0f; }
    StepKnob bass; float needle = 0;
};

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
        case reverbs::cathedral: return std::make_unique<CathedralFace> (p);
        case reverbs::fog:      return std::make_unique<FogFace> (p);
        case reverbs::well:     return std::make_unique<WellFace> (p);
        case reverbs::sheet:    return std::make_unique<SheetFace> (p);
        case reverbs::slam:     return std::make_unique<SlamFace> (p);
        case reverbs::abyss:    return std::make_unique<AbyssFace> (p);
        case reverbs::baths:    return std::make_unique<BathsFace> (p);
        default:                return std::make_unique<RoomFace> (p);
    }
}
