// NeoBeat 3.1 - the frame: what stands round the display in every room (the layers on the left, the rooms' names, the
// levers and the keys), the glass's colours, the start screen, and the whole-preset rooms FX, Mod and Mix.
//
// A preset holds four kinds of layer - Drums, Matrixxxer, Layermax, Sampler (Rt.h, Layer) - each a plate of its own with
// its level, mute and solo, and a picture of what it plays.
#include "UI.h"
#include "Blocks.h"

namespace ui
{
juce::Colour layerColour (int k) { return glass::tint (juce::jlimit (0, nb::kNumLayers - 1, k)); }
// the room a layer opens: Drums (any of them) the sequencer, then Matrixxxer, Layermax, and the key map for a Sampler
int roomOfLayer (int k) { static const int r[] = { 0, 1, 2, 3 }; return r[juce::jlimit (0, 3, nb::layerKind (k))]; }

// The order layers are shown in, everywhere: the plan's (Drums, Layermax, Matrixxxer, Sampler), as on the start
// screen, with each kind's extra layers after its first. The engine numbers them otherwise (nb::Layer), so plates,
// the legend, the mix and the Stereoroom map through this; a layer the preset does not hold is left out (nb::layerExists).
std::vector<int> shownLayers (const nb::Project& P)
{
    static constexpr int kOrder[nb::kNumLayers] = { nb::kLayerDrums, nb::kLayerDrums2, nb::kLayerDrums3, nb::kLayerDrums4, nb::kLayerGrid, nb::kLayerMatrix,
                                                    nb::kLayerSampler, nb::kLayerSampler2, nb::kLayerSampler3, nb::kLayerSampler4 };
    std::vector<int> v;
    for (int k : kOrder) if (nb::layerExists (P, k)) v.push_back (k);
    return v;
}
void openLayer (Ctx& ctx, int k)
{
    ctx.layer = k; ctx.room = roomOfLayer (k);
    if (const int d = nb::drumsIndex (k); d >= 0) { ctx.drums = d; ctx.viewBar = 0; ctx.select ({ Sel::Pad, ctx.pad }); }
    else if (k == nb::kLayerGrid) ctx.select ({ Sel::Grid, 0 });
    else { if (const int s = nb::samplerIndex (k); s >= 0) ctx.sampler = s; ctx.select ({ Sel::None, 0 }); }
}
void openRoom (Ctx& ctx, int room)
{
    ctx.room = room; ctx.layer = -1;
    if (room == 3) ctx.select ({ Sel::None, 0 });
    if (ctx.refreshAll) ctx.refreshAll();
}
bool openIfPreset (Ctx& ctx, const juce::StringArray& files)
{
    if (files.isEmpty()) return true;
    const juce::File f (files[0]); if (! f.hasFileExtension ("njq")) return false;
    juce::String err;
    if (ctx.proc.openPreset (f, NeoBeatProcessor::Apply::Preset, 0, err))
    {
        ctx.commit(); ctx.home = false;
        if (const auto l = shownLayers (ctx.P()); ! l.empty()) openLayer (ctx, l.front());
        if (ctx.refreshAll) ctx.refreshAll();
    }
    else { ctx.noticesShown.removeString ("njq"); ctx.notify ("njq", "COULD NOT LOAD", err); }
    return true;
}
bool importIfFolder (Ctx& ctx, const juce::StringArray& files)
{
    if (files.isEmpty() || ! juce::File (files[0]).isDirectory()) return false;
    ctx.overlay = 3; ctx.overlayFile = files[0]; if (ctx.refreshAll) ctx.refreshAll();
    return true;
}
void askName (juce::Component& asker, const juce::String& title, const juce::String& text, const juce::String& start, std::function<void (const juce::String&)> done)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", start);
    w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    const juce::Component::SafePointer<juce::Component> safe (&asker);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, safe, done] (int r) { if (r == 1 && safe != nullptr) done (w->getTextEditorContents ("name")); }), true);
}

namespace
{
juce::String dbText (float db) { return db <= -59.5f ? juce::String ("off") : (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB"; }

// what a layer is doing, in a few words, for its tip
juce::String layerState (Ctx& ctx, int k)
{
    auto& P = ctx.P();
    if (const int d = nb::drumsIndex (k); d >= 0)
    {
        const auto& ks = nb::kits();
        const int kit = d == 0 ? ctx.proc.currentKit.load() : P.drums[(size_t) d - 1].kit;
        static const char* modes[] = { "", ", from the keys", ", one lane to a key" };
        const int mode = d == 0 ? (int) ctx.proc.apvts.getRawParameterValue ("mode")->load() : P.drums[(size_t) d - 1].mode;
        return juce::String (ks[(size_t) juce::jlimit (0, (int) ks.size() - 1, kit)].name) + ", 16 lanes" + modes[juce::jlimit (0, 2, mode)];
    }
    if (k == nb::kLayerMatrix)
    {
        juce::StringArray on;
        if (P.matrix.seqOn) on.add ("Draw");
        if (P.matrix.oneShotOn) on.add ("One Shot");
        if (P.matrix.sampleOn) on.add ("Sample");
        return on.isEmpty() ? juce::String ("nothing on") : on.joinIntoString (", ") + " on";
    }
    if (k == nb::kLayerGrid)
    {
        int follows = 0; for (const auto& f : P.grid.follow) follows += f.on ? 1 : 0;
        return "Pattern " + juce::String (P.grid.current + 1) + (P.grid.play ? ", playing" : follows > 0 ? ", follows the lanes" : ", off");
    }
    int zones = 0;
    for (const auto& z : P.keymap.zones) zones += nb::zoneLayer (z) == k ? 1 : 0;
    return zones == 0 ? juce::String ("no samples on the keys yet") : juce::String (zones) + (zones == 1 ? " sample zone" : " sample zones");
}
} // namespace

// ================================================================== a vertical fader
// Drag up and down; double-click for 0 dB. Used for the layers and the lanes in MIX.
class Fader final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Fader (float lo, float hi) : lo (lo), hi (hi) {}
    std::function<void (float)> onChange;
    std::function<juce::String (float)> toText = [] (float v) { return dbText (v); };
    juce::String label;
    int layer = -1;                                   // whose colour it takes
    void setValue (float v) { if (v != value) { value = juce::jlimit (lo, hi, v); repaint(); } }
    float getValue() const { return value; }

    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto r = getLocalBounds().toFloat(); const auto track = travel(); const float y = yOf (value), zero = yOf (0.0f);
        paintLabel (g, label, getLocalBounds().removeFromTop (16), juce::Justification::centred, 9.0f, C::text());
        g.setColour (glass::line()); g.fillRoundedRectangle (track.withSizeKeepingCentre (2.0f, track.getHeight()), 1.0f);
        g.setColour (glass::veil (0.4f)); g.fillRect (track.getCentreX() - 9.0f, zero - 0.5f, 5.0f, 1.0f); g.fillRect (track.getCentreX() + 4.0f, zero - 0.5f, 5.0f, 1.0f);
        g.setColour (layer >= 0 ? glass::tint (layer) : glass::tint (glass::accent()));
        g.fillRoundedRectangle (track.withSizeKeepingCentre (3.0f, track.getHeight()).withTop (y), 1.5f);
        glass::bead (g, { r.getCentreX(), y }, std::min (8.5f, r.getWidth() * 0.24f));
        g.setColour (C::label()); g.setFont (font (11.5f));
        g.drawFittedText (toText (value), getLocalBounds().removeFromBottom (16), juce::Justification::centred, 1, 0.7f);
    }
    void mouseDown (const juce::MouseEvent& e) override { dragStart = value; dragY = e.position.y; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float range = hi - lo, perPixel = range / std::max (20.0f, travel().getHeight()) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        set (dragStart - (e.position.y - dragY) * perPixel);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (juce::jlimit (lo, hi, 0.0f)); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value + nsr::wheelUp (w) * (hi - lo) * 0.05f); }

private:
    juce::Rectangle<float> travel() const { return getLocalBounds().toFloat().reduced (0.0f, 22.0f).withSizeKeepingCentre (6.0f, (float) getHeight() - 56.0f); }
    float yOf (float v) const { auto t = travel(); return t.getBottom() - (v - lo) / (hi - lo) * t.getHeight(); }
    void set (float v) { v = juce::jlimit (lo, hi, v); if (v == value) return; value = v; repaint(); if (onChange) onChange (v); }
    float lo, hi, value = 0.0f, dragStart = 0.0f, dragY = 0.0f;
};

// ================================================================== the layers (left)
// A plate for each, standing on the glass: its name, mute, solo, what it plays as a small picture with the playhead in
// it, and its level as the line along its foot. Click one to open its room; right-click for its menu.
class LayerPanel final : public juce::Component, public Part, public juce::SettableTooltipClient
{
public:
    explicit LayerPanel (Ctx& c) : ctx (c)
    {
        addAndMakeVisible (add); glass::bare (add);
        add.setTooltip ("Add a layer: another Drums kit with its own 16 lanes and scenes, or another Sampler. Four of each at most.");
        add.onClick = [this] { addMenu(); };
        refresh();
    }

    void refresh() override { layout(); dirty = true; repaint(); }
    void resized() override { layout(); }

    // the pictures are drawn again when something in them has changed: looked for a few times a second
    void tick() override
    {
        if (++ticks % 5 != 0) return;
        bool now = false;
        for (int k : shown) if (const int d = nb::drumsIndex (k); d >= 0)
        {
            now = ctx.shapes->look (d) || now;
            const auto v = ctx.proc.patternOf (d).version.load(); if (v != seen[(size_t) d]) { seen[(size_t) d] = v; now = true; }
        }
        if (const float s = ctx.swing(); s != swingSeen) { swingSeen = s; now = true; }
        if (now) { dirty = true; repaint(); }
    }
    void move() override
    {
        for (int k : shown)
        {
            const float at = headOf (k), l = light (k); auto& a = headShown[(size_t) k]; auto& s = lightShown[(size_t) k];
            if (std::abs (at - a) * (float) kPicW >= 0.5f) { a = at; repaint (picture (k).expanded (2, 0)); }
            if (std::abs (l - s) > 0.03f || (l < 0.01f && s > 0.0f && l != s)) { s = l; repaint (cards[(size_t) k].expanded (7)); }
        }
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Glass);
        auto& P = ctx.P(); const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (dirty || scale != pictureScale) { pictureScale = scale; dirty = false; for (int k : shown) draw (k); }
        for (int k : shown)
        {
            const auto c = cards[(size_t) k]; const bool open = isOpen (k); const auto& m = P.layerMix[(size_t) k];
            const bool heard = ! m.mute && (! anySolo() || m.solo);
            glass::slab (g, c.toFloat(), getPosition());
            glass::shine (g, glass::Light::Slab, c.toFloat(), lightShown[(size_t) k], k);
            g.setColour (glass::ink (open ? 0 : 1).withMultipliedAlpha (heard ? 1.0f : 0.6f)); g.setFont (glass::display (15.5f));
            if (dragging == k) g.drawText (dbText (m.levelDb), nameArea (k), juce::Justification::centredLeft, true);
            else g.drawText (nb::layerName (k), nameArea (k), juce::Justification::centredLeft, true);
            g.setFont (glass::sans (12.0f));
            auto letter = [&] (juce::Rectangle<int> r, const char* t, bool on, juce::Colour c2) { g.setColour (on ? c2 : glass::ink (hoverRect == r ? 0 : 1)); g.drawText (t, r, juce::Justification::centred, false); };
            if (tabFxCount (P, k) > 0) letter (fxRect (k), "FX", true, glass::tint (k));      // the tab goes through effects: click for its chains
            letter (muteRect (k), "M", m.mute, glass::darkInk() ? juce::Colour (0xffa52314) : juce::Colour (0xffffb4a8));
            letter (soloRect (k), "S", m.solo, glass::tint (k));
            // what it plays, and where it is
            const auto pic = picture (k);
            if (pics[(size_t) k].isValid())
            {
                juce::Graphics::ScopedSaveState keep (g); g.setOpacity (heard ? 1.0f : 0.3f);
                g.drawImageTransformed (pics[(size_t) k], juce::AffineTransform::scale (1.0f / pictureScale).translated ((float) pic.getX(), (float) pic.getY()));
            }
            const float at = headShown[(size_t) k];
            g.setColour ((glass::darkInk() ? juce::Colour (0xff0c1210) : juce::Colours::white).withAlpha (at >= 0.0f ? 0.9f : 0.4f));
            g.fillRect ((float) pic.getX() + std::max (0.0f, at) * (float) pic.getWidth(), (float) pic.getY() + 1.0f, 1.0f, (float) pic.getHeight() - 2.0f);
            // the level: the line along the plate's foot
            const auto lv = levelBar (k).toFloat(); const float f = juce::jlimit (0.0f, 1.0f, (m.levelDb + 60.0f) / 72.0f);
            g.setColour (glass::veil (0.2f)); g.fillRoundedRectangle (lv, 1.0f);
            g.setColour (glass::tint (k).withAlpha (heard ? 0.85f : 0.3f)); g.fillRoundedRectangle (lv.withWidth (lv.getWidth() * f), 1.0f);
            if (hover == k || dragging == k) glass::bead (g, { lv.getX() + lv.getWidth() * f, lv.getCentreY() }, 4.5f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto pt = e.getPosition(); int h = -1; juce::Rectangle<int> r;
        for (int k : shown) { if (cards[(size_t) k].contains (pt)) h = k; for (auto q : { muteRect (k), soloRect (k), fxRect (k) }) if (q.contains (pt)) r = q; }
        if (h != hover || r != hoverRect)
        {
            hover = h; hoverRect = r; repaint();
            setTooltip (h < 0 ? juce::String() : r == muteRect (h) ? juce::String ("Mute") : r == soloRect (h) ? juce::String ("Solo: only the soloed layers are heard")
                              : juce::String (nb::layerName (h)) + ": " + layerState (ctx, h) + ". Click to open it, right-click to send it to an effect. The line along its foot is its level, " + dbText (ctx.P().layerMix[(size_t) h].levelDb));
        }
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; hoverRect = {}; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.getPosition();
        dragging = -1;
        for (int k : shown)
        {
            auto& m = ctx.P().layerMix[(size_t) k];
            if (muteRect (k).contains (pt)) { m.mute = ! m.mute; ctx.changed (false); repaint(); return; }
            if (soloRect (k).contains (pt)) { m.solo = ! m.solo; ctx.changed (false); repaint(); return; }
            if (tabFxCount (ctx.P(), k) > 0 && fxRect (k).contains (pt)) { const bool shut = ctx.chainTab == k; ctx.shutWindows(); if (! shut) ctx.chainTab = k; ctx.chainRow = ctx.chainSlot = 0; if (ctx.refreshAll) ctx.refreshAll(); return; }
            if (levelBar (k).expanded (4, 5).contains (pt) && ! e.mods.isPopupMenu())
            {
                if (e.getNumberOfClicks() > 1) { m.levelDb = 0.0f; ctx.changed (false); repaint(); return; }
                dragging = k; dragX = pt.x; dragFrom = m.levelDb; return;
            }
            if (cards[(size_t) k].contains (pt))
            {
                if (e.mods.isPopupMenu()) cardMenu (k);
                else openLayer (ctx, k);
                return;
            }
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        auto& m = ctx.P().layerMix[(size_t) dragging];
        const float perPixel = 72.0f / (float) levelBar (dragging).getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        m.levelDb = juce::jlimit (-60.0f, 12.0f, dragFrom + (float) (e.getPosition().x - dragX) * perPixel);
        ctx.changed (false);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging >= 0) { dragging = -1; repaint(); } }

private:
    static constexpr int kPicW = 152;
    bool isOpen (int k) const { return ctx.layer == k; }
    bool anySolo() const { for (const auto& m : ctx.P().layerMix) if (m.solo) return true; return false; }
    float light (int k) const { return std::min (1.0f, (isOpen (k) ? 0.7f : 0.06f) + 0.4f * ctx.layerLight[(size_t) k]) * (glass::darkInk() ? 0.55f : 1.0f); }
    // how far through its loop a layer is, 0..1; -1 while it does not play
    float headOf (int k) const
    {
        auto& P = ctx.P(); auto& ws = ctx.proc.workstation();
        if (const int d = nb::drumsIndex (k); d >= 0) { const float s = ctx.playAt (d); return s < 0.0f ? -1.0f : s / (float) std::max (1, ctx.proc.patternOf (d).length()); }
        if (k == nb::kLayerMatrix) { const double b = ws.seqBeat.load(); return b < 0.0 || ctx.heads[0].step < 0 ? -1.0f : (float) (b / (std::max (1, P.matrix.seq.bars) * 4.0)); }
        if (k == nb::kLayerGrid) { const int c = ws.gridCol.load(); return c < 0 || ! P.grid.play ? -1.0f : (float) c / (float) std::max (1, P.grid.patterns[(size_t) P.grid.current].length); }
        return -1.0f;
    }
    // what a layer plays: the lanes' hits as blocks, the marks drawn, the grid's boxes, or the zones along the keys
    void draw (int k)
    {
        const auto r = picture (k); const float s = pictureScale; const int w = juce::roundToInt ((float) r.getWidth() * s), h = juce::roundToInt ((float) r.getHeight() * s);
        auto& P = ctx.P(); juce::Image im (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
        const auto ink = glass::darkInk() ? glass::tint (k).interpolatedWith (juce::Colour (0xff101513), 0.3f) : glass::lamp (k).interpolatedWith (juce::Colour (0xfffafdfb), 0.3f);
        if (const int d = nb::drumsIndex (k); d >= 0)
        {
            auto& pat = ctx.proc.patternOf (d); const int len = pat.length(); const float perStep = (float) w / (float) std::max (1, len), pps = perStep / (float) ctx.stepSeconds();
            Blocks b (w, 3);
            for (int p = 0; p < 16; ++p) if (const auto shape = ctx.shapes->of (d, p))
                for (int t = 0; t < len; ++t) if (const auto st = pat.get (p, t); st.vel > 0 && ctx.proc.laneValue (d, p, "mute") < 0.5f)
                    b.add (*shape, ctx.swung (t) * perStep, pps, (float) w, (0.35f + 0.75f * (float) st.vel / 127.0f) * ctx.shapes->weight (d, p), 4.5f * s, ink, 0.6f, 0.2f, false);
            juce::Image::BitmapData o (im, juce::Image::BitmapData::readWrite); b.draw (o, (float) h * 0.5f, (float) h / 7.6f, std::max (1.0f, 0.7f * s));
        }
        else
        {
            juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (s)); const float W = (float) r.getWidth(), H = (float) r.getHeight();
            if (k == nb::kLayerMatrix)
            {
                const auto& q = P.matrix.seq; const float len = (float) std::max (1, q.bars) * 16.0f;
                for (const auto& m : q.marks) { g.setColour (ink.withAlpha (0.3f + 0.6f * m.intensity)); g.fillRect (m.start / len * W, H - 2.0f - (float) m.row / (float) nb::SeqPreset::kRows * (H - 4.0f), std::max (1.6f, m.length / len * W), 1.7f); }
                if (q.marks.empty()) for (const auto& c : P.matrix.oneShot.cells) { g.setColour (ink.withAlpha (0.7f)); g.fillRect ((float) (c.step % 32) / 32.0f * W, 2.0f + (float) c.pad / 16.0f * (H - 4.0f), std::max (2.0f, (float) c.span / 32.0f * W), 1.6f); }
            }
            else if (k == nb::kLayerGrid)
            {
                const auto& p = P.grid.patterns[(size_t) P.grid.current]; const int len = std::max (1, std::min (p.length, nb::GridPattern::kSize)); const float cw = W / (float) len;
                std::vector<int> seenAt ((size_t) len * 8, 0);
                for (int y = 0; y < nb::GridPattern::kSize; ++y) for (int x = 0; x < len; ++x) if ((p.cells[(size_t) (y * nb::GridPattern::kSize + x)] & nb::GridPattern::kOn) != 0) ++seenAt[(size_t) (x + len * (y / 8))];
                for (int y = 0; y < 8; ++y) for (int x = 0; x < len; ++x) if (const int n = seenAt[(size_t) (x + len * y)]) { g.setColour (ink.withAlpha (std::min (0.95f, 0.4f + 0.2f * (float) n))); g.fillRect ((float) x * cw, (float) y * H / 8.0f + 0.4f, std::max (1.0f, cw - 0.7f), H / 8.0f - 0.8f); }
            }
            else
                for (const auto& z : P.keymap.zones) if (nb::zoneLayer (z) == k)
                {
                    auto x = [&] (int n) { return (float) (juce::jlimit (36, 97, n) - 36) / 61.0f * W; };
                    const juce::Rectangle<float> q (x (z.loKey), 1.0f + (1.0f - (float) z.hiVel / 127.0f) * (H - 2.0f), std::max (2.0f, x (z.hiKey + 1) - x (z.loKey) - 1.0f), std::max (2.0f, (float) (z.hiVel - z.loVel) / 127.0f * (H - 2.0f)));
                    g.setColour (ink.withAlpha (0.22f)); g.fillRect (q); g.setColour (ink.withAlpha (0.8f)); g.fillRect (q.withWidth (1.0f)); g.fillRect (juce::Rectangle<float> (x (z.root), q.getY(), 1.4f, q.getHeight()));
                }
        }
        pics[(size_t) k] = im;
    }
    void addMenu()
    {
        const auto& P = ctx.P();
        juce::PopupMenu m;
        m.addSectionHeader ("ADD A LAYER");
        const bool drums = (P.inUse & 1) != 0, sampler = (P.inUse & 8) != 0;
        m.addItem (1, drums ? "Drums: another kit with its own 16 lanes and scenes" : "Drums: a kit with 16 lanes and four scenes", ! drums || (int) P.drums.size() < nb::kMaxDrums - 1);
        if ((P.inUse & 2) == 0) m.addItem (4, "Layermax: a grid of up to 64 sounds");
        if ((P.inUse & 4) == 0) m.addItem (5, "Matrixxxer: draw with sound");
        m.addItem (2, sampler ? "Sampler: another set of samples across the keys" : "Sampler: samples across the keys", ! sampler || P.samplers < nb::kMaxSamplers);
        m.addSeparator();
        m.addItem (3, "Four of each is the most: Drums " + juce::String (1 + (int) P.drums.size()) + " of 4, Sampler " + juce::String (P.samplers) + " of 4", false);
        juce::Component::SafePointer<LayerPanel> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& ctx = safe->ctx; auto& P2 = ctx.P();
            auto first = [&] (int layer) { P2.inUse |= nb::useBit (layer); ctx.changed(); ctx.commit(); openLayer (ctx, layer); };
            if (r == 1 && (P2.inUse & 1) == 0) { first (nb::kLayerDrums); return; }
            if (r == 2 && (P2.inUse & 8) == 0) { first (nb::kLayerSampler); return; }
            if (r == 4) { first (nb::kLayerGrid); return; }
            if (r == 5) { first (nb::kLayerMatrix); return; }
            if (r == 1) { const int d = ctx.proc.addDrumsLayer(); if (d > 0) { ctx.commit(); openLayer (ctx, nb::drumsLayer (d)); } }
            if (r == 2) { const int s = ctx.proc.addSamplerLayer(); if (s > 0) { ctx.commit(); openLayer (ctx, nb::samplerLayer (s)); } }
        });
    }
    void cardMenu (int k)
    {
        const int d = nb::drumsIndex (k), s = nb::samplerIndex (k);
        juce::PopupMenu m;
        m.addSectionHeader (juce::String (nb::layerName (k)));
        m.addItem (1, "Open"); m.addItem (2, "Mute", true, ctx.P().layerMix[(size_t) k].mute); m.addItem (3, "Solo", true, ctx.P().layerMix[(size_t) k].solo);
        m.addItem (4, "Level back to 0 dB");
        m.addSeparator();
        // everything this tab plays through a reverb or a delay (the user, 22 December)
        addTabFxMenu (m, ctx, k, 100);
        juce::PopupMenu whole; addTabFxMenu (whole, ctx, nb::kTabWhole, 200);
        m.addSubMenu ("The whole mix", whole, true, nullptr, tabFxCount (ctx.P(), nb::kTabWhole) > 0);
        m.addSeparator();
        if (d > 0 || s > 0) m.addItem (10, "Remove this layer (Undo brings it back)");
        else m.addItem (11, "Take this layer out (adding it again brings it back as it was)", shownLayers (ctx.P()).size() > 1);
        juce::Component::SafePointer<LayerPanel> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, k, d, s] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& ctx = safe->ctx; auto& mx = ctx.P().layerMix[(size_t) k];
            if (tabFxMenu (ctx, k, 100, r) || tabFxMenu (ctx, nb::kTabWhole, 200, r)) return;
            const auto openWhatIsLeft = [&ctx] { const auto left = shownLayers (ctx.P()); if (left.empty()) ctx.home = true; else openLayer (ctx, left.front()); };     // nothing left: the start screen
            if (r == 1) openLayer (ctx, k);
            if (r == 2) { mx.mute = ! mx.mute; ctx.changed (false); }
            if (r == 3) { mx.solo = ! mx.solo; ctx.changed (false); }
            if (r == 4) { mx.levelDb = 0.0f; ctx.changed (false); }
            if (r == 10)
            {
                if (d > 0) { ctx.proc.removeDrumsLayer (d); if (ctx.drums >= d) ctx.drums = std::max (0, ctx.drums - 1); }
                if (s > 0) { ctx.proc.removeSamplerLayer (s); if (ctx.sampler >= s) ctx.sampler = std::max (0, ctx.sampler - 1); }
                ctx.commit();
                const int next = d > 0 ? nb::drumsLayer (ctx.drums) : nb::samplerLayer (ctx.sampler);
                if (nb::layerExists (ctx.P(), next)) openLayer (ctx, next); else openWhatIsLeft();
            }
            if (r == 11) { ctx.P().inUse &= ~nb::useBit (k); ctx.changed(); ctx.commit(); openWhatIsLeft(); }
            if (ctx.refreshAll) ctx.refreshAll();
        });
    }
    juce::Rectangle<int> nameArea (int k) const { const auto c = cards[(size_t) k]; return { c.getX() + 13, c.getY() + 6, tabFxCount (ctx.P(), k) > 0 ? 84 : 108, 20 }; }
    juce::Rectangle<int> fxRect (int k) const { return muteRect (k).translated (-24, 0).withWidth (22); }
    juce::Rectangle<int> muteRect (int k) const { return { cards[(size_t) k].getRight() - 54, cards[(size_t) k].getY() + 6, 20, 20 }; }
    juce::Rectangle<int> soloRect (int k) const { return { cards[(size_t) k].getRight() - 30, cards[(size_t) k].getY() + 6, 20, 20 }; }
    juce::Rectangle<int> levelBar (int k) const { const auto c = cards[(size_t) k]; return { c.getX() + 13, c.getBottom() - 9, kPicW, 2 }; }
    juce::Rectangle<int> picture (int k) const { const auto c = cards[(size_t) k]; return { c.getX() + 13, c.getY() + 28, kPicW, std::max (8, c.getHeight() - 42) }; }
    // the plates where the picture of the box has room for them: closer together once there are more than eight
    void layout()
    {
        shown = shownLayers (ctx.P());
        for (auto& c : cards) c = {};
        const int n = std::max (1, (int) shown.size()), pitch = std::min (76, 632 / n);
        for (int i = 0; i < (int) shown.size(); ++i) cards[(size_t) shown[(size_t) i]] = { 22, 20 + i * pitch, 178, std::min (68, pitch - 7) };
        // + LAYER: another Drums or Sampler layer, up to four of each (the user, 18 Dec)
        add.setBounds (124, 0, 78, 18);
        add.setEnabled ((int) ctx.P().drums.size() < nb::kMaxDrums - 1 || ctx.P().samplers < nb::kMaxSamplers || ctx.P().inUse != 15);
    }

    Ctx& ctx;
    std::vector<int> shown;
    std::array<juce::Rectangle<int>, nb::kNumLayers> cards {};
    std::array<juce::Image, nb::kNumLayers> pics {};
    std::array<float, nb::kNumLayers> headShown {}, lightShown {};
    std::array<uint32_t, nb::kMaxDrums> seen {};
    float pictureScale = 1.0f, swingSeen = 0.0f;
    bool dirty = true;
    int ticks = 0;
    Pill add { "+ LAYER" };
    int hover = -1, dragging = -1, dragX = 0;
    juce::Rectangle<int> hoverRect;
    float dragFrom = 0.0f;
};

// ================================================================== the rooms' names
// The open layer's own room, then the rooms of the whole preset. Between the scenes and the modes in the Drums room; at
// the display's top in every other, with a few words on what the room is for.
class RoomNames final : public juce::Component, public Part, public juce::SettableTooltipClient
{
public:
    explicit RoomNames (Ctx& c) : ctx (c) {}
    void refresh() override
    {
        items.clear();
        const int l = ctx.roomLayer >= 0 && nb::layerExists (ctx.P(), ctx.roomLayer) ? ctx.roomLayer : firstWithRoom();
        if (l >= 0) items.push_back ({ nb::layerName (l), l, -1, {} });
        static const char* n[] = { "Key map", "FX", "Mod", "Jack", "Mix", "Stereo" }; static const int r[] = { 3, 5, 6, 4, 7, 8 };
        for (int i = 0; i < 6; ++i) items.push_back ({ n[i], -1, r[i], {} });
        place(); repaint();
    }
    void resized() override { place(); }
    void paint (juce::Graphics& g) override
    {
        const bool page = ctx.room != 0; glass::on (page ? glass::On::Page : glass::On::Glass);
        g.setFont (glass::sans (page ? 14.0f : 13.0f));
        for (int i = 0; i < (int) items.size(); ++i) { g.setColour (glass::ink (chosen (items[(size_t) i]) || i == hover ? 0 : 1)); g.drawText (items[(size_t) i].name, items[(size_t) i].r, juce::Justification::centred, false); }
        if (! page) return;
        for (const auto& it : items) if (chosen (it)) { g.setColour (glass::tint (glass::accent())); g.fillRoundedRectangle (it.r.toFloat().withTop ((float) it.r.getBottom() - 4.0f).withHeight (1.6f).reduced (9.0f, 0.0f), 0.8f); }
        g.setColour (glass::ink (1).withMultipliedAlpha (0.8f)); g.setFont (glass::sans (12.5f)); g.drawText (what(), getLocalBounds().withTrimmedLeft (items.empty() ? 0 : items.back().r.getRight() + 16).withTrimmedRight (10), juce::Justification::centredRight, true);
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = at (e.getPosition()); if (i < 0) return; const auto it = items[(size_t) i];
        if (e.mods.isPopupMenu() && it.room == 7) { wholeMenu(); return; }            // Mix: the whole mix can be sent to an effect too
        if (it.layer >= 0) openLayer (ctx, it.layer); else openRoom (ctx, it.room);
    }
private:
    struct Item { juce::String name; int layer, room; juce::Rectangle<int> r; };
    bool chosen (const Item& it) const { return it.layer >= 0 ? ctx.room == (int) nb::layerKind (it.layer) && ctx.room < 3 : ctx.room == it.room; }
    int firstWithRoom() const { for (int k : shownLayers (ctx.P())) if (nb::layerKind (k) != nb::kLayerSampler) return k; return -1; }
    int at (juce::Point<int> p) const { for (int i = 0; i < (int) items.size(); ++i) if (items[(size_t) i].r.contains (p)) return i; return -1; }
    juce::String what() const
    {
        switch (ctx.room)
        {
            case 1: return "draw with sound";
            case 2: return "a grid of up to 64 sounds";
            case 3: return "which keys start what";
            case 4: return "glitch on the swung triplet grid, while it is held";
            case 5: return "what acts on the whole preset";
            case 6: return "what moves the knobs";
            case 7: return tabFxCount (ctx.P(), nb::kTabWhole) > 0 ? "through " + tabFxLine (ctx.P(), nb::kTabWhole) : juce::String ("every layer's and lane's level");
            case 8: return "where each sound stands";
            default: return {};
        }
    }
    void place()
    {
        const bool page = ctx.room != 0; const auto f = glass::sans (page ? 14.0f : 13.0f); int w = 0; std::vector<int> ws;
        for (const auto& it : items) { ws.push_back ((int) std::ceil (nsui::textW (f, it.name)) + (page ? 26 : 22)); w += ws.back(); }
        int x = page ? 0 : std::max (0, (getWidth() - w) / 2);
        for (size_t i = 0; i < items.size(); ++i) { items[i].r = { x, 0, ws[i], getHeight() }; x += ws[i]; }
    }
    void wholeMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader ("THE WHOLE MIX");
        addTabFxMenu (m, ctx, nb::kTabWhole, 200);
        juce::Component::SafePointer<RoomNames> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int r) { if (safe != nullptr) tabFxMenu (safe->ctx, nb::kTabWhole, 200, r); });
    }
    Ctx& ctx;
    std::vector<Item> items;
    int hover = -1;
};

// ================================================================== the glass's colours
// Night or day, how clear the glass is, and twenty-four colours of it. A change is seen at once and kept for every
// NeoBeat on this computer.
class Skins final : public juce::Component, public Part
{
public:
    explicit Skins (Ctx& c) : ctx (c), times ({ "NIGHT", "DAY" })
    {
        addAndMakeVisible (times); addAndMakeVisible (see);
        times.onSelect = [this] (int i) { auto k = glass::choice(); k.day = i == 1; glass::choose (k); refresh(); };
        see.setRange (0.0, 100.0, 1.0);
        see.onValueChange = [this] { auto k = glass::choice(); (k.day ? k.light : k.night) = (float) see.getValue() / 100.0f; glass::choose (k, ! see.isMouseButtonDown()); repaint(); };
        see.onDragEnd = [] { glass::choose (glass::choice()); };
        see.setTooltip ("From frosted to clear. Night and day each keep their own");
    }
    void refresh() override { times.setSelected (glass::choice().day ? 1 : 0); see.setValue (glass::clear() * 100.0f, juce::dontSendNotification); repaint(); }
    void resized() override { times.setBounds (30, 28, getWidth() - 60, 30); see.setBounds (28, 88, getWidth() - 56, 22); }
    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (12.0f));
        const auto r = juce::Rectangle<int> (30, 68, getWidth() - 60, 18); g.setFont (glass::sans (13.0f));
        g.setColour (glass::ink (1)); g.drawText ("Frosted", r, juce::Justification::centredLeft); g.drawText ("Clear", r, juce::Justification::centredRight);
        g.setColour (glass::ink (0)); g.drawText ("Transparency " + juce::String (juce::roundToInt (glass::clear() * 100.0f)) + "%", r, juce::Justification::centred);
        const auto& all = glass::colours();
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto q = row (i); const bool on = i == glass::choice().colour; const auto c = juce::Rectangle<float> (28.0f, 16.0f).withPosition ((float) q.getX(), (float) q.getCentreY() - 8.0f);
            auto tone = [&] (float k) { return juce::Colour::fromFloatRGBA (std::pow (all[(size_t) i].pane[0], k), std::pow (all[(size_t) i].pane[1], k), std::pow (all[(size_t) i].pane[2], k), 1.0f); };
            g.setGradientFill (juce::ColourGradient::vertical (tone (0.45f), c.getY(), tone (0.8f), c.getBottom())); g.fillRoundedRectangle (c, 8.0f);
            g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawRoundedRectangle (c.reduced (0.5f), 7.5f, 1.0f);
            if (on) { g.setColour (glass::ink (0)); g.drawRoundedRectangle (c.expanded (2.0f), 10.0f, 1.5f); }
            g.setColour (glass::ink (on || i == hover ? 0 : 1)); g.setFont (glass::sans (13.0f)); g.drawText (all[(size_t) i].name, q.withTrimmedLeft (38), juce::Justification::centredLeft, true);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { int h = -1; for (int i = 0; i < (int) glass::colours().size(); ++i) if (row (i).contains (e.getPosition())) h = i; if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < (int) glass::colours().size(); ++i) if (row (i).contains (e.getPosition())) { auto k = glass::choice(); k.colour = i; glass::choose (k); repaint(); }
    }
private:
    juce::Rectangle<int> row (int i) const { const int w = (getWidth() - 60) / 2; return { 30 + (i / 12) * w, 122 + (i % 12) * 27, w - 4, 27 }; }
    Ctx& ctx;
    Segmented times;
    juce::Slider see { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    int hover = -1;
};

// ================================================================== the levers (step 5)
// Eight levers at the strip's left end, where the wheels sit on a keyboard: a glass bead on a steel rod. Each is Ableton's
// Lever n; the middle moves nothing, up adds to what the lever is on, down takes away. Touching one lights everything it
// moves, and the top of the window says what that is. Double-click a name to rename it.
class LeverBank final : public juce::Component
{
public:
    explicit LeverBank (Ctx& c) : ctx (c)
    {
        for (int l = 0; l < nb::kLevers; ++l)
            if (auto* prm = ctx.proc.apvts.getParameter ("lever" + juce::String (l + 1)))
            {
                att[(size_t) l] = std::make_unique<juce::ParameterAttachment> (*prm, [this, l] (float v) { value[(size_t) l] = v; repaint(); }, nullptr);
                att[(size_t) l]->sendInitialUpdate();
            }
    }
    static constexpr int kW = 37;
    // drawn in its own space: the window's x 59 to 355 and y 748 to 852. The bead stands nearer the eye than its rod, so it is
    // drawn a little towards the middle of the window's far side, as in the picture of the box
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        for (int l = 0; l < nb::kLevers; ++l)
        {
            const float v = value[(size_t) l], off = std::abs (v - 0.5f); const auto c = beadAt (l, v); const bool lit = ctx.litLever == l;
            if (off > 0.004f || lit)
            {   // the light in it, as strong as what it adds or takes away
                const auto col = glass::lamp (glass::accent()); const float a = std::min (0.75f, off * 1.8f + (lit ? 0.3f : 0.0f));
                g.setGradientFill (juce::ColourGradient (col.withAlpha (a), c.x, c.y, col.withAlpha (0.0f), c.x + 20.0f, c.y, true)); g.fillEllipse (juce::Rectangle<float> (40.0f, 40.0f).withCentre (c));
            }
            glass::leverBead (g, l, c);
            if (off > 0.004f || lit) { const auto col = glass::lamp (glass::accent()); g.setColour (col.interpolatedWith (juce::Colours::white, 0.4f).withAlpha (std::min (0.9f, off * 2.4f + (lit ? 0.4f : 0.0f)))); g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (c)); }
            g.setColour (glass::ink (lit ? 0 : 1)); g.setFont (glass::sans (11.5f));
            g.drawFittedText (juce::String (ctx.P().levers[(size_t) l].name), nameArea (l), juce::Justification::centred, 1, 0.75f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int l = leverAt (e.getPosition());
        if (l < 0) return;
        if (e.mods.isPopupMenu()) { menu (l); return; }
        if (nameArea (l).contains (e.getPosition())) return;      // a name: double-click renames
        // Touching a lever only lights what it moves; it changes when it is dragged, by how far, not to where the
        // pointer landed, so the short throw still gives fine control (shift for finer still).
        dragging = l; dragFrom = value[(size_t) l]; moved = false;
        light (l);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || ! att[(size_t) dragging]) return;
        if (! moved) { if (e.getDistanceFromDragStartY() == 0) return; moved = true; att[(size_t) dragging]->beginGesture(); }
        const float v = juce::jlimit (0.0f, 1.0f, dragFrom - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 600.0f : 150.0f));
        att[(size_t) dragging]->setValueAsPartOfGesture (v);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0 && moved && att[(size_t) dragging]) att[(size_t) dragging]->endGesture();
        dragging = -1; moved = false;
        light (-1);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int l = leverAt (e.getPosition());
        if (l < 0) return;
        if (nameArea (l).contains (e.getPosition())) { rename (l); return; }
        if (att[(size_t) l]) att[(size_t) l]->setValueAsCompleteGesture (0.5f);     // back to the middle: moves nothing
    }
    void refresh() { repaint(); }

private:
    static juce::Point<float> beadAt (int l, float v) { const float x = 78.0f + 37.0f * (float) l; return { x + (x - 720.0f) * 0.00328f - 59.0f, 792.1f - 748.0f + (0.5f - v) * 48.0f }; }
    juce::Rectangle<int> column (int l) const { return { l * kW, 0, kW, getHeight() }; }
    juce::Rectangle<int> nameArea (int l) const { const auto c = column (l); return { c.getX() - 2, 82, c.getWidth() + 4, 17 }; }
    int leverAt (juce::Point<int> p) const { for (int l = 0; l < nb::kLevers; ++l) if (column (l).contains (p)) return l; return -1; }
    void light (int l)
    {
        ctx.litLever = l;
        if (auto* top = getTopLevelComponent()) top->repaint();     // the knobs it moves light up, or go back
        repaint();
    }
    // Renamed in place, in a small text box over the lever's name: a separate window would be the only desktop
    // window the strip opens (and the host test's display cannot take one).
    void rename (int l)
    {
        finishRename (false);
        renaming = l;
        nameEd = std::make_unique<juce::TextEditor>();
        nameEd->setFont (glass::sans (12.0f));
        nameEd->setJustification (juce::Justification::centred);
        nameEd->setInputRestrictions (14);
        nameEd->setText (ctx.P().levers[(size_t) l].name, false);
        const auto c = column (l);
        nameEd->setBounds (juce::jlimit (0, std::max (0, getWidth() - 96), c.getCentreX() - 48), 78, 96, 22);
        juce::Component::SafePointer<LeverBank> safe (this);
        auto later = [safe] (bool keep) { juce::MessageManager::callAsync ([safe, keep] { if (safe != nullptr) safe->finishRename (keep); }); };
        nameEd->onReturnKey = [later] { later (true); };
        nameEd->onEscapeKey = [later] { later (false); };
        nameEd->onFocusLost = [later] { later (true); };
        addAndMakeVisible (*nameEd);
        nameEd->grabKeyboardFocus();
        nameEd->selectAll();
    }
    void finishRename (bool keep)
    {
        if (nameEd == nullptr) return;
        const int l = renaming;
        const auto name = nameEd->getText().trim();
        auto ed = std::move (nameEd);       // gone from the strip before anything below repaints it
        renaming = -1;
        if (keep && l >= 0 && name.isNotEmpty() && name.toStdString() != ctx.P().levers[(size_t) l].name)
        {
            ctx.P().levers[(size_t) l].name = name.toStdString();
            ctx.changed(); ctx.commit();
        }
        repaint();
    }
    void menu (int l)
    {
        juce::PopupMenu m;
        const auto& lv = ctx.P().levers[(size_t) l];
        m.addSectionHeader ("Lever " + juce::String (l + 1) + ": " + juce::String (lv.name));
        m.addItem (1, "Back to the middle (moves nothing)");
        m.addItem (2, "Rename");
        m.addSeparator();
        if (lv.targets.empty()) m.addItem (-1, "Nothing on it yet: right-click a knob and choose Put on a lever", false);
        for (size_t i = 0; i < lv.targets.size(); ++i)
            m.addItem (100 + (int) i, "Take off: " + leverTargetText (lv.targets[i].dest) + " (" + juce::String (juce::roundToInt (lv.targets[i].depth * 100.0f)) + " % at the top)");
        m.addSeparator();
        m.addItem (3, "Back to how a new preset starts", true);
        juce::Component::SafePointer<LeverBank> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, l] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& c = safe->ctx;
            if (r == 1 && safe->att[(size_t) l]) safe->att[(size_t) l]->setValueAsCompleteGesture (0.5f);
            if (r == 2) safe->rename (l);
            if (r == 3) { c.P().levers[(size_t) l] = nb::defaultLevers()[(size_t) l]; c.changed(); c.commit(); }
            if (r >= 100)
            {
                auto& t = c.P().levers[(size_t) l].targets;
                if (r - 100 < (int) t.size()) { t.erase (t.begin() + (r - 100)); c.changed(); c.commit(); }
            }
            safe->repaint();
        });
    }

    Ctx& ctx;
    std::array<std::unique_ptr<juce::ParameterAttachment>, nb::kLevers> att;
    std::array<float, nb::kLevers> value {};
    int dragging = -1;
    float dragFrom = 0.5f;
    bool moved = false;
    std::unique_ptr<juce::TextEditor> nameEd;
    int renaming = -1;
};

// ================================================================== the keys
// Five octaves of clear keys, C1 to C6. A key that plays something carries a point of light in the colour of its layer:
// the Drums lanes on their keys, the Sampler's samples, the Layermax patterns and the scenes the key map puts there.
class KeyStrip final : public juce::Component, public Part, public juce::SettableTooltipClient
{
public:
    explicit KeyStrip (Ctx& c) : ctx (c), levers (c)
    {
        addAndMakeVisible (levers);
        setTooltip ("Each key in the colour of the layer it plays. Press one to hear it; lower on the key plays it harder.");
    }
    static constexpr int kLow = 36, kHigh = 96;   // C1 to C6, as in the picture

    void refresh() override
    {
        owner.fill (-1);
        const auto& P = ctx.P();
        for (const auto& z : P.keymap.zones)
        {
            // a key shows a layer's colour only where the layer also listens (its key range in the Layer tab)
            const int layer = nb::zoneLayer (z);
            const auto& m = P.layerMix[(size_t) layer];
            for (int n = std::max ({ 0, z.loKey, m.keyLo }); n <= std::min ({ 127, z.hiKey, m.keyHi }); ++n) if (owner[(size_t) n] < 0) owner[(size_t) n] = layer;
        }
        // a Drums layer in KEY mode with no Sequence zone of its own: every key it hears starts its sequence, so
        // they show its colour (a Sequence zone shows through the zones above)
        starts.fill (false);
        for (int d = (int) P.drums.size(); d >= 0; --d)
        {
            if (modeOf (d) != 1) continue;
            const auto& m = P.layerMix[(size_t) nb::drumsLayer (d)];
            for (int n = std::max (0, m.keyLo); n <= std::min (127, m.keyHi); ++n) if (startsAt (d, n)) { starts[(size_t) n] = true; if (! zoned (d)) owner[(size_t) n] = nb::drumsLayer (d); }
        }
        modesSeen = modesNow();
        levers.refresh();
        repaint();
    }
    void tick() override
    {
        // a layer switched to or from KEY mode changes the colours
        if (modesNow() != modesSeen) refresh();
    }
    void move() override
    {   // a pressed key's light comes quickly and goes slowly
        for (int i = 0; i <= kHigh - kLow; ++i)
        {
            auto& a = glowOf[(size_t) i]; const float to = held == kLow + i ? 1.0f : 0.0f; if (a == to) continue;
            a += (to - a) * (to > a ? 0.5f : 0.12f); if (std::abs (a - to) < 0.02f) a = to;
            repaint (keyRect (kLow + i).getSmallestIntegerContainer().expanded (5));
        }
    }
    void resized() override { levers.setBounds (15, 0, LeverBank::kW * nb::kLevers, getHeight()); }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Glass);
        const float pale = glass::darkInk() ? 0.6f : 1.0f;
        auto edges = [&] (int n, float a, int layer)
        {   // the light along a key's edges, cut from the picture of all of them lit
            const auto r = keyRect (n).expanded (3.0f); const auto win = r.translated ((float) lay::strip().getX(), (float) lay::strip().getY());
            glass::shine (g, glass::Light::Keys, r, a * pale, layer, 0, win.translated (-364.0f, -746.0f));
        };
        const auto clip = g.getClipBounds();
        for (int pass = 0; pass < 2; ++pass)
            for (int n = kLow; n <= kHigh; ++n)
            {
                if (isBlack (n) != (pass == 1)) continue;
                const auto r = keyRect (n); if (! clip.intersects (r.getSmallestIntegerContainer().expanded (4))) continue;
                const int own = owner[(size_t) n]; const float a = glowOf[(size_t) (n - kLow)];
                if (starts[(size_t) n]) edges (n, 0.45f, own >= 0 ? own : glass::accent());
                if (a > 0.01f)
                {
                    const auto c = glass::lamp (own >= 0 ? own : glass::accent());
                    g.setGradientFill (juce::ColourGradient::vertical (c.withAlpha ((pass == 1 ? 0.16f : 0.03f) * a), r.getY(), c.withAlpha ((pass == 1 ? 0.62f : 0.55f) * a), r.getBottom())); g.fillRoundedRectangle (r, 3.0f);
                    edges (n, a, own >= 0 ? own : glass::accent());
                }
                if (own >= 0)
                {
                    const auto c = glass::tint (own);
                    if (pass == 0) { const juce::Point<float> at (r.getCentreX(), 80.6f); g.setColour (c.withAlpha (0.28f)); g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (at)); g.setColour (c); g.fillEllipse (juce::Rectangle<float> (5.4f, 5.4f).withCentre (at)); }
                    else { g.setColour (glass::lamp (own)); g.fillRoundedRectangle (juce::Rectangle<float> (7.0f, 2.4f).withCentre ({ r.getCentreX(), r.getBottom() - 7.0f }), 1.2f); }
                }
            }
        // the octaves' names, on the edge of the box under their C
        g.setFont (glass::sans (10.5f)); g.setColour (glass::ink (1).withMultipliedAlpha (0.8f));
        for (int n = kLow; n <= kHigh; n += 12) g.drawText (noteName (n), keyRect (n).withY (62.0f).withHeight (12.0f).toNearestInt(), juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { keyMenu (noteAt (e.getPosition())); return; }
        press (noteAt (e.getPosition()), e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; const int n = noteAt (e.getPosition()); if (n != held) { release(); press (n, e); } }
    void mouseUp (const juce::MouseEvent&) override { release(); }

private:
    static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    // the keys as the picture has them: 36 white ones, 28 wide, from the window's 372, 754
    static juce::Rectangle<float> keyRect (int n)
    {
        int w = 0; for (int m = kLow; m < n; ++m) if (! isBlack (m)) ++w;
        const float x = 372.0f - (float) lay::strip().getX() + 28.0f * (float) w, y = 754.0f - (float) lay::strip().getY();
        return isBlack (n) ? juce::Rectangle<float> (x - 8.5f, y, 17.0f, 55.0f) : juce::Rectangle<float> (x + 0.9f, y, 26.2f, 90.0f);
    }
    int noteAt (juce::Point<int> p) const
    {
        for (int pass = 1; pass >= 0; --pass) for (int n = kLow; n <= kHigh; ++n) if (isBlack (n) == (pass == 1) && keyRect (n).expanded (0.9f, 0.0f).contains (p.toFloat())) return n;
        return -1;
    }
    void press (int n, const juce::MouseEvent& e)
    {
        if (n < 0) return;
        held = n;
        const auto a = keyRect (kLow);
        const float vel = juce::jlimit (0.2f, 1.0f, 0.35f + 0.65f * ((float) e.getPosition().y - a.getY()) / a.getHeight());
        ctx.proc.auditionNote (n, vel);
    }
    void release() { if (held >= 0) ctx.proc.auditionNoteOff (held); held = -1; }

    int modeOf (int d) const
    {
        if (d <= 0) return (int) ctx.proc.apvts.getRawParameterValue ("mode")->load();
        return d <= (int) ctx.P().drums.size() ? ctx.P().drums[(size_t) d - 1].mode : 0;
    }
    bool zoned (int d) const
    {
        for (const auto& z : ctx.P().keymap.zones) if (z.src == nb::ZoneSource::Sequence && z.index == d) return true;
        return false;
    }
    bool startsAt (int d, int note) const
    {
        if (! zoned (d)) return true;
        for (const auto& z : ctx.P().keymap.zones) if (z.src == nb::ZoneSource::Sequence && z.index == d && note >= z.loKey && note <= z.hiKey) return true;
        return false;
    }
    int modesNow() const { int m = 0; for (int d = 0; d <= (int) ctx.P().drums.size(); ++d) m = m * 3 + modeOf (d); return m * 8 + (int) ctx.P().drums.size(); }
    // Right-click a key: how it starts the sequence of the Drums layer it belongs to (step 8)
    void keyMenu (int note)
    {
        if (note < 0) return;
        menuNote = note;
        const auto& P = ctx.P();
        int d = -1;
        for (int k = 0; k <= (int) P.drums.size() && d < 0; ++k)
        {
            const auto& m = P.layerMix[(size_t) nb::drumsLayer (k)];
            if (modeOf (k) == 1 && startsAt (k, note) && note >= m.keyLo && note <= m.keyHi) d = k;   // C3 plays it as written
        }
        juce::PopupMenu menu;
        if (d < 0)
        {
            menu.addSectionHeader (noteName (note));
            menu.addItem (1, "Start the Drums sequence from every key (Key mode for Drums" + juce::String (ctx.firstDrums() ? "" : " " + juce::String (ctx.drums + 1)) + ")");
            menu.addItem (3, "Start the Drums sequence from this key only (a zone in the key map)");
        }
        else
        {
            const auto& k = d == 0 ? P.keys : P.drums[(size_t) d - 1].keys;
            menu.addSectionHeader (noteName (note) + " STARTS DRUMS" + (d > 0 ? " " + juce::String (d + 1) : juce::String()));
            menu.addItem (10, "Held: plays while the key is down", true, k.hold == 0);
            menu.addItem (11, "Latch: plays until a key is pressed again", true, k.hold == 1);
            menu.addSeparator();
            menu.addItem (20, "Starts on the next bar", true, k.start == 0);
            menu.addItem (21, "Starts on the next beat", true, k.start == 1);
            menu.addItem (22, "Starts at once", true, k.start == 2);
            menu.addSeparator();
            menu.addItem (30, "Transposed by the key", true, k.transpose);
            juce::PopupMenu groups;
            groups.addItem (40, "In no group", true, k.group == 0);
            for (int g = 1; g <= 4; ++g) groups.addItem (40 + g, "Group " + juce::String (g), true, k.group == g);
            menu.addSubMenu ("Group: starting one stops the others", groups);
            menu.addSeparator();
            menu.addItem (2, "Back to Host mode");
        }
        juce::Component::SafePointer<KeyStrip> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options(), [safe, d] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& ctx = safe->ctx;
            if (r == 1) { ctx.setMode (1); ctx.changed(); ctx.commit(); return; }
            if (r == 3)
            {   // one key, played as written on it; widen it in the key map
                nb::Zone z; z.name = "Drums " + std::to_string (ctx.drums + 1) + " sequence"; z.src = nb::ZoneSource::Sequence;
                z.index = ctx.firstDrums() ? 0 : ctx.drums; z.loKey = z.hiKey = z.root = safe->menuNote;
                if (ctx.P().keymap.layers.empty()) ctx.P().keymap.layers.push_back ({ "Drums", glass::lamp (nb::kLayerDrums).getARGB(), true });
                ctx.P().keymap.zones.push_back (z);
                ctx.setMode (1); ctx.changed(); ctx.commit(); return;
            }
            if (d < 0 || d > (int) ctx.P().drums.size()) return;
            if (r == 2)
            {
                if (d == 0) ctx.proc.setParam ("mode", 0.0f); else ctx.P().drums[(size_t) d - 1].mode = 0;
                ctx.changed(); ctx.commit(); return;
            }
            auto& k = d == 0 ? ctx.P().keys : ctx.P().drums[(size_t) d - 1].keys;
            if (r == 10 || r == 11) k.hold = r - 10;
            if (r >= 20 && r <= 22) k.start = r - 20;
            if (r == 30) k.transpose = ! k.transpose;
            if (r >= 40 && r <= 44) k.group = r - 40;
            ctx.changed(); ctx.commit();
        });
    }

    Ctx& ctx;
    LeverBank levers;
    std::array<int, 128> owner {};
    std::array<bool, 128> starts {};
    std::array<float, 61> glowOf {};
    int held = -1, modesSeen = -1, menuNote = 60;
};

// ================================================================== the start screen
// A new NeoBeat opens here, with nothing playing: one plate of the display per function, the presets under them with the
// search already focused, and the last eight you had open on the right. Drop a file on a plate to start with it. A
// project reopened in its host skips this; HOME brings it back.
class StartScreen final : public juce::Component, public Part, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit StartScreen (Ctx& c) : ctx (c)
    {
        setOpaque (true);
        browser = makeBrowser (ctx, false);
        addAndMakeVisible (*browser);
        browserOnLoaded (browser.get(), [this] { enter (0, 0); });
        browserOnClose (browser.get(), [this] { close(); });
        for (auto* b : { &back, &opensHere, &skins }) { addAndMakeVisible (b); glass::bare (*b); }
        back.getProperties().set ("strong", true);
        back.onClick = [this] { close(); };
        back.setTooltip ("Back to the preset as it is");
        opensHere.onClick = [this] { auto st = shared::Settings::load(); st.startupNjq.clear(); st.save(); refresh(); };
        skins.onClick = [this] { ctx.skins = ! ctx.skins; if (ctx.refreshAll) ctx.refreshAll(); };
        skins.setTooltip ("The glass: night or day, how clear it is, and its colour");
        skins.setVisible (false);
    }

    void refresh() override
    {
        recentFiles = ctx.proc.recent();
        const auto st = shared::Settings::load();
        startsOn = st.startupNjq.isNotEmpty() ? juce::File (st.startupNjq).getFileNameWithoutExtension() : juce::String();
        opensHere.setVisible (startsOn.isNotEmpty()); back.setVisible (ctx.P().inUse != 0);                     // a new one has nothing to go back to
        opensHere.setTooltip ("A new NeoBeat opens on your default preset, " + startsOn + ". Click to have it open on this screen instead");
        resized();
        repaint();
    }
    void visibilityChanged() override
    {
        if (isVisible()) { refresh(); browserOpen (browser.get()); }
        else browserRestore (browser.get());          // what was being tried goes back when the screen closes
    }
    void tick() override { if (auto* p = dynamic_cast<Part*> (browser.get())) p->tick(); }          // (the list ends what it plays after about a bar)
    // nothing moves until the pointer rests on something: then that part lights
    void move() override
    {
        if (! isVisible()) return;
        for (int i = 0; i < kTiles; ++i)
        {
            auto& e = glow[(size_t) i]; const float to = i == over || i == dropTile ? 1.0f : 0.0f; if (e == to) continue;
            e += (to - e) * 0.18f; if (std::abs (e - to) < 0.01f) e = to; repaint (tileRect (i));
        }
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Glass); glass::accent (nb::kLayerDrums);
        glass::paintBox (g, glass::Box::Drums, true);
        for (int l = 0; l < nb::kLevers; ++l) { const float x = 78.0f + 37.0f * (float) l; glass::leverBead (g, l, { x + (x - 720.0f) * 0.00328f, 792.1f }); }
        g.setFont (glass::display (25.0f, true)); g.setColour (glass::ink (0));
        g.drawText (ctx.P().inUse == 0 ? "Nothing playing. Choose where to begin." : "Choose where to go.", juce::Rectangle<int> (266, 40, 490, 36), juce::Justification::centredLeft, true);
        // the knobs of a sound that is not there yet
        for (int k = 0; k < 13; ++k) glass::knobCap (g, k < 8 ? juce::Point<float> (1144.0f + 64.0f * (float) (k % 4), k < 4 ? 318.0f : 446.0f) : juce::Point<float> (1138.0f + 51.0f * (float) (k - 8), 574.0f), 18.0f);
        g.setFont (glass::sans (13.0f)); g.setColour (glass::ink (1)); g.drawText (nb::kTester ? juce::String ("NeoBeat ") + nb::kVersion + ", for testing" : juce::String ("NeoBeat ") + nb::kVersion, juce::Rectangle<int> (67, 46, 180, 26), juce::Justification::centredLeft, false);
        glass::on (glass::On::Page);
        for (int i = 0; i < kTiles; ++i)
        {
            const auto r = tileRect (i); const float e = glow[(size_t) i];
            if (e > 0.01f) { g.setColour (glass::veil (0.07f * e)); juce::Path p; p.addRoundedRectangle ((float) r.getX(), (float) r.getY(), (float) r.getWidth(), (float) r.getHeight(), 20.0f, 20.0f, i == 0, i == kTiles - 1, i == 0, i == kTiles - 1); g.fillPath (p); }
            icon (g, i, r.toFloat(), 0.62f + 0.38f * e);
            g.setColour (glass::ink (0)); g.setFont (glass::display (17.0f)); g.drawText (tileNames[i], r.getX() + 20, r.getBottom() - 74, r.getWidth() - 24, 22, juce::Justification::centredLeft, true);
            g.setColour (glass::ink (1)); g.setFont (glass::sans (13.0f)); g.drawFittedText (tileLines[i], r.getX() + 20, r.getBottom() - 48, r.getWidth() - 28, 34, juce::Justification::topLeft, 2, 1.0f);
        }
        glass::on (glass::On::Glass);
        // the last ones you had open
        g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f)); g.drawText ("Recent", juce::Rectangle<int> (1116, 94, 250, 28), juce::Justification::centredLeft, false);
        g.setFont (glass::sans (13.5f));
        if (recentFiles.isEmpty()) { g.setColour (glass::ink (1)); g.setFont (glass::sans (13.0f)); g.drawFittedText ("What you open or save shows here.", juce::Rectangle<int> (1116, 128, 250, 20), juce::Justification::topLeft, 1); }
        for (int i = 0; i < recentFiles.size(); ++i)
        {
            const auto r = recentRow (i); const bool on = r.contains (hover);
            if (on) { g.setColour (glass::veil (0.07f)); g.fillRoundedRectangle (r.toFloat(), 11.0f); }
            g.setColour (glass::ink (on ? 0 : 1)); g.drawText (recentFiles[i].getFileNameWithoutExtension(), r.withTrimmedLeft (8).withTrimmedRight (6), juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        browser->setBounds (262, 343, 840, 391);
        back.setBounds (1290, 708, 84, 26);
        opensHere.setBounds (1108, 708, 176, 26);
        skins.setBounds (1108, 680, 60, 26);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        hover = e.getPosition(); const int t = tileAt (hover); over = t;
        setMouseCursor (t >= 0 || recentAt (hover) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        setTooltip (t >= 0 ? juce::String (tileTips[t]) : juce::String()); repaint (1100, 120, 280, 190);
    }
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; over = -1; repaint (1100, 120, 280, 190); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int i = recentAt (e.getPosition()); i >= 0) { settle(); openNjq (recentFiles[i]); return; }
        if (const int i = tileAt (e.getPosition()); i >= 0) { settle(); tile (i); }
    }
    // What was only being tried in the list goes back first. (It did when the screen closed, and took with it whatever had just been
    // chosen here: with the pointer once rested on a row, a tile opened its room without its layer, and a recent preset did not open.)
    void settle() { browserRestore (browser.get()); }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dropTile = tileAt ({ x, y }); }
    void fileDragExit (const juce::StringArray&) override { dropTile = -1; }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        dropTile = -1;
        if (files.isEmpty()) return;
        settle(); const juce::File f (files[0]);
        if (f.hasFileExtension ("njq")) { openNjq (f); return; }   // an .NJQ dropped anywhere opens
        switch (tileAt ({ x, y }))
        {
            case kDrums:
                if (f.isDirectory()) { enter (0, 0); ctx.overlay = 3; ctx.overlayFile = f.getFullPathName(); }    // the import asks: all, or the most musical
                else
                {   // one to a lane, from the first
                    bool any = false; for (int i = 0; i < files.size() && i < 16; ++i) if (ctx.proc.loadSample (i, juce::File (files[i]))) { ctx.proc.matchLevel (i); ctx.proc.teachLane (i); any = true; }
                    if (any) { enter (0, 0); ctx.select ({ Sel::Pad, 0 }); } else ctx.noSoundIn (files);
                }
                break;
            case kLayermax:
                if (f.isDirectory() ? ctx.proc.loadGridFolder (f) > 0 : ctx.proc.addGridSounds (NeoBeatProcessor::soundsIn (files), 0) > 0) enter (2, 2); else ctx.noSoundIn (files);
                break;
            case kSampler:
                if (const auto sounds = NeoBeatProcessor::soundsIn (files); sounds.size() > 1) { if (addKeySounds (ctx, sounds, 36, 0) > 0) enter (3, 3); else ctx.noSoundIn (files); }      // several: a key each, from C1
                else if (! sounds.isEmpty() && ctx.proc.loadFile (sounds[0]) != nullptr) { samplerZone (sounds[0]); enter (3, 3); }
                else ctx.noSoundIn (files);
                break;
            case kDesign:
                ctx.designFolder = f.isDirectory() ? f : f.getParentDirectory(); ctx.designing = true;
                break;
            default: break;
        }
        if (ctx.refreshAll) ctx.refreshAll();
    }

private:
    enum { kDrums, kLayermax, kMatrix, kSampler, kDesign, kAll };
    static constexpr int kTiles = nb::kPresetDesign ? (int) kAll : (int) kDesign;          // (Preset Design is the last: without it there are four)
    const char* tileNames[kAll] = { "Drums", "Layermax", "Matrixxxer", "Sampler", "Preset Design" };
    const char* tileLines[kAll] = { "Sixteen lanes, four scenes", "A grid of sixty-four sounds", "Draw with sound", "Your samples across the keys", "Ten presets from a folder" };
    const char* tileTips[kAll] = {
        "16 lanes and the sequencer, on the stock kit. Drop samples here, one to a lane, or a folder to make a kit of it",
        "A grid of up to 64 sounds. Drop samples or a folder here to fill its rows",
        "Draw with sound, or cut one sample into 32 cells",
        "Samples across the keys. Drop a sample here to spread it over them, or several to give each a key",
        "A folder of your sounds in, 60 presets out, in the vibe you pick. The ten best save themselves. Drop a folder here to start" };

    static juce::Rectangle<int> tileRect (int i) { const float w = 832.0f / (float) kTiles; const int a = juce::roundToInt (w * (float) i), b = juce::roundToInt (w * (float) (i + 1)); return { 266 + a, 94, b - a, 244 }; }
    juce::Rectangle<int> recentRow (int i) const { return { 1108, 124 + i * 22, 262, 22 }; }
    int recentAt (juce::Point<int> p) const { for (int i = 0; i < recentFiles.size(); ++i) if (recentRow (i).contains (p)) return i; return -1; }
    int tileAt (juce::Point<int> p) const { for (int i = 0; i < kTiles; ++i) if (tileRect (i).contains (p)) return i; return -1; }

    // each function as a few blocks of its own: hits, a grid, a drawn line, one long sound, rows of candidates
    static void icon (juce::Graphics& g, int i, juce::Rectangle<float> r, float b)
    {
        const float x0 = r.getX() + 20.0f, cy = r.getY() + 87.0f; const auto ink = glass::ink (0);
        auto rnd = [i] (int n) { const float x = std::sin ((float) n * 127.1f + (float) i * 311.7f) * 43758.5453f; return x - std::floor (x); };
        auto column = [&] (float x, float n, float w, float a, float l)
        {
            for (int k = 0; (float) k < n; ++k)
            {
                const float f = std::min (1.0f, n - (float) k), up = cy - (float) (k + 1) * 7.0f + 0.5f, down = cy + (float) k * 7.0f + 0.5f;
                g.setColour (ink.withAlpha (a * f * b)); g.fillRect (x, up, w, 6.0f); g.fillRect (x, down, w, 6.0f); g.setColour (ink.withAlpha (l * f * b)); g.fillRect (x, up, 0.9f, 6.0f); g.fillRect (x, down, 0.9f, 6.0f);
            }
        };
        if (i == 0) { static const float v[] = { 1, .3f, .55f, .3f, .85f, .42f, .6f, .3f }; for (int s = 0; s < 8; ++s) for (int k = 0; k < 7; ++k) { const float x = (float) s * 15.8f + (float) k * 2.6f; if (x < 124.0f) column (x0 + x, v[s] * std::exp (-(float) k * 0.5f) * 7.5f, std::min (13.0f, 126.0f - x), 0.1f, 0.6f); } }
        if (i == 1) for (int y = 0; y < 8; ++y) for (int q = 0; q < 8; ++q) { const float v = rnd (y * 8 + q); g.setColour (ink.withAlpha ((v > 0.62f ? 0.3f + 0.6f * v : 0.1f) * b)); g.fillRect (x0 + (float) q * 15.8f, r.getY() + 26.0f + (float) y * 15.4f, 14.0f, 13.6f); }
        if (i == 2) for (int s = 0; s < 42; ++s) { const float u = (float) s / 41.0f, m = std::sin (u * 5.4f + 0.4f) * 36.0f * (1.0f - u * 0.3f), n = 1.0f + 3.4f * std::sin (u * 3.14f); for (int k = 0; k < 5; ++k) { const float f = juce::jlimit (0.0f, 1.0f, n - std::abs ((float) k - 2.0f) * 1.4f); g.setColour (ink.withAlpha (std::max (0.0f, f * (0.75f - std::abs ((float) k - 2.0f) * 0.2f) * b))); g.fillRect (x0 + u * 124.0f, cy - m + ((float) k - 2.0f) * 7.0f, 2.2f, 6.0f); } }
        if (i == 3) for (int s = 0; s < 46; ++s) { const float u = (float) s / 45.0f, v = std::exp (-u * 2.7f) * (0.6f + 0.4f * rnd (s)); column (x0 + u * 124.0f, v * 9.0f, std::min (12.0f, 126.0f - u * 124.0f), 0.07f, 0.55f); }
        if (i == 4) for (int y = 0; y < 10; ++y) for (int s = 0; s < 24; ++s) { const float u = (float) s / 23.0f, v = std::abs (std::sin (u * (3.0f + (float) (y % 4)) * 3.14f + (float) y)) * std::exp (-std::fmod (u * 3.0f, 1.0f) * 1.6f); g.setColour (ink.withAlpha ((0.1f + 0.8f * v) * (1.0f - (float) y * 0.06f) * b)); g.fillRect (x0 + u * 121.0f, r.getY() + 26.0f + (float) y * 12.4f, 4.3f, 9.4f); }
    }

    void tile (int i)
    {
        switch (i)
        {
            case kDrums: enter (0, 0); break;
            case kLayermax: enter (2, 2); break;
            case kMatrix: enter (1, 1); break;
            case kSampler: enter (3, 3); break;
            case kDesign: ctx.designing = true; if (ctx.refreshAll) ctx.refreshAll(); break;
            default: break;
        }
    }
    void enter (int layer, int room)
    {
        // a fresh NeoBeat has no layer yet: the one chosen is the only one; otherwise it joins those there
        auto& P = ctx.P();
        P.inUse = P.inUse == 0 ? nb::useBit (layer) : (P.inUse | nb::useBit (layer));
        ctx.changed (false);
        ctx.layer = layer; ctx.room = room;
        ctx.home = false; ctx.proc.showStart.store (false);
        if (layer == 0) { ctx.drums = 0; ctx.select ({ Sel::Pad, ctx.pad }); }
        else if (layer == 2) ctx.select ({ Sel::Grid, 0 });
        else ctx.select ({ Sel::None, 0 });
        if (ctx.refreshAll) ctx.refreshAll();
    }
    void close() { settle(); if (ctx.P().inUse == 0) { ctx.P().inUse = 1; ctx.changed (false); } ctx.home = false; ctx.proc.showStart.store (false); if (ctx.refreshAll) ctx.refreshAll(); }
    void openNjq (const juce::File& f)
    {
        juce::String err;
        if (ctx.proc.openPreset (f, NeoBeatProcessor::Apply::Preset, 0, err)) { ctx.commit(); enter (0, 0); }      // a whole preset, or a kit as before
        else { ctx.noticesShown.removeString ("njq"); ctx.notify ("njq", "COULD NOT LOAD", err); }
    }
    // a sample spread across the keys from C1 to C6, its own pitch on C3
    void samplerZone (const juce::File& f)
    {
        auto& km = ctx.P().keymap;
        int layer = -1;
        for (int l = 0; l < (int) km.layers.size(); ++l) if (km.layers[(size_t) l].name == "Sampler") layer = l;
        if (layer < 0) { km.layers.push_back ({ "Sampler", glass::lamp (nb::kLayerSampler).getARGB(), true }); layer = (int) km.layers.size() - 1; }
        nb::Zone z; z.name = f.getFileNameWithoutExtension().toStdString(); z.layer = layer;
        z.src = nb::ZoneSource::Sample; z.file = f.getFullPathName().toStdString();
        z.loKey = 36; z.hiKey = 96; z.root = 60; z.keytrack = true;
        km.zones.push_back (z);
        ctx.changed (false);
    }
    Ctx& ctx;
    std::unique_ptr<juce::Component> browser;
    Pill back { "CONTINUE" }, opensHere { "OPEN HERE INSTEAD" }, skins { "SKINS" };
    juce::Array<juce::File> recentFiles;
    juce::String startsOn;
    juce::Point<int> hover { -1, -1 };
    std::array<float, kTiles> glow {};
    int over = -1, dropTile = -1;
};

// ================================================================== FX: the windows, BANDS and TONE
// The effects that act on the whole preset, each with what it is doing and a button to open it.
class FxRoom final : public juce::Component, public Part
{
public:
    explicit FxRoom (Ctx& c) : ctx (c)
    {
        for (int i = 0; i < 4; ++i) { addAndMakeVisible (open[i]); open[i].setButtonText ("OPEN"); }
        addAndMakeVisible (chains);
        chains.setTooltip ("Send a whole tab, or the whole mix, through reverbs and delays: up to four chains side by side. A right-click on a tab does the same.");
        chains.onClick = [this] { ctx.shutWindows(); ctx.chainTab = ctx.layer >= 0 ? ctx.layer : shownLayers (ctx.P()).empty() ? nb::kTabWhole : shownLayers (ctx.P()).front(); ctx.chainRow = ctx.chainSlot = 0; if (ctx.refreshAll) ctx.refreshAll(); };
        open[0].onClick = [this] { ctx.openWindow (true, ctx.fsSlot); };
        open[1].onClick = [this] { ctx.openWindow (false, ctx.bdSlot); };
        open[2].onClick = [this] { ctx.shutWindows(); ctx.bandsOpen = true; if (ctx.refreshAll) ctx.refreshAll(); };
        open[3].onClick = [this] { ctx.shutWindows(); ctx.toneOpen = true; if (ctx.refreshAll) ctx.refreshAll(); };
    }
    void refresh() override { repaint(); }
    void resized() override
    {
        for (int i = 0; i < 4; ++i) open[i].setBounds (card (i).getRight() - 98, card (i).getY() + 14, 84, 30);
        chains.setBounds (getWidth() - 14 - 176, 8, 176, 28);
    }
    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page);
        auto& P = ctx.P();
        int fsN = 0, bdN = 0, bands = 0;
        for (const auto& s : P.fs) fsN += s.on ? 1 : 0;
        for (const auto& s : P.bd) bdN += s.on ? 1 : 0;
        for (int p = 0; p < nb::kNumPads; ++p) bands += ctx.proc.getParam (ctx.proc.paramId (p, "bands")) > 0.001f ? 1 : 0;
        const auto& ch = P.chain;
        juce::StringArray tone;
        tone.add ("Colour: " + juce::String (nb::colourModeName (ch.colourMode)) + ", " + juce::String (juce::roundToInt (ch.colourAmount * 100.0f)) + "%");
        tone.add (juce::String ("Bus compressor: ") + (ch.compOn ? "on" : "off"));
        tone.add (juce::String ("Transient designer: ") + (ch.transientOn ? "on" : "off"));
        tone.add (juce::String ("Disperser: ") + (ch.disperserOn ? "on" : "off"));
        const bool eqFlat = ch.air == 0.5f && ch.fire == 0.5f && ch.stone == 0.5f;
        tone.add (juce::String ("Mastering EQ: ") + (eqFlat ? "flat" : "shaping"));
        const juce::String title[4] = { "FRICTION STRETCH", "BOUNCE DELAY", "BANDS", "TONE" };
        const juce::String what[4] = {
            juce::String (fsN) + " of 8 slots on. Stretches a lane's hit in time without changing its pitch.",
            juce::String (bdN) + " of 8 slots on. A bouncing-ball delay on a lane's hit.",
            juce::String (bands) + (bands == 1 ? " lane sends" : " lanes send") + " to it. The spectral delay: each lane reaches it through its Bands knob.",
            "The sound chain every sound passes through.\n" + tone.joinIntoString ("\n") };
        for (int i = 0; i < 4; ++i)
        {
            const auto r = card (i);
            paintWell (g, r.toFloat());
            g.setColour (C::text()); g.setFont (glass::display (18.0f));
            g.drawText (glass::say (title[i]), r.withTrimmedLeft (16).withHeight (40).translated (0, 8), juce::Justification::centredLeft, false);
            g.setColour (C::label()); g.setFont (font (13.0f));
            g.drawFittedText (what[i], r.reduced (16, 0).withTop (r.getY() + 54).withHeight (r.getHeight() - 70), juce::Justification::topLeft, 8, 1.0f);
        }
    }
private:
    juce::Rectangle<int> card (int i) const
    {
        const int w = (getWidth() - 28 - 12) / 2, h = (getHeight() - 52 - 12) / 2;
        return { 14 + (i % 2) * (w + 12), 44 + (i / 2) * (h + 12), w, h };
    }
    Ctx& ctx;
    Pill open[4], chains { "EFFECT CHAINS PER TAB" };
};

// ================================================================== MOD: the modulation sources
// The sources and where they go. Drag a source onto a knob in the inspector.
class ModRoom final : public juce::Component, public Part
{
public:
    explicit ModRoom (Ctx& c) : ctx (c), dock (makeDock (c)) { addAndMakeVisible (*dock); }
    void refresh() override { if (auto* p = dynamic_cast<Part*> (dock.get())) p->refresh(); }
    void tick() override { if (auto* p = dynamic_cast<Part*> (dock.get())) p->tick(); }
    void resized() override { dock->setBounds (getLocalBounds()); }
private:
    Ctx& ctx;
    std::unique_ptr<juce::Component> dock;
};

// ================================================================== MIX: every layer and lane level
class MixRoom final : public juce::Component, public Part
{
public:
    explicit MixRoom (Ctx& c) : ctx (c)
    {
        for (int k = 0; k < nb::kNumLayers; ++k)
        {
            auto* f = layer.add (new Fader (-60.0f, 12.0f));
            f->label = juce::String (nb::layerName (k)); f->layer = k;
            f->onChange = [this, k] (float v) { ctx.P().layerMix[(size_t) k].levelDb = v; ctx.changed (false); };
            f->setTooltip ("This layer's level: everything it plays. Double-click for 0 dB, shift for fine steps.");
            addAndMakeVisible (f);
            for (int b = 0; b < 2; ++b)
            {
                auto* p = ms.add (new Pill (b == 0 ? "M" : "S", true));
                p->onClick = [this, k, b, p] { auto& m = ctx.P().layerMix[(size_t) k]; (b == 0 ? m.mute : m.solo) = p->getToggleState(); ctx.changed (false); };
                p->setTooltip (b == 0 ? "Mute this layer" : "Solo: hear only the soloed layers");
                addAndMakeVisible (p);
            }
        }
        master = std::make_unique<Fader> (-30.0f, 6.0f);
        master->label = "Master";
        master->onChange = [this] (float v) { ctx.proc.setParam ("master", v); };
        master->setTooltip ("The master volume, after the sound chain's EQ and before the peak control");
        addAndMakeVisible (*master);
        for (int p = 0; p < nb::kNumPads; ++p)
        {
            auto* prm = ctx.proc.apvts.getParameter (ctx.proc.paramId (p, "level"));
            const auto range = prm != nullptr ? prm->getNormalisableRange() : juce::NormalisableRange<float> (-60.0f, 24.0f);
            auto* f = lane.add (new Fader (range.start, range.end));
            f->label = juce::String (p + 1).paddedLeft ('0', 2);
            f->onChange = [this, p] (float v) { ctx.setLane (p, "level", v); };
            addAndMakeVisible (f);
            auto* m = laneMute.add (new Pill ("M", true));
            m->onClick = [this, p, m] { ctx.setLane (p, "mute", m->getToggleState() ? 1.0f : 0.0f); };
            m->setTooltip ("Mute this lane");
            addAndMakeVisible (m);
        }
    }
    void refresh() override
    {
        for (int k = 0; k < nb::kNumLayers; ++k)
        {
            const auto& m = ctx.P().layerMix[(size_t) k];
            layer[k]->setValue (m.levelDb);
            ms[2 * k]->setToggleState (m.mute, juce::dontSendNotification);
            ms[2 * k + 1]->setToggleState (m.solo, juce::dontSendNotification);
        }
        for (int p = 0; p < nb::kNumPads; ++p) lane[p]->setTooltip (ctx.laneName (p) + ": its level. Double-click for 0 dB.");
        resized();
        tick();
    }
    void tick() override
    {
        master->setValue (ctx.proc.getParam ("master"));
        for (int p = 0; p < nb::kNumPads; ++p)
        {
            lane[p]->setValue (ctx.lane (p, "level"));
            laneMute[p]->setToggleState (ctx.laneMuted (p), juce::dontSendNotification);
        }
    }
    void resized() override
    {
        const int top = 34, fh = 236;
        const auto layers = shownLayers (ctx.P());
        // as many layers as the preset holds, side by side; narrower when there are many
        const int step = std::min (110, (getWidth() - 160) / std::max (1, (int) layers.size()));
        for (int k = 0; k < nb::kNumLayers; ++k) { layer[k]->setVisible (false); ms[2 * k]->setVisible (false); ms[2 * k + 1]->setVisible (false); }
        for (int i = 0; i < (int) layers.size(); ++i)
        {
            const int k = layers[(size_t) i], x = 24 + i * step, fw = std::min (70, step - 8);
            layer[k]->setVisible (true); ms[2 * k]->setVisible (true); ms[2 * k + 1]->setVisible (true);
            layer[k]->setBounds (x, top, fw, fh);
            ms[2 * k]->setBounds (x + fw / 2 - 33, top + fh + 4, 32, 22);
            ms[2 * k + 1]->setBounds (x + fw / 2 + 1, top + fh + 4, 32, 22);
        }
        master->setBounds (getWidth() - 110, top, 80, fh);
        const int ly = top + fh + 58, lw = (getWidth() - 32) / nb::kNumPads, lh = getHeight() - ly - 30;
        for (int p = 0; p < nb::kNumPads; ++p)
        {
            lane[p]->setBounds (16 + p * lw, ly, lw - 2, lh);
            laneMute[p]->setBounds (16 + p * lw + 4, ly + lh + 4, lw - 10, 22);
        }
    }
    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page);
        g.setColour (C::text()); g.setFont (glass::display (16.0f));
        g.drawText ("The layers", 16, 6, 300, 20, juce::Justification::centredLeft);
        g.drawText ("The lanes of " + juce::String (nb::layerName (nb::drumsLayer (ctx.firstDrums() ? 0 : ctx.drums))), 16, 34 + 236 + 34, 500, 20, juce::Justification::centredLeft);
    }
private:
    Ctx& ctx;
    juce::OwnedArray<Fader> layer, lane;
    juce::OwnedArray<Pill> ms, laneMute;
    std::unique_ptr<Fader> master;
};

std::unique_ptr<juce::Component> makeLayerPanel (Ctx& c) { return std::make_unique<LayerPanel> (c); }
std::unique_ptr<juce::Component> makeRoomNames (Ctx& c) { return std::make_unique<RoomNames> (c); }
std::unique_ptr<juce::Component> makeSkins (Ctx& c) { return std::make_unique<Skins> (c); }
std::unique_ptr<juce::Component> makeKeyStrip (Ctx& c) { return std::make_unique<KeyStrip> (c); }
std::unique_ptr<juce::Component> makeStartScreen (Ctx& c) { return std::make_unique<StartScreen> (c); }
std::unique_ptr<juce::Component> makeFxRoom (Ctx& c) { return std::make_unique<FxRoom> (c); }
std::unique_ptr<juce::Component> makeModRoom (Ctx& c) { return std::make_unique<ModRoom> (c); }
std::unique_ptr<juce::Component> makeMixRoom (Ctx& c) { return std::make_unique<MixRoom> (c); }
} // namespace ui
