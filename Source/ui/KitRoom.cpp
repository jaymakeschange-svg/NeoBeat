// NeoBeat 3.1 — the Drums room: the display with what is playing in it, a row of scenes, rooms and modes, and the sixteen
// lanes on the board under it, where every hit is drawn as its own sound (Blocks.h).
//
// What had no place on the board went into the display: the pattern and its arrows, saving and clearing a scene, the
// chain, how many bars are shown, and Key mode's settings while it is on. The 4 x 4 pads went: a lane's name plays it,
// its lamp mutes it, a right-click on it holds the pads' menu, and a sample is dropped on it.
#include "UI.h"
#include "Blocks.h"
#include "../neobeat/shared/PatternXml.h"

namespace ui
{
// the stock kits, the newer ones first (an item's number is its kit's, counted from 1)
juce::PopupMenu kitList (int now)
{
    juce::PopupMenu m, older;
    for (int i : nb::kitsHere()) (i < nb::kFirstKit ? older : m).addItem (i + 1, nb::kits()[(size_t) i].name, true, i == now);
    if (older.getNumItems() > 0) { m.addSeparator(); m.addSubMenu ("Older kits", older, true, nullptr, now >= 0 && now < nb::kFirstKit); }
    return m;
}

// ------------------------------------------------------------------ a lane's menus, for its name here and in the inspector
juce::PopupMenu soundList (Ctx& ctx, int p)
{
    juce::PopupMenu m, older; juce::String group; juce::PopupMenu sub; bool inIt = false, inOlder = false;
    const auto& sounds = ctx.proc.library().sounds; const int now = ctx.laneUsesSample (p) ? -1 : NeoBeatProcessor::whole (ctx.lane (p, "sound")), first = ctx.proc.library().firstForge;
    if (nb::kTester)
    {   // sixteen of them: one plain list
        for (int i = 0; i < (int) sounds.size(); ++i) if (sounds[(size_t) i].here) m.addItem (i + 1, sounds[(size_t) i].name, true, i == now);
        return m;
    }
    // the sounds of December 2026 first, group by group; the 84 before them in a menu of their own under them
    auto list = [&] (int from, int to, juce::PopupMenu& into)
    {
        auto close = [&] { if (sub.getNumItems() > 0) into.addSubMenu (group, sub, true, nullptr, inIt); sub.clear(); inOlder = inOlder || (inIt && &into == &older); inIt = false; };
        for (int i = from; i < to; ++i)
        {
            const juce::String g (sounds[(size_t) i].group);
            if (g != group) { close(); group = g; }
            sub.addItem (i + 1, sounds[(size_t) i].name, true, i == now); inIt = inIt || i == now;
        }
        close();
    };
    list (first, (int) sounds.size(), m); list (0, first, older);
    m.addSeparator(); m.addSubMenu ("Older sounds", older, true, nullptr, inOlder); return m;
}
void soundMenu (Ctx& ctx, int p, juce::Component* from)
{
    juce::PopupMenu::Options o; if (from != nullptr) o = o.withTargetComponent (from);
    soundList (ctx, p).showMenuAsync (o, [&c = ctx, p] (int r)
    {
        if (r <= 0) return;
        c.setLane (p, "sound", (float) (r - 1)); if (c.firstDrums()) c.proc.clearSample (p);
        c.audition (p, 0.85f); c.changed(); c.commit();
    });
}
static void assignSlot (Ctx& ctx, bool fs, int p)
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
void loadSampleOnto (Ctx& ctx, int p)
{
    ctx.chooser = std::make_unique<juce::FileChooser> ("Load a sample onto lane " + juce::String (p + 1), juce::File(), NeoBeatProcessor::kSoundFiles);
    ctx.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [&c = ctx, p] (const juce::FileChooser& fc)
    {
        if (fc.getResult().existsAsFile() && c.loadSample (p, fc.getResult())) { c.changed(); c.commit(); }
    });
}
void laneMenu (Ctx& ctx, int p)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Lane " + juce::String (p + 1) + ", " + ctx.laneName (p));
    m.addItem (1, "Load a sample...");
    m.addItem (2, "Back to the library sound", ctx.laneUsesSample (p));
    m.addItem (6, "Match the stock sounds' loudness", ctx.firstDrums() && ctx.proc.padUsesSample (p));
    juce::PopupMenu stars; const int now = ctx.firstDrums() ? juce::jlimit (0, 5, juce::roundToInt (ctx.proc.laneRating (p))) : 0;
    for (int i = 0; i <= 5; ++i) stars.addItem (20 + i, i == 0 ? juce::String ("Not rated") : juce::String (i) + (i == 1 ? " star" : " stars"), true, now == i);
    m.addSubMenu ("My rating: it teaches NeoBeat what you like", stars, ctx.firstDrums() && ctx.proc.padUsesSample (p));
    m.addSeparator();
    m.addItem (3, "Mute in the sequencer", true, ctx.laneMuted (p));
    m.addSeparator();
    m.addItem (4, "Send lane to a Friction Stretch window", ctx.firstDrums());
    m.addItem (5, "Send lane to a Bounce Delay window", ctx.firstDrums());
    m.showMenuAsync (juce::PopupMenu::Options(), [&c = ctx, p] (int r)
    {
        if (r <= 0) return;
        if (r == 1) { loadSampleOnto (c, p); return; }
        if (r == 4 || r == 5) { assignSlot (c, r == 4, p); return; }
        if (r == 6) c.proc.matchLevel (p);
        if (r == 2) c.clearSample (p);
        if (r == 3) c.toggleLaneMute (p);
        if (r >= 20) c.proc.rateLane (p, (float) (r - 20));
        c.changed(); c.commit();
    });
}

namespace
{
juce::Colour mixed (juce::Colour a, juce::Colour b, float k) { return a.interpolatedWith (b, k); }
const juce::Colour kWhite (0xfffafdfb), kBlack (0xff101513);
bool heard (const nb::Project& P, int layer)
{
    bool solo = false; for (const auto& m : P.layerMix) solo = solo || m.solo;
    const auto& m = P.layerMix[(size_t) layer]; return ! m.mute && (! solo || m.solo);
}
}

// ------------------------------------------------------------------ the lanes' names
class LaneNames final : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit LaneNames (Ctx& c) : ctx (c) {}
    static constexpr int kText = 22;          // from the lamp's place to the name
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        auto& P = ctx.P(); const bool own = ctx.firstDrums();
        for (int p = 0; p < 16; ++p)
        {
            const int y = p * lay::kRowH; const bool on = p == ctx.pad, muted = ctx.laneMuted (p);
            bool any = false; const int n = ctx.pat().length(); for (int s = 0; s < n && ! any; ++s) any = ctx.pat().get (p, s).vel > 0;
            if (p == dropLane) { g.setColour (glass::veil (0.16f)); g.fillRoundedRectangle ((float) kText - 6.0f, (float) y + 1.0f, (float) getWidth() - (float) kText, 20.0f, 10.0f); }
            // what the lane goes through besides its own sound: inserts, windows and its algorithm, a dot each
            int x = getWidth() - 8;
            if (own)
            {
                auto dot = [&] (juce::Colour c) { g.setColour (glass::tone (c)); g.fillEllipse ((float) x - 5.0f, (float) y + 8.5f, 5.0f, 5.0f); x -= 8; };
                for (const auto& ins : P.padFx[(size_t) p].inserts) if (ins.kind != nb::CellFx::None) dot (C::fxColour (ins));
                for (const auto& s : P.fs) if (s.on && s.src.kind == nb::SourceKind::Pad && s.src.index == p) dot (C::family ("FRICTION"));
                for (const auto& s : P.bd) if (s.on && s.src.kind == nb::SourceKind::Pad && s.src.index == p) dot (C::family ("BOUNCE"));
                if (P.mod.algos[(size_t) p].type > 0) dot (C::mod (P.mod.algos[(size_t) p].src));
            }
            g.setFont (glass::sans (13.0f, on));
            if (muted) { g.setColour (glass::darkInk() ? juce::Colour (0xffa52314) : juce::Colour (0xffffb4a8)); g.drawText ("M", kText, y, 14, lay::kRowH, juce::Justification::centredLeft, false); }
            g.setColour (glass::ink (on || p == hover ? 0 : any ? 1 : 2).withMultipliedAlpha (muted ? 0.6f : 1.0f));
            g.drawText (ctx.laneName (p), kText + (muted ? 15 : 0), y, x - kText - (muted ? 15 : 0) - 4, lay::kRowH, juce::Justification::centredLeft, true);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = laneAt (e.y); if (h != hover) { hover = h; repaint(); }
        setTooltip (e.x < kText - 6 ? "Lane " + juce::String (h + 1) + "'s lamp. Click it to mute the lane, or let it sound again"
                                    : "Lane " + juce::String (h + 1) + ": " + ctx.laneName (h) + ". Click to hear it and open it on the right. Right-click to load a sample, mute it or send it to a window. A sample can be dropped on it");
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int p = laneAt (e.y);
        if (e.mods.isPopupMenu()) { laneMenu (ctx, p); return; }
        if (e.x < kText - 6) { ctx.toggleLaneMute (p); ctx.changed (false); repaint(); return; }
        ctx.audition (p, 0.85f); ctx.light (p, 0.85f);
        ctx.select ({ Sel::Pad, p });
    }
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int, int y) override { const int p = laneAt (y); if (p != dropLane) { dropLane = p; repaint(); } }
    void fileDragExit (const juce::StringArray&) override { dropLane = -1; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int y) override
    {
        dropLane = -1; drop (ctx, laneAt (y), files); repaint();
    }
    // on the first Drums layer: as loud as the stock sounds, and this is the lane you say it belongs on
    // (several at once: one to a lane, downwards)
    static void drop (Ctx& ctx, int p, const juce::StringArray& files)
    {
        if (openIfPreset (ctx, files) || importIfFolder (ctx, files)) return;
        bool any = false; for (int i = 0; i < files.size() && p + i < 16; ++i) any = ctx.loadSample (p + i, juce::File (files[i])) || any;
        if (any) { ctx.select ({ Sel::Pad, p }); ctx.commit(); } else ctx.noSoundIn (files);
    }
    static int laneAt (int y) { return juce::jlimit (0, 15, y / lay::kRowH); }
private:
    Ctx& ctx;
    int hover = -1, dropLane = -1;
};

// ------------------------------------------------------------------ the sequencer
// A page of the scene: `viewBars` bars from `viewBar`. Click to add a hit or take one off, drag along the lane to paint or
// clear, drag up or down for its velocity.
class StepGrid final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit StepGrid (Ctx& c) : ctx (c) {}
    int first() const { return ctx.firstStep(); }
    int shown() const { return ctx.shownSteps(); }
    int slots() const { return ctx.viewBars * 16; }
    float stepW() const { return (float) getWidth() / (float) slots(); }
    // where a step of the page starts, late by the swing
    float xOf (int col) const { return ctx.swung (col) * stepW(); }

    // which node is under the mouse (step: in the scene)
    bool cellAt (juce::Point<int> pos, int& track, int& step) const
    {
        if (! getLocalBounds().contains (pos)) return false;
        int col = (int) ((float) pos.x / stepW()); while (col > 0 && xOf (col) > (float) pos.x + 1.0f) --col;
        if (col >= shown()) return false;
        track = juce::jlimit (0, 15, pos.y / lay::kRowH); step = first() + col;
        return true;
    }

    void redraw() { dirty = true; repaint(); }
    // every step the playhead reaches lights the hits on it
    void stepped (int step)
    {
        const int col = step - first(); if (col < 0 || col >= shown()) return;
        for (int t = 0; t < 16; ++t) if (! ctx.laneMuted (t) && ctx.pat().get (t, step).vel > 0) { flashes.push_back ({ t, col, 1.0f }); repaint (cellArea (t, col)); }
    }
    void move (float dt)
    {
        for (auto& f : flashes) { f.a *= std::exp (-dt * 4.5f); repaint (cellArea (f.lane, f.col)); }
        flashes.erase (std::remove_if (flashes.begin(), flashes.end(), [] (const Flash& f) { return f.a < 0.03f; }), flashes.end());
        const float x = headX(); if (std::abs (x - headShown) >= 0.4f) { for (float q : { headShown, x }) if (q >= 0.0f) repaint ((int) q - 2, 0, 5, getHeight()); headShown = x; }
    }
    float headX() const
    {
        const int d = ctx.firstDrums() ? 0 : ctx.drums; const float at = ctx.playScene() == ctx.scene() ? ctx.playAt (d) - (float) first() : -1.0f;
        return at < 0.0f || at > (float) slots() ? -1.0f : at * stepW();
    }

    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor(), sw = stepW();
        if (dirty || scale != made) build (scale);
        const auto clip = g.getClipBounds(); const bool dark = glass::darkInk(); const int len = shown(), li = nb::drumsLayer (ctx.firstDrums() ? 0 : ctx.drums);
        // the lane that is open: a little light across it, from its lamp to the end
        {
            const float y = (float) (ctx.pad * lay::kRowH) + 0.5f; juce::ColourGradient b (glass::lamp (li).withAlpha (dark ? 0.34f : 0.15f), 0.0f, y, glass::lamp (li).withAlpha (0.0f), (float) getWidth(), y, false); b.addColour (0.5, glass::lamp (li).withAlpha (dark ? 0.16f : 0.07f));
            g.setGradientFill (b); g.fillRoundedRectangle (-12.0f, y, (float) getWidth() + 12.0f, 21.0f, 10.0f);
        }
        if (len < slots()) { g.setColour (glass::veil (0.05f)); g.fillRect (xOf (len), 0.0f, (float) getWidth() - xOf (len), (float) getHeight()); }      // past the scene's end
        // the board's own gold pads are every eighth of the page; these are the steps between them
        g.setColour (dark ? juce::Colour (16, 26, 22).withAlpha (0.36f) : juce::Colour (232, 244, 238).withAlpha (0.24f));
        for (int s = 0; s < len; ++s) if (s % (slots() / 8) != 0) { const float x = xOf (s); if (x >= (float) clip.getX() - 2.0f && x <= (float) clip.getRight() + 2.0f) for (int t = 0; t < 16; ++t) g.fillRect (x, (float) (t * lay::kRowH) + 10.3f, 1.0f, 1.4f); }
        const auto back = juce::AffineTransform::scale (1.0f / made);
        g.setOpacity (1.0f); g.drawImageTransformed (pic, back);
        for (const auto& f : flashes)
        {
            const auto r = cellArea (f.lane, f.col); if (! clip.intersects (r)) continue;
            juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (r); g.setOpacity (f.a); g.drawImageTransformed (hot, back);
        }
        // where a node is sent, how far its effect reaches, rolls written out, and the node chosen
        auto& P = ctx.P(); const int f0 = first(), scene = ctx.scene();
        if (P.matrix.oneShotOn && ctx.firstDrums())
            for (const auto& c : P.matrix.oneShot.cells) if (c.scene == scene && c.step >= f0 && c.step < f0 + len)
            {
                const float x = xOf (c.step - f0); g.setColour (glass::tone (C::fxColour (c.fx)).withAlpha (0.95f));
                g.fillRoundedRectangle (x, (float) (c.pad * lay::kRowH) + 0.5f, std::max (4.0f, std::min ((float) c.span, (float) (f0 + len - c.step)) * sw - 3.0f), 1.8f, 0.9f);
            }
        // a roll: a short tick under the hit for every time it plays
        g.setColour (glass::ink (1));
        for (int t = 0; t < 16; ++t) for (int s = 0; s < len; ++s) if (const auto st = ctx.pat().get (t, f0 + s); st.vel > 0 && st.roll > 0)
            for (int q = st.roll == 5 ? 3 : (int) st.roll; --q >= 0;) g.fillRect (xOf (s) + 1.0f + 3.6f * (float) q, (float) (t * lay::kRowH) + 19.6f, 2.0f, 1.4f);
        if (ctx.sel.kind == Sel::Node || ctx.sel.kind == Sel::Cell)
        {
            int t = ctx.sel.index / nb::Pattern::kMaxSteps, s = ctx.sel.index % nb::Pattern::kMaxSteps;
            if (ctx.sel.kind == Sel::Cell) { t = -1; if (ctx.sel.index < (int) P.matrix.oneShot.cells.size()) { const auto& c = P.matrix.oneShot.cells[(size_t) ctx.sel.index]; if (c.scene == scene) { t = c.pad; s = c.step; } } }
            if (t >= 0 && s >= f0 && s < f0 + len) { g.setColour (glass::tint (li)); g.drawRoundedRectangle (xOf (s - f0) - 3.0f, (float) (t * lay::kRowH) + 1.0f, std::max (14.0f, sw - 2.0f), 20.0f, 5.0f, 1.3f); }
        }
        // the line where it is playing, or where it will start
        const float x = headX(); g.setColour (dark ? juce::Colour (0xff0c1210) : juce::Colours::white); g.setOpacity (1.0f);
        g.setColour ((dark ? juce::Colour (0xff0c1210) : juce::Colours::white).withAlpha (x >= 0.0f ? 0.95f : 0.4f)); g.fillRect (std::max (0.0f, x), 0.0f, 1.0f, (float) getHeight());
        // the hit a click would add
        if (hoverT >= 0 && ctx.pat().get (hoverT, hoverS).vel == 0 && hoverS >= f0 && hoverS < f0 + len)
        {
            const int col = hoverS - f0; const float px = xOf (col); g.setColour (glass::ink (0).withAlpha (0.55f)); g.fillRect (px, (float) (hoverT * lay::kRowH) + 6.0f, 1.0f, 10.0f);
            g.setColour (glass::ink (0).withAlpha (0.12f)); g.fillRect (px, (float) (hoverT * lay::kRowH) + 6.0f, std::min (sw - 1.0f, 26.0f), 10.0f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { int t = -1, s = -1; if (! cellAt (e.getPosition(), t, s)) t = s = -1; if (t != hoverT || s != hoverS) { for (int q = 0; q < 2; ++q) { if (hoverT >= 0) repaint (cellArea (hoverT, hoverS - first())); hoverT = t; hoverS = s; } } }
    void mouseExit (const juce::MouseEvent&) override { hoverT = hoverS = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        int t, s; dragMode = Idle;
        if (! cellAt (e.getPosition(), t, s)) return;
        if (e.mods.isPopupMenu()) { stepMenu (t, s); return; }
        downT = t; downS = s; const auto st = ctx.pat().get (t, s);
        if (t != ctx.pad || ctx.sel.kind != Sel::Pad) ctx.select ({ Sel::Pad, t });
        const bool set = e.mods.isShiftDown() || e.mods.isAltDown();
        dragVel = e.mods.isShiftDown() ? 127 : e.mods.isAltDown() ? 40 : 96;
        if (st.vel > 0 && ! set) { dragMode = OnHit; downVel = st.vel; return; }       // taken off when the button comes up, unless it is dragged
        dragMode = Added; downVel = dragVel; put (t, s, dragVel); ctx.audition (t, (float) dragVel / 127.0f); ctx.light (t, (float) dragVel / 127.0f);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragMode == Idle) return;
        int t, s; const bool in = cellAt (e.getPosition(), t, s); const int dx = std::abs (e.getDistanceFromDragStartX()), dy = std::abs (e.getDistanceFromDragStartY());
        if (dragMode == OnHit || dragMode == Added)
        {   // which way it goes first says what it does: up and down the velocity, along the lane more of the same
            if (in && s != downS && dx > dy) { const bool clear = dragMode == OnHit; dragMode = clear ? Clear : Paint; if (clear) put (downT, downS, 0); }
            else if (dy > 4 && dy > dx) dragMode = Velocity;
        }
        if (dragMode == Velocity) put (downT, downS, juce::jlimit (6, 127, downVel - juce::roundToInt ((float) e.getDistanceFromDragStartY() * 1.4f)));
        if (! in) return;
        if (dragMode == Paint && ctx.pat().get (t, s).vel == 0) put (t, s, dragVel);
        if (dragMode == Clear && ctx.pat().get (t, s).vel > 0) put (t, s, 0);
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragMode == OnHit) put (downT, downS, 0); dragMode = Idle; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int t, s;
        if (! cellAt (e.getPosition(), t, s)) return;
        if (const auto st = ctx.pat().get (t, s); st.vel > 0) if (const int n = wheel (w); n != 0) put (t, s, juce::jlimit (1, 127, (int) st.vel + 8 * n));
    }
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int y) override { LaneNames::drop (ctx, LaneNames::laneAt (y), files); }

    // a node's menu: where it is sent (Init: nowhere), then the hit itself
    void stepMenu (int t, int s)
    {
        auto st = ctx.pat().get (t, s);
        // a node sent to an effect is a One Shot cell, which belongs to the first Drums layer (step 4)
        const bool own = ctx.firstDrums();
        const int cell = own ? nodeCell (ctx, t, s) : -1;
        juce::PopupMenu m;
        m.addSectionHeader ("Node: lane " + juce::String (t + 1) + ", step " + juce::String (s / 16 + 1) + "." + juce::String (s % 16 + 1));
        if (own) addSendMenu (m, 100, cell >= 0 ? fxIndex (ctx.P().matrix.oneShot.cells[(size_t) cell].fx) : -1);
        m.addItem (40, "Copy"); m.addItem (41, "Paste", ctx.clipHas);
        m.addItem (31, "Clear");
        m.addItem (42, "Show its settings on the right", st.vel > 0);
        m.addSeparator();
        m.addItem (1, "Single hit", true, st.roll == 0);
        m.addItem (2, "Ratchet x2", true, st.roll == 2);
        m.addItem (3, "Ratchet x3", true, st.roll == 3);
        m.addItem (4, "Ratchet x4", true, st.roll == 4);
        m.addItem (5, "Triplet roll (over two steps)", true, st.roll == 5);
        m.addSeparator();
        m.addItem (10, "Accent"); m.addItem (11, "Normal"); m.addItem (12, "Ghost");
        m.addSeparator();
        m.addItem (20, "Nudge early (-20 %)"); m.addItem (21, "On the grid"); m.addItem (22, "Nudge late (+20 %)");
        juce::Component::SafePointer<StepGrid> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, t, s] (int r)
        {
            if (safe == nullptr || r <= 0) return;   // dismissed (also what an editor closing with the menu open sends)
            auto& ctx = safe->ctx;
            if (r >= 100) { sendNode (ctx, t, s, r - 101); safe->redraw(); return; }
            if (r == 40) { copyNode (ctx, t, s); return; }
            if (r == 41) { pasteNode (ctx, t, s); safe->redraw(); return; }
            if (r == 42) { const int c = ctx.firstDrums() ? nodeCell (ctx, t, s) : -1; ctx.select (c >= 0 ? Sel { Sel::Cell, c } : Sel { Sel::Node, t * nb::Pattern::kMaxSteps + s }, c >= 0 ? 1 : 0); return; }
            auto st2 = ctx.pat().get (t, s);
            if (st2.vel == 0 && r < 30) st2.vel = 96;
            if (r >= 1 && r <= 5) st2.roll = (uint8_t) (r == 1 ? 0 : r);
            if (r == 10) st2.vel = 127; if (r == 11) st2.vel = 96; if (r == 12) st2.vel = 40;
            if (r == 20) st2.nudge = -20; if (r == 21) st2.nudge = 0; if (r == 22) st2.nudge = 20;
            if (r == 31)
            {
                st2 = {};
                const int c = ctx.firstDrums() ? nodeCell (ctx, t, s) : -1;
                if (c >= 0) { auto& cs = ctx.P().matrix.oneShot.cells; cs.erase (cs.begin() + c); ctx.select ({ Sel::Pad, t }); ctx.changed(); }
            }
            ctx.pat().set (t, s, st2);
            safe->redraw();
        });
    }

private:
    struct Flash { int lane, col; float a; };
    enum Mode { Idle, OnHit, Added, Paint, Clear, Velocity };
    juce::Rectangle<int> cellArea (int t, int col) const { return { (int) xOf (col) - 4, t * lay::kRowH, std::max (18, std::min (60, (int) (stepW() * 3.0f))) + 6, lay::kRowH }; }
    void put (int t, int s, int vel)
    {
        auto st = ctx.pat().get (t, s); if (vel == 0) st = {}; else st.vel = (uint8_t) vel;
        ctx.pat().set (t, s, st); redraw();
    }
    // the page's hits, each its lane's sound from where it starts to where the lane's next hit cuts in, once as it lies
    // there and once lit
    void build (float scale)
    {
        made = scale; dirty = false; const int w = juce::roundToInt ((float) getWidth() * scale), h = juce::roundToInt ((float) getHeight() * scale);
        const int d = ctx.firstDrums() ? 0 : ctx.drums, li = nb::drumsLayer (d), f0 = first(), len = shown(); const bool dark = glass::darkInk(); const float sw = stepW() * scale, pps = sw / (float) ctx.stepSeconds();
        const auto ink = dark ? mixed (glass::tint (li), kBlack, 0.45f) : mixed (glass::lamp (li), kWhite, 0.4f), lit = dark ? juce::Colours::black : juce::Colours::white;
        pic = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true); hot = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
        juce::Image::BitmapData a (pic, juce::Image::BitmapData::readWrite), b (hot, juce::Image::BitmapData::readWrite);
        for (int t = 0; t < 16; ++t)
        {
            const auto* shape = ctx.shapes->of (d, t); if (shape == nullptr) continue;
            const float quiet = ctx.laneMuted (t) ? 0.35f : 1.0f; Blocks one (w, 3), two (w, 3); bool any = false;
            for (int s = 0; s < len; ++s)
            {
                const auto st = ctx.pat().get (t, f0 + s); if (st.vel == 0) continue; any = true;
                int n = s + 1; while (n < len && ctx.pat().get (t, f0 + n).vel == 0) ++n;
                const float x = ctx.swung (s) * sw + (float) st.nudge * 0.01f * sw, end = n < len ? ctx.swung (n) * sw - 1.5f * scale : (float) w, gain = 0.35f + 0.75f * (float) st.vel / 127.0f;
                const int rolls = st.roll == 5 ? 3 : std::max (1, (int) st.roll); const float gap = (st.roll == 5 ? 2.0f : 1.0f) * sw / (float) rolls;
                for (int k = 0; k < rolls; ++k)
                {
                    const float from = x + (float) k * gap, to = k + 1 < rolls ? from + gap - 1.0f * scale : end;
                    one.add (*shape, from, pps, to, gain, 8.5f * scale, ink, 0.8f * quiet, 0.24f * quiet, false); two.add (*shape, from, pps, to, gain, 8.5f * scale, lit, 1.0f, 0.4f, false);
                }
            }
            if (! any) continue;
            const float cy = ((float) (t * lay::kRowH) + 11.0f) * scale; one.draw (a, cy, 3.2f * scale, scale); two.draw (b, cy, 3.2f * scale, scale);
        }
    }

    Ctx& ctx;
    juce::Image pic, hot;
    float made = 0.0f, headShown = -1.0f;
    bool dirty = true;
    std::vector<Flash> flashes;
    Mode dragMode = Idle;
    nsr::WheelSteps wheel;
    int dragVel = 96, downT = 0, downS = 0, downVel = 96, hoverT = -1, hoverS = -1;
};

// ------------------------------------------------------------------ the scene's bars at a glance: click one to go there
class BarStrip final : public juce::Component
{
public:
    explicit BarStrip (Ctx& c) : ctx (c) {}
    int bars() const { return std::max (1, (ctx.pat().length() + 15) / 16); }
    float barW() const { return std::min (22.0f, (float) getWidth() / (float) bars()); }
    float left() const { return ((float) getWidth() - barW() * (float) bars()) * 0.5f; }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const int n = bars(); const float w = barW(), x0 = left();
        const bool here = ctx.playScene() == ctx.scene();
        const int playBar = here && ctx.playStep() >= 0 ? ctx.playStep() / 16 : -1;
        for (int b = 0; b < n; ++b)
        {
            const auto r = juce::Rectangle<float> (x0 + (float) b * w + 1.0f, 4.0f, w - 2.0f, (float) getHeight() - 8.0f);
            int hits = 0;
            for (int t = 0; t < 16; ++t) for (int s = b * 16; s < b * 16 + 16 && s < ctx.pat().length(); ++s) hits += ctx.pat().get (t, s).vel > 0 ? 1 : 0;
            const bool inView = b >= ctx.viewBar && b < ctx.viewBar + ctx.viewBars;
            g.setColour (glass::veil (0.08f)); g.fillRoundedRectangle (r, 2.5f);
            g.setColour (glass::tint (glass::accent()).withAlpha (juce::jlimit (0.0f, 0.75f, (float) hits / 48.0f) * (inView ? 1.0f : 0.6f))); g.fillRoundedRectangle (r, 2.5f);
            if (inView) { g.setColour (glass::ink (1)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f); }
            if (b == playBar) { g.setColour (glass::ink (0)); g.fillRect (r.withTop (r.getBottom() + 1.0f).withHeight (1.4f)); }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int n = bars();
        const int b = juce::jlimit (0, n - 1, (int) (((float) e.x - left()) / barW()));
        const int start = juce::jlimit (0, std::max (0, n - ctx.viewBars), b - b % ctx.viewBars);
        if (start != ctx.viewBar) { ctx.viewBar = start; ctx.follow = false; if (ctx.refreshAll) ctx.refreshAll(); }
    }
private:
    Ctx& ctx;
};

// ------------------------------------------------------------------ the chain: scenes one after another
class ChainStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ChainStrip (Ctx& c) : ctx (c) { setTooltip ("The chain, played from left to right. Click one for the next scene, wheel for how often it plays, right-click for more. + adds the scene shown"); }
    int step() const { return std::min (40, (getWidth() - 20) / std::max (1, ctx.song().numLinks)); }
    juce::Rectangle<int> link (int i) const { const int w = step(), used = w * ctx.song().numLinks + 20; return { getWidth() - used + i * w, 0, w - 3, getHeight() }; }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto& sg = ctx.song();
        const int playing = sg.chainOn ? ctx.playLink() : -1;
        g.setFont (glass::sans (13.0f));
        for (int i = 0; i < sg.numLinks; ++i)
        {
            const auto r = link (i).toFloat();
            if (i == playing) glass::paintThumb (g, r); else { g.setColour (glass::veil (0.07f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); }
            g.setColour (glass::ink (i == playing ? 0 : sg.chainOn ? 1 : 2));
            g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + sg.chain[(size_t) i].scene)) + (sg.chain[(size_t) i].repeats > 1 ? " x" + juce::String ((int) sg.chain[(size_t) i].repeats) : juce::String()), link (i), juce::Justification::centred);
        }
        if (sg.numLinks < nb::SongSettings::kMaxLinks) { g.setColour (glass::ink (1)); g.setFont (glass::sans (16.0f)); g.drawText ("+", link (sg.numLinks).withWidth (18), juce::Justification::centred); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto& sg = ctx.song();
        if (sg.numLinks < nb::SongSettings::kMaxLinks && link (sg.numLinks).withWidth (20).contains (e.getPosition()))
        {
            sg.chain[(size_t) sg.numLinks++] = { (uint8_t) ctx.scene(), 1 };
            sg.chainOn = true; ctx.changed(); return;
        }
        for (int i = 0; i < sg.numLinks; ++i)
        {
            if (! link (i).contains (e.getPosition())) continue;
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                for (int sc = 0; sc < nb::kNumScenes; ++sc) m.addItem (1 + sc, "Scene " + juce::String::charToString ((juce::juce_wchar) ('A' + sc)), true, sg.chain[(size_t) i].scene == sc);
                m.addSeparator();
                for (int r : { 1, 2, 3, 4, 8, 16 }) m.addItem (100 + r, "Play it " + juce::String (r) + (r == 1 ? " time" : " times"), true, sg.chain[(size_t) i].repeats == r);
                m.addSeparator(); m.addItem (99, "Remove from the chain");
                juce::Component::SafePointer<ChainStrip> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options(), [safe, i] (int r)
                {
                    if (safe == nullptr || r <= 0) return;
                    auto& s2 = safe->ctx.song();
                    if (i >= s2.numLinks) return;
                    if (r >= 1 && r <= nb::kNumScenes) s2.chain[(size_t) i].scene = (uint8_t) (r - 1);
                    if (r > 100) s2.chain[(size_t) i].repeats = (uint8_t) (r - 100);
                    if (r == 99) { for (int k = i; k + 1 < s2.numLinks; ++k) s2.chain[(size_t) k] = s2.chain[(size_t) k + 1]; --s2.numLinks; if (s2.numLinks == 0) s2.chainOn = false; }
                    safe->ctx.changed();
                });
                return;
            }
            sg.chain[(size_t) i].scene = (uint8_t) ((sg.chain[(size_t) i].scene + 1) % nb::kNumScenes);
            ctx.changed(); return;
        }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        auto& sg = ctx.song(); const int n = wheel (w); if (n == 0) return;
        for (int i = 0; i < sg.numLinks; ++i)
            if (link (i).contains (e.getPosition())) { sg.chain[(size_t) i].repeats = (uint8_t) juce::jlimit (1, 32, (int) sg.chain[(size_t) i].repeats + n); ctx.changed (false); repaint(); }
    }
private:
    Ctx& ctx; nsr::WheelSteps wheel;
};

// ------------------------------------------------------------------ the display
// The bars shown, as sound: every Drums layer that is heard, the open one brightest, each hit still where it was drawn.
// Only the line moves, with a little light behind it. Round the edge, in small print, what can be done with the scene.
class DrumsDisplay final : public juce::Component
{
public:
    explicit DrumsDisplay (Ctx& c) : ctx (c), strip (c), chainStrip (c), zoom ({ "1", "2", "4" }), keyHold ({ "HELD", "LATCH" }), keyStart ({ "NEXT BAR", "NEXT BEAT", "AT ONCE" })
    {
        getProperties().set ("on", 1);
        for (auto* b : { &prevPat, &nextPat, &patName, &save, &clear, &followBtn, &chain, &kit, &keyTranspose, &keyGroup }) { addAndMakeVisible (b); glass::bare (*b); }
        for (auto* c2 : std::initializer_list<juce::Component*> { &strip, &chainStrip, &zoom, &keyHold, &keyStart }) addAndMakeVisible (c2);
        patName.getProperties().set ("left", true); patName.getProperties().set ("strong", true); kit.getProperties().set ("left", true); kit.getProperties().set ("menu", true); keyGroup.getProperties().set ("menu", true);
        kit.onClick = [this] { kitMenu(); };
        kit.setTooltip ("The kit: the sixteen lanes' sounds. Click for the others; the pattern stays");
        followBtn.setClickingTogglesState (true); chain.setClickingTogglesState (true); keyTranspose.setClickingTogglesState (true);
    }
    std::function<void (int)> onZoom;

    void redraw() { dirty = true; repaint(); }
    void showPlaying (bool key, bool chained)
    {
        for (auto* c2 : std::initializer_list<juce::Component*> { &keyHold, &keyStart, &keyTranspose, &keyGroup }) c2->setVisible (key);
        chainStrip.setVisible (chained); strip.setVisible (strip.bars() > ctx.viewBars);
        if (key != keyRow) { keyRow = key; redraw(); }
    }
    void resized() override
    {
        prevPat.setBounds (12, 5, 18, 24); nextPat.setBounds (30, 5, 18, 24); patName.setBounds (54, 5, 280, 24);
        int x = 822; const auto f = glass::sans (13.0f);
        for (auto* b : { &save, &clear, &followBtn, &chain }) { const int w = (int) std::ceil (nsui::textW (f, glass::say (b->getButtonText()))) + 18; b->setBounds (x - w, 5, w, 24); x -= w; }
        keyHold.setBounds (18, 31, 112, 22); keyStart.setBounds (136, 31, 214, 22); keyTranspose.setBounds (354, 31, 74, 22); keyGroup.setBounds (430, 31, 70, 22);
        chainStrip.setBounds (340, 6, x - 340 + 4, 22);
        kit.setBounds (20, 212, 210, 22); strip.setBounds (236, 212, 360, 22); zoom.setBounds (680, 213, 78, 20);
    }
    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor(); if (dirty || scale != made) build (scale);
        const auto back = juce::AffineTransform::scale (1.0f / made); const bool dark = glass::darkInk();
        g.setOpacity (1.0f); g.drawImageTransformed (pic, back);
        const float x = headX(), at = x < 0.0f ? 20.0f : x;
        if (x >= 0.0f)
            for (int q = 0; q < 8; ++q)
            {
                const juce::Rectangle<float> r (at - (float) (q + 1) * 4.0f, 0.0f, 4.0f, (float) getHeight()); if (r.getX() < 16.0f) break;
                juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (r.getSmallestIntegerContainer()); g.setOpacity (1.0f - (float) q / 8.0f); g.drawImageTransformed (hot, back);
            }
        g.setColour ((dark ? juce::Colour (0xff0c1210) : juce::Colours::white).withAlpha (x >= 0.0f ? 1.0f : 0.45f)); g.fillRect (at - 0.5f, keyRow ? 54.0f : 26.0f, 1.0f, keyRow ? 160.0f : 188.0f);
        g.setFont (glass::sans (13.0f)); g.setColour (glass::ink (0)); g.drawText (clock, 752, 212, 60, 22, juce::Justification::centredRight, false);
        g.setColour (glass::ink (1)); g.drawText ("Bars shown", 596, 212, 78, 22, juce::Justification::centredRight, false);
    }
    void move()
    {
        const float x = headX();
        if (std::abs (x - headShown) >= 0.4f) { for (float q : { headShown, x }) repaint ((int) std::max (20.0f, q) - 34, 0, 38, getHeight()); headShown = x; }
        const int s = ctx.playStep(); const auto t = juce::String (std::max (0, s) / 16 + 1) + "." + juce::String (std::max (0, s) / 4 % 4 + 1);
        if (t != clock) { clock = t; repaint (752, 212, 62, 22); }
    }
    Pill prevPat { "<" }, nextPat { ">" }, patName { "PATTERN" }, save { "SAVE SCENE" }, clear { "CLEAR" }, followBtn { "FOLLOW" }, chain { "CHAIN" }, kit { "KIT" }, keyTranspose { "TRANSPOSE" }, keyGroup { "NO GROUP" };
    Ctx& ctx;
    BarStrip strip;
    ChainStrip chainStrip;
    Segmented zoom, keyHold, keyStart;

private:
    float headX() const
    {
        const int d = ctx.firstDrums() ? 0 : ctx.drums; const int slots = ctx.viewBars * 16; const float at = ctx.playScene() == ctx.scene() ? ctx.playAt (d) - (float) ctx.firstStep() : -1.0f;
        return at < 0.0f || at > (float) slots ? -1.0f : 20.0f + at / (float) slots * 792.0f;
    }
    void build (float scale)
    {
        made = scale; dirty = false; const int w = juce::roundToInt ((float) getWidth() * scale), h = juce::roundToInt ((float) getHeight() * scale);
        auto& P = ctx.P(); const bool dark = glass::darkInk(); const int slots = ctx.viewBars * 16, f0 = ctx.firstStep(), open = ctx.firstDrums() ? 0 : ctx.drums;
        const float px = 792.0f * scale / (float) slots, pps = px / (float) ctx.stepSeconds(), x0 = 20.0f * scale, len = juce::jlimit (12.0f, 40.0f, 792.0f / (float) slots) * scale;
        pic = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true); hot = juce::Image (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
        {
            juce::Graphics g (pic); g.addTransform (juce::AffineTransform::scale (scale)); g.setColour (dark ? juce::Colour (20, 28, 24).withAlpha (0.3f) : juce::Colour (236, 244, 240).withAlpha (0.2f)); g.fillRect (20.0f, (keyRow ? 133.0f : 120.0f) - 0.4f, 792.0f, 0.8f);
            for (int b = 0; b <= 8; ++b) g.fillRect (20.0f + (float) b * 99.0f - 0.4f, 238.0f - (b % 4 == 0 ? 5.0f : 2.0f), 0.8f, b % 4 == 0 ? 5.0f : 2.0f);
        }
        std::vector<int> order; for (int d = 0; d <= (int) P.drums.size(); ++d) if (d != open) order.push_back (d); order.push_back (open);
        Blocks one (w, 11), two (w, 11);
        for (int d : order)
        {
            const int li = nb::drumsLayer (d); const bool on = d == open; if (! nb::layerExists (P, li) || ! heard (P, li)) continue;
            const auto ink = dark ? mixed (glass::tint (li), kBlack, on ? 0.8f : 0.2f) : mixed (glass::lamp (li), kWhite, on ? 0.7f : 0.1f), lit = dark ? juce::Colours::black : juce::Colours::white; const float much = on ? 1.0f : 0.5f;
            auto& pat = ctx.proc.patternOf (d); const int n = std::max (1, pat.length());
            for (int t = 0; t < 16; ++t)
            {
                const auto* shape = ctx.shapes->of (d, t); if (shape == nullptr || ctx.proc.laneValue (d, t, "mute") > 0.5f) continue;
                const float wt = ctx.shapes->weight (d, t);
                for (int s = 0; s < slots; ++s)
                {
                    const int step = f0 + s; if (on && step >= n) break;
                    const auto st = pat.get (t, step % n); if (st.vel == 0) continue;
                    const float x = x0 + (ctx.swung (s) + (float) st.nudge * 0.01f) * px, gain = (0.25f + 0.95f * (float) st.vel / 127.0f) * wt, end = x0 + 792.0f * scale;
                    const int rolls = st.roll == 5 ? 3 : std::max (1, (int) st.roll); const float gap = (st.roll == 5 ? 2.0f : 1.0f) * px / (float) rolls;
                    for (int k = 0; k < rolls; ++k) { one.add (*shape, x + (float) k * gap, pps, end, gain, len, ink, 0.55f * much, 0.13f * much, true); two.add (*shape, x + (float) k * gap, pps, end, gain, len, lit, 0.95f * much, 0.3f * much, true); }
                }
            }
        }
        juce::Image::BitmapData a (pic, juce::Image::BitmapData::readWrite), b (hot, juce::Image::BitmapData::readWrite);
        // (the line of settings for playing it from keys takes a little of its height)
        const float mid = keyRow ? 133.0f : 120.0f, row = keyRow ? 7.1f : 8.4f;
        one.draw (a, mid * scale, row * scale, scale); two.draw (b, mid * scale, row * scale, scale);
    }
    void kitMenu()
    {
        juce::Component::SafePointer<DrumsDisplay> safe (this);
        kitList (ctx.kitShown()).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&kit), [safe] (int r) { if (safe == nullptr || r <= 0) return; safe->ctx.loadKit (r - 1); safe->ctx.changed(); safe->ctx.commit(); });
    }
    juce::Image pic, hot;
    float made = 0.0f, headShown = -1.0f;
    bool dirty = true, keyRow = false;
    juce::String clock { "1.1" };
};

// ------------------------------------------------------------------ the four scenes
class Scenes final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Scenes (Ctx& c) : ctx (c) { setTooltip ("Four scenes, each up to 32 bars. While it plays, a new scene starts on the next bar. Right-click: copy or clear."); }
    std::function<void (int)> onPick, onMenu;
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const int q = ctx.song().chainOn ? -1 : ctx.queuedScene();
        for (int i = 0; i < 4; ++i)
        {
            const auto r = at (i); const bool on = i == ctx.scene(); g.setFont (glass::sans (14.0f, on)); g.setColour (glass::ink (on || i == hover ? 0 : 1));
            g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + i)), r, juce::Justification::centred, false);
            if (on || i == q) { g.setColour (i == q ? C::amber() : glass::tint (glass::accent())); g.fillRoundedRectangle (r.toFloat().withTop ((float) r.getBottom() - 6.0f).withHeight (1.6f).reduced (6.0f, 0.0f), 0.8f); }
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = juce::jlimit (0, 3, e.x / 24); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { const int i = juce::jlimit (0, 3, e.x / 24); if (e.mods.isPopupMenu()) { if (onMenu) onMenu (i); } else if (onPick) onPick (i); }
private:
    juce::Rectangle<int> at (int i) const { return { i * 24, 0, 24, getHeight() }; }
    Ctx& ctx;
    int hover = -1;
};

// ------------------------------------------------------------------ the room
class KitRoom final : public juce::Component, public Part
{
public:
    // the rooms' names stand in this room's row of controls but belong to the window: clicks go through to them, unless
    // the pattern window lies over them
    bool hitTest (int x, int y) override { return ! juce::Rectangle<int> (212, 253, 442, 30).contains (x, y) || (patternWin != nullptr && patternWin->isVisible() && patternWin->getBounds().contains (x, y)); }
    explicit KitRoom (Ctx& c) : ctx (c), screen (c), laneNames (c), steps (c), scenes (c), modes ({ "HOST", "KEY", "PADS" })
    {
        // The pattern menu (fix 7): the stock patterns and yours in a small window that opens under the name, with
        // the browser's rules (fix 8) - a row plays once the pointer rests on it, nothing reaches Ableton until a
        // click loads it, and Escape or a click elsewhere puts back what was there. The arrows step and load at once.
        for (auto* c2 : std::initializer_list<juce::Component*> { &screen, &laneNames, &steps, &scenes, &barsBtn, &modes }) addAndMakeVisible (c2);
        screen.prevPat.onClick = [this] { stepPattern (-1); };
        screen.nextPat.onClick = [this] { stepPattern (1); };
        screen.prevPat.setTooltip ("The pattern before this one");
        screen.nextPat.setTooltip ("The pattern after this one");
        screen.patName.setTooltip ("The patterns: the " + juce::String ((int) nb::patternsHere().size()) + " stock ones and the scenes you saved. Rest on one to hear it, click to load it.");
        screen.patName.onClick = [this]
        {
            if (patternWin->isVisible()) { browserClose (patternWin.get()); return; }
            patternWin->setVisible (true); patternWin->toFront (false); browserOpen (patternWin.get());
        };
        patternWin = makeBrowser (ctx, true); patternWin->getProperties().set ("on", 1);
        addChildComponent (*patternWin);
        browserSetOpener (patternWin.get(), &screen.patName);
        browserOnClose (patternWin.get(), [this] { patternWin->setVisible (false); });
        browserOnLoaded (patternWin.get(), [this] { refresh(); });
        screen.save.onClick = [this] { saveUser(); };
        screen.save.setTooltip ("Keep this scene's pattern among your own, under a name. The whole preset is saved with Save at the top");
        screen.clear.onClick = [this] { ctx.clearScene (ctx.scene()); ctx.changed(); };
        screen.clear.setTooltip ("Empty this scene (its nodes and where they are sent)");
        modes.onSelect = [this] (int i) { ctx.setMode (i); refresh(); };
        modes.setItemTooltip (0, here ("Host: the sequence plays with Ableton's transport"));
        modes.setItemTooltip (1, "Key: any key starts the sequence, C3 as written - or only the keys of a Drums sequence zone in the key map (right-click a key on the keyboard for one)");
        modes.setItemTooltip (2, "Pads: each key plays one lane, nothing runs by itself");
        // KEY mode's settings (step 8, fix N2), in the display while KEY is on
        screen.keyHold.setTooltip (here ("Held: it plays while a key is down. Latch: a key starts it and it keeps playing until a key is pressed again, or Ableton stops"));
        screen.keyHold.onSelect = [this] (int i) { ctx.keys().hold = i; ctx.changed (false); };
        screen.keyStart.setTooltip (here ("Where it starts: on Ableton's next bar, on the next beat, or at once. With Ableton stopped it starts at once"));
        screen.keyStart.onSelect = [this] (int i) { ctx.keys().start = i; ctx.changed (false); };
        screen.keyTranspose.setTooltip ("The key moves the pitch of every lane, C3 as written. Off: every key plays it as written");
        screen.keyTranspose.onClick = [this] { ctx.keys().transpose = screen.keyTranspose.getToggleState(); ctx.changed (false); };
        screen.keyGroup.setTooltip ("Drums layers in the same group stop each other: starting one stops the rest");
        screen.keyGroup.onClick = [this] { groupMenu(); };
        scenes.onPick = [this] (int i) { ctx.setScene (i); ctx.viewBar = 0; if (ctx.sel.kind == Sel::Node || ctx.sel.kind == Sel::Cell) ctx.sel = { Sel::Pad, ctx.pad }; if (ctx.refreshAll) ctx.refreshAll(); };
        scenes.onMenu = [this] (int i) { sceneMenu (i); };
        glass::bare (barsBtn, true); barsBtn.getProperties().set ("menu", true);
        barsBtn.setTooltip ("How long this scene is");
        barsBtn.onClick = [this]
        {
            juce::PopupMenu m; const int now = std::max (1, (ctx.pat().length() + 15) / 16);
            for (int b : { 1, 2, 4, 8, 16, 32 }) m.addItem (b, juce::String (b) + (b == 1 ? " bar" : " bars"), true, b == now);
            juce::Component::SafePointer<KitRoom> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&barsBtn), [safe] (int b)
            {
                if (safe == nullptr || b <= 0) return;
                auto& c2 = safe->ctx; c2.pat().setLength (b * 16); c2.viewBar = juce::jlimit (0, std::max (0, b - c2.viewBars), c2.viewBar); c2.changed();
            });
        };
        screen.zoom.onSelect = [this] (int i) { ctx.viewBars = 1 << i; ctx.viewBar -= ctx.viewBar % ctx.viewBars; if (ctx.refreshAll) ctx.refreshAll(); };
        screen.zoom.setTooltip ("How many bars are shown at once");
        screen.chain.onClick = [this]
        {
            auto& sg = ctx.song(); if (screen.chain.getToggleState() && sg.numLinks == 0) sg.chain[(size_t) sg.numLinks++] = { (uint8_t) ctx.scene(), 1 };      // it starts with the scene shown
            sg.chainOn = screen.chain.getToggleState(); ctx.changed();
        };
        screen.chain.setTooltip ("Play the scenes one after another (up to 128 bars and more), instead of looping the one shown");
        screen.followBtn.onClick = [this] { ctx.follow = screen.followBtn.getToggleState(); };
        screen.followBtn.setTooltip ("Turn the pages with the playhead");
        refresh();
    }

    // right-click on a scene
    void sceneMenu (int sc)
    {
        juce::PopupMenu m;
        const juce::String name = juce::String::charToString ((juce::juce_wchar) ('A' + sc));
        m.addSectionHeader ("Scene " + name);
        for (int to = 0; to < nb::kNumScenes; ++to) if (to != sc) m.addItem (1 + to, "Copy to scene " + juce::String::charToString ((juce::juce_wchar) ('A' + to)));
        m.addSeparator(); m.addItem (20, "Clear scene " + name);
        juce::Component::SafePointer<KitRoom> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, sc] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& c2 = safe->ctx;
            if (r >= 1 && r <= nb::kNumScenes) c2.copySceneTo (sc, r - 1);
            if (r == 20) c2.clearScene (sc);
            c2.changed();
        });
    }

    void saveUser()
    {
        askName (*this, "Save the scene", "A name for this scene's pattern (kept in your NeoBeat presets).\nTo keep the whole preset, every layer and its sounds, click Save at the top.",
                 nb::patternPreset (juce::jmax (0, ctx.presetShown())).name + " (mine)", [this] (const juce::String& name)
        {
            if (ctx.firstDrums()) ctx.proc.saveUserPreset ("Pattern", name);
            else
            {   // another Drums layer's scene, written as the first layer's would be
                juce::XmlElement e ("NEOBEAT_PRESET"); e.setAttribute ("section", "Pattern");
                nb::Pattern pat; ctx.pat().snapshot (pat);
                auto* pe = e.createNewChildElement ("PATTERN"); io::writePattern (*pe, pat);
                pe->setAttribute ("swing", (double) ctx.proc.getParam ("swing")); pe->setAttribute ("tempo", (double) ctx.proc.getParam ("tempo"));
                e.writeTo (NeoBeatProcessor::freeFile (NeoBeatProcessor::userRoot().getChildFile ("Pattern"), name, ".nbp"));
            }
            refresh();
        });
    }

    void paint (juce::Graphics&) override { glass::on (glass::On::Glass); }

    void resized() override
    {
        const auto at = [this] (int x, int y, int w, int h) { return juce::Rectangle<int> (x - getX(), y - getY(), w, h); };      // the window's own numbers
        screen.setBounds (at (266, 94, 832, 244));
        scenes.setBounds (at (262, 343, 96, 30));
        barsBtn.setBounds (at (364, 343, 84, 30));
        modes.setBounds (at (924, 345, 174, 26));
        laneNames.setBounds (at (246, lay::kRow0, 176, 16 * lay::kRowH));
        steps.setBounds (at (lay::kGridX, lay::kRow0, lay::kGridW, 16 * lay::kRowH));
        patternWin->setBounds (at (276, 124, 520, 560));
    }

    void refresh() override
    {
        showNames();
        const int bars = std::max (1, (ctx.pat().length() + 15) / 16);
        barsBtn.setButtonText (ctx.pat().length() % 16 != 0 ? juce::String (ctx.pat().length()) + " steps" : juce::String (bars) + (bars == 1 ? " bar" : " bars"));
        ctx.viewBar = juce::jlimit (0, std::max (0, bars - 1), ctx.viewBar);
        screen.zoom.setSelected (ctx.viewBars == 1 ? 0 : ctx.viewBars == 2 ? 1 : 2);
        screen.chain.setToggleState (ctx.song().chainOn, juce::dontSendNotification);
        screen.followBtn.setToggleState (ctx.follow, juce::dontSendNotification);
        modes.setSelected (ctx.mode());
        {
            const auto& k = ctx.keys();
            screen.keyHold.setSelected (k.hold); screen.keyStart.setSelected (k.start);
            screen.keyTranspose.setToggleState (k.transpose, juce::dontSendNotification);
            screen.keyGroup.setButtonText (k.group > 0 ? "GROUP " + juce::String (k.group) : juce::String ("NO GROUP")); screen.keyGroup.setToggleState (k.group > 0, juce::dontSendNotification);
            screen.showPlaying (ctx.mode() == 1, ctx.song().numLinks > 0);
        }
        if (ctx.shapes != nullptr) for (int d = 0; d <= (int) ctx.P().drums.size(); ++d) ctx.shapes->look (d);
        screen.redraw(); steps.redraw(); laneNames.repaint(); scenes.repaint();
    }

    void move() override
    {
        const double now = ctx.now; const float dt = (float) juce::jlimit (0.0, 0.1, now - lastMove); lastMove = now;
        if (! isVisible()) return;
        const int s = ctx.playScene() == ctx.scene() ? ctx.heads[(size_t) (ctx.firstDrums() ? 0 : ctx.drums)].step : -1;
        if (s != stepSeen) { stepSeen = s; if (s >= 0) steps.stepped (s); }
        steps.move (dt); screen.move();
    }

    void tick() override
    {
        if (auto* w = dynamic_cast<Part*> (patternWin.get())) w->tick();          // (the list of patterns ends what it plays after about a bar)
        // the chain plays other scenes than the one shown: show the one that sounds
        const int playing = ctx.playScene();
        if (ctx.song().chainOn && ctx.playStep() >= 0 && ctx.follow && playing != ctx.scene()) { ctx.pat().edit.store (playing); ctx.viewBar = 0; if (ctx.refreshAll) ctx.refreshAll(); }
        // a scene chosen by the host (automation) or reached on the bar line
        const int wanted = ctx.firstDrums() ? (int) std::lround (ctx.proc.apvts.getRawParameterValue ("scene")->load()) : ctx.copy()->scene;
        if (! ctx.song().chainOn && wanted != ctx.scene()) { ctx.pat().edit.store (juce::jlimit (0, 3, wanted)); if (ctx.refreshAll) ctx.refreshAll(); }
        const int s = ctx.playStep();
        if (ctx.follow && s >= 0 && playing == ctx.scene())
        {
            const int page = (s / 16) - (s / 16) % ctx.viewBars;
            if (page != ctx.viewBar) { ctx.viewBar = page; if (ctx.refreshAll) ctx.refreshAll(); }
        }
        if (! isVisible()) return;
        // what the pictures are made of: the scenes, the lanes' sounds, who is heard, the tempo and the swing. The lanes'
        // sounds are looked at ten times a second, the rest whenever it has changed
        uint32_t v = 0; for (int d = 0; d <= (int) ctx.P().drums.size(); ++d) v = v * 31u + ctx.proc.patternOf (d).version.load();
        uint32_t mix = 0; for (const auto& m : ctx.P().layerMix) mix = mix * 5u + (m.mute ? 1u : 0u) + (m.solo ? 2u : 0u);
        for (int p = 0; p < 16; ++p) mix = mix * 3u + (ctx.laneMuted (p) ? 1u : 0u);
        const float swing = ctx.swing(), bpm = (float) ctx.proc.displayBpm.load();
        bool again = v != lastVersion || mix != lastMix || std::abs (swing - lastSwing) > 0.002f || std::abs (bpm - lastBpm) > 0.4f;
        if (++ticks % 3 == 0 && ctx.shapes != nullptr) for (int d = 0; d <= (int) ctx.P().drums.size(); ++d) again = ctx.shapes->look (d) || again;
        if (v != lastVersion) if (const bool e = sceneEmpty(); e != seenEmpty) { seenEmpty = e; showNames(); }
        if (again) { if (v != lastVersion || mix != lastMix) { screen.strip.repaint(); laneNames.repaint(); } lastVersion = v; lastMix = mix; lastSwing = swing; lastBpm = bpm; screen.redraw(); steps.redraw(); }
        if (s / 16 != lastStep / 16) screen.strip.repaint(); lastStep = s;
        const int q = ctx.queuedScene(), link = ctx.playLink();
        if (q != lastQueued || link != lastLink) { lastQueued = q; lastLink = link; scenes.repaint(); screen.chainStrip.repaint(); }
        // a pattern loaded from elsewhere (the host's program list) shows here
        if (ctx.presetShown() != seenPreset || ctx.kitShown() != seenKit || ownLanes() != seenOwn) showNames();
    }

private:
    Ctx& ctx;
    DrumsDisplay screen;
    LaneNames laneNames;
    StepGrid steps;
    Scenes scenes;
    Pill barsBtn { "2 BARS" };
    std::unique_ptr<juce::Component> patternWin;
    int seenPreset = -2, seenKit = -1, seenOwn = 0; bool seenEmpty = false;                       // the stock pattern and kit last shown by name, and whether there is a hit at all
    bool sceneEmpty() const { auto p = std::make_unique<nb::Pattern>(); ctx.pat().snapshot (*p); for (const auto& lane : p->steps) for (int s = 0; s < p->length; ++s) if (lane[(size_t) s].vel > 0) return false; return true; }
    int ownLanes() const { int n = 0; for (int p = 0; p < nb::kNumPads; ++p) n += ctx.laneUsesSample (p) ? 1 : 0; return n; }          // how many of the sixteen play a sound of yours
    void showNames()
    {
        seenPreset = ctx.presetShown(); seenKit = ctx.kitShown(); seenOwn = ownLanes(); const int i = seenPreset;
        screen.patName.getProperties().set ("keepCase", true);
        screen.patName.setButtonText (i >= 0 && i < nb::numPatterns() ? juce::String (nb::patternLabel (i)) : juce::String (seenEmpty ? "Pick a pattern" : "Your pattern"));
        const auto& ks = nb::kits(); screen.kit.getProperties().set ("keepCase", true);
        screen.kit.setButtonText (seenOwn == nb::kNumPads ? juce::String ("Your sounds") : juce::String (ks[(size_t) juce::jlimit (0, (int) ks.size() - 1, seenKit)].name));      // (none of the kit's is left)
    }
    void stepPattern (int by)
    {
        const int now = ctx.presetShown(); const auto& here = nb::patternsHere();
        ctx.loadPreset (now >= 0 ? nb::patternBeside (now, by) : by > 0 ? here.front() : here.back());
        ctx.changed(); ctx.commit();
    }
    void groupMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "In no group", true, ctx.keys().group == 0);
        for (int g = 1; g <= 4; ++g) m.addItem (g + 1, "Group " + juce::String (g) + ": starting one stops the others", true, ctx.keys().group == g);
        juce::Component::SafePointer<KitRoom> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&screen.keyGroup), [safe] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            safe->ctx.keys().group = r - 1; safe->ctx.changed(); safe->ctx.commit();
        });
    }
    Segmented modes;
    int lastStep = -2, lastQueued = -2, lastLink = -2, stepSeen = -1, ticks = 0;
    uint32_t lastVersion = 0, lastMix = 0;
    float lastSwing = 0.0f, lastBpm = 0.0f;
    double lastMove = 0.0;
};

std::unique_ptr<juce::Component> makeKitRoom (Ctx& c) { return std::make_unique<KitRoom> (c); }
} // namespace ui
