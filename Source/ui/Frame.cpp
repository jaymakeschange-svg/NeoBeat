// NeoBeat 3.0 - the frame (build step 3): the start screen, the layer panel on the left, the keyboard strip at
// the bottom, and the whole-preset rooms the frame adds (FX, MOD, MIX). The user's plan: "NeoBeat: a layered
// interface plan", "Opening NeoBeat: the start screen" and "The main window" - five regions that stay where
// they are in every room: the top bar, the layer panel, the room, the inspector and the keyboard strip.
//
// A preset holds four kinds of layer - Drums, Matrixxxer, Layermax, Sampler (Rt.h, Layer) - each with its own
// level, mute and solo on its card. Several layers of a kind come with step 4.
#include "UI.h"

namespace ui
{
juce::Colour layerColour (int k)
{
    // the first four kinds, then Drums 2-4 near the first Drums' teal and Sampler 2-4 near its violet, apart
    // enough to tell on the keyboard strip
    static const juce::uint32 c[] = { 0xff4fc7b4, 0xffe0a24a, 0xff8ea6f2, 0xffc58ee0,
                                      0xff3fa2d6, 0xff6fd47e, 0xff2f8f80,
                                      0xffe08ec2, 0xff9a7ee0, 0xffdcaaf2 };
    return juce::Colour (c[juce::jlimit (0, nb::kNumLayers - 1, k)]);
}
// the room a layer opens: Drums (any of them) the sequencer, then Matrixxxer, Layermax, and the key map for a Sampler
int roomOfLayer (int k) { static const int r[] = { 0, 1, 2, 3 }; return r[juce::jlimit (0, 3, nb::layerKind (k))]; }

// The order layers are shown in, everywhere: the plan's (Drums, Layermax, Matrixxxer, Sampler), as on the start
// screen, with each kind's extra layers after its first. The engine numbers them otherwise (nb::Layer), so cards,
// the legend, the mix and the Stereoroom map through this; a layer the preset does not hold is left out (nb::layerExists).
std::vector<int> shownLayers (const nb::Project& P)
{
    static constexpr int kOrder[nb::kNumLayers] = { nb::kLayerDrums, nb::kLayerDrums2, nb::kLayerDrums3, nb::kLayerDrums4, nb::kLayerGrid, nb::kLayerMatrix,
                                                    nb::kLayerSampler, nb::kLayerSampler2, nb::kLayerSampler3, nb::kLayerSampler4 };
    std::vector<int> v;
    for (int k : kOrder) if (nb::layerExists (P, k)) v.push_back (k);
    return v;
}

namespace
{

juce::String dbText (float db) { return db <= -59.5f ? juce::String ("off") : (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB"; }

// what a layer is doing, in a few words, for its card
juce::String layerState (Ctx& ctx, int k)
{
    auto& P = ctx.P();
    if (const int d = nb::drumsIndex (k); d >= 0)
    {
        const auto& ks = nb::kits();
        const int kit = d == 0 ? ctx.proc.currentKit.load() : P.drums[(size_t) d - 1].kit;
        static const char* modes[] = { "", " | Key", " | Pads" };
        const int mode = d == 0 ? (int) ctx.proc.apvts.getRawParameterValue ("mode")->load() : P.drums[(size_t) d - 1].mode;
        return juce::String (ks[(size_t) juce::jlimit (0, (int) ks.size() - 1, kit)].name) + " | 16 lanes" + modes[juce::jlimit (0, 2, mode)];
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
        return "Pattern " + juce::String (P.grid.current + 1) + (P.grid.play ? " | playing" : follows > 0 ? " | follows the lanes" : " | off");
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
    juce::Colour colour = C::teal();
    void setValue (float v) { if (v != value) { value = juce::jlimit (lo, hi, v); repaint(); } }
    float getValue() const { return value; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintLabel (g, label, getLocalBounds().removeFromTop (14), juce::Justification::centred, 6.5f);
        auto track = travel();
        paintWell (g, track.expanded (5.0f, 4.0f));
        const float y = yOf (value);
        g.setColour (colour.withAlpha (0.55f));
        g.fillRoundedRectangle (track.withTop (y), 2.5f);
        const float zero = yOf (0.0f);
        g.setColour (C::dim()); g.drawHorizontalLine ((int) zero, track.getX() - 7.0f, track.getRight() + 7.0f);
        auto cap = juce::Rectangle<float> (r.getCentreX() - 13.0f, y - 7.0f, 26.0f, 14.0f);
        paintPearl (g, cap, 5.0f);
        g.setColour (C::text()); g.setFont (font (10.0f));
        g.drawText (toText (value), getLocalBounds().removeFromBottom (14), juce::Justification::centred, true);
    }
    void mouseDown (const juce::MouseEvent& e) override { dragStart = value; dragY = e.position.y; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float range = hi - lo, perPixel = range / std::max (20.0f, travel().getHeight()) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        set (dragStart - (e.position.y - dragY) * perPixel);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (juce::jlimit (lo, hi, 0.0f)); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value + w.deltaY * (hi - lo) * 0.05f); }

private:
    juce::Rectangle<float> travel() const { return getLocalBounds().toFloat().reduced (0.0f, 22.0f).withSizeKeepingCentre (6.0f, (float) getHeight() - 52.0f); }
    float yOf (float v) const { auto t = travel(); return t.getBottom() - (v - lo) / (hi - lo) * t.getHeight(); }
    void set (float v) { v = juce::jlimit (lo, hi, v); if (v == value) return; value = v; repaint(); if (onChange) onChange (v); }
    float lo, hi, value = 0.0f, dragStart = 0.0f, dragY = 0.0f;
};

// ================================================================== the layer panel (left)
// A card per layer - its name, what it is doing, mute, solo, level - then the whole-preset rooms. Click a card or a
// room to open it. While Drums is open its sixteen lanes are listed under it, one click to pick a lane.
class LayerPanel final : public juce::Component, public Part
{
public:
    explicit LayerPanel (Ctx& c) : ctx (c)
    {
        addAndMakeVisible (add);
        add.setTooltip ("Add a layer: another Drums kit with its own 16 lanes and scenes, or another Sampler. Four of each at most.");
        add.onClick = [this] { addMenu(); };
        refresh();
    }

    void refresh() override { layout(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        paintPlate (g, getLocalBounds().toFloat());
        paintLabel (g, "LAYERS", { 12, 8, 120, 12 }, juce::Justification::centredLeft, 7.5f, C::dim());
        auto& P = ctx.P();
        for (int k : shown)
        {
            const auto c = cards[(size_t) k];
            const auto r = c.toFloat();
            const bool open = ctx.layer == k;
            paintPearl (g, r, 10.0f, open);
            if (! open && r.contains (hover.toFloat())) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, 10.0f); }
            g.setColour (layerColour (k)); g.fillRoundedRectangle (r.withWidth (5.0f).reduced (0.0f, 8.0f).translated (6.0f, 0.0f), 2.5f);
            const auto& m = P.layerMix[(size_t) k];
            const bool heard = ! m.mute && (! anySolo() || m.solo);
            g.setColour (heard ? C::text() : C::dim());
            g.setFont (caps (12.5f));
            g.drawText (juce::String (nb::layerName (k)).toUpperCase(), c.withTrimmedLeft (18).withHeight (24).translated (0, 4), juce::Justification::centredLeft, true);
            if (cardH >= 50)
            {
                g.setColour (C::dim()); g.setFont (font (10.5f));
                g.drawText (layerState (ctx, k), c.withTrimmedLeft (18).withTrimmedRight (8).withTop (c.getY() + 24).withHeight (14), juce::Justification::centredLeft, true);
            }
            // the level, as a bar along the card's foot: drag it, double-click for 0 dB
            const auto lv = levelBar (k).toFloat();
            g.setColour (juce::Colour (0x30000000)); g.fillRoundedRectangle (lv, 3.0f);
            const float f = (m.levelDb + 60.0f) / 72.0f;
            g.setColour (layerColour (k).withAlpha (heard ? 0.9f : 0.35f)); g.fillRoundedRectangle (lv.withWidth (lv.getWidth() * juce::jlimit (0.0f, 1.0f, f)), 3.0f);
            g.setColour (C::dim()); g.setFont (font (9.5f));
            // the level in numbers: above the bar on a full card, beside M and S on a short one
            const auto dbArea = cardH >= 50 ? levelBar (k).translated (0, -13).withHeight (12) : muteRect (k).translated (-50, 0).withWidth (46);
            g.drawText (dbText (m.levelDb), dbArea, juce::Justification::centredRight, false);
            pill (g, muteRect (k), "M", m.mute, juce::Colour (0xffd96b5a));
            pill (g, soloRect (k), "S", m.solo, juce::Colour (0xffe3c24a));
        }
        // the open Drums layer's lanes
        for (int p = 0; p < (int) laneRows.size(); ++p)
        {
            const auto r = laneRows[(size_t) p];
            const bool sel = ctx.room == 0 && ctx.pad == p;
            if (sel) paintPearl (g, r.toFloat(), 6.0f, true);
            else if (r.contains (hover)) { g.setColour (juce::Colours::white.withAlpha (0.3f)); g.fillRoundedRectangle (r.toFloat(), 6.0f); }
            g.setColour (C::text()); g.setFont (font (10.5f));
            g.drawText (juce::String (p + 1).paddedLeft ('0', 2) + "  " + ctx.laneName (p), r.withTrimmedLeft (8), juce::Justification::centredLeft, true);
        }
        if (! roomRows.empty())
            paintLabel (g, "ROOMS | THE WHOLE PRESET", { 12, roomRows.front().getY() - 18, 190, 12 }, juce::Justification::centredLeft, 7.5f, C::dim());
        static const char* roomNames[] = { "KEY MAP", "FX", "MOD", "JACK", "MIX", "STEREO" };
        static const char* roomLines[] = { "which keys start what", "windows, BANDS and TONE", "LFOs, envelope, random, XY", "IDM Jack and ROLL", "every layer and lane level",
                                           "where each sound stands" };
        for (int i = 0; i < (int) roomRows.size(); ++i)
        {
            const auto r = roomRows[(size_t) i];
            const bool open = ctx.layer < 0 && ctx.room == roomIndex (i);
            if (open) paintPearl (g, r.toFloat(), 8.0f, true);
            else if (r.contains (hover)) { g.setColour (juce::Colours::white.withAlpha (0.3f)); g.fillRoundedRectangle (r.toFloat(), 8.0f); }
            g.setColour (C::text()); g.setFont (caps (11.0f));
            g.drawText (roomNames[i], r.withTrimmedLeft (10).withWidth (70), juce::Justification::centredLeft, true);
            g.setColour (C::dim()); g.setFont (font (10.0f));
            g.drawText (roomLines[i], r.withTrimmedLeft (78).withTrimmedRight (6), juce::Justification::centredLeft, true);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { hover = e.getPosition(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.getPosition();
        dragging = -1;
        for (int k : shown)
        {
            auto& m = ctx.P().layerMix[(size_t) k];
            if (muteRect (k).contains (pt)) { m.mute = ! m.mute; ctx.changed (false); repaint(); return; }
            if (soloRect (k).contains (pt)) { m.solo = ! m.solo; ctx.changed (false); repaint(); return; }
            if (levelBar (k).expanded (0, 5).contains (pt))
            {
                if (e.getNumberOfClicks() > 1) { m.levelDb = 0.0f; ctx.changed (false); repaint(); return; }
                dragging = k; dragX = pt.x; dragFrom = m.levelDb; return;
            }
            if (cards[(size_t) k].contains (pt))
            {
                if (e.mods.isPopupMenu()) cardMenu (k);
                else open (k);
                return;
            }
        }
        for (int p = 0; p < (int) laneRows.size(); ++p)
            if (laneRows[(size_t) p].contains (pt))
            {
                ctx.room = 0; ctx.layer = nb::drumsLayer (ctx.drums); ctx.select ({ Sel::Pad, p });
                if (! e.mods.isPopupMenu()) ctx.audition (p, 0.85f);
                return;
            }
        for (int i = 0; i < (int) roomRows.size(); ++i)
            if (roomRows[(size_t) i].contains (pt))
            {
                ctx.room = roomIndex (i); ctx.layer = -1;
                if (ctx.room == 3) ctx.select ({ Sel::None, 0 });
                if (ctx.refreshAll) ctx.refreshAll();
                return;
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

private:
    static constexpr int kRooms = 6;      // Key Map, FX, Mod, Jack, Mix and the Stereoroom (step 6)
    static int roomIndex (int i) { static const int r[] = { 3, 5, 6, 4, 7, 8 }; return r[i]; }
    bool anySolo() const { for (const auto& m : ctx.P().layerMix) if (m.solo) return true; return false; }
    void open (int k)
    {
        ctx.layer = k; ctx.room = roomOfLayer (k);
        if (const int d = nb::drumsIndex (k); d >= 0) { ctx.drums = d; ctx.viewBar = 0; ctx.select ({ Sel::Pad, ctx.pad }); }
        else if (k == nb::kLayerGrid) ctx.select ({ Sel::Grid, 0 });
        else { if (const int s = nb::samplerIndex (k); s >= 0) ctx.sampler = s; ctx.select ({ Sel::None, 0 }); }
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
        m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
        {
            auto& P2 = ctx.P();
            auto first = [&] (int layer) { P2.inUse |= nb::useBit (layer); ctx.changed(); ctx.commit(); open (layer); };
            if (r == 1 && (P2.inUse & 1) == 0) { first (nb::kLayerDrums); return; }
            if (r == 2 && (P2.inUse & 8) == 0) { first (nb::kLayerSampler); return; }
            if (r == 4) { first (nb::kLayerGrid); return; }
            if (r == 5) { first (nb::kLayerMatrix); return; }
            if (r == 1) { const int d = ctx.proc.addDrumsLayer(); if (d > 0) { ctx.commit(); open (nb::drumsLayer (d)); } }
            if (r == 2) { const int s = ctx.proc.addSamplerLayer(); if (s > 0) { ctx.commit(); open (nb::samplerLayer (s)); } }
        });
    }
    void cardMenu (int k)
    {
        const int d = nb::drumsIndex (k), s = nb::samplerIndex (k);
        juce::PopupMenu m;
        m.addSectionHeader (juce::String (nb::layerName (k)).toUpperCase());
        m.addItem (1, "Open"); m.addItem (2, "Mute", true, ctx.P().layerMix[(size_t) k].mute); m.addItem (3, "Solo", true, ctx.P().layerMix[(size_t) k].solo);
        m.addItem (4, "Level back to 0 dB");
        m.addSeparator();
        if (d > 0 || s > 0) m.addItem (10, "Remove this layer (Undo brings it back)");
        else m.addItem (10, "The first layer of a kind stays", false);
        m.showMenuAsync (juce::PopupMenu::Options(), [this, k, d, s] (int r)
        {
            auto& mx = ctx.P().layerMix[(size_t) k];
            if (r == 1) open (k);
            if (r == 2) { mx.mute = ! mx.mute; ctx.changed (false); }
            if (r == 3) { mx.solo = ! mx.solo; ctx.changed (false); }
            if (r == 4) { mx.levelDb = 0.0f; ctx.changed (false); }
            if (r == 10)
            {
                if (d > 0) { ctx.proc.removeDrumsLayer (d); if (ctx.drums >= d) ctx.drums = std::max (0, ctx.drums - 1); }
                if (s > 0) { ctx.proc.removeSamplerLayer (s); if (ctx.sampler >= s) ctx.sampler = std::max (0, ctx.sampler - 1); }
                ctx.commit();
                open (d > 0 ? nb::drumsLayer (ctx.drums) : nb::samplerLayer (ctx.sampler));
            }
            if (ctx.refreshAll) ctx.refreshAll();
        });
    }
    juce::Rectangle<int> muteRect (int k) const { return { cards[(size_t) k].getRight() - 52, cards[(size_t) k].getY() + 7, 22, 18 }; }
    juce::Rectangle<int> soloRect (int k) const { return { cards[(size_t) k].getRight() - 28, cards[(size_t) k].getY() + 7, 22, 18 }; }
    juce::Rectangle<int> levelBar (int k) const { const auto c = cards[(size_t) k]; return { c.getX() + 18, c.getBottom() - 12, c.getWidth() - 28, 5 }; }
    static void pill (juce::Graphics& g, juce::Rectangle<int> r, const char* t, bool on, juce::Colour onColour)
    {
        g.setColour (on ? onColour : juce::Colour (0x22000000)); g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (on ? juce::Colours::black.withAlpha (0.8f) : C::dim()); g.setFont (caps (9.5f));
        g.drawText (t, r, juce::Justification::centred, false);
    }
    // Cards, + LAYER, the open Drums layer's lanes, then the rooms at the foot. With many layers the cards get
    // shorter (their second line goes), and if that is not enough the lane list goes: the sequencer shows the lanes.
    void layout()
    {
        const int w = getWidth() - 16;
        shown = shownLayers (ctx.P());
        for (auto& c : cards) c = {};
        laneRows.clear(); roomRows.clear(); addRow = {};
        const int roomsTop = getHeight() - kRooms * 23 - 8;
        const int avail = roomsTop - 20 - 24 - 30;                    // above the rooms' heading, below LAYERS, less + LAYER
        const int lanesH = nb::kNumPads * 14 + 4;
        const bool drumsOpen = nb::drumsIndex (ctx.layer) >= 0;
        cardH = 56;
        int need = (int) shown.size() * (cardH + 4) + (drumsOpen ? lanesH : 0);
        if (need > avail) { cardH = 42; need = (int) shown.size() * (cardH + 4) + (drumsOpen ? lanesH : 0); }
        const bool lanes = drumsOpen && need <= avail;
        int y = 24;
        for (int k : shown)
        {
            cards[(size_t) k] = { 8, y, w, cardH };
            y += cardH + 4;
            if (lanes && k == ctx.layer)
            {
                for (int p = 0; p < nb::kNumPads; ++p) laneRows.push_back ({ 14, y + p * 14, w - 6, 14 });
                y += lanesH;
            }
        }
        addRow = { 8, y + 2, w, 24 };
        // + LAYER: another Drums or Sampler layer, up to four of each (the user, 18 Dec)
        add.setBounds (addRow);
        add.setEnabled ((int) ctx.P().drums.size() < nb::kMaxDrums - 1 || ctx.P().samplers < nb::kMaxSamplers || ctx.P().inUse != 15);
        y = std::max (y + 46, roomsTop);
        for (int i = 0; i < kRooms; ++i) roomRows.push_back ({ 8, y + i * 23, w, 22 });
    }

    Ctx& ctx;
    std::vector<int> shown;
    int cardH = 56;
    std::array<juce::Rectangle<int>, nb::kNumLayers> cards {};
    std::vector<juce::Rectangle<int>> laneRows, roomRows;
    juce::Rectangle<int> addRow;
    Pill add { "+ LAYER" };
    juce::Point<int> hover { -1, -1 };
    int dragging = -1, dragX = 0;
    float dragFrom = 0.0f;
};

// ================================================================== the keyboard strip (bottom)
// What every key plays, in the colour of the layer it plays: the Drums lanes on their keys, the Sampler's samples,
// the Layermax patterns and the One Shot cells the key map puts on keys. Press a key to hear it. It folds away.
// ================================================================== the levers (step 5)
// Eight levers at the strip's left end, where the wheels sit on a keyboard. Each is Ableton's Lever n; the
// middle moves nothing, up adds to what the lever is on, down takes away. Touching one lights everything it
// moves, in its colour, and the status line says what that is. Double-click a name to rename it.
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
    static constexpr int kW = 36;
    void paint (juce::Graphics& g) override
    {
        paintLabel (g, "LEVERS", { 2, 0, 80, 12 }, juce::Justification::centredLeft, 8.0f);
        for (int l = 0; l < nb::kLevers; ++l)
        {
            const auto col = colour (l);
            const auto tr = track (l).toFloat();
            g.setColour (juce::Colour (0x26000000)); g.fillRoundedRectangle (tr, 4.0f);
            const float mid = tr.getCentreY(), y = yOf (l, value[(size_t) l]);
            // filled from the middle to the lever: what it adds or takes away
            g.setColour (col.withAlpha (ctx.litLever == l ? 0.95f : 0.7f));
            g.fillRoundedRectangle (juce::Rectangle<float> (tr.getX() + 3.0f, std::min (mid, y), tr.getWidth() - 6.0f, std::abs (y - mid) + 1.0f), 2.0f);
            g.setColour (juce::Colour (0x50000000)); g.drawHorizontalLine ((int) mid, tr.getX() + 1.0f, tr.getRight() - 1.0f);
            const auto knob = juce::Rectangle<float> (tr.getX() - 2.0f, y - 5.0f, tr.getWidth() + 4.0f, 10.0f);
            paintPearl (g, knob, 4.0f, ctx.litLever == l);
            g.setColour (col); g.fillRect (knob.reduced (4.0f, 4.0f));
            // its name under it, and its value above while it is touched
            // its name under it; its value is in the status line while it is touched
            g.setColour (ctx.litLever == l ? C::text() : C::dim()); g.setFont (caps (8.5f));
            g.drawFittedText (juce::String (ctx.P().levers[(size_t) l].name).toUpperCase(), nameArea (l), juce::Justification::centred, 1, 0.8f);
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
        if (auto* top = getTopLevelComponent()) top->repaint();     // the status line shows the new value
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
    juce::Colour colour (int l) const { return C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + l)); }
    juce::Rectangle<int> column (int l) const { return { l * kW, 14, kW, getHeight() - 14 }; }
    juce::Rectangle<int> track (int l) const { const auto c = column (l); return { c.getCentreX() - 7, c.getY() + 4, 14, c.getHeight() - 30 }; }
    juce::Rectangle<int> nameArea (int l) const { const auto c = column (l); return { c.getX() + 1, c.getBottom() - 22, c.getWidth() - 2, 20 }; }
    float yOf (int l, float v) const { const auto t = track (l).toFloat().reduced (0.0f, 5.0f); return t.getBottom() - v * t.getHeight(); }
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
        nameEd->setFont (font (11.0f));
        nameEd->setJustification (juce::Justification::centred);
        nameEd->setInputRestrictions (14);
        nameEd->setText (ctx.P().levers[(size_t) l].name, false);
        const auto c = column (l);
        nameEd->setBounds (juce::jlimit (0, std::max (0, getWidth() - 96), c.getCentreX() - 48), c.getBottom() - 24, 96, 22);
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
        m.addSectionHeader ("LEVER " + juce::String (l + 1) + " | " + juce::String (lv.name).toUpperCase());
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

class KeyStrip final : public juce::Component, public Part, public juce::SettableTooltipClient
{
public:
    explicit KeyStrip (Ctx& c) : ctx (c), levers (c)
    {
        addAndMakeVisible (levers);
        setTooltip ("Each key in the colour of the layer it plays. Press one to hear it; lower on the key plays it harder.");
        addAndMakeVisible (fold);
        fold.onClick = [this] { ctx.stripFolded = ! ctx.stripFolded; if (ctx.refreshAll) ctx.refreshAll(); };
        fold.setTooltip ("Fold the keyboard strip away, for a taller room, or bring it back");
    }
    static constexpr int kLow = 24, kHigh = 96;   // C0 to C6

    void refresh() override
    {
        fold.setButtonText (ctx.stripFolded ? "SHOW KEYS" : "FOLD");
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
        for (int d = (int) P.drums.size(); d >= 0; --d)
        {
            if (modeOf (d) != 1 || zoned (d)) continue;
            const auto& m = P.layerMix[(size_t) nb::drumsLayer (d)];
            for (int n = std::max (0, m.keyLo); n <= std::min (127, m.keyHi); ++n) owner[(size_t) n] = nb::drumsLayer (d);
        }
        modesSeen = modesNow();
        levers.refresh();
        levers.setVisible (! ctx.stripFolded);
        repaint();
    }
    void tick() override
    {
        // a key the strip holds shows as pressed; a layer switched to or from KEY mode changes the colours
        if (modesNow() != modesSeen) refresh();
    }
    void resized() override
    {
        fold.setBounds (getWidth() - 96, 8, 84, 24);
        levers.setBounds (12, 6, LeverBank::kW * nb::kLevers, getHeight() - 10);
    }

    void paint (juce::Graphics& g) override
    {
        paintPlate (g, getLocalBounds().toFloat());
        if (ctx.stripFolded) { paintLabel (g, "KEYS AND LEVERS", { 14, 10, 160, 12 }, juce::Justification::centredLeft, 8.0f); return; }
        const auto area = keysArea();
        // white keys
        for (int n = kLow; n <= kHigh; ++n)
        {
            if (isBlack (n)) continue;
            auto r = keyRect (n, area).toFloat();
            g.setColour (n == held ? juce::Colour (0xffd8e0dc) : juce::Colour (0xfff4f6f3)); g.fillRoundedRectangle (r, 3.0f);
            if (owner[(size_t) n] >= 0) { g.setColour (layerColour (owner[(size_t) n]).withAlpha (0.85f)); g.fillRoundedRectangle (r.withTop (r.getBottom() - 16.0f).reduced (2.0f, 2.0f), 2.0f); }
            g.setColour (juce::Colour (0x40000000)); g.drawRoundedRectangle (r, 3.0f, 0.8f);
            if (n % 12 == 0) { g.setColour (C::dim()); g.setFont (font (9.0f)); g.drawText (noteName (n), r.toNearestInt().withTrimmedBottom (18).withTrimmedTop ((int) r.getHeight() - 32), juce::Justification::centred, false); }
        }
        for (int n = kLow; n <= kHigh; ++n)
        {
            if (! isBlack (n)) continue;
            auto r = keyRect (n, area).toFloat();
            g.setColour (n == held ? juce::Colour (0xff59615d) : juce::Colour (0xff2b302d)); g.fillRoundedRectangle (r, 2.5f);
            if (owner[(size_t) n] >= 0) { g.setColour (layerColour (owner[(size_t) n])); g.fillRoundedRectangle (r.withTop (r.getBottom() - 10.0f).reduced (2.0f, 2.0f), 2.0f); }
        }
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
    // the keys start after the levers (step 5 put them where the colour legend was: the cards show the colours)
    static constexpr int kKeysX = 12 + LeverBank::kW * nb::kLevers + 14;
    juce::Rectangle<int> keysArea() const { return { kKeysX, 10, getWidth() - kKeysX - 110, getHeight() - 20 }; }
    int whiteIndex (int n) const { int w = 0; for (int m = kLow; m < n; ++m) if (! isBlack (m)) ++w; return w; }
    int whiteCount() const { int w = 0; for (int m = kLow; m <= kHigh; ++m) if (! isBlack (m)) ++w; return w; }
    juce::Rectangle<int> keyRect (int n, juce::Rectangle<int> a) const
    {
        const float ww = (float) a.getWidth() / (float) whiteCount();
        if (! isBlack (n)) return juce::Rectangle<float> (a.getX() + whiteIndex (n) * ww, (float) a.getY(), ww - 1.0f, (float) a.getHeight()).toNearestInt();
        const float x = a.getX() + whiteIndex (n) * ww - ww * 0.32f;
        return juce::Rectangle<float> (x, (float) a.getY(), ww * 0.64f, a.getHeight() * 0.6f).toNearestInt();
    }
    int noteAt (juce::Point<int> p) const
    {
        const auto a = keysArea();
        if (! a.contains (p)) return -1;
        for (int n = kLow; n <= kHigh; ++n) if (isBlack (n) && keyRect (n, a).contains (p)) return n;
        for (int n = kLow; n <= kHigh; ++n) if (! isBlack (n) && keyRect (n, a).contains (p)) return n;
        return -1;
    }
    void press (int n, const juce::MouseEvent& e)
    {
        if (n < 0 || ctx.stripFolded) return;
        held = n;
        const auto a = keysArea();
        const float vel = juce::jlimit (0.2f, 1.0f, 0.35f + 0.65f * (float) (e.getPosition().y - a.getY()) / (float) std::max (1, a.getHeight()));
        ctx.proc.auditionNote (n, vel);
        repaint();
    }
    void release() { if (held >= 0) ctx.proc.auditionNoteOff (held); held = -1; repaint(); }

    static constexpr int kKeyRoot = 60;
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
            menu.addItem (1, "Start the Drums sequence from every key (KEY mode for Drums" + juce::String (ctx.firstDrums() ? "" : " " + juce::String (ctx.drums + 1)) + ")");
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
            menu.addItem (2, "Back to HOST mode");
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
                if (ctx.P().keymap.layers.empty()) ctx.P().keymap.layers.push_back ({ "Drums", layerColour (nb::kLayerDrums).getARGB(), true });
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
    Pill fold { "FOLD" };
    std::array<int, 128> owner {};
    int held = -1, modesSeen = -1, menuNote = 60;
};

// ================================================================== the start screen
// A new NeoBeat opens here: one tile per function on the left, the presets on the right with the search already
// focused. Drop a file on a tile to start with it. A project reopened in its host skips this; HOME brings it back.
class StartScreen final : public juce::Component, public Part, public juce::FileDragAndDropTarget
{
public:
    explicit StartScreen (Ctx& c) : ctx (c)
    {
        // the presets: the same browser the console opens (fix 7), here on the right
        browser = makeBrowser (ctx, false);
        addAndMakeVisible (*browser);
        browserOnLoaded (browser.get(), [this] { enter (0, 0); });
        browserOnClose (browser.get(), [this] { close(); });
        addAndMakeVisible (back);
        back.onClick = [this] { close(); };
        back.setTooltip ("Back to the preset as it is");
        addAndMakeVisible (opensHere);
        opensHere.onClick = [this] { auto st = shared::Settings::load(); st.startupNjq.clear(); st.save(); refresh(); };
        opensHere.setTooltip ("A new NeoBeat opens on this screen instead of your default preset");
    }

    void refresh() override
    {
        recentFiles = ctx.proc.recent();
        const auto st = shared::Settings::load();
        startsOn = st.startupNjq.isNotEmpty() ? juce::File (st.startupNjq).getFileNameWithoutExtension() : juce::String();
        opensHere.setVisible (startsOn.isNotEmpty());
        resized();
        repaint();
    }
    void visibilityChanged() override
    {
        if (isVisible()) { refresh(); browserOpen (browser.get()); }
        else browserRestore (browser.get());          // what was being tried goes back when the screen closes
    }

    void paint (juce::Graphics& g) override
    {
        paintChassis (g, getLocalBounds().toFloat());
        auto brand = juce::Rectangle<float> (40, 28, 220, 64);
        paintPearl (g, brand, 16.0f);
        paintGem (g, { brand.getX() + 16, brand.getCentreY() - 6, 12, 12 });
        g.setFont (caps (22.0f)); g.setColour (C::text());
        g.drawText ("NEOBEAT", brand.toNearestInt().withTrimmedLeft (38).withTrimmedBottom (18), juce::Justification::centredLeft);
        paintLabel (g, "3.1 | START", brand.toNearestInt().withTrimmedLeft (38).withTrimmedTop (38), juce::Justification::centredLeft, 7.0f);
        paintLabel (g, "START WITH | CLICK A TILE, OR DROP A FILE ON ONE", { 44, 112, 600, 14 }, juce::Justification::centredLeft, 8.0f, C::dim());
        for (int i = 0; i < kTiles; ++i)
        {
            const auto r = tileRect (i).toFloat();
            const bool enabled = i != kDesign;
            paintPlate (g, r, 16.0f);
            if (enabled && (r.contains (hover.toFloat()) || i == dropTile)) { g.setColour (C::teal().withAlpha (0.18f)); g.fillRoundedRectangle (r, 16.0f); }
            static const int tileLayer[] = { nb::kLayerDrums, nb::kLayerGrid, nb::kLayerMatrix, nb::kLayerSampler };
            if (i < 4) { g.setColour (layerColour (tileLayer[i])); g.fillRoundedRectangle (r.withWidth (6.0f).reduced (0.0f, 18.0f).translated (12.0f, 0.0f), 3.0f); }
            g.setColour (enabled ? C::text() : C::dim()); g.setFont (caps (17.0f));
            g.drawText (tileNames[i], tileRect (i).withTrimmedLeft (30).withHeight (40).translated (0, 14), juce::Justification::centredLeft, true);
            g.setColour (C::dim()); g.setFont (font (12.5f));
            g.drawFittedText (tileLines[i], tileRect (i).withTrimmedLeft (30).withTrimmedRight (16).withTop (tileRect (i).getY() + 52).withHeight (64), juce::Justification::topLeft, 4, 1.0f);
        }
        // recent, under its tile
        const auto rr = tileRect (kRecent);
        if (recentFiles.isEmpty())
        {
            g.setColour (C::dim()); g.setFont (font (12.0f));
            g.drawText ("Nothing yet: what you open or save shows here.", rr.withTrimmedLeft (30).withTop (rr.getY() + 90).withHeight (18), juce::Justification::centredLeft, true);
        }
        for (int i = 0; i < recentFiles.size(); ++i)
        {
            const auto r = recentRow (i);
            if (r.contains (hover)) { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRoundedRectangle (r.toFloat(), 6.0f); }
            g.setColour (C::text()); g.setFont (font (12.0f));
            g.drawText (recentFiles[i].getFileNameWithoutExtension(), r.withTrimmedLeft (8), juce::Justification::centredLeft, true);
        }
        // under the presets: what a new NeoBeat opens on
        const auto br = browserRect();
        paintLabel (g, "PRESETS | TYPE TO SEARCH", { br.getX() + 4, br.getY() - 18, 400, 14 }, juce::Justification::centredLeft, 8.0f, C::dim());
        g.setColour (C::dim()); g.setFont (font (11.5f));
        const juce::String opens = startsOn.isNotEmpty() ? "A new NeoBeat opens on your default preset, " + startsOn + "."
                                                         : juce::String ("A new NeoBeat opens on this screen. To open on a preset of your own, right-click SAVE > Make this a default sequence.");
        g.drawFittedText (opens, juce::Rectangle<int> (br.getX() + 4, br.getBottom() + 4, br.getWidth() - (startsOn.isNotEmpty() ? 190 : 8), 32), juce::Justification::centredLeft, 2);
    }

    void resized() override
    {
        const auto br = browserRect();
        browser->setBounds (br);
        back.setBounds (getWidth() - 150, 40, 110, 36);
        opensHere.setBounds (br.getRight() - 176, br.getBottom() + 6, 160, 28);
    }

    void mouseMove (const juce::MouseEvent& e) override { hover = e.getPosition(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < recentFiles.size(); ++i)
            if (recentRow (i).contains (e.getPosition())) { openNjq (recentFiles[i]); return; }
        for (int i = 0; i < kTiles; ++i)
            if (tileRect (i).contains (e.getPosition())) { tile (i); return; }
    }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { const int t = tileAt ({ x, y }); if (t != dropTile) { dropTile = t; repaint(); } }
    void fileDragExit (const juce::StringArray&) override { dropTile = -1; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        dropTile = -1;
        if (files.isEmpty()) return;
        const juce::File f (files[0]);
        if (f.hasFileExtension ("njq")) { openNjq (f); return; }   // an .NJQ dropped anywhere opens
        switch (tileAt ({ x, y }))
        {
            case 0:
                if (f.isDirectory()) { enter (0, 0); ctx.overlay = 3; ctx.overlayFile = f.getFullPathName(); }    // the import asks: all, or the most musical
                else if (ctx.proc.loadSample (0, f)) { ctx.proc.matchLevel (0); ctx.proc.teachLane (0); enter (0, 0); ctx.select ({ Sel::Pad, 0 }); }
                break;
            case 2:
                if (f.isDirectory() && ctx.proc.loadGridFolder (f) > 0) enter (2, 2);
                break;
            case 3:
                if (! f.isDirectory() && ctx.proc.loadFile (f) != nullptr) { samplerZone (f); enter (3, 3); }
                break;
            default: break;
        }
        if (ctx.refreshAll) ctx.refreshAll();
    }

private:
    enum { kDrums, kLayermax, kMatrix, kSampler, kDesign, kBrowse, kRecent, kTiles };
    const char* tileNames[kTiles] = { "DRUMS", "LAYERMAX", "MATRIXXXER", "SAMPLER", "PRESET DESIGN", "BROWSE PRESETS", "RECENT" };
    const char* tileLines[kTiles] = {
        "16 lanes and the sequencer, on the stock kit. Drop a sample for lane 1, or a folder to make a kit of it.",
        "A grid of up to 64 sounds. Drop a folder to fill its rows.",
        "Draw with sound, or cut one sample into 32 cells.",
        "Samples across the keys. Drop a sample to spread it over them.",
        "A folder of one-shots in, 60 candidates out, in the vibe you pick. It comes with this release.",
        "Every preset, searchable. Typing goes straight into the search.",
        "The last eight presets you opened or saved:" };

    juce::Rectangle<int> tileRect (int i) const
    {
        const int w = 300, h = 140, x0 = 40, y0 = 136;
        if (i == kRecent) return { x0, y0 + 3 * (h + 14), 2 * w + 14, getHeight() - (y0 + 3 * (h + 14)) - 40 };
        return { x0 + (i % 2) * (w + 14), y0 + (i / 2) * (h + 14), w, h };
    }
    juce::Rectangle<int> recentRow (int i) const { const auto r = tileRect (kRecent); return { r.getX() + 24 + (i % 2) * (r.getWidth() / 2 - 12), r.getY() + 84 + (i / 2) * 24, r.getWidth() / 2 - 36, 22 }; }
    juce::Rectangle<int> browserRect() const { return { 684, 112, getWidth() - 712, getHeight() - 160 }; }
    int tileAt (juce::Point<int> p) const { for (int i = 0; i < kTiles; ++i) if (tileRect (i).contains (p)) return i; return -1; }

    void tile (int i)
    {
        switch (i)
        {
            case kDrums: enter (0, 0); break;
            case kLayermax: enter (2, 2); break;
            case kMatrix: enter (1, 1); break;
            case kSampler: enter (3, 3); break;
            case kBrowse: browserOpen (browser.get()); break;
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
    void close() { if (ctx.P().inUse == 0) { ctx.P().inUse = 1; ctx.changed (false); } ctx.home = false; ctx.proc.showStart.store (false); if (ctx.refreshAll) ctx.refreshAll(); }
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
        if (layer < 0) { km.layers.push_back ({ "Sampler", layerColour (nb::kLayerSampler).getARGB(), true }); layer = (int) km.layers.size() - 1; }
        nb::Zone z; z.name = f.getFileNameWithoutExtension().toStdString(); z.layer = layer;
        z.src = nb::ZoneSource::Sample; z.file = f.getFullPathName().toStdString();
        z.loKey = 36; z.hiKey = 96; z.root = 60; z.keytrack = true;
        km.zones.push_back (z);
        ctx.changed (false);
    }
    Ctx& ctx;
    std::unique_ptr<juce::Component> browser;
    Pill back { "CONTINUE" }, opensHere { "OPEN HERE INSTEAD" };
    juce::Array<juce::File> recentFiles;
    juce::String startsOn;
    juce::Point<int> hover { -1, -1 };
    int dropTile = -1;
};

// ================================================================== FX: the windows, BANDS and TONE
// The effects that act on the whole preset, each with what it is doing and a button to open it.
class FxRoom final : public juce::Component, public Part
{
public:
    explicit FxRoom (Ctx& c) : ctx (c)
    {
        for (int i = 0; i < 4; ++i) { addAndMakeVisible (open[i]); open[i].setButtonText ("OPEN"); }
        open[0].onClick = [this] { ctx.openWindow (true, ctx.fsSlot); };
        open[1].onClick = [this] { ctx.openWindow (false, ctx.bdSlot); };
        open[2].onClick = [this] { ctx.bandsOpen = true; ctx.fsOpen = ctx.bdOpen = ctx.toneOpen = false; if (ctx.refreshAll) ctx.refreshAll(); };
        open[3].onClick = [this] { ctx.toneOpen = true; ctx.fsOpen = ctx.bdOpen = ctx.bandsOpen = false; if (ctx.refreshAll) ctx.refreshAll(); };
    }
    void refresh() override { repaint(); }
    void resized() override { for (int i = 0; i < 4; ++i) open[i].setBounds (card (i).getRight() - 98, card (i).getY() + 14, 84, 30); }
    void paint (juce::Graphics& g) override
    {
        paintPlate (g, getLocalBounds().toFloat());
        paintLabel (g, "FX | WHAT ACTS ON THE WHOLE PRESET", { 16, 12, 400, 14 }, juce::Justification::centredLeft, 8.0f);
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
            juce::String (bands) + (bands == 1 ? " lane sends" : " lanes send") + " to it. The spectral delay: each lane reaches it through its BANDS knob.",
            "The sound chain every sound passes through.\n" + tone.joinIntoString ("\n") };
        for (int i = 0; i < 4; ++i)
        {
            const auto r = card (i);
            paintWell (g, r.toFloat());
            g.setColour (C::text()); g.setFont (caps (13.0f));
            g.drawText (title[i], r.withTrimmedLeft (16).withHeight (40).translated (0, 8), juce::Justification::centredLeft, false);
            g.setColour (C::dim()); g.setFont (font (12.5f));
            g.drawFittedText (what[i], r.reduced (16, 0).withTop (r.getY() + 56).withHeight (r.getHeight() - 70), juce::Justification::topLeft, 8);
        }
    }
private:
    juce::Rectangle<int> card (int i) const
    {
        const int w = (getWidth() - 48) / 2, h = (getHeight() - 60) / 2;
        return { 16 + (i % 2) * (w + 16), 40 + (i / 2) * (h + 12), w, h };
    }
    Ctx& ctx;
    Pill open[4];
};

// ================================================================== MOD: the modulation sources
// The dock, moved from the bottom of the window into a room of its own, with room to work in. Drag a source onto a
// knob in the inspector. The Mod room gets its rebuild in step 5.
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
            f->label = juce::String (nb::layerName (k)).toUpperCase(); f->colour = layerColour (k);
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
        master->label = "MASTER"; master->colour = C::text();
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
        const int top = 40, fh = 250;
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
        const int ly = top + fh + 70, lw = (getWidth() - 32) / nb::kNumPads, lh = getHeight() - ly - 40;
        for (int p = 0; p < nb::kNumPads; ++p)
        {
            lane[p]->setBounds (16 + p * lw, ly, lw - 2, lh);
            laneMute[p]->setBounds (16 + p * lw + 4, ly + lh + 4, lw - 10, 22);
        }
    }
    void paint (juce::Graphics& g) override
    {
        paintPlate (g, getLocalBounds().toFloat());
        paintLabel (g, "MIX | THE LAYERS", { 16, 12, 300, 14 }, juce::Justification::centredLeft, 8.0f);
        paintLabel (g, juce::String (nb::layerName (nb::drumsLayer (ctx.firstDrums() ? 0 : ctx.drums))).toUpperCase() + " | ITS LANES (THE DRUMS LAYER OPEN LAST)",
                    { 16, 40 + 250 + 44, 500, 14 }, juce::Justification::centredLeft, 8.0f);
    }
private:
    Ctx& ctx;
    juce::OwnedArray<Fader> layer, lane;
    juce::OwnedArray<Pill> ms, laneMute;
    std::unique_ptr<Fader> master;
};

std::unique_ptr<juce::Component> makeLayerPanel (Ctx& c) { return std::make_unique<LayerPanel> (c); }
std::unique_ptr<juce::Component> makeKeyStrip (Ctx& c) { return std::make_unique<KeyStrip> (c); }
std::unique_ptr<juce::Component> makeStartScreen (Ctx& c) { return std::make_unique<StartScreen> (c); }
std::unique_ptr<juce::Component> makeFxRoom (Ctx& c) { return std::make_unique<FxRoom> (c); }
std::unique_ptr<juce::Component> makeModRoom (Ctx& c) { return std::make_unique<ModRoom> (c); }
std::unique_ptr<juce::Component> makeMixRoom (Ctx& c) { return std::make_unique<MixRoom> (c); }
} // namespace ui
