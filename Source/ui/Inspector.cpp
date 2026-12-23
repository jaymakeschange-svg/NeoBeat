// NeoBeat 3.1 — the inspector, on the right of the glass: whatever is chosen, with its name, a picture of its sound, and
// four tabs. Sound, for a lane, is the thirteen knobs that stand over the board's gold wires; everything else (FX, Mod, the
// layer, a node, a mark, a zone) is a list of controls that scrolls where it needs to.
#include "UI.h"
#include "Blocks.h"

namespace ui
{
// ------------------------------------------------------------------ a panel that flows its widgets
class FlowPanel final : public juce::Component
{
public:
    explicit FlowPanel (Ctx& c) : ctx (c) {}
    static constexpr int kW = 256;

    void section (const juce::String& s) { closeRow(); rows.push_back ({ Row::Section, {}, s, 24 }); }
    void text (const juce::String& s)
    {
        closeRow();
        juce::AttributedString a; a.append (s, glass::sans (12.5f)); juce::TextLayout l; l.createLayout (a, (float) kW - 12.0f);
        rows.push_back ({ Row::Text, {}, s, (int) std::ceil (l.getHeight()) + 5 });
    }

    Knob& knob (const juce::String& label, float lo, float hi, float v, bool log, std::function<void (float)> set,
                const juce::String& dest = {}, std::function<juce::String (float)> fmt = {})
    {
        auto* k = own (new Knob (ctx, label, lo, hi, v, log));
        k->setValue (v);
        k->onChange = std::move (set);
        k->setDest (dest);
        if (fmt) k->toText = std::move (fmt);
        if (current.empty() || currentKind != Row::Knobs || current.size() >= 4) { closeRow(); currentKind = Row::Knobs; }
        current.push_back (k);
        return *k;
    }

    juce::ComboBox& combo (const juce::String& label, const juce::StringArray& items, int selected, std::function<void (int)> onPick)
    {
        closeRow();
        auto* c = own (new juce::ComboBox());
        c->addItemList (items, 1);
        c->setSelectedItemIndex (selected, juce::dontSendNotification);
        c->onChange = [c, onPick] { if (onPick) onPick (c->getSelectedItemIndex()); };
        rows.push_back ({ Row::Combo, { c }, label, 28 });
        return *c;
    }

    Pill& button (const juce::String& t, std::function<void()> fn, bool toggle = false, bool state = false)
    {
        auto* b = own (new Pill (t, toggle));
        b->setToggleState (state, juce::dontSendNotification);
        b->onClick = std::move (fn);
        // three short ones to a row, or as many as their words leave room for
        const int w = (int) std::ceil (nsui::textW (glass::sans (12.5f), glass::say (t))) + 26;
        if (currentKind != Row::Buttons || used + w > kW) { closeRow(); currentKind = Row::Buttons; }
        used += w; current.push_back (b);
        return *b;
    }

    void custom (juce::Component* c, int h) { closeRow(); own (c); rows.push_back ({ Row::Custom, { c }, {}, h }); }

    int contentHeight()
    {
        closeRow();
        int y = 4;
        for (auto& r : rows) y += r.h + 4;
        return y;
    }

    void resized() override
    {
        closeRow();
        int y = 4;
        const int w = kW;
        for (auto& r : rows)
        {
            r.y = y;
            if (r.kind == Row::Knobs)
            {
                const int kw = w / 4;
                int x = (w - kw * (int) r.items.size()) / 2;
                for (auto* c : r.items) { c->setBounds (x, y, kw, r.h); x += kw; }
            }
            else if (r.kind == Row::Buttons)
            {
                const int bw = (w - 8) / (int) r.items.size();
                int x = 4;
                for (auto* c : r.items) { c->setBounds (x, y + 1, bw - 4, r.h - 2); x += bw; }
            }
            else if (r.kind == Row::Combo) r.items[0]->setBounds (86, y + 1, w - 90, r.h - 2);
            else if (r.kind == Row::Custom) r.items[0]->setBounds (0, y, w, r.h);
            y += r.h + 4;
        }
    }

    // a heading in the middle of a line that turns down at both ends, as over the three rows of knobs
    static void heading (juce::Graphics& g, const juce::String& t, float x, float y, float w)
    {
        const auto f = glass::sans (12.0f); const float tw = std::min (w - 30.0f, nsui::textW (f, t)), side = (w - tw) * 0.5f - 10.0f;
        g.setColour (glass::line()); juce::Path p;
        for (float s : { 1.0f, -1.0f }) { const float a = s > 0.0f ? x : x + w; p.startNewSubPath (a + s * 0.5f, y + 15.0f); p.lineTo (a + s * 0.5f, y + 14.0f); p.quadraticTo (a + s * 0.5f, y + 8.5f, a + s * 6.0f, y + 8.5f); p.lineTo (a + s * side, y + 8.5f); }
        g.strokePath (p, juce::PathStrokeType (1.0f)); g.setColour (glass::ink (1)); g.setFont (f); g.drawText (t, juce::Rectangle<float> (x, y, w, 17.0f), juce::Justification::centred, true);
    }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        for (const auto& r : rows)
        {
            if (r.kind == Row::Section) heading (g, r.label, 4.0f, (float) r.y + 4.0f, (float) kW - 8.0f);
            if (r.kind == Row::Combo) { g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f)); g.drawFittedText (glass::say (r.label), 4, r.y, 80, r.h, juce::Justification::centredLeft, 1, 0.8f); }
            if (r.kind == Row::Text) { juce::AttributedString a; a.append (r.label, glass::sans (12.5f), glass::ink (1)); a.draw (g, juce::Rectangle<float> (6.0f, (float) r.y, (float) kW - 12.0f, (float) r.h)); }
        }
    }

private:
    struct Row { enum Kind { Section, Text, Knobs, Combo, Buttons, Custom } kind; std::vector<juce::Component*> items; juce::String label; int h; int y = 0; };
    template <class T> T* own (T* c) { owned.add (c); addAndMakeVisible (c); return c; }
    void closeRow()
    {
        used = 0; if (current.empty()) return;
        rows.push_back ({ currentKind, current, {}, currentKind == Row::Knobs ? 90 : 28 });
        current.clear();
    }
    Ctx& ctx;
    juce::OwnedArray<juce::Component> owned;
    std::vector<Row> rows;
    std::vector<juce::Component*> current;
    Row::Kind currentKind = Row::Knobs;
    int used = 0;
};

// one route: what moves what, how far, and off
class RouteRow final : public juce::Component
{
public:
    RouteRow (Ctx& c, int i) : ctx (c), index (i)
    {
        const auto& r = ctx.P().mod.routes[(size_t) i];
        slider.setSliderStyle (juce::Slider::LinearHorizontal); slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange (-100, 100, 1); slider.setValue (r.depth * 100, juce::dontSendNotification);
        slider.setColour (juce::Slider::trackColourId, C::mod (r.src));
        slider.onValueChange = [this] { auto& rs = ctx.P().mod.routes; if (index < (int) rs.size()) { rs[(size_t) index].depth = (float) slider.getValue() / 100.0f; ctx.changed (false); repaint(); } };
        addAndMakeVisible (slider);
        remove.onClick = [this] { auto& rs = ctx.P().mod.routes; if (index < (int) rs.size()) { rs.erase (rs.begin() + index); ctx.changed(); } };
        remove.setTooltip ("Take this source off that knob");
        addAndMakeVisible (remove); glass::bare (remove);
    }
    void resized() override { slider.setBounds (20, 20, getWidth() - 70, 20); remove.setBounds (getWidth() - 22, 1, 20, 20); }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto& rs = ctx.P().mod.routes;
        if (index >= (int) rs.size()) return;
        const auto& r = rs[(size_t) index];
        g.setColour (C::mod (r.src)); g.fillEllipse (7.0f, 7.0f, 7.0f, 7.0f);
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
        g.drawFittedText (glass::say (nb::modSrcName (r.src)) + " on " + destLabel (r.dest), 22, 1, getWidth() - 46, 19, juce::Justification::centredLeft, 1, 0.8f);
        g.drawText (juce::String (juce::roundToInt (r.depth * 100)) + "%", getWidth() - 48, 20, 44, 20, juce::Justification::centredRight);
    }
private:
    Ctx& ctx;
    int index;
    juce::Slider slider;
    Pill remove { "X" };
};

// ------------------------------------------------------------------ a lane's sound, drawn as it is struck
class WaveView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveView (Ctx& c) : ctx (c) { setTooltip ("This lane's sound as the knobs shape it. Click to hear it"); }
    int lane = 0;
    void redraw() { made = 0.0f; repaint(); }
    void tick()
    {
        const auto* s = ctx.shapes->of (ctx.firstDrums() ? 0 : ctx.drums, lane); if (s != seen) redraw();
        const float a = std::min (1.0f, ctx.laneLight[(size_t) lane]); if (std::abs (a - lit) > 0.03f || (a < 0.03f && lit != 0.0f)) { lit = a < 0.03f ? 0.0f : a; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor(); seen = ctx.shapes->of (ctx.firstDrums() ? 0 : ctx.drums, lane);
        if (scale != made)
        {
            made = scale; const int w = juce::roundToInt ((float) getWidth() * scale), h = juce::roundToInt ((float) getHeight() * scale), li = nb::drumsLayer (ctx.firstDrums() ? 0 : ctx.drums); const bool dark = glass::darkInk();
            pic = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true); hot = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
            if (seen != nullptr && seen->seconds > 0.0f)
            {
                // the whole of it from edge to edge; anything longer than two seconds by its first two
                const float pps = (float) w / juce::jlimit (0.12f, 2.0f, seen->seconds + 0.02f);
                const auto ink = dark ? glass::tint (li).interpolatedWith (juce::Colour (0xff101513), 0.5f) : glass::lamp (li).interpolatedWith (juce::Colour (0xfffafdfb), 0.5f);
                Blocks a (w, 7), b (w, 7); a.add (*seen, 0.0f, pps, (float) w, 1.0f, 13.0f * scale, ink, 0.62f, 0.13f, false); b.add (*seen, 0.0f, pps, (float) w, 1.0f, 13.0f * scale, dark ? juce::Colours::black : juce::Colours::white, 1.0f, 0.34f, false);
                juce::Image::BitmapData p (pic, juce::Image::BitmapData::readWrite), q (hot, juce::Image::BitmapData::readWrite); a.draw (p, (float) h * 0.5f, 5.4f * scale, scale); b.draw (q, (float) h * 0.5f, 5.4f * scale, scale);
            }
        }
        const auto back = juce::AffineTransform::scale (1.0f / made); g.setOpacity (1.0f); g.drawImageTransformed (pic, back);
        if (lit > 0.02f) { g.setOpacity (lit * 0.85f); g.drawImageTransformed (hot, back); }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) { ctx.audition (lane, 0.9f); ctx.light (lane, 0.9f); } }
private:
    Ctx& ctx;
    const Shape* seen = nullptr;
    juce::Image pic, hot;
    float made = 0.0f, lit = 0.0f;
};

// ------------------------------------------------------------------ the Sound tab of a lane
// Its thirteen knobs, over the gold wires that run to them. The first eight shape the sound. The five under them are the
// lane's own effects (the lane-effect rule, 18 Dec 2026): each is off until it is switched on - by its name, or by
// turning it - so a sound never carries an effect that no control shows. A light in the middle of the cap says it is on,
// and one that is off keeps its amount for when it is switched on again.
class SoundPanel final : public juce::Component
{
public:
    explicit SoundPanel (Ctx& c) : ctx (c), bands (c)
    {
        static const char* label[] = { "Tune", "Decay", "Tone", "Drive", "Evolve", "Pan", "Level", "Width" };
        for (int i = 0; i < 8; ++i) addAndMakeVisible (shape.add (new Knob (ctx, label[i], 0.0f, 1.0f, 0.0f)));
        static const char* fx[] = { "Hollow", "Body", "Fat", "Space", "Transient" };
        static const char* tip[] = {
            "Plays the sound inside a hollow, ringing body, as if it were struck inside a tube. The amount is how much of the sound goes in.",
            "A ringing body under the hit, tuned to the sound, like the shell of a drum.",
            "Pushes the sound into soft clipping just after it starts, so it sounds thicker and louder.",
            "A short room around the sound. A built-in sound that has a room of its own plays it only while this is on.",
            "Shapes the start of every hit on this lane: up makes the attack sharper, down makes it softer. It works on all the lane plays, its inserts and windows included." };
        for (int i = 0; i < 5; ++i)
        {
            auto* k = effect.add (new Knob (ctx, fx[i], i == 4 ? -1.0f : 0.0f, 1.0f, 0.0f)); addAndMakeVisible (k);
            k->setTooltip (juce::String (tip[i]) + " Click its name to switch it on or off; turning it switches it on.");
        }
        shape[6]->setTooltip ("Up to +24 dB, so a quiet recording can sit beside the stock sounds");
        shape[7]->setTooltip ("Stereo: 0 is mono, 100 % is the sound as it is, 200 % is wide (the widening disappears in mono, it never thins the sound)");
        addAndMakeVisible (bands); bands.size = 13.0f;
        bands.text = [this] { const float v = ctx.lane (lane, "bands"); return v < 0.005f ? juce::String ("Bands") : "Bands " + juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
        bands.setTooltip ("How much of this lane goes through Bands, the spectral delay (open it in the FX room). Drag up or down. "
                          "At full the lane sounds as Bands is set: its own sound at the Dry level, the bank over it at Wet. At 0 it is untouched.");
        for (auto* b : { &place, &choke, &sample }) { addAndMakeVisible (b); glass::bare (*b); b->getProperties().set ("menu", true); }
        sample.getProperties().set ("strong", true);
        place.setTooltip ("Puts the sound in one of MaterialLab's rooms, at that room's distance and width. None leaves it where it is.");
        choke.setTooltip ("Lanes in the same choke group cut each other off, as an open hat and a closed one do");
        place.onClick = [this] { placeMenu(); }; choke.onClick = [this] { chokeMenu(); };
        sample.onClick = [this] { if (ctx.laneUsesSample (lane)) laneMenu (ctx, lane); else loadSampleOnto (ctx, lane); };
    }
    // the lane it shows: its knobs are tied to Ableton's parameters on the first Drums layer, to the project on the others
    void show (int d, int p)
    {
        const bool again = d != drums || p != lane; drums = d; lane = p; if (again || ! bound) bind();
        sync();
    }
    void sync()
    {
        const auto& lt = ctx.proc.laneTone (drums, lane);
        for (int i = 0; i < 8; ++i) { if (drums == 0) shape[i]->syncFromParam(); else shape[i]->setValue (ctx.lane (lane, id (i))); }
        // what Body, Fat and Space start at when switched on: the lane's own amount, or else its sound's
        nb::CharacterSpec own = nb::sampleCharacter();
        if (! ctx.laneUsesSample (lane)) { const int s = NeoBeatProcessor::whole (ctx.lane (lane, "sound")); const auto& sounds = ctx.proc.library().sounds; if (s >= 0 && s < (int) sounds.size()) own = sounds[(size_t) s].character; }
        const bool on[] = { lt.hollowOn, lt.bodyOn, lt.fatOn, lt.spaceOn, lt.transientOn }; const float v[] = { ctx.lane (lane, "hollow"), lt.body >= 0.0f ? lt.body : own.body, lt.fat >= 0.0f ? lt.fat : own.fat, lt.space >= 0.0f ? lt.space : own.space, lt.transient };
        for (int i = 0; i < 5; ++i) { effect[i]->setSwitch (on[i]); if (i == 0 && drums == 0) effect[0]->syncFromParam(); else effect[i]->setValue (v[i]); }
        bands.setVisible (drums == 0); bands.strong = drums == 0 && ctx.lane (lane, "bands") > 0.005f; bands.tick();
        auto word = [this] (Pill& b, const juce::String& t, bool set) { if (b.getButtonText() == t && (bool) b.getProperties()["strong"] == set) return; b.getProperties().set ("strong", set); b.setButtonText (t); resized(); b.repaint(); };
        word (place, lt.place >= 0 && lt.place < nb::kNumPlaces ? juce::String (nb::placePreset (lt.place).name) : juce::String ("Place"), lt.place >= 0);
        const int c = NeoBeatProcessor::whole (ctx.lane (lane, "choke")); word (choke, c > 0 ? "Choke " + juce::String (c) : juce::String ("Choke"), c > 0);
        // (a room with a long name, or a choke group, takes the room of a word here; measured only when one of them changes)
        if (const auto now = place.getButtonText() + "|" + choke.getButtonText() + (drums == 0 ? "|" : ""); now != fitted)
        {
            fitted = now;
            const auto f = glass::sans (13.0f);
            tight = (drums == 0 ? nsui::textW (f, "Bands 100%") : 0.0f) + nsui::textW (f, place.getButtonText()) + nsui::textW (f, choke.getButtonText()) + nsui::textW (f, "Load sample") > 222.0f;
        }
        word (sample, ctx.laneUsesSample (lane) || tight ? "Sample" : "Load sample", true);
    }
    // the knobs' places are the picture's (tools/glass/lay.py, KNOBS)
    void resized() override
    {
        const int ox = lay::inspector().getX() + getX(), oy = lay::inspector().getY() + getY();
        for (int i = 0; i < 8; ++i) shape[i]->setBounds (1144 + 64 * (i % 4) - 32 - ox, (i < 4 ? 290 : 418) - oy, 64, 88);
        for (int i = 0; i < 5; ++i) effect[i]->setBounds (1138 + 51 * i - 26 - oy + oy - ox, 546 - oy, 53, 74);
        const auto f = glass::sans (13.0f); auto w = [&f] (const juce::String& t) { return (int) std::ceil (nsui::textW (f, t)); };
        const int y = 712 - oy, l = 1116 - ox, r = 1366 - ox; bands.setBounds (l, y, w ("Bands 100%") + 2, 22);
        const int sw = w (sample.getButtonText()) + 6; sample.setBounds (r - sw + 3, y, sw, 22);
        const int a = drums == 0 ? l + w ("Bands 100%") + 4 : l - 3, room = r - sw - a, pw = w (place.getButtonText()) + 8, cw = w (choke.getButtonText()) + 8, gap = std::max (0, (room - pw - cw) / 3);
        place.setBounds (a + (drums == 0 ? gap : 0), y, std::min (pw, room - cw), 22); choke.setBounds (a + (drums == 0 ? 2 : 1) * gap + pw, y, cw, 22);
    }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const int ox = lay::inspector().getX() + getX(), oy = lay::inspector().getY() + getY();
        FlowPanel::heading (g, "Shape", 1116.0f - (float) ox, 262.0f - (float) oy, 250.0f); FlowPanel::heading (g, "Space", 1116.0f - (float) ox, 390.0f - (float) oy, 250.0f); FlowPanel::heading (g, "Effects", 1116.0f - (float) ox, 518.0f - (float) oy, 250.0f);
    }

private:
    static const char* id (int i) { static const char* n[] = { "tune", "decay", "tone", "drive", "evolve", "pan", "level", "width" }; return n[i]; }
    juce::String fitted; bool tight = false;        // what the row under the knobs was measured for, and whether it is full
    juce::RangedAudioParameter* param (int p, const char* name) const { return dynamic_cast<juce::RangedAudioParameter*> (ctx.proc.apvts.getParameter (ctx.proc.paramId (p, name))); }
    static std::function<juce::String (float)> textOf (juce::RangedAudioParameter* prm)
    {
        return [prm] (float v) { return prm != nullptr ? prm->getText (prm->convertTo0to1 (v), 8) + (prm->getLabel().isEmpty() ? "" : " " + prm->getLabel()) : juce::String (v); };
    }
    // a lane knob of another Drums layer: only a lever can be put on it
    juce::String destOf (const char* macro) const { return (drums == 0 ? juce::String() : "drums" + juce::String (drums + 1) + "/") + "pad/" + juce::String (lane) + "/" + macro; }
    void bind()
    {
        bound = true; const int p = lane, d = drums;
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *shape[i]; const juce::String name (id (i)); auto* prm = param (d == 0 ? p : 0, id (i));          // the same ranges and wording on every layer: lane 1's parameters stand as the template
            k.attach (d == 0 ? prm : nullptr); k.toText = textOf (prm);
            if (d == 0) k.onChange = nullptr;
            else
            {
                const auto r = prm != nullptr ? prm->getNormalisableRange() : juce::NormalisableRange<float> (0.0f, 1.0f); k.setRange (r.start, r.end, false); k.setDefault (prm != nullptr ? prm->convertFrom0to1 (prm->getDefaultValue()) : 0.0f);
                k.onChange = [this, p, name] (float v) { ctx.setLane (p, name.toRawUTF8(), v); };
            }
            if (i == 1) k.setRange (0.25f, 4.0f, true);
            k.setDest (d > 0 && i == 7 ? juce::String() : destOf (id (i)));      // (the levers reach every Drums layer, but not its width)
        }
        auto lane_ = [this, p, d] () -> nb::LaneTone& { return ctx.proc.laneTone (d, p); };
        static bool nb::LaneTone::* const sw[] = { &nb::LaneTone::hollowOn, &nb::LaneTone::bodyOn, &nb::LaneTone::fatOn, &nb::LaneTone::spaceOn, &nb::LaneTone::transientOn };
        static float nb::LaneTone::* const amt[] = { nullptr, &nb::LaneTone::body, &nb::LaneTone::fat, &nb::LaneTone::space, &nb::LaneTone::transient };
        for (int i = 0; i < 5; ++i)
        {
            auto& k = *effect[i]; const auto s = sw[i]; const auto a = amt[i]; auto* prm = param (d == 0 ? p : 0, "hollow");
            k.onSwitch = [this, lane_, s] (bool on) { lane_().*s = on; ctx.changed (false); };
            k.attach (i == 0 && d == 0 ? prm : nullptr);
            if (i == 0) { k.toText = textOf (prm); k.onChange = d == 0 ? std::function<void (float)>() : [this, p] (float v) { ctx.setLane (p, "hollow", v); }; }
            else
            {
                k.onChange = [this, lane_, a] (float v) { lane_().*a = v; ctx.changed (false); };
                k.toText = [i] (float v) { const int q = juce::roundToInt (v * 100.0f); return (i == 4 && q > 0 ? "+" : "") + juce::String (q) + "%"; };
            }
            k.setDest (i == 0 ? destOf ("hollow") : i == 3 ? destOf ("space") : juce::String());       // the two a lever or a source can move
        }
        if (d == 0) if (auto* prm = param (p, "bands")) bands.attach (prm);
    }
    void placeMenu()
    {
        juce::PopupMenu m; const int now = ctx.proc.laneTone (drums, lane).place; m.addItem (1, "None", true, now < 0); m.addSeparator();
        for (int i = 0; i < nb::kNumPlaces; ++i) m.addItem (i + 2, nb::placePreset (i).name, true, i == now);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&place), [&c = ctx, d = drums, p = lane] (int r) { if (r <= 0) return; c.proc.laneTone (d, p).place = r - 2; c.changed(); c.commit(); });
    }
    void chokeMenu()
    {
        juce::PopupMenu m; const int now = NeoBeatProcessor::whole (ctx.lane (lane, "choke")); m.addItem (1, "None", true, now == 0);
        for (int i = 1; i <= 4; ++i) m.addItem (i + 1, "Group " + juce::String (i), true, now == i);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&choke), [&c = ctx, p = lane] (int r) { if (r <= 0) return; c.setLane (p, "choke", (float) (r - 1)); c.changed(); c.commit(); });
    }
    Ctx& ctx;
    juce::OwnedArray<Knob> shape, effect;
    DragText bands;
    Pill place { "Place" }, choke { "Choke" }, sample { "Load sample" };
    int drums = 0, lane = 0;
    bool bound = false;
};

// ------------------------------------------------------------------ the inspector
class Inspector final : public juce::Component, public Part
{
    // the name of what is chosen; a lane's opens the library's sounds
    struct Name final : public juce::Button
    {
        Name() : juce::Button ("name") { getProperties().set ("menu", true); }
        juce::String text; bool opens = false;
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            glass::stand (*this);
            auto f = glass::display (20.0f); const float w = nsui::textW (f, text), room = (float) getWidth() - (opens ? 16.0f : 0.0f); if (w > room) f = glass::display (std::max (14.0f, 20.0f * room / w));
            g.setFont (f); g.setColour (glass::ink (0)); g.drawText (text, getLocalBounds().withWidth ((int) room), juce::Justification::centredLeft, true);
            if (! opens) return;
            const float x = std::min (room, nsui::textW (f, text)) + 8.0f, y = (float) getHeight() * 0.5f + 1.5f; juce::Path p; p.startNewSubPath (x - 3.5f, y - 1.8f); p.lineTo (x, y + 1.8f); p.lineTo (x + 3.5f, y - 1.8f);
            g.setColour (glass::ink (over ? 0 : 1)); g.strokePath (p, juce::PathStrokeType (1.3f));
        }
    };
public:
    explicit Inspector (Ctx& c) : ctx (c), tabs ({ "SOUND", "FX", "MOD", "LAYER" }), wave (c), sound (c)
    {
        for (auto* c2 : std::initializer_list<juce::Component*> { &name, &mute, &wave, &tabs, &view, &sound }) addAndMakeVisible (c2);
        glass::bare (mute); mute.setClickingTogglesState (true); mute.setTooltip ("Mute this lane in the sequencer"); mute.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd96b5a));
        mute.onClick = [this] { ctx.setLane (laneShown, "mute", mute.getToggleState() ? 1.0f : 0.0f); ctx.changed (false); };
        name.onClick = [this] { if (name.opens) soundMenu (ctx, laneShown, &name); };
        tabs.onSelect = [this] (int i) { ctx.tab = i; refresh(); };
        view.setScrollBarsShown (true, false);
        view.setScrollBarThickness (9);
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Glass);
        g.setFont (glass::sans (13.0f)); g.setColour (glass::ink (1));
        g.drawText (note, juce::Rectangle<int> (150, 8, 110 - (laneShown >= 0 ? 20 : 0), 24), juce::Justification::centredRight, true);
        if (laneShown < 0) { juce::AttributedString a; a.append (lines, glass::sans (13.5f), glass::ink (1)); a.setLineSpacing (3.0f); a.draw (g, juce::Rectangle<float> (10.0f, 40.0f, 250.0f, 74.0f)); }
    }

    void resized() override
    {
        name.setBounds (10, 4, 172, 28); mute.setBounds (242, 8, 20, 24);
        wave.setBounds (10, 38, 250, 76);
        tabs.setBounds (10, 124, 248, 28);
        sound.setBounds (0, 160, getWidth(), getHeight() - 160);
        view.setBounds (4, 160, getWidth() - 4, getHeight() - 164);
        if (body) body->setSize (FlowPanel::kW, std::max (body->contentHeight(), view.getHeight()));
    }

    void refresh() override
    {
        tabs.setSelected (ctx.tab);
        const int scroll = view.getViewPositionY();
        laneShown = -1; name.opens = false; lines.clear();
        const bool knobs = ctx.tab == 0 && isLane();
        if (knobs)
        {
            laneHead (ctx.pad); sound.show (ctx.firstDrums() ? 0 : ctx.drums, ctx.pad);
            view.setViewedComponent (nullptr, false); body.reset();
        }
        else
        {
            auto panel = std::make_unique<FlowPanel> (ctx);
            build (*panel);
            view.setViewedComponent (nullptr, false);
            body = std::move (panel);
            body->setSize (FlowPanel::kW, std::max (body->contentHeight(), view.getHeight()));
            view.setViewedComponent (body.get(), false);
            view.setViewPosition (0, sameSel () ? scroll : 0);
        }
        sound.setVisible (knobs); view.setVisible (! knobs);
        if (knobs != ctx.wired) { ctx.wired = knobs; if (auto* p = getParentComponent()) p->repaint (getBounds().expanded (10)); }      // the wires behind the knobs come and go with them
        wave.setVisible (laneShown >= 0); mute.setVisible (laneShown >= 0); if (laneShown >= 0) { wave.lane = laneShown; wave.redraw(); mute.setToggleState (ctx.laneMuted (laneShown), juce::dontSendNotification); }
        name.setTooltip (name.opens ? "The sound on this lane. Click for the library's, by group; a sample is dropped on the lane's name, or loaded below" : juce::String());
        name.setBounds (10, 4, laneShown >= 0 ? 172 : 186, 28);
        lastSel = ctx.sel; lastTab = ctx.tab;
        name.repaint(); repaint();
    }
    void tick() override
    {
        if (laneShown < 0) return;
        wave.tick(); if (sound.isVisible()) sound.sync();
        if (const bool m = ctx.laneMuted (laneShown); m != mute.getToggleState()) mute.setToggleState (m, juce::dontSendNotification);
    }

private:
    bool sameSel() const { return lastSel == ctx.sel && lastTab == ctx.tab; }
    // nothing else is chosen, so the lane is
    bool isLane() const
    {
        const auto& P = ctx.proc.project; const auto& s = ctx.sel;
        if (s.kind == Sel::Cell && s.index >= 0 && s.index < (int) P.matrix.oneShot.cells.size()) return false;
        if (s.kind == Sel::Node || (s.kind == Sel::SampleOp && s.index >= 0 && s.index < (int) P.matrix.sample.ops.size()) || (s.kind == Sel::Mark && s.index >= 0 && s.index < (int) P.matrix.seq.marks.size())) return false;
        if (s.kind == Sel::Zone && s.index >= 0 && s.index < (int) P.keymap.zones.size()) return false;
        return ! (ctx.room == 1 && s.kind != Sel::Pad) && ctx.room != 2 && s.kind != Sel::Grid;
    }
    void head (const juce::String& title, const juce::String& right, const juce::String& what) { name.text = title; note = right; lines = what; }
    void laneHead (int p) { head (ctx.laneName (p), "Lane " + juce::String (p + 1), {}); laneShown = p; name.opens = true; }

    void build (FlowPanel& f)
    {
        auto& P = ctx.P();
        const auto& s = ctx.sel;
        if (ctx.tab == 3) { buildLayer (f); return; }
        if (s.kind == Sel::Cell && s.index >= 0 && s.index < (int) P.matrix.oneShot.cells.size()) { buildCell (f, s.index); return; }
        if (s.kind == Sel::Node) { buildNode (f, s.index / nb::Pattern::kMaxSteps, s.index % nb::Pattern::kMaxSteps); return; }
        if (s.kind == Sel::SampleOp && s.index >= 0 && s.index < (int) P.matrix.sample.ops.size()) { buildOp (f, s.index); return; }
        if (s.kind == Sel::Mark && s.index >= 0 && s.index < (int) P.matrix.seq.marks.size()) { buildMark (f, s.index); return; }
        if (s.kind == Sel::Zone && s.index >= 0 && s.index < (int) P.keymap.zones.size()) { buildZone (f, s.index); return; }
        if (ctx.room == 1 && s.kind != Sel::Pad) { buildMatrixView (f); return; }
        if (ctx.room == 2 || s.kind == Sel::Grid) { buildGrid (f); return; }
        buildPad (f, ctx.pad);
    }

    void routes (FlowPanel& f, const juce::String& prefix, const juce::String& prefix2 = {})
    {
        f.section ("What moves it");
        auto& rs = ctx.P().mod.routes;
        int n = 0;
        for (int i = 0; i < (int) rs.size(); ++i)
        {
            const juce::String d (rs[(size_t) i].dest);
            if (! d.startsWith (prefix) && (prefix2.isEmpty() || ! d.startsWith (prefix2))) continue;
            f.custom (new RouteRow (ctx, i), 42);
            ++n;
        }
        if (n == 0) f.text ("Nothing moves this yet. In the Mod room, drag a source onto one of its knobs here, or right-click a knob and add one.");
    }

    // knobs for an effect's settings; `get` returns the live CellFx (fetched again each time)
    void fxKnobs (FlowPanel& f, std::function<nb::CellFx*()> get, std::function<void()> openWindow)
    {
        auto* fx = get();
        if (fx == nullptr || fx->kind == nb::CellFx::None) return;
        auto ch = [this] { ctx.changed (false); };
        if (fx->kind == nb::CellFx::Library)
        {
            const auto& info = nb::matrixFxInfo()[(size_t) fx->fx];
            for (int k = 0; k < (int) info.params.size() && k < (int) fx->settings.p.size(); ++k)
            {
                const auto& q = info.params[(size_t) k];
                const bool lg = q.lo > 0.0f && q.hi / q.lo >= 50.0f;
                const juce::String unit (q.unit);
                f.knob (juce::String (q.name).toUpperCase(), q.lo, q.hi, fx->settings.p[(size_t) k], lg,
                        [get, k, ch] (float v) { if (auto* x = get()) if (k < (int) x->settings.p.size()) { x->settings.p[(size_t) k] = v; ch(); } }, {},
                        [unit] (float v) { return (std::fabs (v) >= 100 ? juce::String (juce::roundToInt (v)) : juce::String (v, std::fabs (v) < 10 ? 2 : 1)) + (unit.isEmpty() ? "" : " " + unit); });
            }
        }
        else if (fx->kind == nb::CellFx::FrictionStretchFx)
        {
            f.knob ("STRETCH", 1.0f, 64.0f, fx->stretch.stretch, true, [get, ch] (float v) { if (auto* x = get()) { x->stretch.stretch = v; ch(); } }, {}, [] (float v) { return "x" + juce::String (v, 1); });
            f.knob ("TEAR", 0, 1, fx->stretch.tear, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.tear = v; ch(); } });
            f.knob ("PEEL", 0, 1, fx->stretch.peel, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.peel = v; ch(); } });
            f.knob ("SCREECH", 100, 4000, fx->stretch.screechHz, true, [get, ch] (float v) { if (auto* x = get()) { x->stretch.screechHz = v; ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; });
            f.knob ("RUSH", -1, 1, fx->stretch.rush, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.rush = std::fabs (v) < 0.03f ? 0.0f : v; ch(); } }, {}, [] (float v) { return std::fabs (v) < 0.03f ? juce::String ("even") : juce::String (juce::roundToInt (v * 100)) + " %"; });
            f.knob ("PAN RAND", 0, 1, fx->stretch.panRandom, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.panRandom = v; ch(); } });
            f.knob ("DRIVE", 0, 1, fx->stretch.drive, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.drive = v; ch(); } });
            f.knob ("ROLL", 0, 1, fx->stretch.roll, false, [get, ch] (float v) { if (auto* x = get()) { x->stretch.roll = v; ch(); } });
            f.knob ("DECAY", 20, 4000, fx->stretch.decayMs, true, [get, ch] (float v) { if (auto* x = get()) { x->stretch.decayMs = v; ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; });
            if (openWindow) f.button ("FULL VIEW | FRICTION WINDOW", openWindow);
        }
        else if (fx->kind == nb::CellFx::BounceDelayFx)
        {
            f.knob ("BOUNCE", 0.3f, 0.95f, fx->bounce.bounciness, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.bounciness = v; ch(); } });
            f.knob ("CLIMB", -12, 12, fx->bounce.climb, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.climb = std::round (v); ch(); } }, {}, [] (float v) { const int s = juce::roundToInt (v); return s == 0 ? juce::String ("level") : (s > 0 ? "+" : "") + juce::String (s) + " st"; });
            f.knob ("SPEED", 0, 1, fx->bounce.speed, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.speed = v; ch(); } });
            f.knob ("PAN RAND", 0, 1, fx->bounce.panRandom, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.panRandom = v; ch(); } });
            f.knob ("NEAR", 0.3f, 30, fx->bounce.distStart, true, [get, ch] (float v) { if (auto* x = get()) { x->bounce.distStart = v; ch(); } }, {}, [] (float v) { return juce::String (v, 1) + " m"; });
            f.knob ("FAR", 0.3f, 40, fx->bounce.distEnd, true, [get, ch] (float v) { if (auto* x = get()) { x->bounce.distEnd = v; ch(); } }, {}, [] (float v) { return juce::String (v, 1) + " m"; });
            f.knob ("ROOM", 0, 1, fx->bounce.space, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.space = v; ch(); } });
            f.knob ("SURFACE", 0, (float) nb::BounceSurface::kKinds - 1.0f, (float) fx->bounce.surface, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.surface = juce::roundToInt (v); ch(); } }, {}, [] (float v) { return juce::String (nb::BounceSurface::nameOf (juce::roundToInt (v))); });
            f.knob ("RING", 0, 1, fx->bounce.ring, false, [get, ch] (float v) { if (auto* x = get()) { x->bounce.ring = v; ch(); } });
            if (openWindow) f.button ("FULL VIEW | BOUNCE WINDOW", openWindow);
        }
    }

    // ---------------------------------------------------------------- a lane: its FX and Mod tabs (Sound is SoundPanel)
    void buildPad (FlowPanel& f, int p)
    {
        laneHead (p);
        const juce::String dp = "pad/" + juce::String (p) + "/";
        if (! ctx.firstDrums())
        {   // a lane of a later Drums layer (step 4): its inserts, windows, Bands and modulation stay with the first for now
            f.text ("Inserts, windows, Bands and modulation work on the first Drums layer's lanes. On this layer every lane has "
                    "its sound knobs and its effects, in the Sound tab, and the levers reach them.");
            return;
        }
        if (ctx.tab == 1)
        {
            f.section ("On every hit");
            f.text ("A hit goes through its node's effect, these inserts, the windows, then the mix. They all run live: turn a knob and hear it now.");
            juce::StringArray items { "None" }; items.addArray (fxMenuNames());
            for (int i = 0; i < nb::kNumInserts; ++i)
            {
                auto get = [this, p, i] () -> nb::CellFx* { return &ctx.P().padFx[(size_t) p].inserts[(size_t) i]; };
                f.combo ("INSERT " + juce::String (i + 1), items, fxIndex (*get()) + 1, [this, p, i] (int sel)
                {
                    ctx.P().padFx[(size_t) p].inserts[(size_t) i] = sel <= 0 ? nb::CellFx() : fxFromIndex (sel - 1);
                    ctx.changed();
                });
                fxKnobs (f, get, [this, p, i] { ctx.openEffect ({ Ctx::WinHome::Insert, p * nb::kNumInserts + i }); });
            }
            f.section ("Windows listening to it");
            auto& P = ctx.P();
            int n = 0;
            for (int s = 0; s < nb::kNumSlots; ++s)
                for (int w = 0; w < 2; ++w)
                {
                    const bool fs = w == 0;
                    const bool on = fs ? P.fs[(size_t) s].on : P.bd[(size_t) s].on;
                    const auto src = fs ? P.fs[(size_t) s].src : P.bd[(size_t) s].src;
                    if (! on || src.kind != nb::SourceKind::Pad || src.index != p) continue;
                    ++n;
                    f.knob ((fs ? "FRICTION " : "BOUNCE ") + juce::String (s + 1), 0, 1.5f, fs ? P.fs[(size_t) s].level : P.bd[(size_t) s].level, false,
                            [this, fs, s] (float v) { (fs ? ctx.P().fs[(size_t) s].level : ctx.P().bd[(size_t) s].level) = v; ctx.changed (false); });
                }
            if (n == 0) f.text ("None yet. Send this lane to a window and its hits feed it too.");
            f.button ("SEND TO FRICTION", [this, p] { assign (true, p); });
            f.button ("SEND TO BOUNCE", [this, p] { assign (false, p); });
        }
        else
        {
            routes (f, dp, "pad/*/");
            f.section ("Its algorithm");
            auto& a = ctx.P().mod.algos[(size_t) p];
            juce::StringArray types; for (int t = 0; t <= 5; ++t) types.add (nb::padAlgoName (t));
            f.combo ("TYPE", types, a.type, [this, p] (int t) { ctx.P().mod.algos[(size_t) p].type = t; ctx.changed(); });
            if (a.type > 0)
            {
                f.knob ("AMOUNT", 0, 1, a.amount, false, [this, p] (float v) { ctx.P().mod.algos[(size_t) p].amount = v; ctx.changed (false); });
                f.knob ("MIX", 0, 1, a.mix, false, [this, p] (float v) { ctx.P().mod.algos[(size_t) p].mix = v; ctx.changed (false); });
                f.knob ("BY SOURCE", -1, 1, a.srcDepth, false, [this, p] (float v) { ctx.P().mod.algos[(size_t) p].srcDepth = v; ctx.changed (false); });
                juce::StringArray srcs; for (int s = 0; s < nb::kDockSources; ++s) srcs.add (nb::modSrcName ((nb::ModSrc) s));
                f.combo ("SOURCE", srcs, (int) a.src, [this, p] (int s) { ctx.P().mod.algos[(size_t) p].src = (nb::ModSrc) s; ctx.changed (false); });
            }
            juce::StringArray pres { "Presets..." };
            for (const auto& ap : nb::algoPresets()) pres.add (ap.name);
            if (! nb::kTester) f.combo ("PRESET", pres, 0, [this, p] (int i) { if (i > 0) { ctx.P().mod.algos[(size_t) p] = nb::algoPresets()[(size_t) i - 1].algo; ctx.changed(); } });
        }
    }

    void assign (bool fs, int p)
    {
        auto& P = ctx.P();
        int free = -1;
        for (int s = 0; s < nb::kNumSlots && free < 0; ++s) if (! (fs ? P.fs[(size_t) s].on : P.bd[(size_t) s].on)) free = s;
        if (free < 0) free = 0;
        if (fs) { P.fs[(size_t) free].on = true; P.fs[(size_t) free].src = { nb::SourceKind::Pad, p }; }
        else { P.bd[(size_t) free].on = true; P.bd[(size_t) free].src = { nb::SourceKind::Pad, p }; }
        ctx.proc.projectChanged();
        ctx.openWindow (fs, free);
    }

    // ---------------------------------------------------------------- a node that is sent to an effect
    void buildCell (FlowPanel& f, int i)
    {
        auto& c = ctx.P().matrix.oneShot.cells[(size_t) i];
        const juce::String sceneName = juce::String::charToString ((juce::juce_wchar) ('A' + c.scene));
        head (fxName (c.fx), "Lane " + juce::String (c.pad + 1), {}); laneShown = c.pad;
        f.text ("The hit on step " + juce::String (c.step / 16 + 1) + "." + juce::String (c.step % 16 + 1) + " of scene " + sceneName + ", and the effect it is sent to.");
        auto get = [this, i] () -> nb::CellFx* { auto& cs = ctx.P().matrix.oneShot.cells; return i < (int) cs.size() ? &cs[(size_t) i].fx : nullptr; };
        if (ctx.tab == 2) { routes (f, "cell/" + juce::String (i) + "/"); return; }
        juce::StringArray items { "Init (no effect)" }; items.addArray (fxMenuNames());
        const int lane = c.pad, step = c.step;
        f.combo ("SEND NODE TO", items, fxIndex (c.fx) + 1, [this, lane, step] (int sel) { sendNode (ctx, lane, step, sel - 1); });
        const auto mc = nb::mainControl (c.fx);
        auto& h = f.knob ("HEIGHT", 0, 1, c.height, false, [this, i] (float v) { auto& cs = ctx.P().matrix.oneShot.cells; if (i < (int) cs.size()) { cs[(size_t) i].height = v; ctx.changed (false); } },
                          "cell/" + juce::String (i) + "/main", [mc] (float v) { return juce::String (mc.valueAt (v), mc.hi > 50 ? 0 : 2); });
        h.setMain (true);
        h.setTooltip ("Height sets the main control: " + juce::String (mc.name));
        f.knob ("REACH", 1, 64, (float) c.span, false, [this, i] (float v) { auto& cs = ctx.P().matrix.oneShot.cells; if (i < (int) cs.size()) { cs[(size_t) i].span = juce::roundToInt (v); ctx.changed (false); } }, {},
                [] (float v) { return juce::String (juce::roundToInt (v)) + " steps"; });
        f.text ("Live: every knob here is heard as you turn it, also on a hit that is still ringing. Height is " + juce::String (mc.name) + "; Reach is how far the effect rings past the hit.");
        f.section ("Settings");
        fxKnobs (f, get, [this, i] { ctx.openEffect ({ Ctx::WinHome::Cell, i }); });
        f.button ("PLAY THE HIT", [this, i] { auto& cs = ctx.P().matrix.oneShot.cells; if (i < (int) cs.size()) ctx.proc.audition (cs[(size_t) i].pad, 0.9f); });
        f.button ("BACK TO INIT", [this, lane, step] { sendNode (ctx, lane, step, -1); });
    }

    // ---------------------------------------------------------------- a node as it starts: Init (no effect)
    void buildNode (FlowPanel& f, int lane, int step)
    {
        const auto st = ctx.pat().get (lane, step);
        const juce::String sceneName = juce::String::charToString ((juce::juce_wchar) ('A' + ctx.scene()));
        head (ctx.laneName (lane), "Lane " + juce::String (lane + 1), {}); laneShown = lane;
        f.text ("The hit on step " + juce::String (step / 16 + 1) + "." + juce::String (step % 16 + 1) + " of scene " + sceneName + (st.vel == 0 ? ": empty." : "."));
        if (ctx.tab == 2) { f.text ("Send the node to an effect first: its main control is then something the Mod room's sources can move."); return; }
        if (ctx.firstDrums())
        {
            juce::StringArray items { "Init (no effect)" }; items.addArray (fxMenuNames());
            f.combo ("SEND NODE TO", items, 0, [this, lane, step] (int sel) { if (sel > 0) sendNode (ctx, lane, step, sel - 1); });
            f.text ("Init: this node plays its lane's sound as it is. Send it to an effect and that effect is on this one hit only.");
        }
        else f.text ("Effects on single hits work on the first Drums layer. Here a node is its hit: velocity, nudge and roll.");
        f.section ("The hit");
        auto setStep = [this, lane, step] (std::function<void (nb::Step&)> fn) { auto s2 = ctx.pat().get (lane, step); fn (s2); ctx.pat().set (lane, step, s2); };
        f.knob ("VELOCITY", 0, 127, (float) st.vel, false, [setStep] (float v) { setStep ([v] (nb::Step& x) { x.vel = (uint8_t) juce::roundToInt (v); }); }, {}, [] (float v) { return juce::roundToInt (v) == 0 ? juce::String ("off") : juce::String (juce::roundToInt (v)); });
        f.knob ("NUDGE", -50, 50, (float) st.nudge, false, [setStep] (float v) { setStep ([v] (nb::Step& x) { x.nudge = (int8_t) juce::roundToInt (v); }); }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; });
        f.combo ("ROLL", { "Single hit", "Ratchet x2", "Ratchet x3", "Ratchet x4", "Triplet roll (two steps)" }, st.roll == 0 ? 0 : st.roll - 1,
                 [setStep] (int i) { setStep ([i] (nb::Step& x) { x.roll = (uint8_t) (i == 0 ? 0 : i + 1); if (x.vel == 0) x.vel = 96; }); });
        f.button ("PLAY THE HIT", [this, lane] { ctx.audition (lane, 0.9f); });
        f.button ("COPY", [this, lane, step] { copyNode (ctx, lane, step); });
        f.button ("PASTE", [this, lane, step] { pasteNode (ctx, lane, step); if (ctx.refreshAll) ctx.refreshAll(); });
    }

    // ---------------------------------------------------------------- a Sample view box
    void buildOp (FlowPanel& f, int i)
    {
        auto& o = ctx.P().matrix.sample.ops[(size_t) i];
        const float lo = std::min (o.fLo, o.fHi), hi = std::max (o.fLo, o.fHi);
        const float height = juce::jlimit (0.0f, 1.0f, std::log2 (hi / std::max (20.0f, lo)) / std::log2 (16000.0f / 30.0f));
        const auto mc = nb::mainControl (o.fx);
        head (fxName (o.fx), "Box " + juce::String (i + 1), "Slices " + juce::String (std::min (o.c0, o.c1) + 1) + " to " + juce::String (std::max (o.c0, o.c1)) + "\n" + juce::String (juce::roundToInt (lo)) + " to " + juce::String (juce::roundToInt (hi)) + " Hz");
        if (ctx.tab == 2) { routes (f, "sample/"); return; }
        auto get = [this, i] () -> nb::CellFx* { auto& os = ctx.P().matrix.sample.ops; return i < (int) os.size() ? &os[(size_t) i].fx : nullptr; };
        auto op = [this, i] () -> nb::SampleOp* { auto& os = ctx.P().matrix.sample.ops; return i < (int) os.size() ? &os[(size_t) i] : nullptr; };
        f.combo ("EFFECT", fxMenuNames(), fxIndex (o.fx), [this, op] (int sel) { if (auto* x = op()) { x->fx = fxFromIndex (sel); ctx.changed(); } });
        f.text ("The box's height (its band, in octaves) is the main control: " + juce::String (mc.name) + " = " + juce::String (mc.valueAt (height), mc.hi > 50 ? 0 : 2) + ". Taller boxes go further; the rest of the sound passes untouched.");
        f.knob ("BAND LOW", 20, 18000, lo, true, [this, op] (float v) { if (auto* x = op()) { x->fLo = v; ctx.changed (false); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; });
        f.knob ("BAND HIGH", 30, 20000, hi, true, [this, op] (float v) { if (auto* x = op()) { x->fHi = v; ctx.changed (false); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; });
        f.knob ("MIX", 0, 1, o.mix, false, [this, op] (float v) { if (auto* x = op()) { x->mix = v; ctx.changed (false); } });
        f.knob ("FROM", 0, 31, (float) std::min (o.c0, o.c1), false, [this, op] (float v) { if (auto* x = op()) { x->c0 = juce::roundToInt (v); if (x->c1 <= x->c0) x->c1 = x->c0 + 1; ctx.changed (false); } }, {}, [] (float v) { return "slice " + juce::String (juce::roundToInt (v) + 1); });
        f.knob ("TO", 1, 32, (float) std::max (o.c0, o.c1), false, [this, op] (float v) { if (auto* x = op()) { x->c1 = juce::roundToInt (v); if (x->c1 <= x->c0) x->c0 = x->c1 - 1; ctx.changed (false); } }, {}, [] (float v) { return "slice " + juce::String (juce::roundToInt (v)); });
        f.section ("Settings");
        fxKnobs (f, get, nullptr);
        f.button ("DELETE BOX", [this, i] { auto& os = ctx.P().matrix.sample.ops; if (i < (int) os.size()) { os.erase (os.begin() + i); ctx.select ({ Sel::None, 0 }); ctx.changed(); } });
    }

    // ---------------------------------------------------------------- a drawn mark
    void buildMark (FlowPanel& f, int i)
    {
        auto& P = ctx.P().matrix.seq;
        auto& m = P.marks[(size_t) i];
        const char* types[] = { "Dot", "Dash", "Warble", "Tick", "Spray" };
        head (types[(int) m.type], "Mark " + juce::String (i + 1), noteName (nb::rowNote (P, m.row)) + ", from step " + juce::String (m.start + 1, 1) + "\n" + juce::String (m.length, 1) + " steps long");
        if (ctx.tab == 2) { routes (f, "seq/"); return; }
        auto mk = [this, i] () -> nb::Mark* { auto& ms = ctx.P().matrix.seq.marks; return i < (int) ms.size() ? &ms[(size_t) i] : nullptr; };
        f.combo ("TYPE", { "Dot (sparkle)", "Dash (drone)", "Warble", "Tick", "Spray (grain cloud)" }, (int) m.type, [this, mk] (int t) { if (auto* x = mk()) { x->type = (nb::MarkType) t; ctx.changed(); } });
        auto ch = [this] { ctx.changed (false); };
        f.knob ("INTENSITY", 0, 1, m.intensity, false, [mk, ch] (float v) { if (auto* x = mk()) { x->intensity = v; ch(); } });
        f.knob ("INERTIA", 0, 0.5f, m.inertia, false, [mk, ch] (float v) { if (auto* x = mk()) { x->inertia = v; ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v * 1000)) + " ms"; });
        f.knob ("LEVEL", 0, 1, m.level, false, [mk, ch] (float v) { if (auto* x = mk()) { x->level = v; ch(); } });
        f.knob ("PAN", -1, 1, m.pan, false, [mk, ch] (float v) { if (auto* x = mk()) { x->pan = v; ch(); } });
        f.knob ("DEPTH", 0, 200, m.depth, false, [mk, ch] (float v) { if (auto* x = mk()) { x->depth = v; ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " ct"; });
        f.knob ("RATE", 0.1f, 20, m.rate, true, [mk, ch] (float v) { if (auto* x = mk()) { x->rate = v; ch(); } }, {}, [] (float v) { return juce::String (v, 1) + " Hz"; });
        f.knob ("LENGTH", 0.25f, 64, m.length, true, [mk, ch] (float v) { if (auto* x = mk()) { x->length = v; ch(); } }, {}, [] (float v) { return juce::String (v, 2) + " st"; });
        f.knob ("ROW", 0, (float) nb::SeqPreset::kRows - 1, (float) m.row, false, [this, mk, ch] (float v) { if (auto* x = mk()) { x->row = juce::roundToInt (v); ch(); } }, {},
                [this] (float v) { return noteName (nb::rowNote (ctx.P().matrix.seq, juce::roundToInt (v))); });
        f.button ("DELETE MARK", [this, i] { auto& ms = ctx.P().matrix.seq.marks; if (i < (int) ms.size()) { ms.erase (ms.begin() + i); ctx.select ({ Sel::None, 0 }); ctx.changed(); } });
    }

    // ---------------------------------------------------------------- a Matrixxxer view (nothing selected)
    void buildMatrixView (FlowPanel& f)
    {
        auto& M = ctx.P().matrix;
        const int v = M.view;
        if (v == 0)
        {
            auto& S = M.seq;
            head ("Draw", juce::String (S.marks.size()) + " marks", juce::String (S.name) + "\n" + juce::String (nb::scaleNames()[(size_t) S.scale]) + ", " + juce::String (S.bars) + (S.bars == 1 ? " bar" : " bars"));
            if (ctx.tab == 2) { routes (f, "seq/"); return; }
            f.combo ("ENGINE", { "ADD | additive partials", "FM | two operators", "FFT | harmonic bands of noise", "SMP | grains of a pad" }, (int) S.engine,
                     [this] (int i) { ctx.P().matrix.seq.engine = (nb::MarkEngine) i; ctx.changed(); });
            juce::StringArray sc; for (const auto& s : nb::scaleNames()) sc.add (s);
            f.combo ("SCALE", sc, S.scale, [this] (int i) { ctx.P().matrix.seq.scale = i; ctx.changed(); });
            f.combo ("ROOT", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, S.root, [this] (int i) { ctx.P().matrix.seq.root = i; ctx.changed(); });
            f.combo ("DIVISION", { "1/16 (swung)", "1/16 triplets", "1/8 triplets", "1/32" }, S.grid, [this] (int i) { ctx.P().matrix.seq.grid = i; ctx.changed(); });
            auto ch = [this] { ctx.changed (false); };
            f.knob ("BARS", 1, 32, (float) S.bars, false, [this, ch] (float x) { ctx.P().matrix.seq.bars = juce::roundToInt (x); ch(); }, {}, [] (float x) { return juce::String (juce::roundToInt (x)); });
            f.knob ("OCTAVE", 1, 6, (float) S.baseOctave, false, [this, ch] (float x) { ctx.P().matrix.seq.baseOctave = juce::roundToInt (x); ch(); }, {}, [] (float x) { return "C" + juce::String (juce::roundToInt (x) - 2); });
            f.knob ("LEVEL", 0, 1, S.level, false, [this, ch] (float x) { ctx.P().matrix.seq.level = x; ch(); }, "seq/level");
            auto& pan = f.knob ("PAN MOD", -1, 1, 0, false, nullptr, "seq/pan"); pan.setTooltip ("A mod destination: drop a source here to move every mark's pan");
            auto& pit = f.knob ("PITCH MOD", -1, 1, 0, false, nullptr, "seq/pitch"); pit.setTooltip ("A mod destination: drop a source here to bend every mark");
            if (S.engine == nb::MarkEngine::Smp)
            {
                f.knob ("GRAIN", 5, 200, S.grainMs, true, [this, ch] (float x) { ctx.P().matrix.seq.grainMs = x; ch(); }, {}, [] (float x) { return juce::String (juce::roundToInt (x)) + " ms"; });
                f.knob ("SPRAY", 0, 1, S.spray, false, [this, ch] (float x) { ctx.P().matrix.seq.spray = x; ch(); });
                juce::StringArray padsList; for (int p = 0; p < 16; ++p) padsList.add ("Lane " + juce::String (p + 1) + " | " + ctx.proc.padName (p));
                f.combo ("GRAINS OF", padsList, std::max (0, S.samplePad), [this] (int i) { ctx.P().matrix.seq.samplePad = i; ctx.changed(); });
            }
            f.button (S.mirror ? "MIRROR MAIN RHYTHM: ON" : "MIRROR MAIN RHYTHM", [this] { auto& s2 = ctx.P().matrix.seq; s2.mirror = ! s2.mirror; ctx.changed(); }, true, S.mirror);
            f.button (M.seqOn ? "VIEW ON" : "VIEW OFF", [this] { ctx.P().matrix.seqOn = ! ctx.P().matrix.seqOn; ctx.changed(); }, true, M.seqOn);
            f.text ("Pick a brush and draw on the canvas: click for dots and ticks, drag for dashes, warbles and sprays. Click a mark to edit it here.");
        }
        else if (v == 1)
        {
            head ("One Shot", juce::String (M.oneShot.cells.size()) + " sent", juce::String (M.oneShot.name) + "\nSingle hits, each with an effect of its own");
            if (ctx.tab == 2) { routes (f, "cell/"); return; }
            f.button (M.oneShotOn ? "VIEW ON" : "VIEW OFF", [this] { ctx.P().matrix.oneShotOn = ! ctx.P().matrix.oneShotOn; ctx.changed(); }, true, M.oneShotOn);
            f.button ("ALL BACK TO INIT", [this] { ctx.P().matrix.oneShot.cells.clear(); ctx.changed(); });
            f.text ("Pick an effect in the brush, then click a node to send it there (or right-click any node: Send node to). Drag its right edge for its reach, drag it up or down for its height (the main control). Click it to edit it here.");
        }
        else
        {
            auto& S = M.sample;
            head ("Sample", juce::String (S.ops.size()) + (S.ops.size() == 1 ? " box" : " boxes"), juce::String (S.name) + "\nPlays on lane " + juce::String (S.pad + 1));
            if (ctx.tab == 2) { routes (f, "sample/"); return; }
            juce::StringArray padsList; for (int p = 0; p < 16; ++p) padsList.add ("Lane " + juce::String (p + 1) + " | " + ctx.proc.padName (p));
            f.combo ("PLAYS ON", padsList, S.pad, [this] (int i) { ctx.P().matrix.sample.pad = i; ctx.changed(); });
            f.text (S.file.empty() ? juce::String ("The sample is that lane's own hit. Load a file to mangle any sound instead.") : "The sample: " + juce::File (S.file).getFileName());
            f.button ("LOAD FILE", [this]
            {
                chooser = std::make_unique<juce::FileChooser> ("A sample to mangle", juce::File(), NeoBeatProcessor::kSoundFiles);
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult().existsAsFile() && ctx.proc.loadFile (fc.getResult())) { ctx.P().matrix.sample.file = fc.getResult().getFullPathName().toStdString(); ctx.changed(); }
                });
            });
            f.button ("USE THE LANE'S HIT", [this] { ctx.P().matrix.sample.file.clear(); ctx.changed(); });
            f.button (M.sampleOn ? "VIEW ON" : "VIEW OFF", [this] { ctx.P().matrix.sampleOn = ! ctx.P().matrix.sampleOn; ctx.changed(); }, true, M.sampleOn);
            f.button ("CLEAR BOXES", [this] { ctx.P().matrix.sample.ops.clear(); ctx.changed(); });
            f.text ("Drag on the spectrogram to draw a box: its time span and band are where the brush's effect acts. A taller box (a wider band) pushes the effect further.");
        }
    }

    // ---------------------------------------------------------------- Layermax
    // the LAYER tab: the layer the selection belongs to - its level, mute and solo, and what plays it
    void buildLayer (FlowPanel& f)
    {
        const int fromRoom[] = { nb::drumsLayer (ctx.firstDrums() ? 0 : ctx.drums), nb::kLayerMatrix, nb::kLayerGrid, nb::samplerLayer (ctx.sampler) };
        const int k = ctx.layer >= 0 ? ctx.layer : (ctx.room >= 0 && ctx.room < 4 ? fromRoom[ctx.room] : nb::kLayerDrums);
        auto& m = ctx.P().layerMix[(size_t) k];
        head (nb::layerName (k), "Layer", "Its level, and what plays it");
        f.section ("Its level");
        auto& lv = f.knob ("LEVEL", -60.0f, 12.0f, m.levelDb, false, [this, k] (float v) { ctx.P().layerMix[(size_t) k].levelDb = v; ctx.changed (false); });
        lv.toText = [] (float v) { return v <= -59.5f ? juce::String ("off") : juce::String (v, 1) + " dB"; };
        lv.setTooltip ("Everything this layer plays, louder or quieter. The same as the line along its plate.");
        f.button ("MUTE", [this, k] { auto& mm = ctx.P().layerMix[(size_t) k]; mm.mute = ! mm.mute; ctx.changed(); }, true, m.mute);
        f.button ("SOLO", [this, k] { auto& mm = ctx.P().layerMix[(size_t) k]; mm.solo = ! mm.solo; ctx.changed(); }, true, m.solo);
        // what plays it: the keys the key map gives it, and the range of keys, velocities and channel it listens to
        f.section ("What plays it");
        if (k == nb::kLayerMatrix)
        {
            f.text ("The sequencer's clock: the Draw view's marks play as the pattern runs. No key plays it, so it has no key range.");
            return;
        }
        int lo = 128, hi = -1, zones = 0;
        for (const auto& z : ctx.P().keymap.zones)
        {
            if (nb::zoneLayer (z) != k) continue;
            lo = std::min (lo, z.loKey); hi = std::max (hi, z.hiKey); ++zones;
        }
        juce::String keys = zones == 0 ? juce::String ("No keys yet: the key map gives it none.")
                                       : "The key map gives it " + noteName (lo) + " to " + noteName (hi) + ", in " + juce::String (zones) + (zones == 1 ? " zone." : " zones.");
        if (k == nb::kLayerDrums) keys << " The sequencer plays its lanes whatever is set below.";
        if (nb::drumsIndex (k) > 0)
            keys = "Its 16 lanes are on the 16 keys from its lowest key (from C1 while it listens to every key). Its sequencer plays them whatever is set below.";
        if (k == nb::kLayerGrid) keys << " Its patterns play with the transport, or follow the lanes.";
        f.text (keys);
        // Each pair stays in order: moving one end past the other moves both.
        auto set = [this, k] (std::function<void (nb::LayerMix&)> fn) { fn (ctx.P().layerMix[(size_t) k]); ctx.changed (false); };
        auto noteText = [] (float v) { return noteName (juce::roundToInt (v)); };
        auto& kl = f.knob ("LOWEST KEY", 0.0f, 127.0f, (float) m.keyLo, false,
                           [set] (float v) { set ([v] (nb::LayerMix& x) { x.keyLo = juce::roundToInt (v); x.keyHi = std::max (x.keyHi, x.keyLo); }); }, {}, noteText);
        kl.setTooltip (here ("The lowest key that plays this layer, from Ableton or from NeoBeat's own keys. Keys below it pass it by."));
        auto& kh = f.knob ("HIGHEST KEY", 0.0f, 127.0f, (float) m.keyHi, false,
                           [set] (float v) { set ([v] (nb::LayerMix& x) { x.keyHi = juce::roundToInt (v); x.keyLo = std::min (x.keyLo, x.keyHi); }); }, {}, noteText);
        kh.setTooltip ("The highest key that plays this layer. Two layers can share keys, or split the keyboard between them.");
        auto velText = [] (float v) { return juce::String (juce::roundToInt (v)); };
        auto& vl = f.knob ("SOFTEST", 1.0f, 127.0f, (float) m.velLo, false,
                           [set] (float v) { set ([v] (nb::LayerMix& x) { x.velLo = juce::roundToInt (v); x.velHi = std::max (x.velHi, x.velLo); }); }, {}, velText);
        vl.setTooltip ("The softest note this layer plays (velocity 1 to 127). Softer notes pass it by: another layer can take them.");
        auto& vh = f.knob ("HARDEST", 1.0f, 127.0f, (float) m.velHi, false,
                           [set] (float v) { set ([v] (nb::LayerMix& x) { x.velHi = juce::roundToInt (v); x.velLo = std::min (x.velLo, x.velHi); }); }, {}, velText);
        vh.setTooltip ("The hardest note this layer plays. Set a soft layer and a hard layer on the same keys to switch sounds by how hard you play.");
        juce::StringArray chans { "EVERY CHANNEL" };
        for (int c = 1; c <= 16; ++c) chans.add ("CHANNEL " + juce::String (c));
        f.combo ("MIDI", chans, juce::jlimit (0, 16, m.channel), [set] (int i) { set ([i] (nb::LayerMix& x) { x.channel = i; }); });
        f.text (nb::drumsIndex (k) >= 0 ? juce::String ("In Key mode, the keys start its sequence only on this channel.")
                                     : juce::String ("NeoBeat's own keyboard has no channel: it plays every layer whose keys it reaches."));
    }

    void buildGrid (FlowPanel& f)
    {
        auto& G = ctx.P().grid;
        auto& pat = G.patterns[(size_t) G.current];
        head ("Layermax", "Pattern " + juce::String (G.current + 1), gridSoundsText (G));
        if (ctx.tab == 2) { routes (f, "grid/"); return; }
        auto ch = [this] { ctx.changed (false); };
        if (ctx.tab == 1)
        {   // a row that follows a lane of the sequencer
            const int row = juce::jlimit (0, nb::GridPattern::kSize - 1, ctx.gridRow);
            auto fol = [this, row] () -> nb::GridFollow& { return ctx.P().grid.follow[(size_t) row]; };
            const auto& fw = fol();
            f.section ("Row " + juce::String (row + 1) + " and the sequencer");
            f.knob ("ROW", 1, 64, (float) (row + 1), false, [this] (float v) { const int r = juce::roundToInt (v) - 1; if (r != ctx.gridRow) { ctx.gridRow = r; if (ctx.refreshAll) ctx.refreshAll(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)); });
            f.button (fw.on ? "FOLLOWING" : "FOLLOW A LANE", [this, fol] { fol().on = ! fol().on; ctx.changed(); }, true, fw.on);
            juce::StringArray lanes; for (int p = 0; p < 16; ++p) lanes.add ("Lane " + juce::String (p + 1) + " | " + ctx.proc.padName (p));
            f.combo ("LANE", lanes, fw.lane, [this, fol] (int i) { fol().lane = i; ctx.changed (false); });
            f.combo ("PLAYS", { "With every hit (layer)", "In the gaps the lane leaves (fill)", "With every Nth hit" }, fw.mode, [this, fol] (int i) { fol().mode = i; ctx.changed(); });
            if (fw.mode == 2) f.knob ("EVERY", 2, 16, (float) fw.nth, false, [fol, ch] (float v) { fol().nth = juce::roundToInt (v); ch(); }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + ". hit"; });
            f.knob ("OFFSET", -120, 120, fw.offsetMs, false, [fol, ch] (float v) { fol().offsetMs = std::fabs (v) < 1.0f ? 0.0f : v; ch(); }, {}, [] (float v) { return std::fabs (v) < 1.0f ? juce::String ("on it") : juce::String (juce::roundToInt (v)) + " ms"; });
            f.knob ("LEVEL", 0, 1.5f, fw.level, false, [fol, ch] (float v) { fol().level = v; ch(); });
            f.knob ("PAN", -1, 1, fw.pan, false, [fol, ch] (float v) { fol().pan = v; ch(); });
            f.knob ("PITCH", -24, 24, fw.semis, false, [fol, ch] (float v) { fol().semis = std::round (v); ch(); }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " st"; });
            f.button ("AS HARD AS THE HIT", [this, fol] { fol().velocity = ! fol().velocity; ctx.changed(); }, true, fw.velocity);
            f.button ("UNLINK AND KEEP", [this, row] { bakeFollow (row); }).setTooltip ("Write what this row plays into the Layermax pattern (16ths, the scene shown) and stop following");
            int n = 0; juce::String who;
            for (int r = 0; r < (int) G.follow.size(); ++r) if (G.follow[(size_t) r].on) { ++n; if (who.length() < 60) who << (who.isEmpty() ? "" : ", ") << "row " << (r + 1) << " > lane " << (G.follow[(size_t) r].lane + 1); }
            f.text (n == 0 ? juce::String ("No row follows a lane yet. A following row plays its sound with (or between) that lane's hits, in every scene, whether or not Layermax's own pattern is playing, even when the lane is muted.")
                           : "Following now: " + who + ".");
            return;
        }
        f.combo ("RATE", { "1/8 (swung)", "1/16 (swung)", "1/16 triplets", "1/32" }, pat.rate, [this] (int i) { auto& g = ctx.P().grid; g.patterns[(size_t) g.current].rate = i; ctx.changed(); });
        f.knob ("LENGTH", 1, 64, (float) pat.length, false, [this, ch] (float v) { auto& g = ctx.P().grid; g.patterns[(size_t) g.current].length = juce::roundToInt (v); ch(); }, {}, [] (float v) { return juce::String (juce::roundToInt (v)) + " cols"; });
        f.knob ("SWING", 0.49f, 0.75f, pat.swing < 0 ? 0.49f : pat.swing, false, [this, ch] (float v) { auto& g = ctx.P().grid; g.patterns[(size_t) g.current].swing = v < 0.5f ? -1.0f : v; ch(); }, {},
                [] (float v) { return v < 0.5f ? juce::String ("main") : juce::String (juce::roundToInt (v * 100)) + " %"; });
        f.knob ("LEVEL", 0, 1.5f, G.level, false, [this, ch] (float v) { ctx.P().grid.level = v; ch(); }, "grid/level");
        auto& pm = f.knob ("PITCH MOD", -1, 1, 0, false, nullptr, "grid/pitch"); pm.setTooltip ("A mod destination: drop a source here to bend Layermax");
        f.text ("Paint boxes: red is volume, green is pan, blue is pitch. Tag boxes FS or BD and they also feed the Friction or Bounce window listening to their row. The FX tab makes a row follow a lane of the sequencer.");
    }

    // what a following row plays, written into the pattern (so it can be edited box by box)
    void bakeFollow (int row)
    {
        auto& G = ctx.P().grid;
        auto& fw = G.follow[(size_t) row];
        auto& pat = G.patterns[(size_t) G.current];
        const int len = std::min (nb::GridPattern::kSize, ctx.proc.pattern.length());
        pat.rate = 1; pat.length = std::max (pat.length, len);
        int ordinal = 0;
        for (int s = 0; s < len; ++s)
        {
            const auto st = ctx.proc.pattern.get (fw.lane, s);
            bool on = false; float vel = 0.8f;
            if (fw.mode == 1) on = st.vel == 0;
            else if (st.vel > 0) { on = fw.mode == 0 || ordinal % std::max (1, fw.nth) == 0; ++ordinal; vel = fw.velocity ? st.vel / 127.0f : 0.8f; }
            if (! on) continue;
            const int red = juce::jlimit (1, 255, juce::roundToInt (255.0f * std::pow (juce::jlimit (0.0f, 1.0f, fw.level * vel / 0.8f), 1.0f / 1.5f)));
            pat.cells[(size_t) (row * nb::GridPattern::kSize + s)] = nb::GridPattern::pack (red, juce::jlimit (0, 255, 128 + juce::roundToInt (fw.pan * 127.0f)), juce::jlimit (0, 255, 128 + juce::roundToInt (fw.semis / 12.0f * 128.0f)), nb::GridPattern::kOn);
        }
        fw.on = false; G.play = true;
        ctx.changed();
    }

    // ---------------------------------------------------------------- a key-map zone
    void buildZone (FlowPanel& f, int i)
    {
        auto& K = ctx.P().keymap;
        auto& z = K.zones[(size_t) i];
        head (juce::String (z.name), "Zone " + juce::String (i + 1), "Keys " + noteName (z.loKey) + " to " + noteName (z.hiKey) + ", " + noteName (z.root) + " as it is\nVelocity " + juce::String (z.loVel) + " to " + juce::String (z.hiVel));
        auto zn = [this, i] () -> nb::Zone* { auto& zs = ctx.P().keymap.zones; return i < (int) zs.size() ? &zs[(size_t) i] : nullptr; };
        if (ctx.tab == 2) { routes (f, "pad/" + juce::String (z.index) + "/"); return; }
        if (ctx.tab == 1)
        {
            juce::StringArray items { "None" }; items.addArray (fxMenuNames());
            f.combo ("EFFECT", items, fxIndex (z.fx) + 1, [this, zn] (int s) { if (auto* x = zn()) { x->fx = s <= 0 ? nb::CellFx() : fxFromIndex (s - 1); ctx.changed(); } });
            f.text ("A zone's effect is only on the hits that land in this zone (hard hits freeze, soft ones don't). It runs live.");
            fxKnobs (f, [zn] () -> nb::CellFx* { auto* x = zn(); return x ? &x->fx : nullptr; }, [this, i] { ctx.openEffect ({ Ctx::WinHome::Zone, i }); });
            return;
        }
        // a zone that starts a Drums sequence puts that layer in KEY mode, which is what listens for it
        auto keyMode = [this] (int d)
        {
            if (d <= 0) ctx.proc.setParam ("mode", 1.0f);
            else if (d <= (int) ctx.P().drums.size()) ctx.P().drums[(size_t) d - 1].mode = 1;
        };
        f.combo ("PLAYS", { "A lane", "A sample file", "A whole kit (across the keys)", "A node and its effect", "A Layermax pattern", "A Drums sequence (from these keys)", "A scene, switched on the bar", "IDM Jack, held" }, (int) z.src,
                 [this, zn, keyMode] (int s) { if (auto* x = zn()) { x->src = (nb::ZoneSource) s; x->index = x->src == nb::ZoneSource::Kit ? nb::kitsHere().front() : 0; if (x->src == nb::ZoneSource::Sequence) keyMode (0); ctx.changed(); } });
        juce::StringArray idx;
        switch (z.src)
        {
            case nb::ZoneSource::Pad: for (int p = 0; p < 16; ++p) idx.add ("Lane " + juce::String (p + 1) + " | " + ctx.proc.padName (p)); break;
            case nb::ZoneSource::Kit: for (int k : nb::kitsHere()) idx.add (nb::kits()[(size_t) k].name); break;
            case nb::ZoneSource::OneShot: for (int c = 0; c < (int) ctx.P().matrix.oneShot.cells.size(); ++c) idx.add (sourceLabel (ctx.P(), { nb::SourceKind::Cell, c })); break;
            case nb::ZoneSource::GridPattern: for (int g = 0; g < 16; ++g) idx.add ("Layermax pattern " + juce::String (g + 1)); break;
            case nb::ZoneSource::Sequence: for (int d = 0; d <= (int) ctx.P().drums.size(); ++d) idx.add ("Drums " + juce::String (d + 1)); break;
            case nb::ZoneSource::Scene: for (int s = 0; s < nb::kNumScenes; ++s) idx.add ("Scene " + juce::String::charToString ((juce::juce_wchar) ('A' + s))); break;
            default: break;
        }
        const auto& kits = nb::kitsHere(); const bool isKit = z.src == nb::ZoneSource::Kit;       // (a zone keeps a kit's number in the whole list)
        const int which = isKit ? (int) (std::find (kits.begin(), kits.end(), z.index) - kits.begin()) : z.index;
        if (! idx.isEmpty()) f.combo ("WHICH", idx, which, [this, zn, keyMode, isKit, &kits] (int s) { if (auto* x = zn()) { x->index = isKit && s >= 0 && s < (int) kits.size() ? kits[(size_t) s] : s; if (x->src == nb::ZoneSource::Sequence) keyMode (s); ctx.changed(); } });
        if (z.src == nb::ZoneSource::GridPattern)
        {   // one setting for every Layermax pattern zone (step 8, the user's answer of 22 Dec)
            auto& gk = ctx.P().gridKeys;
            f.combo ("HOLD", { "Held: plays while the key is down", "Latch: the same key again stops it" }, gk.hold, [this] (int s) { ctx.P().gridKeys.hold = s; ctx.changed (false); });
            f.combo ("START", { "On the next bar", "On the next beat", "At once" }, gk.start, [this] (int s) { ctx.P().gridKeys.start = s; ctx.changed (false); });
            f.combo ("GROUP", { "No group", "Group 1", "Group 2", "Group 3", "Group 4" }, gk.group, [this] (int s) { ctx.P().gridKeys.group = s; ctx.changed (false); });
        }
        if (z.src == nb::ZoneSource::Scene)
            f.text ("This key switches the Drums sequence to that scene on the next bar, and it stays there. The same key again gives the scenes back to the chain, or to the scene buttons.");
        if (z.src == nb::ZoneSource::Jack)
            f.text ("IDM Jack is held while this key is down, as if its switch were pressed.");
        if (z.src == nb::ZoneSource::Sequence)
            f.text ("A key in this zone starts that Drums layer's sequence (the layer is in Key mode). The zone's root key plays it as written; the others move its pitch, unless Transpose is off in the Drums room. Held or latch, where it starts and its group are set there too.");
        if ((z.src == nb::ZoneSource::Sample || z.src == nb::ZoneSource::Kit) && ctx.P().samplers > 1)
        {   // which Sampler layer it plays in: that layer's level, mute, solo and ranges are the ones it answers to
            juce::StringArray ss;
            for (int s = 0; s < ctx.P().samplers; ++s) ss.add (juce::String (nb::layerName (nb::samplerLayer (s))).toUpperCase());
            f.combo ("LAYER", ss, juce::jlimit (0, ctx.P().samplers - 1, z.sampler), [this, zn] (int s) { if (auto* x = zn()) { x->sampler = s; ctx.changed(); } });
        }
        if (z.src == nb::ZoneSource::Sample)
        {
            f.text (z.file.empty() ? juce::String ("No file yet.") : juce::File (z.file).getFileName());
            f.button ("LOAD FILE", [this, zn]
            {
                chooser = std::make_unique<juce::FileChooser> ("A sample for this zone", juce::File(), NeoBeatProcessor::kSoundFiles);
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, zn] (const juce::FileChooser& fc)
                {
                    if (auto* x = zn()) if (fc.getResult().existsAsFile() && ctx.proc.loadFile (fc.getResult())) { x->file = fc.getResult().getFullPathName().toStdString(); x->name = fc.getResult().getFileNameWithoutExtension().toStdString(); ctx.changed(); }
                });
            });
        }
        auto ch = [this] { ctx.changed (false); };
        auto noteFmt = [] (float v) { return noteName (juce::roundToInt (v)); };
        f.knob ("LOW KEY", 0, 127, (float) z.loKey, false, [zn, ch] (float v) { if (auto* x = zn()) { x->loKey = juce::roundToInt (v); x->hiKey = std::max (x->hiKey, x->loKey); ch(); } }, {}, noteFmt);
        f.knob ("HIGH KEY", 0, 127, (float) z.hiKey, false, [zn, ch] (float v) { if (auto* x = zn()) { x->hiKey = juce::roundToInt (v); x->loKey = std::min (x->hiKey, x->loKey); ch(); } }, {}, noteFmt);
        f.knob ("ROOT", 0, 127, (float) z.root, false, [zn, ch] (float v) { if (auto* x = zn()) { x->root = juce::roundToInt (v); ch(); } }, {}, noteFmt);
        f.knob ("LOW VEL", 1, 127, (float) z.loVel, false, [zn, ch] (float v) { if (auto* x = zn()) { x->loVel = juce::roundToInt (v); x->hiVel = std::max (x->hiVel, x->loVel); ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)); });
        f.knob ("HIGH VEL", 1, 127, (float) z.hiVel, false, [zn, ch] (float v) { if (auto* x = zn()) { x->hiVel = juce::roundToInt (v); x->loVel = std::min (x->hiVel, x->loVel); ch(); } }, {}, [] (float v) { return juce::String (juce::roundToInt (v)); });
        f.knob ("TUNE", -24, 24, z.tune, false, [zn, ch] (float v) { if (auto* x = zn()) { x->tune = v; ch(); } }, {}, [] (float v) { return juce::String (v, 1) + " st"; });
        f.knob ("GAIN", -24, 12, z.gainDb, false, [zn, ch] (float v) { if (auto* x = zn()) { x->gainDb = v; ch(); } }, {}, [] (float v) { return juce::String (v, 1) + " dB"; });
        f.knob ("PAN", -1, 1, z.pan, false, [zn, ch] (float v) { if (auto* x = zn()) { x->pan = v; ch(); } });
        f.knob ("ROUND ROBIN", 0, 8, (float) z.rrGroup, false, [zn, ch] (float v) { if (auto* x = zn()) { x->rrGroup = juce::roundToInt (v); ch(); } }, {}, [] (float v) { const int g = juce::roundToInt (v); return g == 0 ? juce::String ("off") : "group " + juce::String (g); });
        f.knob ("CHOKE", 0, 4, (float) z.choke, false, [zn, ch] (float v) { if (auto* x = zn()) { x->choke = juce::roundToInt (v); ch(); } }, {}, [] (float v) { const int g = juce::roundToInt (v); return g == 0 ? juce::String ("none") : juce::String (g); });
        f.button ("KEYTRACK", [this, zn] { if (auto* x = zn()) { x->keytrack = ! x->keytrack; ctx.changed(); } }, true, z.keytrack);
        f.button ("PLAY ROOT", [this, zn] { if (auto* x = zn()) ctx.proc.auditionNote (x->root, 0.9f, 1.0f); });
        juce::StringArray layers; for (const auto& l : K.layers) layers.add (l.name);
        f.combo ("LAYER", layers, z.layer, [this, zn] (int s) { if (auto* x = zn()) { x->layer = s; ctx.changed(); } });
        f.button ("DELETE ZONE", [this, i] { auto& zs = ctx.P().keymap.zones; if (i < (int) zs.size()) { zs.erase (zs.begin() + i); ctx.select ({ Sel::None, 0 }); ctx.changed(); } });
    }

    Ctx& ctx;
    Segmented tabs;
    Name name;
    Pill mute { "M" };
    WaveView wave;
    SoundPanel sound;
    juce::Viewport view;
    std::unique_ptr<FlowPanel> body;
    juce::String note, lines;
    int laneShown = -1;                       // the lane whose sound is drawn; -1: what is chosen has none, and is described
    Sel lastSel; int lastTab = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};

std::unique_ptr<juce::Component> makeInspector (Ctx& c) { return std::make_unique<Inspector> (c); }
} // namespace ui
