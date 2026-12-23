// NeoBeat 3.1 — Preset Design (step 9), the room. A folder of sounds goes in on the left, the vibe is picked in the
// middle, how far it may go on the right, and sixty candidates come out in the row along the bottom: the ten best
// first, marked, and saved already.
//
// A click plays a candidate, and a second one stops it. Nothing reaches Ableton until one is opened: until then it
// plays the way the browser tries presets, and leaving the room puts back what was there. What is made stays in the
// processor (NeoBeatProcessor::designer), so the row is still there after the window was closed.
#include "UI.h"
#include "../plugin/PresetDesigner.h"

namespace ui
{
namespace
{
juce::Colour partColour (int part)
{
    switch (part)
    {
        case nsd::PKick:  return juce::Colour (0xff9df5c8);
        case nsd::PSnare: return juce::Colour (0xffffd27a);
        case nsd::PClap:  return juce::Colour (0xffffb08a);
        case nsd::PHat:   return juce::Colour (0xff8fd8ff);
        case nsd::PPerc:  return juce::Colour (0xffd7e58c);
        case nsd::PTonal: return juce::Colour (0xffd4b0ff);
        default:          return juce::Colour (0xffc9d6d0);
    }
}
juce::String partTitle (int part)
{
    static const char* n[] = { "KICKS", "SNARES", "CLAPS", "HATS", "PERCUSSION", "TONES", "EFFECTS" };
    return n[juce::jlimit (0, nsd::kParts - 1, part)];
}
// how many steps of a pattern a card shows at a time: two bars, or one turn of a pattern that counts in sevens
int pageOf (const nb::Pattern& p) { return p.length % 28 == 0 ? 28 : 32; }

// A pattern as a small display: a row for every lane that plays, a mark for every hit, brighter the harder it is.
void paintHits (juce::Graphics& g, juce::Rectangle<float> in, const nb::Pattern& p, int from, int steps)
{
    std::vector<int> lanes;
    for (int l = 0; l < nb::Pattern::kTracks; ++l)
    {
        bool any = false; for (int s = 0; s < p.length && ! any; ++s) any = p.steps[(size_t) l][(size_t) s].vel > 0;
        if (any) lanes.push_back (l);
    }
    const float w = in.getWidth() / (float) steps, h = in.getHeight() / (float) std::max<size_t> (6, lanes.size());
    g.setColour (glass::veil (0.10f));
    for (int s = 4; s < steps; s += 4) g.fillRect (in.getX() + (float) s * w - 0.5f, in.getY(), s % 16 == 0 ? 1.4f : 0.7f, in.getHeight());
    for (size_t k = 0; k < lanes.size(); ++k)
        for (int s = 0; s < steps && from + s < p.length; ++s)
        {
            const auto st = p.steps[(size_t) lanes[k]][(size_t) (from + s)];
            if (st.vel == 0) continue;
            g.setColour (glass::tone (partColour (nsd::partOf (lanes[k]))).withAlpha (0.28f + 0.72f * (float) st.vel / 127.0f));
            const juce::Rectangle<float> r (in.getX() + (float) s * w, in.getY() + (float) k * h, w, h);
            const int parts = st.roll == 5 ? 3 : std::max (1, (int) st.roll);              // a roll: that many thin marks
            const float each = (w - 0.8f) / (float) parts;
            for (int q = 0; q < parts; ++q) g.fillRect (r.getX() + 0.4f + (float) q * each, r.getY() + 0.8f, std::max (0.8f, each - (parts > 1 ? 0.7f : 0.0f)), h - 1.6f);
        }
}
}

// ================================================================== the row of cards
class CardRow final : public juce::Component, public juce::TooltipClient
{
public:
    static constexpr int kW = 168, kGap = 10;
    CardRow (Ctx& c, PresetDesigner& p) : ctx (c), d (p) { setWantsKeyboardFocus (false); }

    std::function<void (int)> onClick, onOpen;
    std::function<void (int, juce::Point<int>)> onMenu;
    std::function<void (int, int)> onStars;

    int widthNeeded() const { return std::max (1, (int) d.row.size() * (kW + kGap) - kGap); }
    juce::Rectangle<int> card (int i) const { return { i * (kW + kGap), 0, kW, getHeight() }; }
    int cardAt (juce::Point<int> p) const { const int i = p.x / (kW + kGap); return p.x >= 0 && i < (int) d.row.size() && card (i).contains (p) ? i : -1; }
    void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }
    int getSelected() const noexcept { return selected; }

    // the step under the playhead, as the card shows it; -1: nothing of it is playing
    int stepNow() const
    {
        if (d.playing < 0 || d.playing >= (int) d.row.size()) return -1;
        return ctx.proc.playStep.load();
    }
    int sceneNow() const
    {
        const int n = (int) d.row[(size_t) d.playing].c.scenes.size();
        return juce::jlimit (0, std::max (0, n - 1), ctx.proc.playScene.load());
    }
    void tick()
    {
        const int s = stepNow(), sc = s >= 0 ? sceneNow() : 0;
        if (s == lastStep && sc == lastScene && d.playing == lastPlaying) return;
        if (lastPlaying >= 0 && lastPlaying != d.playing) repaint (card (lastPlaying));
        lastStep = s; lastScene = sc; lastPlaying = d.playing;
        if (d.playing >= 0) repaint (card (d.playing));
    }
    void forget() { faces.clear(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto clip = g.getClipBounds();
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        for (int i = std::max (0, clip.getX() / (kW + kGap)); i < (int) d.row.size() && card (i).getX() < clip.getRight(); ++i)
        {
            const auto r = card (i);
            const auto& k = d.row[(size_t) i];
            // the card itself changes rarely: it is drawn once and kept
            auto& f = faces[k.c.id];
            const juce::String key = juce::String (i) + "|" + juce::String (k.c.stars) + "|" + juce::String (k.file != juce::File() ? 1 : 0) + "|" + juce::String (scale) + "|" + juce::String (r.getHeight()) + "|" + juce::String (glass::version());
            if (f.key != key)
            {
                f.key = key;
                f.image = juce::Image (juce::Image::ARGB, std::max (1, juce::roundToInt ((float) r.getWidth() * scale)), std::max (1, juce::roundToInt ((float) r.getHeight() * scale)), true);
                juce::Graphics ig (f.image); ig.addTransform (juce::AffineTransform::scale (scale));
                paintCard (ig, r.withZeroOrigin(), i);
            }
            g.setOpacity (1.0f); g.drawImage (f.image, r.toFloat());
            const bool plays = i == d.playing;
            if (plays || i == selected || i == hover)
            {
                g.setColour (plays ? glass::tint (nb::kLayerDrums) : glass::veil (i == selected ? 0.75f : 0.3f));
                g.drawRoundedRectangle (r.toFloat().reduced (2.5f), 12.0f, plays ? 2.2f : 1.3f);
            }
            paintDisplay (g, r, i);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int h = cardAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { if (hover >= 0) { hover = -1; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = cardAt (e.getPosition());
        if (i < 0) return;
        if (e.mods.isPopupMenu()) { setSelected (i); if (onMenu) onMenu (i, e.getScreenPosition()); return; }
        for (int s = 0; s < 5; ++s)
            if (star (card (i), s).expanded (2).contains (e.getPosition())) { setSelected (i); if (onStars) onStars (i, s + 1); return; }
        if (e.getNumberOfClicks() > 1) { if (onOpen) onOpen (i); return; }
        setSelected (i);
        if (onClick) onClick (i);
    }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative();
        const int i = cardAt (p);
        if (i < 0) return {};
        const auto& k = d.row[(size_t) i];
        for (int s = 0; s < 5; ++s) if (star (card (i), s).expanded (2).contains (p)) return "Rate it: this vibe leans towards what you rate well the next time you design";
        juce::StringArray t;
        for (int l = 0; l < nsd::kLanes; ++l)
            if (nsd::Designer::heard (k.c, l) > 0.0f)
            {
                const auto name = d.soundName (k.c.lanes[(size_t) l].sound);
                t.add (juce::String (l + 1) + "  " + (name.isNotEmpty() ? name : juce::String ("NeoBeat's own")));
            }
        if (k.file != juce::File()) t.add ("Saved as " + k.file.getFileNameWithoutExtension());
        return t.joinIntoString ("\n");
    }

private:
    static juce::Rectangle<int> display (const juce::Rectangle<int>& r) { return { r.getX() + 10, r.getY() + 32, r.getWidth() - 20, 100 }; }
    static juce::Rectangle<int> star (const juce::Rectangle<int>& r, int s) { return { r.getX() + 14 + s * 20, r.getBottom() - 30, 16, 16 }; }

    void paintCard (juce::Graphics& g, juce::Rectangle<int> r, int i) const
    {
        const auto& k = d.row[(size_t) i]; const auto& c = k.c;
        paintPlate (g, r.toFloat().reduced (3.0f), 12.0f);
        g.setColour (C::text()); g.setFont (glass::display (16.0f));
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2), r.getX() + 14, r.getY() + 9, 30, 18, juce::Justification::centredLeft);
        if (c.best) { paintGem (g, { (float) r.getX() + 44.0f, (float) r.getY() + 13.0f, 10.0f, 10.0f }); paintLabel (g, "Best", { r.getX() + 58, r.getY() + 10, 40, 16 }, juce::Justification::centredLeft, 6.5f, C::text()); }
        if (k.file != juce::File()) paintLabel (g, "Saved", { r.getRight() - 60, r.getY() + 10, 46, 16 }, juce::Justification::centredRight, 6.5f, C::teal());
        else if (c.like >= 0) paintLabel (g, "More like", { r.getRight() - 74, r.getY() + 10, 60, 16 }, juce::Justification::centredRight, 6.0f, C::dim());
        paintLcd (g, display (r).toFloat(), 6.0f);

        const int x = r.getX() + 13, w = r.getWidth() - 26; int y = display (r).getBottom() + 8;
        g.setColour (C::text()); g.setFont (font (13.0f, true));
        g.drawText (c.vibe, x, y, w, 16, juce::Justification::centredLeft, true); y += 17;
        g.setColour (C::label()); g.setFont (font (11.5f));
        g.drawText (juce::String (c.family) + ", " + juce::String (juce::roundToInt (c.bpm)) + " bpm", x, y, w, 14, juce::Justification::centredLeft, true); y += 19;
        // the sounds that carry it
        static const int main[] = { 0, 2, 4 };
        for (int l : main)
        {
            int lane = l;                                   // a lane that rests gives its line to the other one of its kind
            if (nsd::Designer::heard (c, lane) <= 0.0f) lane = l == 0 ? 1 : l == 2 ? 3 : (nsd::Designer::heard (c, 5) > 0.0f ? 5 : 6);
            if (nsd::Designer::heard (c, lane) <= 0.0f) continue;
            g.setColour (glass::tone (partColour (nsd::partOf (lane)))); g.fillEllipse ((float) x, (float) y + 4.0f, 6.0f, 6.0f);
            const auto name = d.soundName (c.lanes[(size_t) lane].sound);
            g.setColour (glass::ink (name.isEmpty() ? 1 : 0)); g.setFont (font (11.0f));
            g.drawText (name.isEmpty() ? juce::String ("NeoBeat's own") : name, x + 11, y, w - 11, 14, juce::Justification::centredLeft, true);
            y += 14;
        }
        // what it goes through, each thing once
        juce::StringArray fx;
        auto nice = [] (const juce::String& s) { return s.substring (0, 1).toUpperCase() + s.substring (1); };
        for (const auto& e : c.effects) fx.addIfNotAlreadyThere (nice (e.what));
        for (const auto& ch : c.chains) for (const auto& e : ch.effects) fx.addIfNotAlreadyThere (e.first == "any" ? juce::String ("A reverb or delay") : juce::String (e.first));
        for (const auto& l : c.lanes) if (l.algo > 0) { static const char* n[] = { "", "Ring", "Comb", "Crush", "Filter", "Fold" }; fx.addIfNotAlreadyThere (n[juce::jlimit (0, 5, l.algo)]); }
        g.setColour (C::label()); g.setFont (font (11.0f));
        g.drawFittedText (fx.isEmpty() ? juce::String ("No effects") : fx.joinIntoString (", "), x, y + 5, w, std::max (14, star (r, 0).getY() - y - 9), juce::Justification::topLeft, 2, 0.95f);
        for (int s = 0; s < 5; ++s)
        {
            const auto sr = star (r, s).toFloat();
            juce::Path p; p.addStar (sr.getCentre(), 5, 3.4f, 7.6f, 0.0f);
            g.setColour (s < c.stars ? C::amber() : glass::veil (0.25f)); g.fillPath (p);
        }
    }
    void paintDisplay (juce::Graphics& g, const juce::Rectangle<int>& r, int i) const
    {
        const auto& c = d.row[(size_t) i].c;
        if (c.scenes.empty()) return;
        const auto in = display (r).toFloat().reduced (7.0f, 7.0f);
        const int step = i == d.playing ? stepNow() : -1;
        const auto& p = c.scenes[(size_t) (step >= 0 ? sceneNow() : 0)];
        const int page = pageOf (p), at = step >= 0 ? step % std::max (1, p.length) : -1, from = at >= 0 ? at / page * page : 0, steps = std::min (page, std::max (1, p.length - from));
        paintHits (g, in, p, from, steps);
        if (at >= 0)
        {
            const float w = in.getWidth() / (float) steps;
            g.setColour (glass::ink (0).withAlpha (0.28f)); g.fillRect (in.getX() + (float) (at - from) * w, in.getY() - 3.0f, w, in.getHeight() + 6.0f);
        }
        if (c.scenes.size() > 1)
        {
            g.setColour (C::lcdDim()); g.setFont (font (10.5f));
            g.drawText (step >= 0 && sceneNow() == 1 ? "chaos" : "order", display (r).reduced (6, 3), juce::Justification::bottomRight);
        }
    }

    Ctx& ctx;
    PresetDesigner& d;
    struct Face { juce::Image image; juce::String key; };
    std::map<int, Face> faces;                 // by candidate
    int selected = -1, hover = -1, lastStep = -1, lastScene = 0, lastPlaying = -1;
};

// ================================================================== the files that were set aside, and why
class AsideList final : public juce::Component
{
public:
    explicit AsideList (PresetDesigner& p) : d (p) {}
    static constexpr int kRow = 28;
    int heightNeeded() const { return std::max (1, (int) d.heard().aside.size() * kRow); }
    void paint (juce::Graphics& g) override
    {
        glass::stand (*this);
        const auto& a = d.heard().aside;
        const auto clip = g.getClipBounds();
        for (int i = std::max (0, clip.getY() / kRow); i < (int) a.size() && i * kRow < clip.getBottom(); ++i)
        {
            g.setColour (C::text()); g.setFont (font (12.0f));
            g.drawText (a[(size_t) i].first, 6, i * kRow, getWidth() - 12, 14, juce::Justification::centredLeft, true);
            g.setColour (C::label()); g.setFont (font (11.0f));
            g.drawText (a[(size_t) i].second, 6, i * kRow + 13, getWidth() - 12, 13, juce::Justification::centredLeft, true);
        }
    }
private:
    PresetDesigner& d;
};

// ================================================================== the room
class DesignRoom final : public juce::Component, public Part, public juce::FileDragAndDropTarget
{
public:
    explicit DesignRoom (Ctx& c) : ctx (c), d (c.proc.designer()), row (c, d), aside (d), tempo ({ "THE VIBE'S", "MINE", "ABLETON'S" })
    {
        setWantsKeyboardFocus (true); setOpaque (true); glass::bare (back); back.getProperties().set ("strong", true);
        for (auto* x : std::initializer_list<juce::Component*> { &status, &back, &choose, &last, &cuts, &asideView, &far, &tempo, &bpm, &make, &files, &rowView }) addAndMakeVisible (x);
        status.setInterceptsMouseClicks (false, false);
        back.onClick = [this] { leave(); };
        back.setTooltip ("Back. What you were trying goes, and what was there before comes back; the row stays here (Escape)");
        choose.onClick = [this] { chooseFolder(); };
        choose.setTooltip ("Pick a folder of sounds. Its subfolders are heard too, and nothing in it is changed. You can also drop a folder anywhere on this screen");
        last.onClick = [this] { if (lastFolder.isDirectory()) d.listen (lastFolder); };
        last.setTooltip ("Listen to the folder you used last");
        cuts.setClickingTogglesState (true);
        cuts.onClick = [this] { d.choices.cuts = cuts.getToggleState(); };
        cuts.setTooltip ("Long recordings are cut into their single hits. On: every vibe may use those hits. Off: only City does. It turns itself on when the folder has few one-shots.");
        asideView.setViewedComponent (&aside, false); asideView.setScrollBarsShown (true, false); asideView.setScrollBarThickness (10);
        far.setSliderStyle (juce::Slider::LinearHorizontal); far.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        far.setRange (0.0, 1.0, 0.01); far.setDoubleClickReturnValue (true, 0.5);
        far.setValue (d.choices.far, juce::dontSendNotification);
        far.onValueChange = [this] { d.choices.far = (float) far.getValue(); repaint (howRect()); };
        far.setTooltip ("How far a candidate may move away from the patterns it starts from and from the sounds as they are");
        tempo.onSelect = [this] (int i) { d.choices.tempo = i; refresh(); };
        tempo.setItemTooltip (0, "Every candidate at a tempo the vibe is usually played at");
        tempo.setItemTooltip (1, "All of them at the tempo you set");
        tempo.setItemTooltip (2, "All of them at the tempo Ableton has now");
        bpm.setSliderStyle (juce::Slider::LinearHorizontal); bpm.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 22);
        bpm.setRange (60.0, 200.0, 1.0); bpm.setValue (d.choices.bpm, juce::dontSendNotification);
        bpm.onValueChange = [this] { d.choices.bpm = (float) bpm.getValue(); };
        bpm.setTooltip ("Your tempo, in BPM");
        make.onClick = [this] { if (canDesign()) { d.design(); refresh(); } };
        make.setTooltip ("Make sixty new candidates. The ten best are saved to your presets at once; the row above them is replaced, saved ones stay in the browser");
        files.onClick = [this] { if (PresetDesigner::writeVibeFiles()) PresetDesigner::vibeFolder().startAsProcess(); readVibes(); refresh(); };
        files.setTooltip ("Each vibe is a short text: its tempo, its patterns, what it looks for in a sound, its effects. This writes them to a folder and opens it. "
                          "Change one there and NeoBeat uses yours; delete it and its own comes back");
        rowView.setViewedComponent (&row, false); rowView.setScrollBarsShown (false, true); rowView.setScrollBarThickness (12);
        row.onClick = [this] (int i) { playOrStop (i); };
        row.onOpen = [this] (int i) { open (i); };
        row.onMenu = [this] (int i, juce::Point<int>) { menu (i); };
        row.onStars = [this] (int i, int s) { d.rate (i, d.row[(size_t) i].c.stars == s ? 0 : s); row.repaint(); };
        // (built before the shell has given refreshAll its meaning: nothing here may call it)
        readVibes();
    }
    ~DesignRoom() override { d.putBack(); }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            const auto st = shared::Settings::load();
            lastFolder = st.importFolder.isNotEmpty() ? juce::File (st.importFolder) : juce::File();
            readVibes();
            if (ctx.designFolder != juce::File()) { const auto f = ctx.designFolder; ctx.designFolder = juce::File(); d.listen (f); }
            refresh();
            juce::Component::SafePointer<DesignRoom> safe (this);
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->isShowing()) safe->grabKeyboardFocus(); });
        }
        else { d.putBack(); row.repaint(); }
    }

    void refresh() override
    {
        const bool idle = d.busy() == PresetDesigner::Busy::No;
        last.setVisible (lastFolder.isDirectory() && lastFolder != d.heard().folder);
        last.getProperties().set ("keepCase", true); last.setButtonText ("Last: " + lastFolder.getFileName());
        choose.setEnabled (idle); last.setEnabled (idle);
        cuts.setVisible (d.heard().cuts > 0);
        cuts.setButtonText ("USE THE " + juce::String (d.heard().cuts) + " CUT HITS");
        cuts.setToggleState (d.choices.cuts, juce::dontSendNotification);
        tempo.setSelected (d.choices.tempo);
        bpm.setVisible (d.choices.tempo == 1);
        make.setEnabled (canDesign());
        make.setButtonText (d.row.empty() ? "DESIGN 60" : "DESIGN 60 NEW ONES");
        make.setToggleState (canDesign(), juce::dontSendNotification);
        aside.setSize (asideView.getWidth() - 12, aside.heightNeeded());
        const auto at = rowView.getViewPosition();
        row.setSize (row.widthNeeded(), rowView.getHeight() - 14); rowView.setViewPosition (at);
        if (row.getSelected() >= (int) d.row.size()) row.setSelected ((int) d.row.size() - 1);
        repaint(); row.repaint(); aside.repaint();
    }

    void tick() override
    {
        if (! isVisible()) return;
        const auto was = d.busy();
        if (d.poll())
        {
            if (was == PresetDesigner::Busy::Designing) finished();
            row.forget();
            refresh();
        }
        say();
        if (d.busy() != PresetDesigner::Busy::No && std::fabs (d.progress() - shownProgress) > 0.004f) { shownProgress = d.progress(); repaint (makeRect().expanded (4)); }
        row.tick();
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Page); glass::accent (nb::kLayerDrums);
        glass::paintBox (g, glass::Box::Room, false);
        // nothing lies between this room and the board, so its sheet is clear enough to see the wires through
        const juce::Rectangle<float> sheet (26.0f, 22.0f, 1388.0f, 850.0f); g.setColour (glass::page().withAlpha (0.87f)); g.fillRoundedRectangle (sheet, 26.0f); g.setColour (glass::veil (0.22f)); g.drawRoundedRectangle (sheet.reduced (0.5f), 26.0f, 1.0f);
        g.setFont (glass::display (25.0f, true)); g.setColour (glass::ink (0)); g.drawText ("Preset Design", 48, 34, 240, 32, juce::Justification::centredLeft);
        g.setFont (glass::sans (13.0f)); g.setColour (glass::ink (1)); g.drawText ("A folder in, sixty presets out", 49, 66, 240, 20, juce::Justification::centredLeft);

        // ---- the sounds
        const auto fr = folderRect(); const auto& h = d.heard();
        title (g, "1. Your sounds", fr);
        paintPlate (g, fr.toFloat(), 16.0f);
        if (dropping) { g.setColour (C::teal().withAlpha (0.18f)); g.fillRoundedRectangle (fr.toFloat(), 16.0f); }
        if (h.files == 0)
        {
            g.setColour (C::label()); g.setFont (font (13.0f));
            g.drawFittedText ("Choose a folder of sounds, or drop one here.\n\nEvery file is listened to and given its place in the kit. Long recordings are cut into their single hits. "
                              "What cannot be used is set aside, with the reason.", fr.reduced (18, 0).withTrimmedTop (104).withHeight (170), juce::Justification::topLeft, 9);
        }
        else
        {
            int most = 1; for (int p = 0; p < nsd::kParts; ++p) most = std::max (most, h.parts[(size_t) p] + (d.choices.cuts ? h.cutParts[(size_t) p] : 0));
            for (int p = 0; p < nsd::kParts; ++p)
            {
                const int y = fr.getY() + 100 + p * 19, n = h.parts[(size_t) p], cut = h.cutParts[(size_t) p];
                paintLabel (g, partTitle (p), { fr.getX() + 16, y, 84, 16 }, juce::Justification::centredLeft, 7.0f);
                const juce::Rectangle<float> bar ((float) fr.getX() + 100.0f, (float) y + 4.0f, 150.0f, 8.0f);
                g.setColour (glass::veil (0.10f)); g.fillRoundedRectangle (bar, 4.0f);
                const float wide = bar.getWidth() * (float) n / (float) most, more = bar.getWidth() * (float) cut / (float) most;
                g.setColour (C::teal()); if (n > 0) g.fillRoundedRectangle (bar.withWidth (std::max (6.0f, wide)), 4.0f);
                if (d.choices.cuts && cut > 0) { g.setColour (C::teal().withAlpha (0.4f)); g.fillRoundedRectangle (juce::Rectangle<float> (bar.getX() + wide, bar.getY(), std::max (4.0f, more), 8.0f), 4.0f); }
                g.setColour (glass::ink (n + cut > 0 ? 0 : 1)); g.setFont (font (11.5f));
                g.drawText (n + (d.choices.cuts ? cut : 0) > 0 ? juce::String (n + (d.choices.cuts ? cut : 0)) : juce::String ("NeoBeat's"), (int) bar.getRight() + 8, y, 76, 16, juce::Justification::centredLeft, true);
            }
            paintLabel (g, h.aside.empty() ? juce::String ("Nothing was set aside") : "Set aside: " + juce::String ((int) h.aside.size()) + (h.aside.size() == 1 ? " file" : " files"),
                        { fr.getX() + 16, asideView.getY() - 16, 280, 12 }, juce::Justification::centredLeft, 7.0f, C::dim());
        }

        // ---- the vibe
        const auto vr = vibeRect (0);
        title (g, "2. The vibe: one, or two together", vr);
        for (int i = 0; i <= (int) all.size(); ++i)
        {
            const auto r = vibeRect (i).toFloat(); const bool surprise = i == (int) all.size(), on = surprise ? d.choices.surprise : d.choices.vibes.contains (juce::String (all[(size_t) i].name), true);
            paintPlate (g, r, 12.0f);
            if (on) { g.setColour (glass::veil (0.13f)); g.fillRoundedRectangle (r, 12.0f); g.setColour (glass::tint (nb::kLayerDrums)); g.drawRoundedRectangle (r.reduced (1.0f), 12.0f, 1.8f); }
            else if (vibeRect (i).contains (hover)) { g.setColour (glass::veil (0.06f)); g.fillRoundedRectangle (r, 12.0f); }
            g.setColour (C::text()); g.setFont (glass::display (15.0f));
            g.drawText (surprise ? juce::String ("Surprise me") : juce::String (all[(size_t) i].name), vibeRect (i).reduced (12, 0).withHeight (18).translated (0, 11), juce::Justification::centredLeft, true);
            g.setColour (glass::ink (on ? 0 : 1)); g.setFont (font (11.5f));
            g.drawFittedText (surprise ? juce::String ("Every candidate draws its own: any vibe, or any two.") : juce::String (all[(size_t) i].about), vibeRect (i).reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (6), juce::Justification::topLeft, 5, 0.92f);
        }

        // ---- how
        const auto hr = howRect();
        title (g, "3. How", hr);
        paintPlate (g, hr.toFloat(), 16.0f);
        paintLabel (g, "HOW FAR IT MAY GO", { hr.getX() + 18, hr.getY() + 16, 240, 12 }, juce::Justification::centredLeft, 7.5f);
        paintLabel (g, "SUBTLE", { hr.getX() + 18, far.getBottom() + 2, 80, 12 }, juce::Justification::centredLeft, 6.5f, C::dim());
        paintLabel (g, "WILD", { hr.getRight() - 98, far.getBottom() + 2, 80, 12 }, juce::Justification::centredRight, 6.5f, C::dim());
        g.setColour (C::label()); g.setFont (font (12.0f));
        const float f = d.choices.far;
        g.drawFittedText (f < 0.2f ? "Close to the patterns NeoBeat knows, and the sounds nearly as they are."
                                   : f < 0.45f ? "The patterns change a little; pitch, length and tone move gently."
                                               : f < 0.7f ? "Hits are added, moved and dropped, and the sounds are shaped by the vibe."
                                                          : "Patterns taken apart, sounds in places they were not made for, more effects.",
                          juce::Rectangle<int> (hr.getX() + 18, far.getBottom() + 18, hr.getWidth() - 36, 32), juce::Justification::topLeft, 2, 1.0f);
        paintLabel (g, "TEMPO", { hr.getX() + 18, tempo.getY() - 16, 100, 12 }, juce::Justification::centredLeft, 7.5f);
        if (d.choices.tempo == 2)
        {
            g.setColour (C::label()); g.setFont (font (12.0f));
            g.drawText (ctx.proc.hostSynced.load() ? "Ableton plays at " + juce::String (ctx.proc.displayBpm.load(), 1) + " bpm" : juce::String ("Start Ableton once, so NeoBeat can read its tempo"), bpm.getBounds(), juce::Justification::centredLeft, true);
        }

        // ---- the row
        const auto rr = rowView.getBounds();
        paintLabel (g, d.row.empty() ? juce::String ("4. The candidates") : "4. " + juce::String ((int) d.row.size()) + " candidates: the ten best first, saved already. Click one to play it, right-click for more", { rr.getX() + 4, rr.getY() - 18, 1000, 14 }, juce::Justification::centredLeft, 8.0f, C::dim());
        if (d.row.empty())
        {
            paintWell (g, rr.toFloat(), 14.0f);
            g.setColour (C::label()); g.setFont (font (14.0f));
            g.drawFittedText (! d.ready() ? "Sixty presets made from your sounds will stand here. Start with a folder." : ! chosen() ? "Now pick a vibe, or two." : "Ready. Press Design 60.", rr, juce::Justification::centred, 2);
        }
        g.setColour (C::label()); g.setFont (font (12.0f));
        g.drawText ("Left and right step through them and play. Space stops. Return opens one in NeoBeat. 1 to 5 rates. Nothing reaches Ableton until you open one.",
                    juce::Rectangle<int> (rr.getX() + 4, rr.getBottom() + 4, rr.getWidth() - 8, 18), juce::Justification::centredLeft, true);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        glass::stand (*this);
        if (d.busy() == PresetDesigner::Busy::No) return;
        // how far along it is, along the foot of the button
        const auto r = makeRect().toFloat();
        const auto bar = juce::Rectangle<float> (r.getX() + 16.0f, r.getBottom() - 10.0f, r.getWidth() - 32.0f, 4.0f);
        g.setColour (glass::veil (0.2f)); g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (C::teal()); g.fillRoundedRectangle (bar.withWidth (std::max (4.0f, bar.getWidth() * d.progress())), 2.0f);
    }

    void resized() override
    {
        status.setBounds (292, 28, getWidth() - 292 - 166, 64);
        back.setBounds (getWidth() - 150, 42, 110, 36);
        const auto fr = folderRect();
        choose.setBounds (fr.getX() + 14, fr.getY() + 16, 142, 34);
        last.setBounds (fr.getX() + 164, fr.getY() + 16, fr.getWidth() - 178, 34);
        cuts.setBounds (fr.getX() + 14, fr.getY() + 58, fr.getWidth() - 28, 30);
        asideView.setBounds (fr.getX() + 10, fr.getY() + 256, fr.getWidth() - 20, fr.getHeight() - 266);
        const auto hr = howRect();
        far.setBounds (hr.getX() + 12, hr.getY() + 32, hr.getWidth() - 24, 26);
        tempo.setBounds (hr.getX() + 14, hr.getY() + 142, hr.getWidth() - 28, 32);
        bpm.setBounds (hr.getX() + 14, hr.getY() + 180, hr.getWidth() - 28, 26);
        make.setBounds (makeRect());
        files.setBounds (hr.getX() + 14, hr.getBottom() - 42, 120, 28);
        rowView.setBounds (40, 544, getWidth() - 80, 306);
        refresh();
    }

    // ---------------------------------------------------------------- the mouse and the keys
    void mouseMove (const juce::MouseEvent& e) override { const auto was = vibeAt (hover); hover = e.getPosition(); if (vibeAt (hover) != was) repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const int i = vibeAt (e.getPosition());
        if (i < 0) return;
        if (i == (int) all.size()) { d.choices.surprise = ! d.choices.surprise; if (d.choices.surprise) d.choices.vibes.clear(); }
        else
        {
            const juce::String name (all[(size_t) i].name);
            d.choices.surprise = false;
            if (d.choices.vibes.contains (name, true)) d.choices.vibes.removeString (name, true);
            else { if (d.choices.vibes.size() >= 2) d.choices.vibes.remove (0); d.choices.vibes.add (name); }      // a third takes the place of the first
        }
        refresh();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int n = (int) d.row.size(), sel = row.getSelected();
        if (k.isKeyCode (juce::KeyPress::escapeKey)) { leave(); return true; }
        if (n == 0) return false;
        if (k.isKeyCode (juce::KeyPress::rightKey) || k.isKeyCode (juce::KeyPress::leftKey))
        {
            const int to = juce::jlimit (0, n - 1, sel < 0 ? 0 : sel + (k.isKeyCode (juce::KeyPress::rightKey) ? 1 : -1));
            row.setSelected (to); show (to);
            if (to != d.playing || ! sounding()) play (to);
            return true;
        }
        if (k.isKeyCode (juce::KeyPress::spaceKey)) { if (sel >= 0) playOrStop (sel); return true; }
        if (k.isKeyCode (juce::KeyPress::returnKey)) { if (sel >= 0) open (sel); return true; }
        const auto ch = k.getTextCharacter();
        if (ch >= '1' && ch <= '5' && sel >= 0) { row.onStars (sel, ch - '0'); return true; }
        return false;
    }

    // ---------------------------------------------------------------- a folder dropped anywhere on the room
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& list, int, int) override
    {
        dropping = false;
        if (list.isEmpty()) return;
        const juce::File f (list[0]);
        d.listen (f.isDirectory() ? f : f.getParentDirectory());
        refresh();
    }

private:
    void title (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> over) const { paintLabel (g, t, { over.getX() + 4, over.getY() - 18, 400, 14 }, juce::Justification::centredLeft, 8.0f, C::dim()); }
    juce::Rectangle<int> folderRect() const { return { 40, 128, 330, 384 }; }
    juce::Rectangle<int> howRect() const { return { getWidth() - 40 - 330, 128, 330, 384 }; }
    juce::Rectangle<int> makeRect() const { const auto h = howRect(); return { h.getX() + 14, h.getY() + 250, h.getWidth() - 28, 64 }; }
    juce::Rectangle<int> vibeRect (int i) const
    {
        const int x0 = 386, w = (getWidth() - 40 - 330 - 16 - x0 - 4 * 8) / 5, h = (384 - 2 * 8) / 3;
        return { x0 + (i % 5) * (w + 8), 128 + (i / 5) * (h + 8), w, h };
    }
    int vibeAt (juce::Point<int> p) const { for (int i = 0; i <= (int) all.size(); ++i) if (vibeRect (i).contains (p)) return i; return -1; }
    bool chosen() const { return d.choices.surprise || ! d.choices.vibes.isEmpty(); }
    bool canDesign() const { return d.busy() == PresetDesigner::Busy::No && d.ready() && chosen(); }
    bool sounding() const { return d.playing >= 0 && (ctx.proc.hostSynced.load() || ctx.proc.auditionRun.load()); }
    void readVibes() { trouble.clear(); all = PresetDesigner::vibes (&trouble); }

    void chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> ("A folder of sounds", lastFolder.isDirectory() ? lastFolder : juce::File());
        juce::Component::SafePointer<DesignRoom> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || ! fc.getResult().isDirectory()) return;
            safe->d.listen (fc.getResult()); safe->refresh();
        });
    }
    void show (int i)
    {
        const auto r = row.card (i); const int x = rowView.getViewPositionX(), w = rowView.getViewWidth();
        if (r.getX() < x) rowView.setViewPosition (std::max (0, r.getX() - CardRow::kGap), 0);
        else if (r.getRight() > x + w) rowView.setViewPosition (r.getRight() - w + CardRow::kGap, 0);
    }
    void play (int i) { if (d.play (i)) { ctx.changed (false); row.repaint(); } }
    // a click plays; on the one that is playing it stops. With Ableton running there is nothing to stop but the
    // candidate itself, so what was there before comes back.
    void playOrStop (int i)
    {
        if (i == d.playing && sounding()) { if (ctx.proc.hostSynced.load()) d.putBack(); else d.stop(); row.repaint(); return; }
        play (i);
    }
    void open (int i)
    {
        juce::String err;
        if (! d.open (i, err)) { ctx.noticesShown.removeString ("design"); ctx.notify ("design", "COULD NOT OPEN IT", err); return; }
        ctx.designing = false; ctx.home = false; ctx.proc.showStart.store (false);
        ctx.layer = 0; ctx.room = 0; ctx.drums = 0; ctx.pad = 0; ctx.viewBar = 0;
        ctx.sel = { Sel::Pad, 0 }; ctx.proc.selectedPad.store (0);
        ctx.changed(); ctx.commit();
    }
    void leave()
    {
        d.putBack();
        ctx.designing = false;
        if (! ctx.home && ctx.P().inUse == 0) ctx.home = true;                       // still nothing in it: back to the start screen
        if (ctx.refreshAll) ctx.refreshAll();
    }
    void menu (int i)
    {
        const auto& k = d.row[(size_t) i]; const bool saved = k.file.existsAsFile(), idle = d.busy() == PresetDesigner::Busy::No;
        juce::PopupMenu m;
        m.addSectionHeader (saved ? k.file.getFileNameWithoutExtension() : "Candidate " + juce::String (i + 1));
        m.addItem (1, saved ? "Saved already" : "Save it as a numbered preset", ! saved);
        m.addItem (2, "Open it in NeoBeat");
        juce::PopupMenu stars; for (int s = 1; s <= 5; ++s) stars.addItem (10 + s, juce::String (s) + (s == 1 ? " star" : " stars"), true, k.c.stars == s);
        stars.addItem (10, "No rating", k.c.stars > 0);
        m.addSubMenu ("Rate it", stars);
        m.addItem (3, "More like this", idle);
        m.addItem (4, "Show the file in its folder", saved);
        m.addSeparator();
        m.addItem (5, saved ? "Delete it, and put its file in " + juce::String (kBin) : juce::String ("Delete it"));
        const int id = k.c.id;
        juce::Component::SafePointer<DesignRoom> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, id] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& d2 = safe->d;
            int at = -1; for (int q = 0; q < (int) d2.row.size(); ++q) if (d2.row[(size_t) q].c.id == id) at = q;      // the row may have changed while the menu was up
            if (at < 0) return;
            juce::String err;
            if (r == 1 && ! d2.save (at, err)) { safe->ctx.noticesShown.removeString ("design"); safe->ctx.notify ("design", "COULD NOT SAVE IT", err); }
            if (r == 2) { safe->open (at); return; }
            if (r >= 10 && r <= 15) d2.rate (at, r - 10);
            if (r == 3) d2.moreLike (at);
            if (r == 4) d2.row[(size_t) at].file.revealToUser();
            if (r == 5) d2.remove (at);
            safe->refresh();
        });
    }

    // sixty new ones: what was saved, said once, and the first card in view
    void finished()
    {
        int n = 0; juce::String first, lastName;
        for (const auto& k : d.row) if (k.c.best && k.file != juce::File()) { ++n; if (first.isEmpty()) first = k.file.getFileNameWithoutExtension(); lastName = k.file.getFileNameWithoutExtension(); }
        done = d.row.empty() ? juce::String ("Nothing came out of it") : juce::String ((int) d.row.size()) + " candidates. The " + (n == PresetDesigner::kBest ? juce::String ("ten") : juce::String (n)) + " best are saved: " + first + " to " + lastName.fromLastOccurrenceOf (" ", false, false);
        const bool fresh = [this] { for (const auto& k : d.row) if (k.c.like >= 0) return false; return true; }();
        if (fresh) { rowView.setViewPosition (0, 0); row.setSelected (d.row.empty() ? -1 : 0); }
        else done = juce::String (PresetDesigner::kMore) + " more like it, beside it";
    }
    // the display at the top: what it is doing, or what comes next
    void say()
    {
        const auto& h = d.heard();
        juce::String a, b;
        switch (d.busy())
        {
            case PresetDesigner::Busy::Listening: a = "Listening to the folder"; b = juce::String (juce::roundToInt (d.progress() * 100.0f)) + " %"; break;
            case PresetDesigner::Busy::Designing: a = "Designing"; b = juce::String (juce::roundToInt (d.progress() * 100.0f)) + " %"; break;
            default:
                if (h.files == 0) { a = "Start with a folder of sounds"; b = "Your own recordings, a sample pack, anything. The folder is only read, never changed."; }
                else if (! d.ready()) { a = "Nothing in " + h.folder.getFileName() + " can be used"; b = "The list on the left says why. Try another folder."; }
                else
                {
                    a = h.folder.getFileName() + ": " + juce::String (h.usable) + (h.usable == 1 ? " one-shot" : " one-shots") + (h.cuts > 0 ? ", " + juce::String (h.cuts) + " hits cut out of long sounds" : juce::String())
                        + (h.looked < h.files ? ", " + juce::String (h.looked) + " of " + juce::String (h.files) + " files heard" : juce::String());
                    b = done.isNotEmpty() ? done : chosen() ? juce::String ("Press Design 60. The ten best save themselves to your presets.") : juce::String ("Pick a vibe, or two that share the work.");
                }
        }
        if (trouble.isNotEmpty() && d.busy() == PresetDesigner::Busy::No) b = "One of your vibe files: " + trouble.upToFirstOccurrenceOf ("\n", false, false);
        status.set (a, b);
    }

    Ctx& ctx;
    PresetDesigner& d;
    CardRow row;
    AsideList aside;
    juce::Viewport rowView, asideView;
    LcdBox status;
    Pill back { "BACK" }, choose { "CHOOSE FOLDER" }, last, cuts, make { "DESIGN 60" }, files { "VIBE FILES" };
    juce::Slider far, bpm;
    Segmented tempo;
    std::vector<nsd::Vibe> all;
    juce::String trouble, done;
    juce::File lastFolder;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Point<int> hover { -1, -1 };
    bool dropping = false;
    float shownProgress = 0.0f;
};

std::unique_ptr<juce::Component> makeDesignRoom (Ctx& c) { return std::make_unique<DesignRoom> (c); }
} // namespace ui
