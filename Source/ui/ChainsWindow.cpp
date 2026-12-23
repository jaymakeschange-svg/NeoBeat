// NeoBeat 3.1 - a tab's effects (the user, 22 December 2026): "add a right-click feature where I can click on the tab of
// the function I'm using and send that entire tab to an effect" - and "allow the different types of effects to be mixed
// together through parallel style effect chains".
//
// The menu is the quick way: one click puts a whole tab, or the whole mix, through a reverb or a delay, another takes it
// off. Every effect chosen there gets a chain of its own, beside the others. This window is where the chains are
// arranged: the tab's sound runs from left to right through each row at once, up to three effects in a row, and what
// comes out of the rows is added to the sound as it was. What the effects are: Source/engine/TabFx.h.
#include "UI.h"
#include "../dsp/GameSpace.h"

namespace ui
{
namespace
{
const nb::TabKindInfo& infoOf (int kind) { return nb::tabKinds()[(size_t) juce::jlimit (0, nb::kNumTabKinds - 1, kind)]; }
int roomOf (const nb::TabEffect& e) { return juce::jlimit (0, nb::GameRoom::kRooms - 1, juce::roundToInt (e.p[0] * (float) (nb::GameRoom::kRooms - 1))); }
juce::String effectName (const nb::TabEffect& e)
{
    if (e.kind == (int) nb::TabKind::GameRoom) return nb::gameRooms()[(size_t) roomOf (e)].name;       // a game room goes by its own name
    return infoOf (e.kind).name;
}
enum { kRoomsAt = 40, kOpenId = 90, kClearId = 91 };

// where an effect chosen in the menu is on this tab: its chain and place, or none
bool findEffect (const nb::TabChains& T, int kind, int room, int& chain, int& place)
{
    for (int c = 0; c < nb::kTabChains; ++c)
        for (int s = 0; s < nb::kTabSlots; ++s)
        {
            const auto& e = T.chains[(size_t) c].slots[(size_t) s];
            if (e.kind == kind && (room < 0 || roomOf (e) == room)) { chain = c; place = s; return true; }
        }
    return false;
}
int freeChain (const nb::TabChains& T) { for (int c = 0; c < nb::kTabChains; ++c) if (! T.chains[(size_t) c].used()) return c; return -1; }
// taken out of a row, the effects after it move up; a row left empty is as new
void takeOut (nb::TabChains& T, int chain, int place)
{
    auto& C = T.chains[(size_t) chain];
    for (int s = place; s + 1 < nb::kTabSlots; ++s) C.slots[(size_t) s] = C.slots[(size_t) s + 1];
    C.slots[nb::kTabSlots - 1] = {};
    if (! C.used()) C = {};
    if (! T.used()) T.dryDb = 0.0f;
}

// the effects as a menu: ids base + kind, and base + kRoomsAt + room for the game rooms
juce::PopupMenu effectMenu (bool delays, int base, const nb::TabChains* ticks, bool enabled)
{
    juce::PopupMenu m;
    int a = 0, b = 0;
    if (! enabled) { m.addSectionHeader ("ALL FOUR CHAINS ARE IN USE"); }
    auto item = [&] (int k) { const bool on = ticks != nullptr && findEffect (*ticks, k, -1, a, b); m.addItem (base + k, juce::String (infoOf (k).name) + "   |   " + infoOf (k).line, enabled || on, on); };
    m.addSectionHeader ("AIRWINDOWS");
    for (int k = 1; k < nb::kNumTabKinds; ++k) if (infoOf (k).delay == delays && infoOf (k).airwindows) item (k);
    m.addSectionHeader (delays ? "NEOBEAT" : "ROOMS FROM OLD GAMES");
    if (delays) { for (int k = 1; k < nb::kNumTabKinds; ++k) if (infoOf (k).delay && ! infoOf (k).airwindows) item (k); }
    else
        for (int r = 0; r < nb::GameRoom::kRooms; ++r)
        {
            const bool on = ticks != nullptr && findEffect (*ticks, (int) nb::TabKind::GameRoom, r, a, b);
            m.addItem (base + kRoomsAt + r, nb::gameRooms()[(size_t) r].name, enabled || on, on);
        }
    return m;
}
nb::TabEffect effectFor (int id, int place)      // id: a kind, or kRoomsAt + room
{
    if (id >= kRoomsAt && id < kRoomsAt + nb::GameRoom::kRooms)
    {
        auto e = nb::newTabEffect ((int) nb::TabKind::GameRoom, place);
        e.p[0] = (float) (id - kRoomsAt) / (float) (nb::GameRoom::kRooms - 1);
        return e;
    }
    return nb::newTabEffect (id, place);
}
bool isEffectId (int id) { return (id > 0 && id < nb::kNumTabKinds) || (id >= kRoomsAt && id < kRoomsAt + nb::GameRoom::kRooms); }
juce::Colour tabColour (int tab) { return tab == nb::kTabWhole ? C::teal() : layerColour (tab); }
juce::String levelText (float db) { return db <= -59.5f ? juce::String ("off") : (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB"; }
} // namespace

juce::String tabName (int tab) { return tab == nb::kTabWhole ? juce::String ("The whole mix") : juce::String (nb::layerName (tab)); }
int tabFxCount (const nb::Project& P, int tab)
{
    int n = 0; for (const auto& c : P.tabFx[(size_t) tab].chains) for (const auto& e : c.slots) n += e.kind != 0 ? 1 : 0; return n;
}
juce::String tabFxLine (const nb::Project& P, int tab)
{
    juce::StringArray rows;
    for (const auto& c : P.tabFx[(size_t) tab].chains)
    {
        juce::StringArray r; for (const auto& e : c.slots) if (e.kind != 0) r.add (effectName (e));
        if (! r.isEmpty()) rows.add (r.joinIntoString (" > "));
    }
    return rows.joinIntoString (", ");
}

void addTabFxMenu (juce::PopupMenu& m, Ctx& ctx, int tab, int base)
{
    const auto& T = ctx.P().tabFx[(size_t) tab];
    const bool room = freeChain (T) >= 0;
    m.addSubMenu ("Send to a reverb", effectMenu (false, base, &T, room));
    m.addSubMenu ("Send to a delay", effectMenu (true, base, &T, room));
    m.addItem (base + kOpenId, "Effect chains...");
    if (T.used()) m.addItem (base + kClearId, "Take the effects off");
}
bool tabFxMenu (Ctx& ctx, int tab, int base, int result)
{
    const int id = result - base;
    auto& T = ctx.P().tabFx[(size_t) tab];
    if (id == kOpenId)
    {
        ctx.chainTab = tab; ctx.chainRow = ctx.chainSlot = 0; ctx.fsOpen = ctx.bdOpen = ctx.bandsOpen = ctx.toneOpen = false;
        if (ctx.refreshAll) ctx.refreshAll();
        return true;
    }
    if (id == kClearId) { T = {}; ctx.changed(); ctx.commit(); return true; }
    if (! isEffectId (id)) return false;
    const auto e = effectFor (id, 0);
    int chain = 0, place = 0;
    if (findEffect (T, e.kind, e.kind == (int) nb::TabKind::GameRoom ? id - kRoomsAt : -1, chain, place)) takeOut (T, chain, place);        // it was ticked
    else if (const int c = freeChain (T); c >= 0)
    {
        T.chains[(size_t) c] = {}; T.chains[(size_t) c].levelDb = nb::newTabLevel (e.kind); T.chains[(size_t) c].slots[0] = e;
        ctx.chainRow = c; ctx.chainSlot = 0;
    }
    ctx.changed(); ctx.commit();
    return true;
}

// ================================================================== the window
class ChainsWindow final : public juce::Component, public Part, public juce::SettableTooltipClient
{
public:
    explicit ChainsWindow (Ctx& c) : ctx (c)
    {
        for (int i = 0; i < nb::kTabKnobs; ++i)
        {
            auto* k = knobs.add (new Knob (ctx, "", 0.0f, 1.0f, 0.5f));
            k->toText = [this, i] (float) { const auto* e = chosen(); return e != nullptr ? juce::String (nb::tabKnobText (*e, i, ctx.proc.displayBpm.load())) : juce::String(); };
            k->onChange = [this, i, k] (float v)
            {
                if (auto* e = chosen()) { e->p[(size_t) i] = settle (*e, i, v); k->setValue (e->p[(size_t) i]); ctx.changed (false); repaint(); }
            };
            addChildComponent (k);
        }
        addAndMakeVisible (close);
        close.onClick = [this] { ctx.chainTab = -1; if (ctx.refreshAll) ctx.refreshAll(); };
        for (auto* b : { &on, &change, &remove, &timing }) addChildComponent (b);
        on.setClickingTogglesState (true);
        on.setTooltip ("Off, the sound passes by this effect untouched. It keeps its settings.");
        on.onClick = [this] { if (auto* e = chosen()) { e->on = on.getToggleState(); ctx.changed(); } };
        change.setTooltip ("Put another effect in this place.");
        change.onClick = [this] { placeMenu (ctx.chainRow, ctx.chainSlot); };
        remove.setTooltip ("Take it out. The effects after it move up; Undo brings it back.");
        remove.onClick = [this] { if (chosen() != nullptr) { takeOut (tab(), ctx.chainRow, ctx.chainSlot); ctx.changed(); } };
        timing.setTooltip ("The time as a note value, in step with the song, or in milliseconds.");
        timing.onClick = [this]
        {
            if (auto* e = chosen())
            {
                // the same time, said the other way
                const double sec = nb::tabSeconds (*e, ctx.proc.displayBpm.load());
                e->free = ! e->free;
                if (e->free) e->p[0] = juce::jlimit (0.0f, 1.0f, (float) (std::log (std::max (0.02, sec) / 0.02) / std::log (100.0)));
                else
                {
                    int best = 0; double off = 1.0e9;
                    for (int i = 0; i < nb::kTabTimes; ++i) { const double d = std::fabs (nb::tabTimes()[(size_t) i].beats * 60.0 / std::max (20.0, (double) ctx.proc.displayBpm.load()) - sec); if (d < off) { off = d; best = i; } }
                    e->p[0] = nb::tabTimeKnob (best);
                }
                ctx.changed();
            }
        };
    }

    void refresh() override
    {
        if (ctx.chainTab < 0) return;
        ctx.chainRow = juce::jlimit (0, nb::kTabChains - 1, ctx.chainRow); ctx.chainSlot = juce::jlimit (0, nb::kTabSlots - 1, ctx.chainSlot);
        if (chosen() == nullptr)                             // whatever was chosen is gone: the first effect there is
            for (int c = 0; c < nb::kTabChains && chosen() == nullptr; ++c) if (tab().chains[(size_t) c].used()) { ctx.chainRow = c; ctx.chainSlot = 0; while (ctx.chainSlot < nb::kTabSlots - 1 && chosen() == nullptr) ++ctx.chainSlot; }
        const auto* e = chosen();
        for (int i = 0; i < nb::kTabKnobs; ++i)
        {
            auto* k = knobs[i];
            const bool mix = i == nb::kTabKnobs - 1;
            const auto show = e == nullptr ? nb::TabShow::None : mix ? nb::TabShow::Percent : infoOf (e->kind).knobs[(size_t) i].show;
            k->setVisible (show != nb::TabShow::None);
            if (show == nb::TabShow::None) continue;
            k->setLabel (mix ? "MIX" : infoOf (e->kind).knobs[(size_t) i].name);
            k->setTooltip (mix ? "How much of the effect against what goes into it. At half, both are at full level." : infoOf (e->kind).knobs[(size_t) i].tip);
            k->setDefault (mix ? (ctx.chainSlot == 0 ? 1.0f : 0.5f) : infoOf (e->kind).knobs[(size_t) i].start);
            k->setValue (e->p[(size_t) i]); k->setAlpha (e->on ? 1.0f : 0.45f);
        }
        for (auto* b : { &on, &change, &remove }) b->setVisible (e != nullptr);
        timing.setVisible (e != nullptr && infoOf (e->kind).knobs[0].show == nb::TabShow::Time);
        if (e != nullptr) { on.setToggleState (e->on, juce::dontSendNotification); on.setButtonText (e->on ? "ON" : "OFF"); timing.setButtonText (e->free ? "MILLISECONDS" : "NOTE VALUE"); }
        resized(); repaint();
    }

    void resized() override
    {
        close.setBounds (getWidth() - 100, 18, 80, 30);
        const int y = kFoot + 14;
        on.setBounds (24, y + 62, 60, 26); change.setBounds (90, y + 62, 84, 26); remove.setBounds (180, y + 62, 84, 26); timing.setBounds (24, y + 96, 240, 26);
        int x = 300;
        for (int i = 0; i < nb::kTabKnobs; ++i) if (knobs[i]->isVisible()) { if (i == nb::kTabKnobs - 1) x = getWidth() - 24 - 104; knobs[i]->setBounds (x, y + 14, 104, 118); x += 116; }
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (3.0f), 20.0f);
        if (ctx.chainTab < 0) return;
        const auto& T = tab();
        g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f)); g.drawText ("Effect chains", 24, 14, 300, 26, juce::Justification::centredLeft); g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f)); g.drawText ("What each layer goes through, side by side and one after another", 160, 17, 600, 22, juce::Justification::centredLeft);
        // the tabs along the top: every layer there is, then the whole mix
        for (const auto& t : tabs())
        {
            const auto r = t.second.toFloat(); const bool open = t.first == ctx.chainTab;
            if (open) glass::paintThumb (g, r); else { g.setColour (glass::veil (0.06f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); }
            g.setColour (tabColour (t.first)); g.fillEllipse (r.getX() + 9.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setColour (glass::ink (open ? 0 : 1)); g.setFont (glass::sans (13.0f)); g.drawFittedText (tabName (t.first), t.second.withTrimmedLeft (21).withTrimmedRight (tabFxCount (ctx.P(), t.first) > 0 ? 20 : 4), juce::Justification::centredLeft, 1, 0.7f);
            if (const int n = tabFxCount (ctx.P(), t.first); n > 0) { g.setColour (glass::ink (1)); g.setFont (font (11.5f)); g.drawText (juce::String (n), t.second.withTrimmedRight (10), juce::Justification::centredRight); }
        }
        // the sound's way through: in on the left, through every row at once, added up on the right
        const auto col = tabColour (ctx.chainTab);
        const float inX = 62.0f, outX = (float) getWidth() - 62.0f, top = (float) rowY (-1), foot = (float) rowY (lastRow());
        g.setColour (col.withAlpha (0.5f));
        g.drawLine (inX, top, inX, foot, 2.0f); g.drawLine (outX, top, outX, foot, 2.0f);
        for (int c = -1; c < nb::kTabChains; ++c)
        {
            const float y = (float) rowY (c);
            const bool sounds = c < 0 ? T.dryDb > -59.9f : T.chains[(size_t) c].used() && T.chains[(size_t) c].on && T.chains[(size_t) c].levelDb > -59.9f;
            if (c < 0 || T.chains[(size_t) c].used()) { g.setColour (col.withAlpha (sounds ? 0.75f : 0.2f)); g.drawLine (inX, y, outX, y, sounds ? 2.5f : 1.5f); }
            if (c >= 0 && ! T.chains[(size_t) c].used() && c != freeChain (T)) continue;
            if (c >= 0)
                for (int s = 0; s < nb::kTabSlots; ++s)
                {
                    const auto& C1 = T.chains[(size_t) c]; const auto& e = C1.slots[(size_t) s];
                    const auto r = slotRect (c, s).toFloat();
                    if (e.kind != 0)
                    {
                        const bool open = ctx.chainRow == c && ctx.chainSlot == s, live = e.on && C1.on;
                        g.setColour (glass::page()); g.fillRoundedRectangle (r, 9.0f);           // the sound's line runs into the box, not through its name
                        paintPearl (g, r, 9.0f, open);
                        g.setColour (glass::ink (live ? 0 : 2)); g.setFont (glass::sans (13.5f)); g.drawFittedText (effectName (e), slotRect (c, s).reduced (12, 0).withTrimmedBottom (16).translated (0, 3), juce::Justification::centredLeft, 1, 0.8f);
                        g.setColour (glass::ink (1)); g.setFont (font (11.0f)); g.drawFittedText (! e.on ? "off" : infoOf (e.kind).line, slotRect (c, s).reduced (12, 0).withTrimmedTop (22), juce::Justification::centredLeft, 1, 0.8f);
                    }
                    else if (s == 0 || C1.slots[(size_t) s - 1].kind != 0)       // the next free place in the row
                    {
                        g.setColour (glass::page()); g.fillRoundedRectangle (r, 9.0f);
                        g.setColour (glass::veil (0.2f)); { juce::Path q, d; q.addRoundedRectangle (r.reduced (0.5f), 9.0f); const float dash[] = { 4.0f, 4.0f }; juce::PathStrokeType (1.0f).createDashedStroke (d, q, dash, 2); g.fillPath (d); }
                        g.setColour (glass::ink (1)); g.setFont (font (12.0f));
                        g.drawText (s == 0 ? (c == 0 ? "+ a reverb or a delay" : "+ another, beside it") : "+ then", slotRect (c, s), juce::Justification::centred, false);
                    }
                }
            if (c < 0 || T.chains[(size_t) c].used())
            {
                const auto lv = levelRect (c).toFloat(); const float v = c < 0 ? T.dryDb : T.chains[(size_t) c].levelDb;
                g.setColour (glass::veil (0.16f)); g.fillRoundedRectangle (lv, 4.0f);
                g.setColour (col.withAlpha (sounds ? 0.95f : 0.4f)); g.fillRoundedRectangle (lv.withWidth (lv.getWidth() * juce::jlimit (0.0f, 1.0f, (v + 60.0f) / 72.0f)), 4.0f);
                g.setColour (glass::ink (1)); g.setFont (font (11.5f)); g.drawText (levelText (v), levelRect (c).translated (0, -16).withHeight (14), juce::Justification::centredRight, false);
                if (c >= 0)
                {
                    const auto r = onRect (c); g.setColour (T.chains[(size_t) c].on ? col : glass::veil (0.12f)); g.fillEllipse (r.toFloat());
                    g.setColour (C::text().withAlpha (0.5f)); g.drawEllipse (r.toFloat(), 1.0f);
                }
                else { g.setColour (C::text()); g.setFont (glass::sans (13.0f)); g.drawText ("The sound as it is", juce::Rectangle<int> (92, rowY (-1) - 22, 260, 18), juce::Justification::centredLeft, false); }
            }
        }
        g.setColour (glass::ink (1)); g.setFont (font (11.5f));
        g.drawText ("in", juce::Rectangle<int> ((int) inX - 20, rowY (-1) - 24, 40, 14), juce::Justification::centred); g.drawText ("out", juce::Rectangle<int> ((int) outX - 20, rowY (-1) - 24, 40, 14), juce::Justification::centred);
        // the effect chosen
        paintWell (g, juce::Rectangle<float> (14.0f, (float) kFoot, (float) getWidth() - 28.0f, (float) getHeight() - kFoot - 14.0f));
        if (const auto* e = chosen())
        {
            g.setColour (C::text()); g.setFont (glass::display (18.0f)); g.drawFittedText (effectName (*e), { 26, kFoot + 12, 250, 22 }, juce::Justification::centredLeft, 1, 0.8f);
            g.setColour (glass::ink (1)); g.setFont (font (11.5f)); g.drawFittedText (infoOf (e->kind).tip, { 26, kFoot + 34, 252, 42 }, juce::Justification::topLeft, 3, 0.9f);
        }
        else
        {
            g.setColour (glass::ink (1)); g.setFont (font (13.0f));
            g.drawFittedText ("Nothing on this layer yet. Click a place above to put a reverb or a delay there. Everything it plays goes through it, beside the sound as it is.",
                              { 40, kFoot + 40, getWidth() - 80, 60 }, juce::Justification::centred, 2);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = -2;
        if (ctx.chainTab < 0) return;
        const auto pt = e.getPosition(); auto& T = tab();
        for (const auto& t : tabs()) if (t.second.contains (pt)) { ctx.chainTab = t.first; ctx.chainRow = ctx.chainSlot = 0; if (ctx.refreshAll) ctx.refreshAll(); return; }
        for (int c = -1; c < nb::kTabChains; ++c)
        {
            if (c >= 0 && ! T.chains[(size_t) c].used() && c != freeChain (T)) continue;
            if ((c < 0 || T.chains[(size_t) c].used()) && levelRect (c).expanded (0, 8).contains (pt))
            {
                float& v = c < 0 ? T.dryDb : T.chains[(size_t) c].levelDb;
                if (e.getNumberOfClicks() > 1) { v = c < 0 ? 0.0f : nb::newTabLevel (T.chains[(size_t) c].slots[0].kind); ctx.changed (false); repaint(); return; }
                dragging = c; dragX = pt.x; dragFrom = v; return;
            }
            if (c < 0) continue;
            if (T.chains[(size_t) c].used() && onRect (c).expanded (5).contains (pt)) { T.chains[(size_t) c].on = ! T.chains[(size_t) c].on; ctx.changed(); return; }
            for (int s = 0; s < nb::kTabSlots; ++s)
            {
                const auto& fx = T.chains[(size_t) c].slots[(size_t) s];
                if (! slotRect (c, s).contains (pt)) continue;
                if (fx.kind != 0) { ctx.chainRow = c; ctx.chainSlot = s; if (ctx.refreshAll) ctx.refreshAll(); if (e.mods.isPopupMenu()) placeMenu (c, s); return; }
                if (s == 0 || T.chains[(size_t) c].slots[(size_t) s - 1].kind != 0) placeMenu (c, s);
                return;
            }
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < -1 || ctx.chainTab < 0) return;
        float& v = dragging < 0 ? tab().dryDb : tab().chains[(size_t) dragging].levelDb;
        v = juce::jlimit (-60.0f, 12.0f, dragFrom + (float) (e.getPosition().x - dragX) * 72.0f / (float) levelRect (dragging).getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f));
        ctx.changed (false); repaint();
    }

    // what a place's menu does; the host test and the snapshots use it too
    static void put (Ctx& ctx, int tabIndex, int chain, int place, int id)
    {
        auto& T = ctx.P().tabFx[(size_t) tabIndex]; auto& C1 = T.chains[(size_t) chain];
        if (id == kClearId) { takeOut (T, chain, place); ctx.changed(); return; }
        if (! isEffectId (id)) return;
        if (! C1.used()) { C1 = {}; C1.levelDb = nb::newTabLevel (effectFor (id, place).kind); }
        C1.slots[(size_t) place] = effectFor (id, place);
        ctx.chainRow = chain; ctx.chainSlot = place;
        ctx.changed();
    }

private:
    static constexpr int kFoot = 440;
    nb::TabChains& tab() const { return ctx.P().tabFx[(size_t) juce::jlimit (0, nb::kNumTabs - 1, ctx.chainTab)]; }
    nb::TabEffect* chosen() const
    {
        if (ctx.chainTab < 0) return nullptr;
        auto& e = tab().chains[(size_t) juce::jlimit (0, nb::kTabChains - 1, ctx.chainRow)].slots[(size_t) juce::jlimit (0, nb::kTabSlots - 1, ctx.chainSlot)];
        return e.kind != 0 ? &e : nullptr;
    }
    // a knob that picks from a list stands on one of its choices
    static float settle (const nb::TabEffect& e, int i, float v)
    {
        if (i >= nb::kTabKnobs - 1) return v;
        const auto n = [] (float x, int count) { return (float) juce::roundToInt (x * (float) (count - 1)) / (float) (count - 1); };
        switch (infoOf (e.kind).knobs[(size_t) i].show)
        {
            case nb::TabShow::Pick17: return n (v, 17);
            case nb::TabShow::Room: return n (v, nb::GameRoom::kRooms);
            case nb::TabShow::Grid: return n (v, 5);
            case nb::TabShow::Time: return e.free ? v : n (v, nb::kTabTimes);
            case nb::TabShow::None: case nb::TabShow::Percent: case nb::TabShow::Pitch: break;
        }
        return v;
    }
    std::vector<std::pair<int, juce::Rectangle<int>>> tabs() const
    {
        auto all = shownLayers (ctx.P()); all.push_back (nb::kTabWhole);
        std::vector<std::pair<int, juce::Rectangle<int>>> v;
        const int w = std::min (150, (getWidth() - 48) / (int) all.size());
        for (size_t i = 0; i < all.size(); ++i) v.push_back ({ all[i], { 24 + (int) i * w, 56, w - 6, 28 } });
        return v;
    }
    int lastRow() const { int last = -1; for (int c = 0; c < nb::kTabChains; ++c) if (tab().chains[(size_t) c].used()) last = c; return last; }
    int rowY (int c) const { return 134 + (c + 1) * 66; }                                   // -1: the sound as it is
    juce::Rectangle<int> slotRect (int c, int s) const { return { 124 + s * 224, rowY (c) - 21, 206, 42 }; }
    juce::Rectangle<int> levelRect (int c) const { return { getWidth() - 62 - 190, rowY (c) - 4, 160, 8 }; }
    juce::Rectangle<int> onRect (int c) const { return { 86, rowY (c) - 8, 16, 16 }; }
    void placeMenu (int c, int s)
    {
        if (! isShowing()) return;                             // (the tests' editor is never on a screen: no menu to open)
        const bool there = tab().chains[(size_t) c].slots[(size_t) s].kind != 0;
        juce::PopupMenu m;
        m.addSubMenu ("A reverb", effectMenu (false, 1000, nullptr, true));
        m.addSubMenu ("A delay", effectMenu (true, 1000, nullptr, true));
        if (there) { m.addSeparator(); m.addItem (1000 + kClearId, "Take it out"); }
        const int t = ctx.chainTab;
        juce::Component::SafePointer<ChainsWindow> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, t, c, s] (int r) { if (safe != nullptr && r > 0) { put (safe->ctx, t, c, s, r - 1000); safe->ctx.commit(); } });
    }

    Ctx& ctx;
    juce::OwnedArray<Knob> knobs;
    Pill close { "CLOSE" }, on { "ON", true }, change { "CHANGE" }, remove { "TAKE OUT" }, timing { "NOTE VALUE" };
    int dragging = -2, dragX = 0;
    float dragFrom = 0.0f;
};

std::unique_ptr<juce::Component> makeChainsWindow (Ctx& c) { return std::make_unique<ChainsWindow> (c); }
} // namespace ui
