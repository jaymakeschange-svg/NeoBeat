// NeoBeat 3.0 — the Stereoroom (step 6): one stage for the whole preset.
//
// The plan: "One stage, with every lane of every layer standing somewhere on it: left to right, how wide, how far
// away, and how much of the shared room is heard around it. Drag a sound to place it; draw a path to make it travel
// in time with the song. Moving it does not change its loudness. Lock the kick, the snare or anything else:
// centred, mono and still, whatever its path says. Below a crossover the whole stage stays mono. Paths are saved
// with the preset." The sound is in Source/engine/Stage.h and Workstation.h; the law in the shared StereoRoom.h.
//
// Left, every node the preset has: the lanes of each Drums layer, then Matrixxxer, Layermax and each Sampler as
// one node each. Middle, the stage seen from the listener: the back is narrow and high, the front wide and low.
// Right, the chosen node's place and path, and the room.
#include "UI.h"

namespace ui
{
namespace
{
constexpr float kBack = 0.12f, kFront = 0.86f;         // where the back and front of the stage sit, as a share of its height
constexpr int kRowH = 18, kHeadH = 20;
}

class StereoRoom final : public juce::Component, public Part
{
public:
    explicit StereoRoom (Ctx& c)
        : ctx (c), sel (c.stereoSel),
          kPlace (c, "PLACE", -1.0f, 1.0f, 0.0f), kDist (c, "DISTANCE", 0.0f, 1.0f, 0.0f), kWidth (c, "WIDTH", 0.0f, 1.0f, 0.5f),
          kBars (c, "LAP", 0.25f, 16.0f, 4.0f, true), kReach (c, "REACH", 0.0f, 1.0f, 0.5f), kStart (c, "START", 0.0f, 1.0f, 0.0f),
          kSize (c, "SIZE", 0.0f, 1.0f, 0.5f), kDecay (c, "DECAY", 0.0f, 1.0f, 0.5f), kDamp (c, "DAMP", 0.0f, 1.0f, 0.5f),
          kLevel (c, "LEVEL", 0.0f, 1.0f, 0.35f), kMono (c, "MONO BELOW", 0.0f, 250.0f, 120.0f),
          travel ({ "STILL", "SWAY", "SWING", "CIRCLE", "DRIFT", "PATH" })
    {
        auto pct = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
        kPlace.toText = [] (float v) { const int q = juce::roundToInt (v * 100.0f); return q == 0 ? juce::String ("middle") : juce::String (std::abs (q)) + (q < 0 ? "% L" : "% R"); };
        kDist.toText = [] (float v) { return v < 0.005f ? juce::String ("front") : juce::String (juce::roundToInt (v * 100.0f)) + "% back"; };
        kWidth.toText = [] (float v) { return std::abs (v - 0.5f) < 0.005f ? juce::String ("as recorded") : v < 0.005f ? juce::String ("a point") : juce::String (juce::roundToInt (v * 200.0f)) + "%"; };
        kBars.toText = [] (float v) { return v < 0.99f ? juce::String (juce::roundToInt (v * 4.0f)) + (juce::roundToInt (v * 4.0f) > 1 ? " beats" : " beat") : juce::String (v, v < 9.95f ? 1 : 0) + (v > 1.05f ? " bars" : " bar"); };
        kMono.toText = [] (float v) { return v < 20.0f ? juce::String ("off") : juce::String (juce::roundToInt (v)) + " Hz"; };
        for (auto* k : { &kReach, &kStart, &kSize, &kDecay, &kDamp, &kLevel }) k->toText = pct;

        kPlace.setTooltip ("Where it stands, left to right. Moving it does not change how loud it is.");
        kDist.setTooltip ("How far back it stands. Further away is a little quieter and duller, and more of the room is heard around it: that is what reads as distance.");
        kWidth.setTooltip ("How wide it is, from a point to twice as wide as recorded. A mono listener hears the same whatever this is.");
        kBars.setTooltip ("How long one lap of its path takes, in step with the song.");
        kReach.setTooltip ("How far a ready-made path takes it from where you put it.");
        kStart.setTooltip ("Where in the lap it starts, so two things on the same path need not move together.");
        kSize.setTooltip ("How big the room around the stage is.");
        kDecay.setTooltip ("How long the room rings: a quarter of a second to three seconds.");
        kDamp.setTooltip ("How dark the room's ring is.");
        kLevel.setTooltip ("How much of the room is heard at all. Things further back send more to it.");
        kMono.setTooltip ("Everything on the stage below this is summed to the middle, whatever its place says, so the low end stays still. Off at the bottom.");

        // the node's own knobs
        auto place = [this] (auto&& fn) { return [this, fn] (float v) { if (auto* p = node()) { fn (*p, v); p->on = true; ctx.changed (false); refreshList(); repaint(); } }; };
        kPlace.onChange = place ([] (nb::StagePlace& p, float v) { p.x = v; });
        kDist.onChange = place ([] (nb::StagePlace& p, float v) { p.y = v; });
        kWidth.onChange = place ([] (nb::StagePlace& p, float v) { p.width = v; });
        kBars.onChange = place ([] (nb::StagePlace& p, float v) { p.bars = v; });
        kReach.onChange = place ([] (nb::StagePlace& p, float v) { p.depth = v; });
        kStart.onChange = place ([] (nb::StagePlace& p, float v) { p.phase = v; });
        // the room's
        auto room = [this] (auto&& fn) { return [this, fn] (float v) { fn (ctx.P().stereo.stage, v); ctx.changed (false); }; };
        kSize.onChange = room ([] (nsr::Stage& s, float v) { s.size = v; });
        kDecay.onChange = room ([] (nsr::Stage& s, float v) { s.decay = v; });
        kDamp.onChange = room ([] (nsr::Stage& s, float v) { s.damp = v; });
        kLevel.onChange = room ([] (nsr::Stage& s, float v) { s.level = v; });
        kMono.onChange = room ([] (nsr::Stage& s, float v) { s.monoBelowHz = v < 20.0f ? 0.0f : v; });
        for (auto* k : { &kPlace, &kDist, &kWidth, &kBars, &kReach, &kStart, &kSize, &kDecay, &kDamp, &kLevel, &kMono }) addAndMakeVisible (*k);

        travel.setTooltip ("How it moves. Still stays where it is put; Sway and Swing go left and right, smoothly or evenly; Circle walks round the stage; "
                           "Drift goes somewhere new each lap; Path follows the path you draw. Every one keeps time with the song.");
        travel.onSelect = [this] (int t)
        {
            auto* p = node();
            if (p == nullptr) return;
            if (t == 5)
            {   // a path: the one drawn, or draw one now
                if (! p->drawn()) { drawing = true; refreshControls(); repaint(); return; }
            }
            else { p->path.clear(); p->travel = (nsr::Travel) t; if (t > 0 && p->depth < 0.01f) p->depth = 0.5f; }
            p->on = true;
            ctx.changed (false); refreshControls(); repaint();
        };
        addAndMakeVisible (travel);

        onStage.setTooltip ("On the stage, or straight out as it was. Off, nothing here touches its sound.");
        onStage.onClick = [this] { if (auto* p = node()) { p->on = onStage.getToggleState(); ctx.changed (false); refreshControls(); repaint(); } };
        lock.setTooltip ("Pinned to the middle, in mono, and no path moves it: for the kick, the bass, anything that holds the bottom of the mix. "
                         "The kick of every Drums layer starts locked.");
        lock.onClick = [this] { if (auto* p = node()) { p->locked = lock.getToggleState(); p->on = true; ctx.changed (false); refreshControls(); repaint(); } };
        draw.setTooltip ("Draw a path on the stage for this one to follow: press, draw, let go. It goes round it once a lap, and back to where the path starts.");
        draw.onClick = [this] { drawing = draw.getToggleState(); repaint(); };
        clearPath.setTooltip ("The drawn path goes; it stays where it was put.");
        clearPath.onClick = [this] { if (auto* p = node()) { p->path.clear(); p->travel = nsr::Travel::Still; ctx.changed (false); refreshControls(); repaint(); } };
        roomOn.setTooltip ("The room around the stage. With nothing placed nothing reaches it, so it changes no sound until something is on the stage.");
        roomOn.onClick = [this] { ctx.P().stereo.stage.on = roomOn.getToggleState(); ctx.changed (false); };
        spread.setTooltip ("Puts every lane of this Drums layer on the stage, spread across it by lane, a little back from the front. A locked lane stays in the middle.");
        spread.onClick = [this] { spreadLayer(); };
        allBack.setTooltip ("Everything off the stage, back as a new preset has it. Undo brings it back.");
        allBack.onClick = [this] { ctx.P().stereo.places = nb::StereoSettings::defaultPlaces(); ctx.changed (false); refresh(); };
        for (auto* b : { &onStage, &lock, &draw, &clearPath, &roomOn, &spread, &allBack }) addAndMakeVisible (*b);
        refresh();
    }

    // ---------------------------------------------------------------- the list of nodes
    struct Row { int node = -1; int layer = -1; juce::String name; bool head = false; };
    void refreshList()
    {
        rows.clear();
        const auto& P = ctx.P();
        for (int layer : shownLayers (P))
        {
            if (const int d = nb::drumsIndex (layer); d >= 0)
            {
                rows.push_back ({ -1, layer, juce::String (nb::layerName (layer)).toUpperCase(), true });
                for (int p = 0; p < nb::kNumPads; ++p)
                    rows.push_back ({ nb::stageNodeOfLane (d, p), layer, juce::String (p + 1).paddedLeft ('0', 2) + "  " + ctx.proc.laneName (d, p), false });
            }
            else if (const int k = nb::stageNodeOfLayer (layer); k >= 0)
                rows.push_back ({ k, layer, juce::String (nb::layerName (layer)).toUpperCase(), false });
        }
        if (! nodeShown (sel)) sel = rows.size() > 1 ? rows[1].node : -1;
        listTop = juce::jlimit (0, std::max (0, contentH() - listArea().getHeight()), listTop);
    }
    bool nodeShown (int k) const { for (const auto& r : rows) if (r.node == k && k >= 0) return true; return false; }
    int contentH() const { int h = 0; for (const auto& r : rows) h += r.head ? kHeadH : kRowH; return h; }

    // ---------------------------------------------------------------- Part
    void refresh() override
    {
        refreshList();
        refreshControls();
        repaint();
    }
    void tick() override
    {
        // travelling nodes move with the song: redraw the stage while any does and the song moves
        const double b = ctx.proc.workstation().stageBeat.load (std::memory_order_relaxed);
        if (b == lastBeat) return;
        lastBeat = b;
        for (const auto& r : rows) if (r.node >= 0 && ctx.P().stereo.places[(size_t) r.node].travels()) { repaint (stageArea()); return; }
    }

    // ---------------------------------------------------------------- layout
    // the list on the left, the chosen node's controls on the right, the stage between them with the room under it
    juce::Rectangle<int> listArea() const { return { 12, 30, 176, getHeight() - 30 - 8 }; }
    juce::Rectangle<int> sideArea() const { return { getWidth() - 12 - 250, 8, 250, getHeight() - 16 }; }
    juce::Rectangle<int> middle() const { const auto l = listArea(), s = sideArea(); return { l.getRight() + 14, 30, s.getX() - 14 - l.getRight() - 14, getHeight() - 30 - 8 }; }
    juce::Rectangle<int> stageArea() const { const auto m = middle(); return m.withHeight (std::min (m.getHeight() - 230, juce::roundToInt (m.getWidth() * 0.95f))); }

    void resized() override
    {
        const auto s = sideArea();
        int y = s.getY() + 22;
        onStage.setBounds (s.getX(), y, 120, 26); lock.setBounds (s.getX() + 128, y, 120, 26);
        y += 34;
        const int kw = 80, kh = 78;
        kPlace.setBounds (s.getX(), y, kw, kh); kDist.setBounds (s.getX() + kw + 5, y, kw, kh); kWidth.setBounds (s.getX() + 2 * (kw + 5), y, kw, kh);
        y += kh + 22;
        travel.setBounds (s.getX(), y, s.getWidth(), 26);
        y += 32;
        kBars.setBounds (s.getX(), y, kw, kh); kReach.setBounds (s.getX() + kw + 5, y, kw, kh); kStart.setBounds (s.getX() + 2 * (kw + 5), y, kw, kh);
        y += kh + 6;
        draw.setBounds (s.getX(), y, 120, 26); clearPath.setBounds (s.getX() + 128, y, 120, 26);
        const auto st = stageArea();
        spread.setBounds (st.getX(), st.getBottom() + 10, 170, 26);
        allBack.setBounds (st.getRight() - 100, st.getBottom() + 10, 100, 26);
        // the room, under the stage
        int ry = st.getBottom() + 66;
        roomTop = ry - 16;
        roomOn.setBounds (st.getX(), ry, 96, 26);
        ry += 32;
        const int rw = std::min (kw, (st.getWidth() - 4 * 4) / 5);
        int rx = st.getX();
        for (auto* k : { &kSize, &kDecay, &kDamp, &kLevel, &kMono }) { k->setBounds (rx, ry, rw, kh); rx += rw + 4; }
    }

    // ---------------------------------------------------------------- the stage's geometry
    // x -1..1 and y 0 (front) .. 1 (back) to a point on screen, and back
    juce::Point<float> toScreen (float x, float y) const
    {
        const auto a = stageArea().toFloat().reduced (14.0f);
        const float near_ = 1.0f - juce::jlimit (0.0f, 1.0f, y);
        const float half = a.getWidth() * (0.18f + 0.32f * near_);
        return { a.getCentreX() + x * half, a.getY() + a.getHeight() * (kBack + (kFront - kBack) * near_) };
    }
    void fromScreen (juce::Point<float> pt, float& x, float& y) const
    {
        const auto a = stageArea().toFloat().reduced (14.0f);
        y = juce::jlimit (0.0f, 1.0f, 1.0f - ((pt.y - a.getY()) / a.getHeight() - kBack) / (kFront - kBack));
        const float half = a.getWidth() * (0.18f + 0.32f * (1.0f - y));
        x = juce::jlimit (-1.0f, 1.0f, (pt.x - a.getCentreX()) / std::max (1.0f, half));
    }
    juce::Point<float> nodePos (int k) const
    {
        float x = 0.0f, y = 0.0f;
        nb::stagePlaceAt (ctx.P().stereo.places[(size_t) k], ctx.proc.workstation().stageBeat.load (std::memory_order_relaxed), x, y);
        return toScreen (x, y);
    }
    int nodeAt (juce::Point<float> pt) const
    {
        int best = -1; float bestD = 16.0f;
        for (const auto& r : rows)
        {
            if (r.node < 0) continue;
            const auto& p = ctx.P().stereo.places[(size_t) r.node];
            if (! p.on && r.node != sel) continue;
            const float d = nodePos (r.node).getDistanceFrom (pt);
            if (d < bestD || (r.node == sel && d < 16.0f && best != sel)) { bestD = d; best = r.node; }
        }
        return best;
    }

    // ---------------------------------------------------------------- painting
    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page);
        paintList (g);
        paintStage (g);
        paintSide (g);
    }

    void paintList (juce::Graphics& g)
    {
        const auto la = listArea();
        paintWell (g, la.toFloat(), 10.0f);
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (la.reduced (2));
        int y = la.getY() + 4 - listTop;
        for (const auto& r : rows)
        {
            const int h = r.head ? kHeadH : kRowH;
            const juce::Rectangle<int> row (la.getX() + 6, y, la.getWidth() - 12, h);
            y += h;
            if (row.getBottom() < la.getY() || row.getY() > la.getBottom()) continue;
            if (r.head) { paintLabel (g, r.name, row.withTrimmedTop (6), juce::Justification::centredLeft, 7.5f, C::dim()); continue; }
            const auto& p = ctx.P().stereo.places[(size_t) r.node];
            if (r.node == sel) { g.setColour (glass::veil (0.14f)); g.fillRoundedRectangle (row.toFloat(), (float) row.getHeight() * 0.5f); }
            g.setColour (layerColour (r.layer).withAlpha (p.on ? 1.0f : 0.35f));
            g.fillEllipse (juce::Rectangle<float> ((float) row.getX() + 3.0f, (float) row.getCentreY() - 4.0f, 8.0f, 8.0f));
            g.setColour (glass::ink (r.node == sel ? 0 : p.on ? 1 : 2)); g.setFont (font (11.5f));
            g.drawText (r.name, row.withTrimmedLeft (16).withTrimmedRight (44), juce::Justification::centredLeft, true);
            g.setFont (font (11.0f));
            g.setColour (! p.on ? C::dim() : (p.locked ? C::amber() : C::teal()));
            g.drawText (! p.on ? "off" : p.locked ? "mono" : (p.travels() ? (p.drawn() ? "path" : "moves") : "on"), row.withTrimmedRight (4), juce::Justification::centredRight, false);
        }
        g.setColour (C::label()); g.setFont (font (11.5f)); g.drawFittedText ("Double-click: on or off the stage", { la.getX() + 2, la.getY() - 20, la.getWidth(), 18 }, juce::Justification::centredLeft, 1, 0.8f);
    }

    void paintStage (juce::Graphics& g)
    {
        const auto area = stageArea();
        paintWell (g, area.toFloat(), 10.0f);
        // the floor: lines running away from you, and across
        for (int i = 0; i <= 8; ++i)
        {
            const float x = -1.0f + 0.25f * (float) i;
            const auto a = toScreen (x, 0.0f), b = toScreen (x, 1.0f);
            g.setColour (glass::veil (i == 4 ? 0.3f : 0.13f)); g.drawLine (a.x, a.y, b.x, b.y, 1.0f);
        }
        for (int i = 0; i <= 4; ++i)
        {
            const float y = 0.25f * (float) i;
            const auto a = toScreen (-1.0f, y), b = toScreen (1.0f, y);
            g.setColour (glass::veil (0.13f)); g.drawLine (a.x, a.y, b.x, b.y, 1.0f);
        }
        g.setColour (C::label()); g.setFont (font (11.0f));
        const auto fl = toScreen (-1.0f, 0.0f), fr = toScreen (1.0f, 0.0f), bk = toScreen (0.0f, 1.0f);
        g.drawText ("L", (int) fl.x - 4, (int) fl.y + 4, 12, 12, juce::Justification::centred);
        g.drawText ("R", (int) fr.x - 8, (int) fr.y + 4, 12, 12, juce::Justification::centred);
        g.drawText ("Back", (int) bk.x - 30, (int) bk.y - 18, 60, 12, juce::Justification::centred);
        g.drawText ("You", (int) area.getCentreX() - 30, area.getBottom() - 18, 60, 12, juce::Justification::centred);

        // the chosen node's path for one lap
        if (auto* p = node(); p != nullptr && p->on && p->travels())
        {
            juce::Path path;
            const double lap = std::max (0.25, (double) p->bars) * 4.0;
            for (int i = 0; i <= 96; ++i)
            {
                float x = 0.0f, y = 0.0f;
                nb::stagePlaceAt (*p, lap * (double) i / 96.0 - (double) p->phase * lap, x, y);
                const auto s = toScreen (x, y);
                if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
            }
            g.setColour (layerColour (nb::layerOfStageNode (sel)).withAlpha (0.45f));
            g.strokePath (path, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // a path being drawn
        if (! stroke.empty())
        {
            juce::Path path; path.startNewSubPath (stroke.front());
            for (const auto& s : stroke) path.lineTo (s);
            g.setColour (C::amber()); g.strokePath (path, juce::PathStrokeType (2.0f));
        }
        // the nodes: furthest first, so nearer ones sit over them; the chosen one last
        std::vector<std::pair<float, int>> order;
        for (const auto& r : rows)
            if (r.node >= 0 && (ctx.P().stereo.places[(size_t) r.node].on || r.node == sel)) order.push_back ({ nodePos (r.node).y, r.node });
        std::sort (order.begin(), order.end());
        for (const auto& [yy, k] : order)
        {
            if (k == sel) continue;
            paintNode (g, k, false);
        }
        if (sel >= 0) paintNode (g, sel, true);

        if (drawing)
            paintLabel (g, "Draw the path: press on the stage and draw, then let go", area.reduced (12).removeFromTop (16), juce::Justification::centred, 9.0f, C::amber());
        else if (hint.isNotEmpty())
            paintLabel (g, hint, area.reduced (12).removeFromTop (16), juce::Justification::centred, 9.0f, C::amber());
        g.setColour (C::label()); g.setFont (font (12.0f)); g.drawFittedText ("Drag a sound to place it. Moving it does not change how loud it is", { area.getX() + 2, area.getY() - 20, area.getWidth(), 18 }, juce::Justification::centredLeft, 1, 0.8f);
    }

    void paintNode (juce::Graphics& g, int k, bool chosen)
    {
        const auto& p = ctx.P().stereo.places[(size_t) k];
        const auto c = nodePos (k);
        float y = 0.0f, x = 0.0f; nb::stagePlaceAt (p, ctx.proc.workstation().stageBeat.load (std::memory_order_relaxed), x, y);
        const float r = 5.5f + 4.5f * (1.0f - y);                    // nearer is bigger
        const auto col = layerColour (nb::layerOfStageNode (k));
        // its width, as a bar under it
        if (p.on && ! p.locked && p.width > 0.01f)
        {
            const float w = r * 1.2f + 26.0f * p.width * (1.0f - 0.45f * y);
            g.setColour (col.withAlpha (0.25f)); g.fillRoundedRectangle (c.x - w, c.y + r + 2.0f, 2.0f * w, 3.0f, 1.5f);
        }
        g.setColour (col.withAlpha (p.on ? 0.95f : 0.25f));
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        if (p.locked) { g.setColour (C::amber()); g.drawEllipse (c.x - r - 2.0f, c.y - r - 2.0f, 2.0f * r + 4.0f, 2.0f * r + 4.0f, 1.5f); }
        if (chosen) { g.setColour (glass::ink (0)); g.drawEllipse (c.x - r - 4.0f, c.y - r - 4.0f, 2.0f * r + 8.0f, 2.0f * r + 8.0f, 1.5f); }
        // a lane's number inside it (the first letter for a layer); the chosen one's name over it
        g.setColour (glass::page().withAlpha (p.on ? 1.0f : 0.5f)); g.setFont (font (r > 8.0f ? 10.5f : 8.5f, true));
        g.drawText (badge (k), juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r).toNearestInt(), juce::Justification::centred, false);
        if (chosen)
        {
            // its name, on a small sheet of the display so that the nodes behind it do not run through it
            const auto f = font (12.0f); const float w = std::min (170.0f, nsui::textW (f, shortName (k)) + 16.0f);
            const auto on = juce::Rectangle<float> (w, 18.0f).withCentre ({ juce::jlimit ((float) stageArea().getX() + 0.5f * w + 4.0f, (float) stageArea().getRight() - 0.5f * w - 4.0f, c.x), c.y - r - 13.0f });
            g.setColour (glass::page().withAlpha (0.88f)); g.fillRoundedRectangle (on, 9.0f); g.setColour (glass::veil (0.25f)); g.drawRoundedRectangle (on, 9.0f, 1.0f);
            g.setColour (C::text()); g.setFont (f); g.drawText (shortName (k), on.toNearestInt().reduced (6, 0), juce::Justification::centred, true);
        }
    }

    void paintSide (juce::Graphics& g)
    {
        const auto s = sideArea();
        juce::String title = "Nothing chosen";
        if (sel >= 0) title = rowName (sel);
        g.setColour (C::text()); g.setFont (glass::display (15.0f)); g.drawFittedText (title, { s.getX(), s.getY() - 2, s.getWidth(), 18 }, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (C::label()); g.setFont (font (12.0f)); g.drawText ("How it travels", s.getX() + 2, travel.getY() - 19, s.getWidth(), 18, juce::Justification::centredLeft);
        g.drawText ("The room around the stage, and the low end in the middle", stageArea().getX() + 2, roomTop - 4, stageArea().getWidth(), 18, juce::Justification::centredLeft);
    }

    // ---------------------------------------------------------------- the mouse
    void mouseDown (const juce::MouseEvent& e) override
    {
        hint.clear();
        const auto pt = e.position;
        if (listArea().contains (e.getPosition()))
        {
            const int k = rowAt (e.y);
            if (k >= 0)
            {
                sel = k;
                if (e.getNumberOfClicks() > 1) { auto& p = ctx.P().stereo.places[(size_t) k]; p.on = ! p.on; ctx.changed (false); }
                refreshControls(); repaint();
            }
            return;
        }
        if (! stageArea().contains (e.getPosition())) return;
        if (drawing && sel >= 0) { stroke.clear(); stroke.push_back (pt); return; }
        const int k = nodeAt (pt);
        dragging = -1;
        if (k >= 0)
        {
            sel = k; dragging = k; dragFrom = pt; moved = false;
            refreshControls(); repaint();
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! stroke.empty())
        {
            if (stroke.back().getDistanceFrom (e.position) >= 3.0f) stroke.push_back (e.position);
            repaint (stageArea());
            return;
        }
        if (dragging < 0) return;
        auto& p = ctx.P().stereo.places[(size_t) dragging];
        if (! moved && e.position.getDistanceFrom (dragFrom) < 2.0f) return;
        moved = true;
        if (p.locked) { hint = "Locked to the middle. Unlock it to move it"; repaint (stageArea()); return; }
        float x = 0.0f, y = 0.0f;
        fromScreen (e.position, x, y);
        p.on = true; p.x = x; p.y = y;
        if (p.drawn()) { hint = "IT FOLLOWS ITS DRAWN PATH: CLEAR THE PATH TO PUT IT IN ONE PLACE."; }
        ctx.changed (false);
        refreshControls(); refreshList(); repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! stroke.empty()) finishStroke();
        dragging = -1;
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! listArea().contains (e.getPosition())) return;
        listTop = juce::jlimit (0, std::max (0, contentH() - listArea().getHeight() + 8), listTop - juce::roundToInt (w.deltaY * 120.0f));
        repaint (listArea().expanded (2));
    }

private:
    nb::StagePlace* node() { return sel >= 0 && sel < nb::kStageNodes ? &ctx.P().stereo.places[(size_t) sel] : nullptr; }
    int rowAt (int y) const
    {
        int top = listArea().getY() + 4 - listTop;
        for (const auto& r : rows)
        {
            const int h = r.head ? kHeadH : kRowH;
            if (y >= top && y < top + h) return r.head ? -1 : r.node;
            top += h;
        }
        return -1;
    }
    juce::String rowName (int k) const
    {
        for (const auto& r : rows)
            if (r.node == k)
                return nb::drumsIndex (r.layer) >= 0 ? juce::String (nb::layerName (r.layer)) + "  lane " + r.name : r.name;
        return {};
    }
    juce::String badge (int k) const
    {
        if (k < nb::kStageLanes) return juce::String (k % nb::kNumPads + 1);
        if (k == nb::kStageMatrix) return "M";
        if (k == nb::kStageGrid) return "L";
        return "S" + juce::String (k - nb::kStageSampler + 1);
    }
    juce::String shortName (int k) const
    {
        for (const auto& r : rows)
            if (r.node == k)
            {
                if (nb::drumsIndex (r.layer) < 0) return r.name;
                const auto lane = r.name.fromFirstOccurrenceOf ("  ", false, false);
                return (nb::drumsIndex (r.layer) > 0 ? "D" + juce::String (nb::drumsIndex (r.layer) + 1) + " " : juce::String()) + lane;
            }
        return {};
    }

    // the drawn stroke, spread evenly along its length into the path's points
    void finishStroke()
    {
        auto* p = node();
        std::vector<juce::Point<float>> pts;
        std::swap (pts, stroke);
        drawing = false;
        if (p == nullptr || pts.size() < 3) { refreshControls(); repaint(); return; }
        std::vector<float> along (pts.size(), 0.0f);
        for (size_t i = 1; i < pts.size(); ++i) along[i] = along[i - 1] + pts[i].getDistanceFrom (pts[i - 1]);
        const float total = along.back();
        if (total < 8.0f) { refreshControls(); repaint(); return; }
        p->path.clear();
        size_t j = 0;
        for (int n = 0; n < nb::kPathPoints; ++n)
        {
            const float at = total * (float) n / (float) nb::kPathPoints;
            while (j + 1 < pts.size() - 1 && along[j + 1] < at) ++j;
            const float seg = std::max (1.0e-6f, along[j + 1] - along[j]);
            const auto q = pts[j] + (pts[j + 1] - pts[j]) * ((at - along[j]) / seg);
            float x = 0.0f, y = 0.0f; fromScreen (q, x, y);
            p->path.push_back (x); p->path.push_back (y);
        }
        p->on = true; p->locked = false;
        ctx.changed (false); ctx.commit();
        refreshControls(); refreshList(); repaint();
    }

    void spreadLayer()
    {
        const int layer = nb::layerOfStageNode (sel);
        const int d = nb::drumsIndex (layer);
        if (d < 0) { hint = "Spread is for the lanes of a Drums layer: choose one of its lanes"; repaint(); return; }
        for (int lane = 0; lane < nb::kNumPads; ++lane)
        {
            auto& p = ctx.P().stereo.places[(size_t) nb::stageNodeOfLane (d, lane)];
            p.on = true;
            if (p.locked) continue;
            const float t = (float) lane / (float) (nb::kNumPads - 1);
            p.x = -0.8f + 1.6f * ((lane * 7) % nb::kNumPads) / (float) (nb::kNumPads - 1);    // neighbours apart, not in a line
            p.y = 0.1f + 0.3f * t;
            p.width = 0.5f;
        }
        ctx.changed (false); ctx.commit();
        refresh();
    }

    void refreshControls()
    {
        const auto& st = ctx.P().stereo.stage;
        roomOn.setToggleState (st.on, juce::dontSendNotification);
        kSize.setValue (st.size); kDecay.setValue (st.decay); kDamp.setValue (st.damp); kLevel.setValue (st.level); kMono.setValue (st.monoBelowHz);
        auto* p = node();
        const bool has = p != nullptr;
        for (juce::Component* c : std::initializer_list<juce::Component*> { &onStage, &lock, &kPlace, &kDist, &kWidth, &travel, &kBars, &kReach, &kStart, &draw, &clearPath })
            c->setEnabled (has);
        if (! has) return;
        onStage.setToggleState (p->on, juce::dontSendNotification);
        lock.setToggleState (p->locked, juce::dontSendNotification);
        draw.setToggleState (drawing, juce::dontSendNotification);
        kPlace.setValue (p->x); kDist.setValue (p->y); kWidth.setValue (p->width);
        kBars.setValue (p->bars); kReach.setValue (p->depth); kStart.setValue (p->phase);
        travel.setSelected (p->drawn() ? 5 : (int) p->travel);
        // a lock pins it: nothing about its place or path does anything until it is unlocked
        for (juce::Component* c : std::initializer_list<juce::Component*> { &kPlace, &kWidth, &travel, &kBars, &kReach, &kStart, &draw })
            c->setEnabled (! p->locked);
        kReach.setEnabled (! p->locked && ! p->drawn() && p->travel != nsr::Travel::Still);
        clearPath.setEnabled (p->drawn());
    }

    Ctx& ctx;
    int& sel;              // the chosen node, kept in ctx so it outlives a rebuilt editor
    Knob kPlace, kDist, kWidth, kBars, kReach, kStart, kSize, kDecay, kDamp, kLevel, kMono;
    Segmented travel;
    Pill onStage { "ON THE STAGE", true }, lock { "LOCK", true }, draw { "DRAW A PATH", true }, clearPath { "CLEAR PATH" },
         roomOn { "ROOM", true }, spread { "SPREAD THIS LAYER" }, allBack { "ALL OFF" };
    std::vector<Row> rows;
    std::vector<juce::Point<float>> stroke;
    juce::Point<float> dragFrom;
    juce::String hint;
    int dragging = -1, listTop = 0, roomTop = 0;
    bool drawing = false, moved = false;
    double lastBeat = -1.0;
};

std::unique_ptr<juce::Component> makeStereoRoom (Ctx& c) { return std::make_unique<StereoRoom> (c); }
} // namespace ui
