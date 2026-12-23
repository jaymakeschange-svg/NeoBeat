// NeoBeat 2.0 — the effect windows. Friction Stretch: a sonogram of the stretched sound with its
// numbered lines (Fusion-style). Bounce Delay: a room seen from behind the listener, with a ball for
// every bounce, to be taken hold of (SpaceVR-style). Eight slots each; a slot listens to a pad, a grid row or a cell.
#include "UI.h"
#include "../neobeat/dsp/NoTinyNumbers.h"

namespace ui
{
static const std::vector<std::pair<const char*, double>>& divisions()
{
    static const std::vector<std::pair<const char*, double>> d { { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 },
                                                                 { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 }, { "1/64", 0.0625 } };
    return d;
}
static int divisionIndex (double beats)
{
    int best = 0; double err = 1e9;
    for (int i = 0; i < (int) divisions().size(); ++i) if (std::fabs (divisions()[(size_t) i].second - beats) < err) { err = std::fabs (divisions()[(size_t) i].second - beats); best = i; }
    return best;
}

// The frame both windows share: title, slot tabs, source, level, replace, play, close.
class WindowBase : public juce::Component, public Part
{
public:
    WindowBase (Ctx& c, bool isFs) : ctx (c), fs (isFs), slots ({ "1", "2", "3", "4", "5", "6", "7", "8" }), level (c, "LEVEL", 0.0f, 1.5f, 1.0f)
    {
        addAndMakeVisible (slots);
        slots.onSelect = [this] (int i) { (fs ? ctx.fsSlot : ctx.bdSlot) = i; ctx.winHome = {}; if (ctx.refreshAll) ctx.refreshAll(); };
        for (auto* b : { &onOff, &source, &replace, &play, &close, &tempo }) addAndMakeVisible (b);
        onOff.setClickingTogglesState (true); replace.setClickingTogglesState (true); tempo.setClickingTogglesState (true);
        onOff.onClick = [this] { if (! elsewhere()) { (fs ? ctx.P().fs[(size_t) slot()].on : ctx.P().bd[(size_t) slot()].on) = onOff.getToggleState(); ctx.changed(); } };
        replace.onClick = [this] { if (! elsewhere()) { (fs ? ctx.P().fs[(size_t) slot()].replace : ctx.P().bd[(size_t) slot()].replace) = replace.getToggleState(); ctx.changed (false); } };
        source.onClick = [this]
        {
            sourceMenu (ctx.P(), 100).showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
            {
                if (r < 100) return;
                auto src = sourceFromMenu (r, 100);
                if (fs) { auto& s = ctx.P().fs[(size_t) slot()]; s.src = src; s.on = src.kind != nb::SourceKind::None; }
                else { auto& s = ctx.P().bd[(size_t) slot()]; s.src = src; s.on = src.kind != nb::SourceKind::None; }
                ctx.changed();
            });
        };
        play.onClick = [this] { audition(); };
        close.onClick = [this] { (fs ? ctx.fsOpen : ctx.bdOpen) = false; ctx.winHome = {}; if (ctx.refreshAll) ctx.refreshAll(); };
        addAndMakeVisible (level);
        level.onChange = [this] (float v) { if (! elsewhere()) { (fs ? ctx.P().fs[(size_t) slot()].level : ctx.P().bd[(size_t) slot()].level) = v; ctx.changed (false); } };
        addAndMakeVisible (bank);
    }

    int slot() const { return fs ? ctx.fsSlot : ctx.bdSlot; }
    // the effect this window shows, where that is not one of its slots: on a node, a lane or a zone
    nb::CellFx* own() const { auto* x = ctx.effectIn (ctx.winHome); return x != nullptr && x->kind == (fs ? nb::CellFx::FrictionStretchFx : nb::CellFx::BounceDelayFx) ? x : nullptr; }
    bool elsewhere() const { return own() != nullptr; }
    nb::SlotSource currentSource() const
    {
        if (elsewhere())
        {
            const auto w = ctx.winHome;
            if (w.kind == Ctx::WinHome::Cell) return { nb::SourceKind::Cell, w.index };
            if (w.kind == Ctx::WinHome::Insert) return { nb::SourceKind::Pad, w.index / nb::kNumInserts };
            const auto& z = ctx.P().keymap.zones[(size_t) w.index];
            return z.src == nb::ZoneSource::Pad ? nb::SlotSource { nb::SourceKind::Pad, z.index } : nb::SlotSource();
        }
        return fs ? ctx.P().fs[(size_t) slot()].src : ctx.P().bd[(size_t) slot()].src;
    }
    // the lane whose hits it hears (-1: none)
    int lane() const
    {
        const auto s = currentSource(); const auto& cells = ctx.P().matrix.oneShot.cells;
        return s.kind == nb::SourceKind::Pad ? s.index : s.kind == nb::SourceKind::Cell && s.index >= 0 && s.index < (int) cells.size() ? cells[(size_t) s.index].pad : -1;
    }
    void audition()
    {
        if (elsewhere() && ctx.winHome.kind == Ctx::WinHome::Zone)
        {   // a zone's effect is on what its keys play: its own key, held for a moment
            ctx.proc.auditionNote (ctx.P().keymap.zones[(size_t) ctx.winHome.index].root, 0.9f, 0.5f); return;
        }
        if (const int p = lane(); p >= 0) ctx.proc.audition (p, 0.9f);
    }
    // sixty times a second: how long ago the lane was heard, in seconds (-1: not lately). While something is moved and
    // nothing plays, the hit is played, so the change can be heard.
    double heard (double now, bool moving, double lasts)
    {
        if (const int p = lane(); p >= 0) { const auto h = ctx.proc.hitCount (p); if (h != lastHit || p != lastLane) { if (p == lastLane) hitAt = now; lastHit = h; lastLane = p; } }
        if (moving && ctx.proc.playStep.load() < 0 && now - hitAt > 1000.0 * lasts && now - triedAt > 1000.0 * std::max (0.6, lasts)) { triedAt = now; audition(); }
        return now - hitAt < 30000.0 ? (now - hitAt) / 1000.0 : -1.0;
    }
    juce::String destFor (const juce::String& param) const { return elsewhere() ? juce::String() : juce::String (fs ? "fs/" : "bd/") + juce::String (slot()) + "/" + param; }

    void paintFrame (juce::Graphics& g, const juce::String& title)
    {
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (3.0f), 20.0f);
        g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f)); g.drawText (glass::say (title), 22, 10, 260, 26, juce::Justification::centredLeft);
        juce::String sub;
        if (elsewhere())
        {
            const auto w = ctx.winHome;
            if (w.kind == Ctx::WinHome::Cell) { const auto& c = ctx.P().matrix.oneShot.cells[(size_t) w.index]; sub = "On one hit: lane " + juce::String (c.pad + 1) + ", step " + juce::String (c.step + 1); }
            else if (w.kind == Ctx::WinHome::Insert) sub = "On every hit of lane " + juce::String (w.index / nb::kNumInserts + 1) + ", insert " + juce::String (w.index % nb::kNumInserts + 1);
            else sub = "On the zone " + juce::String (ctx.P().keymap.zones[(size_t) w.index].name);
        }
        else sub = "Slot " + juce::String (slot() + 1) + " listens to: " + sourceLabel (ctx.P(), currentSource());
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f)); g.drawText (sub, 22, 35, 600, 18, juce::Justification::centredLeft);
    }

    void layoutFrame()
    {
        slots.setBounds (300, 16, 264, 28);
        slots.setVisible (! elsewhere());
        auto right = juce::Rectangle<int> (610, 16, getWidth() - 630, 28);
        close.setBounds (right.removeFromRight (80).reduced (2, 0));
        play.setBounds (right.removeFromRight (70).reduced (2, 0));
        replace.setBounds (right.removeFromRight (96).reduced (2, 0));
        source.setBounds (right.removeFromRight (190).reduced (2, 0));
        onOff.setBounds (right.removeFromRight (64).reduced (2, 0));
        for (auto* c : { (juce::Component*) &onOff, (juce::Component*) &source, (juce::Component*) &replace }) c->setVisible (! elsewhere());
        level.setVisible (! elsewhere());
    }

    void refreshFrame()
    {
        if (! elsewhere()) ctx.winHome = {};
        slots.setSelected (slot());
        const bool on = fs ? ctx.P().fs[(size_t) slot()].on : ctx.P().bd[(size_t) slot()].on;
        onOff.setToggleState (on, juce::dontSendNotification); onOff.setButtonText (on ? "ON" : "OFF");
        const bool rep = fs ? ctx.P().fs[(size_t) slot()].replace : ctx.P().bd[(size_t) slot()].replace;
        replace.setToggleState (rep, juce::dontSendNotification); replace.setButtonText (rep ? "REPLACES" : "ADDS");
        replace.setTooltip ("Replaces: the effect takes the hit's place (an accent). Adds: the hit stays and the effect is added.");
        source.setButtonText (sourceLabel (ctx.P(), currentSource())); source.getProperties().set ("menu", true);
        level.setValue (fs ? ctx.P().fs[(size_t) slot()].level : ctx.P().bd[(size_t) slot()].level);
    }

    void mouseDown (const juce::MouseEvent&) override {}   // swallow clicks so the shell under it stays put

protected:
    // rows of knobs, each with a name at its left
    struct Bank : public juce::Component
    {
        struct Row { juce::String name; std::vector<Knob*> knobs; };
        void clear() { rows.clear(); items.clear(); }
        void caption (const juce::String& name) { rows.push_back ({ name, {} }); }
        Knob* add (Knob* k) { items.add (k); addAndMakeVisible (k); if (rows.empty()) rows.push_back ({}); rows.back().knobs.push_back (k); return k; }
        static constexpr int kTop = 6;                                    // room for the rings of what moves a knob
        int rowHeight() const { return std::min (102, (getHeight() - kTop) / std::max (1, (int) rows.size())); }
        void resized() override
        {
            int most = 1; for (const auto& r : rows) most = std::max (most, (int) r.knobs.size());
            const int h = rowHeight(), w = std::min (118, (getWidth() - 70) / most);          // the rows stand in the same columns
            for (int r = 0; r < (int) rows.size(); ++r)
                for (int i = 0; i < (int) rows[(size_t) r].knobs.size(); ++i) rows[(size_t) r].knobs[(size_t) i]->setBounds (70 + i * w, kTop + r * h, std::min (w, 96), std::min (96, h));
        }
        void paint (juce::Graphics& g) override
        {
            glass::stand (*this); g.setColour (glass::ink (1)); g.setFont (glass::sans (13.0f)); const int h = rowHeight();
            for (int r = 0; r < (int) rows.size(); ++r) g.drawText (rows[(size_t) r].name, 0, kTop + r * h + 18, 70, 20, juce::Justification::centredLeft);
        }
        juce::OwnedArray<Knob> items; std::vector<Row> rows;
    };

    Knob* addKnob (const juce::String& label, float lo, float hi, float v, bool log, std::function<void (float)> set, const juce::String& dest = {}, std::function<juce::String (float)> fmt = {})
    {
        auto* k = bank.add (new Knob (ctx, label, lo, hi, v, log));
        k->setValue (v); k->onChange = std::move (set); k->setDest (dest);
        if (fmt) k->toText = std::move (fmt);
        return k;
    }

    Ctx& ctx;
    bool fs;
    Segmented slots;
    Pill onOff { "ON" }, source { "SOURCE" }, replace { "REPLACE" }, play { "PLAY" }, close { "CLOSE" }, tempo { "TEMPO" };
    Knob level;
    Bank bank;

private:
    int lastLane = -1; uint32_t lastHit = 0; double hitAt = -1.0e9, triedAt = 0.0;
};

// ================================================================== Friction Stretch
// What the effect makes of its hit, drawn on a thread of its own: the same effect as the one that plays, run through once
// for the eye. Only while its window is open.
class RipDrawer final : private juce::Thread
{
public:
    struct Job { nb::StretchParams p; nb::RenderedPtr hit; std::shared_ptr<const nb::SampleData> sample; double bpm = 120.0; int w = 0, h = 0; juce::Colour deep, bright; std::vector<nb::RollBody> rolls; };
    struct Picture { juce::Image image; double seconds = 0.0; std::vector<double> yanks; };
    explicit RipDrawer (std::function<void()> ready) : juce::Thread ("NeoBeat friction picture"), done (std::move (ready)) {}
    ~RipDrawer() override { stopThread (4000); }
    void ask (Job j) { { const juce::ScopedLock l (lock); next = std::make_unique<Job> (std::move (j)); } if (! isThreadRunning()) startThread (Priority::low); notify(); }
    std::shared_ptr<const Picture> latest() const { const juce::ScopedLock l (lock); return shown; }
    static float hzOf (float y, float h) { return 30.0f * std::pow (16000.0f / 30.0f, juce::jlimit (0.0f, 1.0f, 1.0f - y / h)); }
    static float yOf (float hz, float h) { return h * (1.0f - std::log (juce::jlimit (30.0f, 16000.0f, hz) / 30.0f) / std::log (16000.0f / 30.0f)); }

private:
    void run() override
    {
        const nb::NoTinyNumbers noTiny;
        while (! threadShouldExit())
        {
            std::unique_ptr<Job> j; { const juce::ScopedLock l (lock); j = std::move (next); }
            if (j == nullptr) { wait (-1); continue; }
            if (auto p = draw (*j)) { { const juce::ScopedLock l (lock); shown = p; } if (done) done(); }
        }
    }
    std::shared_ptr<Picture> draw (const Job& j)
    {
        const float* l = j.hit ? j.hit->l.data() : j.sample ? j.sample->left.data() : nullptr; const int n = j.hit ? j.hit->size() : j.sample ? (int) j.sample->left.size() : 0;
        const float* r = j.hit ? j.hit->r.data() : j.sample && ! j.sample->right.empty() ? j.sample->right.data() : l; const float rate = j.hit ? j.hit->sampleRate : j.sample ? j.sample->sampleRate : 48000.0f;
        if (l == nullptr || n < 64 || j.w < 8 || j.h < 8) return {};
        std::vector<float> L, R; nb::FrictionStretch f; f.render (j.p, j.bpm, 0.0, 0.0, l, r, std::min (n, (int) (4.0f * rate)), rate, L, R, j.rolls.data(), (int) j.rolls.size());
        auto p = std::make_shared<Picture>(); p->seconds = (double) L.size() / rate; if (L.size() < 256) return p;
        const auto g = nb::YankGrid::make (j.p, j.bpm, 0.0, nb::LiveFriction::tapeFor (j.p, j.bpm, (double) std::min (n, (int) (4.0f * rate)) / rate)); int64_t k = g.atOrAfter (j.p.attackMs / 1000.0 + 0.02);
        for (; p->yanks.size() < 2000 && g.timeOf (k) < p->seconds - 0.3; ++k) p->yanks.push_back (g.timeOf (k));
        // a column for every pixel; each row reads the spectrum where its frequency is
        constexpr int N = nb::LiveFft::kN; const auto& T = nb::LiveFft::tables(); std::array<float, N> re, im;
        std::vector<float> at ((size_t) j.h), wide ((size_t) j.h); for (int y = 0; y < j.h; ++y) { const float hz = hzOf ((float) y + 0.5f, (float) j.h); at[(size_t) y] = juce::jlimit (1.0f, N / 2.0f - 2.0f, hz / rate * N); wide[(size_t) y] = hz / rate * N * 0.018f; }
        p->image = juce::Image (juce::SoftwareImageType().create (juce::Image::ARGB, j.w, j.h, true)); juce::Image::BitmapData px (p->image, juce::Image::BitmapData::writeOnly);
        std::array<juce::PixelARGB, 256> inks; for (int v = 0; v < 256; ++v) { const float u = (float) v / 255.0f; inks[(size_t) v] = j.deep.interpolatedWith (j.bright, u * u * u).withAlpha (0.94f * std::pow (u, 1.45f)).getPixelARGB(); }
        const double hop = (double) L.size() / j.w; std::array<float, N / 2> mag;
        for (int x = 0; x < j.w && ! threadShouldExit(); ++x)
        {
            const int from = (int) (hop * (x + 0.5)) - N / 2;
            for (int i = 0; i < N; ++i) { const int s = from + i; const float v = s >= 0 && s < (int) L.size() ? 0.5f * (L[(size_t) s] + R[(size_t) s]) : 0.0f; re[(size_t) i] = v * T.win[(size_t) i]; im[(size_t) i] = 0.0f; }
            nb::LiveFft::run (re.data(), im.data(), false);
            for (size_t b = 0; b < mag.size(); ++b) mag[b] = std::sqrt (re[b] * re[b] + im[b] * im[b]);
            for (int y = 0; y < j.h; ++y)
            {
                const float c = at[(size_t) y], half = wide[(size_t) y]; float v;
                if (half < 0.5f) { const int b = (int) c; const float u = c - (float) b; v = mag[(size_t) b] + u * (mag[(size_t) b + 1] - mag[(size_t) b]); }
                else { v = 0.0f; for (int b = std::max (1, (int) (c - half)); b <= std::min (N / 2 - 1, (int) (c + half + 1.0f)); ++b) v = std::max (v, mag[(size_t) b]); }
                *reinterpret_cast<juce::PixelARGB*> (px.getPixelPointer (x, y)) = inks[(size_t) juce::jlimit (0, 255, (int) (255.0f * (20.0f * std::log10 (v * (4.0f / N) + 1.0e-7f) + 76.0f) / 76.0f))];
            }
        }
        return p;
    }
    juce::CriticalSection lock; std::unique_ptr<Job> next; std::shared_ptr<const Picture> shown; std::function<void()> done;
};

// The picture: the rip as it sounds (time across, pitch up), the yanks on the swung grid under it, and the lines. A line
// lies over the band it holds: moved to the right its hand is later, leaning it sweeps the band with every yank.
class FrictionPicture final : public juce::Component, public juce::SettableTooltipClient, private juce::AsyncUpdater
{
public:
    explicit FrictionPicture (Ctx& c) : ctx (c), drawer ([this] { triggerAsyncUpdate(); }) { setOpaque (true); setTooltip ("Double-click to put a line on a band: it is pulled by a hand of its own. Drag the line up and down to move the band, sideways to pull it later or earlier; drag its ends to make the band wider, or to lean it. A double click on a line takes it away."); }
    ~FrictionPicture() override { cancelPendingUpdate(); }
    std::function<nb::StretchParams*()> params;
    std::function<nb::SlotSource()> source;
    std::function<int()> lane;
    std::function<void()> changed, moved;
    std::function<void (int)> chosen;
    int line = -1;                                                         // the line whose knobs are shown

    void ask() { stale = true; redraw(); }                                 // the settings are new: another picture, as soon as there is time
    void move (double heardAt)
    {
        if (dirty) { dirty = false; stale = true; if (changed) changed(); if (moved) moved(); redraw(); }
        const auto d = ctx.proc.renderer().display(); const auto s = source ? source() : nb::SlotSource(); nb::RenderedPtr hit; std::shared_ptr<const nb::SampleData> sample;
        if (d) { const int pad = lane ? lane() : -1; if (pad >= 0 && pad < nb::kNumPads) hit = d->lanes[(size_t) pad]; else if (s.kind == nb::SourceKind::GridRow && ! d->rows.empty()) sample = d->rows[(size_t) (std::max (0, s.index) % (int) d->rows.size())]; }
        const auto now = hit ? std::shared_ptr<const void> (hit) : std::shared_ptr<const void> (sample); const double bpm = std::max (20.0, ctx.proc.displayBpm.load());
        if (nothing != (now == nullptr)) { nothing = ! nothing; redraw(); }
        if (now != nullptr && (stale || now != hitSeen || std::fabs (bpm - bpmSeen) > 0.05 || glassSeen != glass::version()))
            if (const auto* p = params ? params() : nullptr; p != nullptr && getWidth() > 0)
            {
                stale = false; hitSeen = now; bpmSeen = bpm; glassSeen = glass::version(); glass::stand (*this);
                drawer.ask ({ *p, hit, sample, bpm, getWidth(), getHeight() - kFoot, glass::tint (nb::kLayerDrums), glass::ink (0), ctx.proc.workstation().kit().lib().tables.rolls });
            }
        const double was = playing; const double len = shown ? shown->seconds : 0.0; playing = heardAt >= 0.0 && heardAt < len ? heardAt : -1.0;
        if (playing >= 0.0 || was >= 0.0) { const auto strip = [&] (double t) { return juce::Rectangle<int> ((int) xOf (t) - 14, 0, 28, getHeight()); }; if (was >= 0.0) repaint (strip (was)); if (playing >= 0.0) repaint (strip (playing)); }
    }
    void resized() override { stale = true; face = {}; }
    // all of it but the play line stands still, so it is painted once, and the line runs over it
    void paint (juce::Graphics& g) override
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (face.isNull() || faceGlass != glass::version() || faceScale != scale)
        {
            faceGlass = glass::version(); faceScale = scale;
            face = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), juce::jmax (1, juce::roundToInt ((float) getHeight() * scale)), true);
            juce::Graphics f (face); f.addTransform (juce::AffineTransform::scale (scale));
            glass::sheet (f, *this, getLocalBounds().toFloat().expanded (60.0f));          // the window's own ground, for the corners
            paintFace (f);
        }
        g.drawImage (face, getLocalBounds().toFloat());
        glass::stand (*this);
        if (playing >= 0.0)
        {
            const auto ink = glass::ink (0); const float x = xOf (playing), H = (float) (getHeight() - kFoot);
            g.setGradientFill (juce::ColourGradient (ink.withAlpha (0.0f), x - 12.0f, 0.0f, ink.withAlpha (0.20f), x, 0.0f, false)); g.fillRect (x - 12.0f, 0.0f, 12.0f, H); g.setColour (ink); g.fillRect (x, 0.0f, 1.4f, H);
        }
    }
    void redraw() { face = {}; repaint(); }
    void paintFace (juce::Graphics& g)
    {
        glass::stand (*this);
        const auto r = getLocalBounds().toFloat(); const auto ink = glass::ink (0); const float H = (float) (getHeight() - kFoot);
        paintLcd (g, r, 12.0f);
        juce::Path clip; clip.addRoundedRectangle (r, 12.0f); g.reduceClipRegion (clip);
        const auto* p = params ? params() : nullptr; if (p == nullptr) return;
        if (shown && shown->image.isValid()) { g.setOpacity (nothing ? 0.35f : 1.0f); g.drawImage (shown->image, 0, 0, getWidth(), (int) H, 0, 0, shown->image.getWidth(), shown->image.getHeight()); g.setOpacity (1.0f); }
        else { g.setColour (glass::ink (1)); g.setFont (glass::sans (15.0f)); g.drawText (nothing ? "Pick what this listens to: a lane, a Layermax row or a node" : "", r, juce::Justification::centred); }
        // ---- the foot: the yanks on the swung grid, and the seconds
        const double len = shown ? shown->seconds : 0.0;
        if (len > 0.05)
        {
            g.setColour (glass::line()); g.fillRect (0.0f, H, r.getWidth(), 1.0f);
            const float gap = shown->yanks.size() > 1 ? xOf (shown->yanks[1]) - xOf (shown->yanks[0]) : 100.0f; const int each = std::max (1, (int) std::ceil (5.0f / std::max (0.1f, gap)));
            for (size_t k = 0; k < shown->yanks.size(); k += (size_t) each) { const float x = xOf (shown->yanks[k]); g.setColour (ink.withAlpha (k % 2 == 0 ? 0.75f : 0.45f)); g.fillRect (x, H + 4.0f, 1.4f, k % 2 == 0 ? 7.0f : 5.0f); }
            const double s = len > 12.0 ? 4.0 : len > 5.0 ? 1.0 : len > 2.0 ? 0.5 : 0.25;
            g.setFont (glass::sans (11.0f)); g.setColour (glass::ink (1)); for (double t = s; t < len - 0.3 * s; t += s) g.drawText (juce::String (t, s < 1.0 ? 2 : 0) + " s", juce::Rectangle<float> (xOf (t) - 30.0f, H + 11.0f, 60.0f, 13.0f), juce::Justification::centred);
        }
        // ---- the lines
        for (int i = 0; i < (int) p->lines.size(); ++i)
        {
            const auto& l = p->lines[(size_t) i]; const auto e = ends (l); const bool on = i == line; const auto col = glass::tint (nb::kLayerSampler);
            const float y0 = std::min (e.first.y, e.second.y), y1 = std::max (e.first.y, e.second.y);
            g.setColour (col.withAlpha (on ? 0.13f : 0.06f)); g.fillRect (0.0f, y0, r.getWidth(), y1 - y0);
            g.setColour (col.withAlpha (on ? 0.45f : 0.22f)); g.fillRect (0.0f, y0, r.getWidth(), 1.0f); g.fillRect (0.0f, y1, r.getWidth(), 1.0f);
            // where it is pulled: once at every yank, faintly
            if (shown && l.on) { const float slope = (float) (l.tilt * r.getWidth() / std::max (0.05, len)), late = (float) (l.offset * r.getWidth() / std::max (0.05, len)); g.setColour (col.withAlpha (on ? 0.40f : 0.22f)); const size_t each = shown->yanks.size() > 90 ? shown->yanks.size() / 60 : 1; for (size_t k = 0; k < shown->yanks.size(); k += each) { const float x = xOf (shown->yanks[k]) + late; g.drawLine (x, e.first.y, x + slope, e.second.y, 1.0f); } }
            g.setColour (col.withAlpha (l.on ? 1.0f : 0.4f)); g.drawLine ({ e.first, e.second }, on ? 3.0f : 2.0f);
            for (const auto& q : { e.first, e.second }) { g.setColour (glass::page()); g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (q)); g.setColour (col.withAlpha (l.on ? 1.0f : 0.4f)); g.drawEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (q), 2.0f); }
            const auto mid = (e.first + e.second) * 0.5f; g.fillEllipse (juce::Rectangle<float> (20.0f, 20.0f).withCentre (mid)); g.setColour (glass::page()); g.setFont (glass::sans (12.5f, true)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (20.0f, 20.0f).withCentre (mid), juce::Justification::centred);
            if (on && held >= 0)
            {
                auto hz = [] (float f) { return f < 1000.0f ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String (f / 1000.0f, 1) + " kHz"; };
                const auto text = hz (std::min (l.fLo, l.fHi)) + " to " + hz (std::max (l.fLo, l.fHi)) + (std::fabs (l.offset) < 0.001f ? juce::String() : ", " + juce::String (juce::roundToInt (std::fabs (l.offset) * 1000.0f)) + " ms " + (l.offset > 0 ? "later" : "earlier"));
                const auto f = glass::sans (13.0f); const float w = juce::GlyphArrangement::getStringWidth (f, text) + 22.0f; const auto box = juce::Rectangle<float> (w, 24.0f).withPosition (std::min (r.getWidth() - w - 8.0f, mid.x + 20.0f), juce::jlimit (6.0f, H - 30.0f, mid.y - 12.0f));
                g.setColour (glass::page().withAlpha (0.92f)); g.fillRoundedRectangle (box, 12.0f); g.setColour (ink); g.setFont (f); g.drawText (text, box, juce::Justification::centred);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { int part = 0; setMouseCursor (at (e.position, part) >= 0 ? (part == 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::UpDownLeftRightResizeCursor) : juce::MouseCursor::NormalCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* p = params ? params() : nullptr; if (p == nullptr) return;
        held = at (e.position, end); if (held >= 0) grabbed = p->lines[(size_t) held];
        choose (held);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* p = params ? params() : nullptr; if (p == nullptr || held < 0 || held >= (int) p->lines.size() || e.getDistanceFromDragStart() < 2) return;
        const float H = (float) (getHeight() - kFoot), dx = (float) e.getDistanceFromDragStartX() / kPerSecond, dy = (float) e.getDistanceFromDragStartY();
        auto hz = [&] (float f) { return RipDrawer::hzOf (RipDrawer::yOf (f, H) + dy, H); };
        auto& l = p->lines[(size_t) held]; l = grabbed;
        if (end == 0) { const float lo = hz (std::min (grabbed.fLo, grabbed.fHi)), ratio = std::max (grabbed.fLo, grabbed.fHi) / std::max (1.0f, std::min (grabbed.fLo, grabbed.fHi)); l.fLo = juce::jlimit (30.0f, 16000.0f / ratio, lo); l.fHi = l.fLo * ratio; l.offset = juce::jlimit (-0.5f, 0.5f, snap (grabbed.offset + dx)); }
        else if (end < 0) { l.fLo = std::min (hz (grabbed.fLo), l.fHi / 1.2f); l.offset = juce::jlimit (-0.5f, 0.5f, snap (grabbed.offset + dx)); l.tilt = juce::jlimit (-0.5f, 0.5f, grabbed.tilt + grabbed.offset - l.offset); }
        else { l.fHi = std::max (hz (grabbed.fHi), l.fLo * 1.2f); l.tilt = juce::jlimit (-0.5f, 0.5f, snap (grabbed.tilt + dx)); }
        dirty = true;
    }
    void mouseUp (const juce::MouseEvent&) override { held = -1; redraw(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto* p = params ? params() : nullptr; if (p == nullptr) return;
        int part = 0; const int k = at (e.position, part);
        if (k >= 0) remove (k); else if (e.position.y < (float) (getHeight() - kFoot)) add (RipDrawer::hzOf (e.position.y, (float) (getHeight() - kFoot)));
    }
    void add (float hz)
    {
        auto* p = params ? params() : nullptr; if (p == nullptr || p->lines.size() >= nb::StretchLines::kMost) return;
        nb::StretchLine l; l.fLo = juce::jlimit (30.0f, 8000.0f, hz / 1.6f); l.fHi = juce::jlimit (60.0f, 16000.0f, hz * 1.6f); l.offset = 0.04f;       // a little late, so it is heard
        p->lines.push_back (l); choose ((int) p->lines.size() - 1); dirty = true;
    }
    void remove (int k) { auto* p = params ? params() : nullptr; if (p != nullptr && k >= 0 && k < (int) p->lines.size()) { p->lines.erase (p->lines.begin() + k); choose (-1); dirty = true; } }
    bool isHeld() const { return isMouseButtonDown() && held >= 0; }
    double length() const { return shown ? shown->seconds : 1.0; }

private:
    static constexpr int kFoot = 26; static constexpr float kPerSecond = 420.0f, kAnchor = 300.0f;      // the lines themselves are drawn to a scale of their own, so a few milliseconds can be taken hold of
    static float snap (float s) { return std::fabs (s) < 0.006f ? 0.0f : s; }
    float xOf (double t) const { return shown && shown->seconds > 0.0 ? (float) (t / shown->seconds * getWidth()) : 0.0f; }
    std::pair<juce::Point<float>, juce::Point<float>> ends (const nb::StretchLine& l) const
    { const float H = (float) (getHeight() - kFoot), x = kAnchor + l.offset * kPerSecond; return { { x, RipDrawer::yOf (std::min (l.fLo, l.fHi), H) }, { x + l.tilt * kPerSecond, RipDrawer::yOf (std::max (l.fLo, l.fHi), H) } }; }
    // the line under a point; part: -1 its lower end, 1 its upper end, 0 the line itself
    int at (juce::Point<float> q, int& part) const
    {
        const auto* p = params ? params() : nullptr; if (p == nullptr) return -1;
        for (int i = (int) p->lines.size() - 1; i >= 0; --i)
        {
            const auto e = ends (p->lines[(size_t) i]); if (e.first.getDistanceFrom (q) < 10.0f) { part = -1; return i; } if (e.second.getDistanceFrom (q) < 10.0f) { part = 1; return i; }
            juce::Point<float> on; if (juce::Line<float> (e.first, e.second).getDistanceFromPoint (q, on) < 11.0f) { part = 0; return i; }
        }
        return -1;
    }
    void choose (int k) { if (k != line) { line = k; if (chosen) chosen (k); } redraw(); }
    void handleAsyncUpdate() override { shown = drawer.latest(); redraw(); }

    Ctx& ctx; RipDrawer drawer; std::shared_ptr<const RipDrawer::Picture> shown;
    bool stale = true, dirty = false, nothing = false; std::shared_ptr<const void> hitSeen; double bpmSeen = 0.0, playing = -1.0; int glassSeen = -1, held = -1, end = 0;
    nb::StretchLine grabbed;
    juce::Image face; float faceScale = 1.0f; int faceGlass = -1;
};

class FrictionWindow final : public WindowBase
{
public:
    explicit FrictionWindow (Ctx& c) : WindowBase (c, true), picture (c)
    {
        addAndMakeVisible (picture); addAndMakeVisible (addLine); addAndMakeVisible (delLine);
        picture.params = [this] { return params(); };
        picture.source = [this] { return currentSource(); };
        picture.lane = [this] { return lane(); };
        picture.changed = [this] { ctx.changed (false); };
        picture.moved = [this] { follow(); };
        picture.chosen = [this] (int) { knobs(); };
        addLine.setTooltip ("A line holds a band of the sound and pulls it by a hand of its own: later, earlier, swept or torn. Up to six.");
        addLine.onClick = [this] { if (auto* p = params()) picture.add (300.0f * std::pow (2.2f, (float) p->lines.size())); };
        delLine.onClick = [this] { picture.remove (picture.line); };
        tempo.setTooltip ("Tempo: the yanks are note values. Ms: they are milliseconds, whatever the tempo.");
        tempo.onClick = [this] { if (auto* p = params()) { p->rate.tempo = ! p->rate.tempo; change(); knobs(); } };
    }

    nb::StretchParams* params()
    {
        if (auto* x = own()) return &x->stretch;
        return &ctx.P().fs[(size_t) slot()].p;
    }
    void refresh() override
    {
        if (! isVisible()) return;
        refreshFrame();
        const auto* now = params(); if (picture.line >= (int) now->lines.size()) picture.line = -1;
        if (now != shown || now->rate.tempo != shownTempo || wasElsewhere != elsewhere() || shownLine != picture.line) knobs(); else follow();
        picture.ask(); resized(); repaint();
    }
    void resized() override
    {
        layoutFrame();
        picture.setBounds (22, 60, getWidth() - 44, 332);
        tempo.setBounds (22, 400, 90, 28); addLine.setBounds (122, 400, 96, 28); delLine.setBounds (226, 400, 110, 28);
        bank.setBounds (22, 429, getWidth() - 44, getHeight() - 441); bank.resized();
        level.setBounds (getWidth() - 118, bank.getY() + Bank::kTop + 2 * bank.rowHeight(), 96, std::min (96, bank.rowHeight()));
    }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        paintFrame (g, "FRICTION STRETCH");
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
        g.drawText (picture.line >= 0 ? "Sideways: later or earlier. Its ends: a wider band, or a leaning one. The last five knobs are its own." : "The hit, pulled off like tape off a roll. Double-click the picture to pull a band by a hand of its own.", juce::Rectangle<int> (346, 400, getWidth() - 368, 28), juce::Justification::centredRight);
    }
    void move() override
    {
        if (! isVisible()) return;
        picture.move (heard (juce::Time::getMillisecondCounterHiRes(), picture.isHeld(), std::min (3.0, picture.length())));
    }

private:
    void change() { picture.ask(); ctx.changed (false); follow(); }
    void knobs()
    {
        bank.clear(); turns.clear();
        auto* p = params(); if (p == nullptr) return;
        shown = p; shownTempo = p->rate.tempo; wasElsewhere = elsewhere(); shownLine = picture.line;
        auto pct = [] (float v) { return juce::String (juce::roundToInt (v * 100)) + " %"; };
        auto ms = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        const auto d = nb::StretchParams::fresh();
        bank.caption ("Hand");
        if (p->rate.tempo) turn ("JUMP RATE", 0, (float) divisions().size() - 1.0f, false, [] (auto& q) { return (float) divisionIndex (q.rate.beats); }, [] (auto& q, float v) { q.rate.beats = divisions()[(size_t) juce::roundToInt (v)].second; }, d, [] (float v) { return juce::String (divisions()[(size_t) juce::roundToInt (v)].first); }, {}, "How often the hand yanks. Every yank begins on the swung grid.");
        else turn ("JUMP RATE", 10, 1000, true, [] (auto& q) { return (float) q.rate.ms; }, [] (auto& q, float v) { q.rate.ms = v; }, d, ms, {}, "How often the hand yanks, in milliseconds.");
        turn ("SWING", 0.5f, 0.75f, false, [] (auto& q) { return q.rate.swing; }, [] (auto& q, float v) { q.rate.swing = v; }, d, pct, {}, "How late every second yank is.");
        turn ("RUSH", -1, 1, false, [] (auto& q) { return q.rush; }, [] (auto& q, float v) { q.rush = std::fabs (v) < 0.03f ? 0.0f : v; }, d, [] (float v) { const int s = juce::roundToInt (std::fabs (v) * 100); return s == 0 ? juce::String ("even") : juce::String (s) + (v < 0 ? " % slower" : " % faster"); }, "rush", "To the right the yanks come twice and then four times as fast while the tape runs out; to the left they begin that fast and slow down. They stay on the swung grid.");
        turn ("STRETCH", 1, 64, true, [] (auto& q) { return q.stretch; }, [] (auto& q, float v) { q.stretch = v; }, d, [] (float v) { return "x" + juce::String (v, 1); }, "stretch", "How many times longer the hit lasts.")->setMain (true);
        turn ("YANK", 1, 200, true, [] (auto& q) { return q.slipMs; }, [] (auto& q, float v) { q.slipMs = v; }, d, ms, {}, "How long a yank takes. Long ones tear the tape off, very short ones cut.");
        turn ("CREEP", 0, 1, false, [] (auto& q) { return q.creep; }, [] (auto& q, float v) { q.creep = v; }, d, pct, "creep", "How far the tape creeps between two yanks, crackling. At 0 it sticks still.");
        turn ("GRIT", 0, 1, false, [] (auto& q) { return q.grit; }, [] (auto& q, float v) { q.grit = v; }, d, pct, {}, "A rough surface: no two yanks are alike, and they wander a little off the grid.");
        turn ("TEAR", 0, 1, false, [] (auto& q) { return q.tear; }, [] (auto& q, float v) { q.tear = v; }, d, pct, "tear", "At 0 the tape comes off in one smooth zip, at 100 % in rough lumps.");
        turn ("SNAP", 0, 1, false, [] (auto& q) { return q.snap; }, [] (auto& q, float v) { q.snap = v; }, d, pct, {}, "An accent at the start of every yank.");
        if (p->rate.tempo) turn ("GATE", 0, 32, false, [] (auto& q) { return (float) q.gateBeats; }, [] (auto& q, float v) { q.gateBeats = v < 0.02f ? 0.0 : v; }, d, [] (float v) { return v < 0.02f ? juce::String ("all") : juce::String (v, 2) + " beats"; }, {}, "How long it plays before it falls away. All: until the hit is used up.");
        else turn ("GATE", 0, 16000, false, [] (auto& q) { return (float) q.gateMs; }, [] (auto& q, float v) { q.gateMs = v < 1.0f ? 0.0 : v; }, d, [] (float v) { return v < 1.0f ? juce::String ("all") : juce::String (juce::roundToInt (v)) + " ms"; }, {}, "How long it plays before it falls away. All: until the hit is used up.");
        turn ("DECAY", 20, 4000, true, [] (auto& q) { return q.decayMs; }, [] (auto& q, float v) { q.decayMs = v; }, d, ms, "decay", "How fast it falls away once the gate has closed.");
        bank.caption ("Rip");
        turn ("PEEL", 0, 1, false, [] (auto& q) { return q.peel; }, [] (auto& q, float v) { q.peel = v; }, d, pct, "peel", "How loud the rip is: the hit in tiny grains, the glue, the roll and the loose strip.");
        turn ("SCREECH", 100, 4000, true, [] (auto& q) { return q.screechHz; }, [] (auto& q, float v) { q.screechHz = v; }, d, [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; }, "screech", "How many times a second the glue lets go at full speed: the pitch of the rip.");
        turn ("RASP", 0, 1, false, [] (auto& q) { return q.rasp; }, [] (auto& q, float v) { q.rasp = v; }, d, pct, "rasp", "At 0 the rip sings at the pitch of Screech, at 100 % it is a noisy rasp.");
        turn ("GRAIN", 1, 60, true, [] (auto& q) { return q.grainMs; }, [] (auto& q, float v) { q.grainMs = v; }, d, ms, {}, "How much of the hit each slip lets through: longer keeps more of its tone.");
        turn ("ADHESIVE", 0, 1, false, [] (auto& q) { return q.adhesive; }, [] (auto& q, float v) { q.adhesive = v; }, d, pct, "adhesive", "The glue's own sound: hiss and dry snaps.");
        turn ("ROLL", 0, 1, false, [] (auto& q) { return q.roll; }, [] (auto& q, float v) { q.roll = v; }, d, pct, "roll", "The hollow core of the roll, knocked by every yank.");
        turn ("ROLL BODY", 0, 6, false, [] (auto& q) { return (float) q.rollBody; }, [] (auto& q, float v) { q.rollBody = juce::roundToInt (v); }, d, [] (float v) { static const char* bodies[] = { "Basketball", "Bucket", "Can", "Clank", "Pan", "PVC pipe", "Tube clank" }; return juce::String (bodies[juce::jlimit (0, 6, juce::roundToInt (v))]); }, {}, "What the tape is rolled on.");
        turn ("ROLL SIZE", 0.5f, 3.0f, true, [] (auto& q) { return q.rollSize; }, [] (auto& q, float v) { q.rollSize = v; }, d, [] (float v) { return "x" + juce::String (v, 2); }, {}, "Bigger is lower.");
        turn ("STRIP", 0, 1, false, [] (auto& q) { return q.strip; }, [] (auto& q, float v) { q.strip = v; }, d, pct, "strip", "The loose strip between hand and roll. Its pitch rises while the tape sticks and drops on the yank.");
        turn ("WIDTH", 0, 1, false, [] (auto& q) { return q.width; }, [] (auto& q, float v) { q.width = v; }, d, pct, "width", "How far the rip spreads from left to right.");
        turn ("PAN RANDOM", 0, 1, false, [] (auto& q) { return q.panRandom; }, [] (auto& q, float v) { q.panRandom = v; }, d, pct, "pan random", "Every yank from another place: a little off the middle, or anywhere across the field.");
        bank.caption ("Hit");
        turn ("FREEZE", 0, 1, false, [] (auto& q) { return q.freeze; }, [] (auto& q, float v) { q.freeze = v; }, d, pct, "freeze", "The hit's spectrum, held where the tape sticks.");
        turn ("HOLD FADE", 0, 1, false, [] (auto& q) { return q.holdFade; }, [] (auto& q, float v) { q.holdFade = v; }, d, pct, {}, "The held sound dies away before the next yank: a stutter instead of a drone.");
        turn ("TAPE", 0, 1, false, [] (auto& q) { return q.tape; }, [] (auto& q, float v) { q.tape = v; }, d, pct, {}, "The hit dragged like tape: its pitch follows the speed of the yank.");
        turn ("ATTACK", 0, 200, false, [] (auto& q) { return q.attackMs; }, [] (auto& q, float v) { q.attackMs = v; }, d, ms, {}, "How long the hit plays as it is before the tape first sticks.");
        const bool lined = picture.line >= 0 && picture.line < (int) p->lines.size();                   // the chosen line's knobs stand in for the last three
        if (! lined)
        {
            turn ("DRIVE", 0, 1, false, [] (auto& q) { return q.drive; }, [] (auto& q, float v) { q.drive = v; }, d, pct, "drive", "Pushes all of it into saturation: denser and rougher, about as loud.");
            turn ("LOW CUT", 20, 1000, true, [] (auto& q) { return q.lowCut; }, [] (auto& q, float v) { q.lowCut = v < 21.0f ? 20.0f : v; }, d, [] (float v) { return v < 21.0f ? juce::String ("off") : juce::String (juce::roundToInt (v)) + " Hz"; }, "low cut", "Leaves what is below to the hit itself, so the bass stays clean.");
            turn ("WET", 0, 1, false, [] (auto& q) { return q.wet; }, [] (auto& q, float v) { q.wet = v; }, d, pct, "wet", "How loud all of it is.");
        }
        if (picture.line >= 0 && picture.line < (int) p->lines.size())
        {
            const size_t li = (size_t) picture.line; const nb::StretchLine one;
            auto knob = [&] (const char* name, float lo, float hi, float nb::StretchLine::* field, std::function<juce::String (float)> text, const char* tip)
            { turn (name, lo, hi, false, [li, field] (auto& q) { return li < q.lines.size() ? q.lines[li].*field : 0.0f; }, [li, field] (auto& q, float v) { if (li < q.lines.size()) q.lines[li].*field = v; }, d, std::move (text), {}, tip)->setDefault (one.*field); };
            knob ("LATER", -0.5f, 0.5f, &nb::StretchLine::offset, ms1000, "How much later than the rest this band is pulled; to the left, earlier.");
            knob ("LEAN", -0.5f, 0.5f, &nb::StretchLine::tilt, ms1000, "The band is swept with every yank: from its bottom to its top, or the other way.");
            knob ("SPRAY", 0, 1, &nb::StretchLine::spray, pct, "Every slip in this band at a moment of its own.");
            knob ("LEVEL", 0, 2, &nb::StretchLine::level, pct, "How loud this band is.");
            knob ("PAN", -1, 1, &nb::StretchLine::pan, [] (float v) { const int s = juce::roundToInt (std::fabs (v) * 100); return s == 0 ? juce::String ("middle") : juce::String (s) + (v < 0 ? " L" : " R"); }, "Where this band is, left to right.");
        }
        bank.resized(); follow(); repaint();
    }
    static juce::String ms1000 (float v) { return juce::String (juce::roundToInt (v * 1000.0f)) + " ms"; }
    template <class Get, class Set> Knob* turn (const char* name, float lo, float hi, bool log, Get get, Set set, const nb::StretchParams& def, std::function<juce::String (float)> text, const char* dest, const char* tip)
    {
        auto* k = addKnob (name, lo, hi, get (*params()), log, [this, set] (float v) { if (auto* q = params()) { set (*q, v); picture.ask(); ctx.changed (false); } }, juce::String (dest).isEmpty() ? juce::String() : destFor (dest), std::move (text));
        k->setDefault (get (def)); k->setTooltip (tip);
        turns.push_back ([this, k, get] { if (auto* q = params()) k->setValue (get (*q)); });
        return k;
    }
    void follow()
    {
        auto* p = params(); if (p == nullptr) return;
        for (auto& t : turns) t();
        tempo.setToggleState (p->rate.tempo, juce::dontSendNotification); tempo.setButtonText (p->rate.tempo ? "TEMPO" : "MS");
        delLine.setVisible (picture.line >= 0); addLine.setEnabled (p->lines.size() < nb::StretchLines::kMost);
    }

    FrictionPicture picture; Pill addLine { "+ LINE" }, delLine { "DELETE LINE" };
    std::vector<std::function<void()>> turns;
    const nb::StretchParams* shown = nullptr; bool shownTempo = true, wasElsewhere = false; int shownLine = -1;
};

// ================================================================== Bounce Delay
// The picture: a room seen from just behind the listener, and the ball's bounces in it, each where it lands. They can be
// taken hold of: one bounce goes where you drag it, the floor takes them all along. The ball flies over them in time with
// what is heard, and after a change the bounces slide to their new places instead of jumping.
class BouncePicture final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BouncePicture (Ctx& c) : ctx (c) { setOpaque (true); setTooltip ("Drag a bounce to put it somewhere else: sideways is its place left to right, up and down how far away it is. Drag the floor to move them all. A double click gives a bounce back to the ball."); }
    std::function<nb::BounceParams*()> params;
    std::function<void()> changed;                                       // something was moved: told at most sixty times a second
    std::function<void()> moved;                                         // ... by hand, so the knobs follow

    // where the bounces are now, from the settings (at once: they slide there)
    void lay()
    {
        const auto* p = params ? params() : nullptr; if (p == nullptr) return;
        const double bpm = std::max (20.0, ctx.proc.displayBpm.load());
        std::array<nb::Bounce, nb::BounceDelay::kMost> b;
        count = nb::BounceDelay::lay (*p, bpm, 0.0, 0.0, b.data(), nb::BounceDelay::kMost);
        for (int k = 0; k < count; ++k)
        {
            Ball& o = balls[(size_t) k]; const auto& q = b[(size_t) k];
            o.t = q.t; o.to = { q.pan, q.dist, size (q), 0.38f + 0.62f * std::min (1.0f, 1.6f * q.gain) }; o.placed = p->placed (k); o.steps = juce::roundToInt (12.0f * std::log2 (nb::BounceDelay::pitchOf (*p, k)));
            if (! o.there) { o.now = o.to; o.now[3] = 0.0f; o.there = true; }
        }
        for (size_t k = (size_t) count; k < balls.size(); ++k) balls[k].to[3] = 0.0f;
        start = { p->panCenter, p->distStart }; float furthest = std::max (p->distStart, p->distEnd); for (int k = 0; k < count; ++k) furthest = std::max (furthest, b[(size_t) k].dist);
        if (held < 0) reachTo = std::max (8.0f, 1.15f * furthest);                                        // (the floor stays while a bounce is in the hand)
        still = false;
    }
    // sixty times a second. heardAt: how long ago the last hit was heard, in seconds (-1: not lately)
    void move (double seconds, double heardAt)
    {
        if (dirty) { dirty = false; lay(); if (changed) changed(); if (moved) moved(); }
        const bool wasFlying = flying >= 0.0; flying = heardAt >= 0.0 && count > 0 && heardAt < balls[(size_t) count - 1].t + 0.35 ? heardAt : -1.0;
        const float k = 1.0f - (float) std::exp (-seconds / 0.045);
        bool going = false;
        auto ease = [&] (float& x, float to) { if (std::fabs (to - x) < 1.0e-3f) x = to; else { x += k * (to - x); going = true; } };
        for (auto& b : balls)
        {
            if (! b.there) continue;
            for (size_t i = 0; i < 4; ++i) ease (b.now[i], b.to[i]);
            if (b.to[3] <= 0.0f && b.now[3] <= 0.0f) b.there = false;
        }
        ease (reach, reachTo);
        if (going || flying >= 0.0 || wasFlying || ! still) { still = ! going; repaint(); }
    }

    void resized() override { floor = {}; }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto r = getLocalBounds().toFloat();
        paintFloor (g);
        const auto ink = glass::ink (0), tint = glass::tint (nb::kLayerGrid);
        // ---- the way of the ball
        juce::Path way; juce::Point<float> at = spot (start[0], start[1]); way.startNewSubPath (at);
        for (int k = 0; k < count; ++k) for (int j = 1; j <= 14; ++j) way.lineTo (flight (k, (float) j / 14.0f));
        g.setColour (ink.withAlpha (0.20f)); g.strokePath (way, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
        // ---- the bounces, the far ones first
        std::array<int, nb::BounceDelay::kMost> order; int n = 0; for (int k = 0; k < (int) balls.size(); ++k) if (balls[(size_t) k].there) order[(size_t) n++] = k;
        std::sort (order.begin(), order.begin() + n, [this] (int a, int b) { return balls[(size_t) a].now[1] > balls[(size_t) b].now[1]; });
        for (int i = 0; i < n; ++i)
        {
            const int k = order[(size_t) i]; const Ball& b = balls[(size_t) k]; const auto c = spot (b.now[0], b.now[1]); const float d = b.now[2], a = b.now[3];
            // a landing lights it up, and a ring runs out over the floor
            const float since = flying >= 0.0 && k < count ? (float) (flying - b.t) : -1.0f, lit = since >= 0.0f && since < 0.45f ? 1.0f - since / 0.45f : 0.0f;
            if (lit > 0.0f) { const float w = d * (0.8f + 2.6f * (1.0f - lit)); g.setColour (tint.withAlpha (0.55f * lit * lit)); g.drawEllipse (juce::Rectangle<float> (w, w * 0.34f).withCentre ({ c.x, c.y }), 1.6f); }
            g.setColour (juce::Colours::black.withAlpha (0.16f * a)); g.fillEllipse (juce::Rectangle<float> (d * 0.9f, d * 0.24f).withCentre ({ c.x, c.y + d * 0.06f }));
            ball (g, { c.x, c.y - d * 0.45f }, d, tint, a, lit);
            if (b.placed && k < count) { g.setColour (ink.withAlpha (0.85f * a)); g.drawEllipse (juce::Rectangle<float> (d + 7.0f, d + 7.0f).withCentre ({ c.x, c.y - d * 0.45f }), 1.2f); }
            if (k == held || k == over) { g.setColour (ink); g.drawEllipse (juce::Rectangle<float> (d + 7.0f, d + 7.0f).withCentre ({ c.x, c.y - d * 0.45f }), 1.8f); }
            if (d > 16.0f && k < count) { g.setColour (glass::page().withAlpha (std::min (1.0f, 1.3f * a))); g.setFont (glass::sans (std::min (13.0f, 0.52f * d), true)); g.drawText (juce::String (k + 1), juce::Rectangle<float> (30.0f, 16.0f).withCentre ({ c.x, c.y - d * 0.45f }), juce::Justification::centred); }
        }
        // ---- the ball itself
        if (flying >= 0.0 && flying <= balls[(size_t) count - 1].t)
        {
            int k = 0; while (k + 1 < count && balls[(size_t) k].t < flying) ++k;
            for (int j = 5; j >= 0; --j)
            {
                const double t = flying - 0.011 * j; int q = k; while (q > 0 && t < balls[(size_t) q - 1].t) --q;
                const double from = q == 0 ? 0.0 : balls[(size_t) q - 1].t; if (t < 0.0) continue;
                const float u = (float) juce::jlimit (0.0, 1.0, (t - from) / std::max (1.0e-3, balls[(size_t) q].t - from));
                const auto c = flight (q, u); const float z = (q == 0 ? start[1] : balls[(size_t) q - 1].now[1]) * (1.0f - u) + balls[(size_t) q].now[1] * u, d = (6.0f + 13.0f * closeness (z)) * (j == 0 ? 1.0f : 0.75f - 0.1f * (float) j);
                if (j == 0) ball (g, c, d, ink, 1.0f, 0.4f); else { g.setColour (ink.withAlpha (0.30f - 0.05f * (float) j)); g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c)); }
            }
        }
        // ---- the listener, from behind, and what is under the pointer in words
        const juce::Point<float> head (r.getCentreX(), r.getBottom() - 30.0f);
        const auto skull = juce::Rectangle<float> (50.0f, 58.0f).withCentre (head); g.setColour (glass::page()); g.fillEllipse (skull);
        g.setGradientFill (juce::ColourGradient (ink.withAlpha (0.26f), head.x - 9.0f, head.y - 17.0f, ink.withAlpha (0.03f), head.x + 14.0f, head.y + 26.0f, true)); g.fillEllipse (skull);
        g.setColour (ink.withAlpha (0.55f)); g.drawEllipse (skull, 1.4f);
        for (float x : { -28.0f, 28.0f }) g.fillEllipse (juce::Rectangle<float> (6.0f, 15.0f).withCentre ({ head.x + x, head.y + 1.0f }));
        const int k = held >= 0 ? held : over;
        if (k >= 0 && k < count)
        {
            const auto& b = balls[(size_t) k]; const int side = juce::roundToInt (std::fabs (b.to[0]) * 100.0f);
            const auto text = "Bounce " + juce::String (k + 1) + ":  " + juce::String (b.to[1], 1) + " m away, " + (side < 3 ? juce::String ("in the middle") : juce::String (side) + (b.to[0] < 0.0f ? " % left" : " % right")) + ", after " + juce::String (b.t, 2) + " s" + (b.steps == 0 ? juce::String() : ", " + juce::String (std::abs (b.steps)) + (b.steps > 0 ? " semitones up" : " semitones down"));
            const auto f = glass::sans (13.0f); const float w = juce::GlyphArrangement::getStringWidth (f, text) + 22.0f; const auto c = spot (b.now[0], b.now[1]);
            const auto box = juce::Rectangle<float> (w, 24.0f).withCentre ({ juce::jlimit (w * 0.5f + 6.0f, r.getWidth() - w * 0.5f - 6.0f, c.x), std::max (18.0f, c.y - b.now[2] - 24.0f) });
            g.setColour (glass::page().withAlpha (0.92f)); g.fillRoundedRectangle (box, 12.0f); g.setColour (glass::line()); g.drawRoundedRectangle (box, 12.0f, 1.0f);
            g.setColour (ink); g.setFont (f); g.drawText (text, box, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int k = under (e.position); if (k != over) { over = k; repaint(); } setMouseCursor (k >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::UpDownLeftRightResizeCursor); }
    void mouseExit (const juce::MouseEvent&) override { if (over >= 0) { over = -1; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* p = params ? params() : nullptr; if (p == nullptr || e.mods.isPopupMenu()) return;
        held = e.mods.isShiftDown() ? -1 : under (e.position);
        if (held >= nb::BounceParams::kPlaced) held = -1;
        grabbed = *p; from = place (e.position);
        if (held >= 0) { const auto& b = balls[(size_t) held]; offset = { b.to[0] - from[0], std::log (b.to[1] / from[1]) }; repaint(); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* p = params ? params() : nullptr; if (p == nullptr || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 2) return;
        const auto to = place (e.position);
        if (held >= 0) { p->placePan (held, juce::jlimit (-1.0f, 1.0f, to[0] + offset[0])); p->placeDist (held, to[1] * std::exp (offset[1])); }
        else
        {
            const float by = to[1] / from[1];
            p->panCenter = juce::jlimit (-1.0f, 1.0f, grabbed.panCenter + to[0] - from[0]);
            p->distStart = juce::jlimit (0.3f, 30.0f, grabbed.distStart * by); p->distEnd = juce::jlimit (0.3f, 40.0f, grabbed.distEnd * by);
            for (int k = 0; k < nb::BounceParams::kPlaced; ++k)
            {
                if (grabbed.panAt[(size_t) k] != 0) p->placePan (k, juce::jlimit (-1.0f, 1.0f, ((float) grabbed.panAt[(size_t) k] - 128.0f) / 127.0f + to[0] - from[0]));
                if (grabbed.distAt[(size_t) k] != 0) p->placeDist (k, nb::BounceParams::metresOf (grabbed.distAt[(size_t) k]) * by);
            }
        }
        dirty = true;                                                    // heard and drawn with the next picture
    }
    void mouseUp (const juce::MouseEvent&) override { if (held >= 0) { held = -1; repaint(); } }
    void mouseDoubleClick (const juce::MouseEvent& e) override { auto* p = params ? params() : nullptr; const int k = under (e.position); if (p != nullptr && k >= 0) { p->letGo (k); dirty = true; } }
    bool isHeld() const { return isMouseButtonDown(); }
    double length() const { return count > 0 ? balls[(size_t) count - 1].t : 0.0; }

private:
    struct Ball { double t = 0.0; std::array<float, 4> now {}, to {}; bool there = false, placed = false; int steps = 0; };      // side, metres, size, how solid

    // Perspective from above and behind the listener: how big a thing z metres away looks (1: right here).
    float closeness (float z) const { return 4.0f / (4.5f + std::max (0.0f, z) * 8.0f / reach); }
    float horizon() const { return (float) getHeight() * -0.27f; }
    float depth() const { return (float) getHeight() * 1.35f; }
    juce::Point<float> spot (float side, float z, float high = 0.0f) const
    {
        const float s = closeness (z), h = depth();
        return { (float) getWidth() * (0.5f + 0.54f * side * s), horizon() + h * s - high * h * s * 0.28f };
    }
    // ... and back: the place on the floor under a point of the picture
    std::array<float, 2> place (juce::Point<float> p) const
    {
        const float s = juce::jlimit (closeness (40.0f), closeness (0.0f), (p.y - horizon()) / depth()), z = (4.0f / s - 4.5f) * reach / 8.0f;
        return { (p.x / (float) getWidth() - 0.5f) / (0.54f * s), juce::jlimit (0.3f, 40.0f, z) };
    }
    // the arc to landing k: u from 0 (the landing before) to 1
    juce::Point<float> flight (int k, float u) const
    {
        const auto& b = balls[(size_t) k]; const float x0 = k == 0 ? start[0] : balls[(size_t) k - 1].now[0], z0 = k == 0 ? start[1] : balls[(size_t) k - 1].now[1];
        const float gap = (float) (b.t - (k == 0 ? 0.0 : balls[(size_t) k - 1].t)), high = std::min (0.95f, 0.10f + 1.15f * gap);
        return spot (x0 + (b.now[0] - x0) * u, z0 + (b.now[1] - z0) * u, high * 4.0f * u * (1.0f - u));
    }
    float size (const nb::Bounce& b) const { return (9.0f + 34.0f * std::sqrt (std::min (1.2f, std::max (0.0f, b.gain)))) * (0.35f + 0.65f * closeness (b.dist)); }
    int under (juce::Point<float> p) const
    {
        int best = -1; float least = 1.0e9f;
        for (int k = 0; k < count; ++k)
        {
            const auto& b = balls[(size_t) k]; const auto c = spot (b.now[0], b.now[1]); const float d = c.translated (0.0f, -0.45f * b.now[2]).getDistanceFrom (p) - 0.5f * b.now[2];
            if (d < 7.0f && d < least) { least = d; best = k; }
        }
        return best;
    }
    static void ball (juce::Graphics& g, juce::Point<float> c, float d, juce::Colour col, float a, float lit)
    {
        const auto r = juce::Rectangle<float> (d, d).withCentre (c); const auto base = col.interpolatedWith (juce::Colours::white, 0.45f * lit);
        juce::ColourGradient body (base.brighter (0.35f).withAlpha (a), c.x - 0.22f * d, c.y - 0.26f * d, base.darker (0.55f).withAlpha (a), c.x + 0.42f * d, c.y + 0.5f * d, true);
        g.setGradientFill (body); g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (0.75f * a)); g.fillEllipse (juce::Rectangle<float> (0.24f * d, 0.17f * d).withCentre ({ c.x - 0.18f * d, c.y - 0.24f * d }));
    }
    // the floor changes only with the reach, the size and the glass: drawn once and kept
    void paintFloor (juce::Graphics& g)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (floor.isNull() || std::fabs (floorReach - reach) > 0.004f * reach || floorGlass != glass::version() || floorScale != scale)
        {
            floorReach = reach; floorGlass = glass::version(); floorScale = scale;
            floor = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), juce::jmax (1, juce::roundToInt ((float) getHeight() * scale)), true);
            juce::Graphics f (floor); f.addTransform (juce::AffineTransform::scale (scale)); glass::stand (*this);
            glass::sheet (f, *this, getLocalBounds().toFloat().expanded (60.0f));          // the window's own ground, for the corners
            paintLcd (f, getLocalBounds().toFloat(), 12.0f);
            const auto ink = glass::ink (0);
            for (int i = -6; i <= 6; ++i) { const auto a = spot ((float) i / 5.0f, 0.0f), b = spot ((float) i / 5.0f, reach); f.setGradientFill (juce::ColourGradient (ink.withAlpha (i == 0 ? 0.20f : 0.13f), a.x, a.y, ink.withAlpha (0.03f), b.x, b.y, false)); f.drawLine ({ a, b }, 1.0f); }
            f.setFont (glass::sans (11.0f));
            for (const float m : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 40.0f })
            {
                if (m > reach) break;
                const auto a = spot (-1.2f, m), b = spot (1.2f, m); f.setColour (ink.withAlpha (0.04f + 0.14f * closeness (m))); f.drawLine ({ a, b }, 1.0f);
                f.setColour (glass::ink (1).withAlpha (0.8f)); const bool out = b.x + 46.0f > (float) getWidth();      // (a near line runs out of the picture: its name stands on it)
                f.drawText (juce::String (juce::roundToInt (m)) + " m", juce::Rectangle<float> (out ? (float) getWidth() - 50.0f : b.x + 6.0f, b.y - (out ? 17.0f : 8.0f), 40.0f, 16.0f), out ? juce::Justification::centredRight : juce::Justification::centredLeft);
            }
        }
        g.drawImage (floor, getLocalBounds().toFloat());
    }

    Ctx& ctx;
    std::array<Ball, nb::BounceDelay::kMost> balls {}; int count = 0;
    std::array<float, 2> start { 0.0f, 1.5f }, from {}, offset {};
    float reach = 12.0f, reachTo = 12.0f, floorReach = 0.0f, floorScale = 1.0f; int floorGlass = -1;
    double flying = -1.0; int held = -1, over = -1; bool dirty = false, still = false;
    nb::BounceParams grabbed; juce::Image floor;
};

class BounceWindow final : public WindowBase
{
public:
    explicit BounceWindow (Ctx& c) : WindowBase (c, false), picture (c)
    {
        addAndMakeVisible (picture); addChildComponent (allBack);
        picture.params = [this] { return params(); };
        picture.changed = [this] { ctx.changed (false); };
        picture.moved = [this] { follow(); };
        allBack.setTooltip ("Gives every bounce you have placed back to the ball");
        allBack.onClick = [this] { if (auto* p = params()) { p->panAt = {}; p->distAt = {}; change(); } };
        tempo.setTooltip ("Tempo: the gaps are note values. Ms: they are milliseconds, whatever the tempo.");
        tempo.onClick = [this] { if (auto* p = params()) { p->rate.tempo = ! p->rate.tempo; change(); knobs(); } };
    }

    nb::BounceParams* params()
    {
        if (auto* x = own()) return &x->bounce;
        return &ctx.P().bd[(size_t) slot()].p;
    }
    void refresh() override
    {
        if (! isVisible()) return;
        refreshFrame();
        const auto* now = params(); const bool tempoNow = now->rate.tempo;
        if (now != shown || tempoNow != shownTempo || wasElsewhere != elsewhere()) knobs(); else follow();       // the same settings: the knobs stay, and only turn
        picture.lay(); resized(); repaint();
    }
    void resized() override
    {
        layoutFrame();
        picture.setBounds (22, 60, getWidth() - 44, 330);
        tempo.setBounds (22, 397, 90, 28); allBack.setBounds (122, 397, 130, 28);
        bank.setBounds (22, 426, getWidth() - 44, getHeight() - 438); bank.resized();
        level.setBounds (getWidth() - 118, bank.getY() + Bank::kTop, 96, 96);
    }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        paintFrame (g, "BOUNCE DELAY");
        g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
        g.drawText ("Drag a bounce to place it, or the floor to move them all. Every landing stays on the swung grid.", juce::Rectangle<int> (262, 397, getWidth() - 284, 28), juce::Justification::centredRight);
    }
    void move() override
    {
        if (! isVisible()) return;
        const double t = juce::Time::getMillisecondCounterHiRes();
        picture.move (juce::jlimit (0.001, 0.1, (t - movedAt) / 1000.0), heard (t, picture.isHeld(), picture.length() + 0.5)); movedAt = t;       // the ball starts with every hit of the lane
    }

private:
    void change() { picture.lay(); ctx.changed (false); follow(); }
    // the knobs, once for each set of settings; after that they only follow
    void knobs()
    {
        bank.clear(); turns.clear();
        auto* p = params(); if (p == nullptr) return;
        shown = p; shownTempo = p->rate.tempo; wasElsewhere = elsewhere();
        auto pct = [] (float v) { return juce::String (juce::roundToInt (v * 100)) + " %"; };
        auto m = [] (float v) { return juce::String (v, v < 10.0f ? 1 : 0) + " m"; };
        auto note = [] (float v) { return juce::String (divisions()[(size_t) juce::roundToInt (v)].first); };
        auto ms = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        auto whole = [] (float v) { return juce::String (juce::roundToInt (v)); };
        auto side = [] (float v) { const int s = juce::roundToInt (std::fabs (v) * 100); return s == 0 ? juce::String ("middle") : juce::String (s) + (v < 0 ? " L" : " R"); };
        const float last = (float) divisions().size() - 1.0f; const nb::BounceParams d = nb::BounceParams::fresh();
        bank.caption ("Time");
        if (p->rate.tempo)
        {
            turn ("FIRST GAP", 0, last, false, [] (auto& q) { return (float) divisionIndex (q.rate.beats); }, [] (auto& q, float v) { q.rate.beats = divisions()[(size_t) juce::roundToInt (v)].second; }, d, note, {}, "How long the first bounce takes. Every one after it is shorter, by Bounciness.");
            turn ("DIVISION", 0, last, false, [] (auto& q) { return (float) divisionIndex (q.gridBeats); }, [] (auto& q, float v) { q.gridBeats = divisions()[(size_t) juce::roundToInt (v)].second; }, d, note, {}, "The swung grid the bounces land on. Once they come faster than it, they become a roll at this rate.");
        }
        else
        {
            turn ("FIRST GAP", 20, 2000, true, [] (auto& q) { return (float) q.rate.ms; }, [] (auto& q, float v) { q.rate.ms = v; }, d, ms, {}, "How long the first bounce takes. Every one after it is shorter, by Bounciness.");
            turn ("DIVISION", 5, 500, true, [] (auto& q) { return (float) q.gridMs; }, [] (auto& q, float v) { q.gridMs = v; }, d, ms, {}, "The grid the bounces land on, in milliseconds.");
        }
        turn ("SWING", 0.5f, 0.75f, false, [] (auto& q) { return q.rate.swing; }, [] (auto& q, float v) { q.rate.swing = v; }, d, pct, {}, "How late every second landing is.");
        turn ("BOUNCINESS", 0.3f, 0.95f, false, [] (auto& q) { return q.bounciness; }, [] (auto& q, float v) { q.bounciness = v; }, d, pct, "bounciness", "How much of a bounce is left for the next: a hard rubber ball, or a wet towel.")->setMain (true);
        turn ("BOUNCES", 1, 64, false, [] (auto& q) { return (float) q.maxBounces; }, [] (auto& q, float v) { q.maxBounces = juce::roundToInt (v); }, d, whole, {}, "At most this many. It may lie still before that.");
        turn ("SPEED", 0, 1, false, [] (auto& q) { return q.speed; }, [] (auto& q, float v) { q.speed = v; }, d, pct, "speed", "How fast it travels: the pitch rises as it comes closer and falls as it goes. Above half it is faster than anything can be.");
        turn ("TAIL", 0.05f, 4, true, [] (auto& q) { return q.tail; }, [] (auto& q, float v) { q.tail = v; }, d, [] (float v) { return juce::String (v, 2) + " s"; }, {}, "How long each bounce may ring.");
        bank.caption ("Space");
        turn ("NEAR", 0.3f, 30, true, [] (auto& q) { return q.distStart; }, [] (auto& q, float v) { q.distStart = v; }, d, m, "distance start", "How far away the first bounce is.");
        turn ("FAR", 0.3f, 40, true, [] (auto& q) { return q.distEnd; }, [] (auto& q, float v) { q.distEnd = v; }, d, m, "distance end", "How far away the last one is. Farther is quieter, duller, narrower, and has more of the room.");
        turn ("PAN CENTRE", -1, 1, false, [] (auto& q) { return q.panCenter; }, [] (auto& q, float v) { q.panCenter = v; }, d, side, {}, "Where the bounces are, left to right.");
        turn ("PAN RANDOM", 0, 1, false, [] (auto& q) { return q.panRandom; }, [] (auto& q, float v) { q.panRandom = v; }, d, pct, "pan random", "How far from the centre a bounce may land: a little, or anywhere across the field.");
        turn ("WIDTH", 0, 1, false, [] (auto& q) { return q.width; }, [] (auto& q, float v) { q.width = v; }, d, pct, "width", "How wide the sound itself is. It opens as the ball comes close and closes as it goes away. A mono sound needs some 3D for it.");
        turn ("3D", 0, 1, false, [] (auto& q) { return q.around; }, [] (auto& q, float v) { q.around = v; }, d, pct, "3d", "Heard as two ears would hear it: later and duller in the far ear. At 0 it is only louder on one side.");
        turn ("ROOM", 0, 1, false, [] (auto& q) { return q.space; }, [] (auto& q, float v) { q.space = v; }, d, pct, "room", "The room around the bounces: as big as Far says, and heard more the farther a bounce is.");
        turn ("WET", 0, 1, false, [] (auto& q) { return q.wet; }, [] (auto& q, float v) { q.wet = v; }, d, pct, "wet", "How loud the bounces are.");
        turn ("SEED", 1, 99, false, [] (auto& q) { return (float) q.seed; }, [] (auto& q, float v) { q.seed = (uint32_t) juce::roundToInt (v); }, d, whole, {}, "Another roll of the dice for Pan random.");
        bank.caption ("Sound");
        turn ("SURFACE", 0, (float) nb::BounceSurface::kKinds - 1.0f, false, [] (auto& q) { return (float) q.surface; }, [] (auto& q, float v) { q.surface = juce::roundToInt (v); }, d, [] (float v) { return juce::String (nb::BounceSurface::nameOf (juce::roundToInt (v))); }, {}, "What the ball lands on. Every landing strikes it, and it rings: hard landings brighter than soft ones.");
        turn ("RING", 0, 1, false, [] (auto& q) { return q.ring; }, [] (auto& q, float v) { q.ring = v; }, d, pct, "ring", "How loud the surface rings.");
        turn ("SIZE", 0.33f, 3, true, [] (auto& q) { return q.size; }, [] (auto& q, float v) { q.size = v; }, d, [] (float v) { return "x" + juce::String (v, 2); }, "size", "How big the surface is, or its bubbles if it is water. Bigger is lower.");
        turn ("CLIMB", -12, 12, false, [] (auto& q) { return q.climb; }, [] (auto& q, float v) { q.climb = std::round (v); }, d, [] (float v) { const int s = juce::roundToInt (v); return s == 0 ? juce::String ("level") : (s > 0 ? "+" : "") + juce::String (s) + " st"; }, "climb", "Every bounce this many semitones above or below the last, two octaves at most.");
        turn ("LOW CUT", 20, 1000, true, [] (auto& q) { return q.lowCut; }, [] (auto& q, float v) { q.lowCut = v < 21.0f ? 20.0f : v; }, d, [] (float v) { return v < 21.0f ? juce::String ("off") : juce::String (juce::roundToInt (v)) + " Hz"; }, "low cut", "Leaves what is below to the hit itself, so a kick's bounces do not pile up.");
        turn ("DUCK", 0, 1, false, [] (auto& q) { return q.duck; }, [] (auto& q, float v) { q.duck = v; }, d, pct, "duck", "How far the bounces step back when the lane's next hit lands.");
        bank.resized(); follow();
    }
    template <class Get, class Set> Knob* turn (const char* name, float lo, float hi, bool log, Get get, Set set, const nb::BounceParams& def, std::function<juce::String (float)> text, const char* dest, const char* tip)
    {
        auto* k = addKnob (name, lo, hi, get (*params()), log, [this, set] (float v) { if (auto* q = params()) { set (*q, v); picture.lay(); ctx.changed (false); } }, juce::String (dest).isEmpty() ? juce::String() : destFor (dest), std::move (text));
        k->setDefault (get (def)); k->setTooltip (tip);
        turns.push_back ([this, k, get] { if (auto* q = params()) k->setValue (get (*q)); });
        return k;
    }
    void follow()
    {
        auto* p = params(); if (p == nullptr) return;
        for (auto& t : turns) t();
        tempo.setToggleState (p->rate.tempo, juce::dontSendNotification); tempo.setButtonText (p->rate.tempo ? "TEMPO" : "MS");
        allBack.setVisible (p->numPlaced() > 0);
    }

    BouncePicture picture; Pill allBack { "PUT ALL BACK" };
    std::vector<std::function<void()>> turns;
    const nb::BounceParams* shown = nullptr; bool shownTempo = true, wasElsewhere = false;
    double movedAt = 0.0;
};

std::unique_ptr<juce::Component> makeFrictionWindow (Ctx& c) { return std::make_unique<FrictionWindow> (c); }
std::unique_ptr<juce::Component> makeBounceWindow (Ctx& c) { return std::make_unique<BounceWindow> (c); }
} // namespace ui
