// NeoBeat 3.1 — the preset browser (step 7): what the preset's name opens, the list on the start screen, and the small
// pattern window of a Drums layer.
//
// The plan: "A search box on top takes words and #tags as you type. Filter columns ... Type, Genre, Tags, Tempo
// range, Stock or yours, Favourites. Sort by name, genre, tempo, newest, rating, or stock and yours. Ratings from
// 1 to 5, and a favourite star. Similar: one click lists the presets that share the most tags with this one. An
// info panel shows the preset's layers, tempo, tags and notes, with Load as: the whole preset, a new layer, or in
// place of this layer. Lock: keep one part while browsing."
//
// And the rules for trying things (fix 8): a row plays only once the pointer has rested on its name for about a
// quarter of a second, so passing over rows does nothing; only the last row rested on loads, and nothing queues
// (a load happens here, on the editor's thread, one at a time); while browsing, tempo, swing and every other
// value change without telling Ableton, which hears them once, when a preset is loaded. Arrow keys step through
// the results with audition, Return loads, Escape closes and puts back what was there.
#include "UI.h"

namespace ui
{
namespace
{
bool tempoIn (int band, double t)
{
    switch (band)
    {
        case 1: return t < 100.0;
        case 2: return t >= 100.0 && t < 115.0;
        case 3: return t >= 115.0 && t < 125.0;
        case 4: return t >= 125.0 && t < 140.0;
        case 5: return t >= 140.0;
        default: return true;
    }
}
}

class PresetBrowser final : public juce::Component, public Part, private juce::Timer
{
public:
    enum class Mode { Full, Patterns };
    // one row: a stock pattern or kit, a file of yours (a whole preset, a layer or a kit), or a scene pattern of yours
    struct Item
    {
        enum Kind { StockPattern, StockKit, File, MinePattern } kind = StockPattern;
        int index = 0;
        juce::File file;
        juce::String name, genre, type, notes, key;       // type: preset, layer, kit, pattern
        juce::StringArray tags, layers;
        double tempo = 0.0; float swing = 0.62f;
        juce::Time modified;
        bool stock = true;
    };

    PresetBrowser (Ctx& c, Mode m, bool closable) : ctx (c), mode (m), start (m == Mode::Full && ! closable),
        types ({ "ALL", "PRESETS", "LAYERS", "KITS", "PATTERNS" }), source ({ "ALL", "STOCK", "YOURS" }),
        sort ({ "NAME", "GENRE", "TEMPO", "NEWEST", "RATING" }), tempo ({ "ANY", "-100", "100-115", "115-125", "125-140", "140+" })
    {
        addAndMakeVisible (search);
        search.setFont (glass::sans (13.5f)); search.setIndents (14, 6);
        search.onTextChange = [this] { similarTo.clear(); filter(); };
        search.onReturnKey = [this] { loadSelected (Target::Whole); };
        search.onEscapeKey = [this] { closeRestoring(); };
        search.addKeyListener (&keys);
        keys.owner = this;
        addAndMakeVisible (view);
        view.setViewedComponent (&list, false);
        view.setScrollBarsShown (true, false);
        list.owner = this;
        addAndMakeVisible (auditionOn);
        auditionOn.setToggleState (true, juce::dontSendNotification);
        auditionOn.setTooltip (here ("Play a row when the pointer rests on it for a moment, or when the arrow keys reach it. Nothing reaches Ableton until you load."));
        auditionOn.onClick = [this] { if (! auditionOn.getToggleState()) restore(); };
        if (closable)
        {
            addAndMakeVisible (closeBtn);
            closeBtn.setTooltip ("Close, and put back what was there (Escape)");
            closeBtn.onClick = [this] { closeRestoring(); };
        }
        addAndMakeVisible (sort);
        sort.setTooltip ("Sort by name, genre, tempo, the newest first, or your rating");
        sort.onSelect = [this] (int) { filter(); };
        if (mode == Mode::Full)
        {
            for (auto* c2 : std::initializer_list<juce::Component*> { &types, &source, &tempo, &favOnly, &genreBtn, &lockKit, &lockPattern, &loadBtn, &asLayer, &inPlace, &similar, &editTags, &showFile, &tagsEd, &notesEd })
                addAndMakeVisible (c2);
            types.setTooltip ("What a row is: a whole preset (every layer), a saved layer, a kit (lanes and their sequence) or a stock pattern");
            source.setTooltip ("NeoBeat's own, or yours");
            tempo.setTooltip ("Tempo range, in BPM");
            favOnly.setTooltip ("Only the ones you starred");
            lockKit.setTooltip ("Lock the kit: the first Drums layer keeps its sounds while you try other presets' patterns");
            lockPattern.setTooltip ("Lock the pattern: the first Drums layer keeps its scenes while you try other presets' sounds");
            for (auto* sg : { &types, &source, &tempo }) sg->onSelect = [this] (int) { similarTo.clear(); filter(); };
            favOnly.onClick = [this] { filter(); };
            genreBtn.setTooltip ("Only one genre: a stock pattern's family, or the genre a preset was saved with");
            genreBtn.onClick = [this] { genreMenu(); };
            loadBtn.onClick = [this] { loadSelected (Target::Whole); };
            loadBtn.setTooltip ("Load it as it is (Return)");
            asLayer.onClick = [this] { loadSelected (Target::NewLayer); };
            asLayer.setTooltip ("Its kit and its sequence as a new Drums layer, beside what you have");
            inPlace.onClick = [this] { loadSelected (Target::InPlace); };
            inPlace.setTooltip ("Its kit and its sequence in place of the Drums layer that is open");
            similar.onClick = [this] { showSimilar(); };
            similar.setTooltip ("The ones that share the most tags and the genre with this one");
            editTags.onClick = [this] { saveTags(); };
            editTags.setTooltip ("Keep the tags and notes typed above (yours only)");
            showFile.onClick = [this] { if (auto* it = current(); it != nullptr && it->kind == Item::File) it->file.revealToUser(); };
            showFile.setTooltip ("Show the file in its folder");
            notesEd.setMultiLine (true, true);
            for (auto* e : { &tagsEd, &notesEd }) { e->setFont (glass::sans (12.5f)); e->setIndents (10, 5); }
            tagsEd.onReturnKey = [this] { saveTags(); };
        }
        // on the start screen: the search and the list alone. All the rest is in the window the preset's name opens
        if (start) for (auto* c2 : std::initializer_list<juce::Component*> { &auditionOn, &sort, &types, &source, &tempo, &favOnly, &genreBtn, &lockKit, &lockPattern, &loadBtn, &asLayer, &inPlace, &similar, &editTags, &showFile, &tagsEd, &notesEd }) c2->setVisible (false);
        hints();
    }
    ~PresetBrowser() override { stopWatching(); restore(); }
    void lookAndFeelChanged() override { hints(); }
    // the words in the empty boxes, in the lettering of what they lie on
    void hints()
    {
        const auto was = glass::now(); glass::on (start ? glass::On::Glass : glass::On::Page); const auto c = glass::ink (1); glass::on (was);
        search.setTextToShowWhenEmpty (start ? "Search presets, a genre or #tags" : mode == Mode::Full ? "Search: words, a genre, a tempo, or #tags" : "Search patterns", c);
        tagsEd.setTextToShowWhenEmpty ("#tags, space between", c); notesEd.setTextToShowWhenEmpty ("notes", c);
    }

    // An empty box that has the keys shows no hint of its own, and the search has them from the moment the list opens: a dark bar without a word
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! search.isEmpty() || ! search.hasKeyboardFocus (true)) return;
        const auto was = glass::now(); glass::on (start ? glass::On::Glass : glass::On::Page); g.setColour (glass::ink (1)); glass::on (was);
        g.setFont (glass::sans (13.5f)); g.drawText (search.getTextToShowWhenEmpty(), search.getBounds().withTrimmedLeft (16).withTrimmedRight (6), juce::Justification::centredLeft, true);
    }

    std::function<void()> onClose;                 // the owner hides it
    std::function<void (const Item&)> onLoaded;    // after a real load (the start screen goes into the Drums room)

    // ---------------------------------------------------------------- opening and closing
    void open()
    {
        scan();
        similarTo.clear();
        selected = -1;
        filter();
        // the row of what is loaded, if it is listed
        for (int i = 0; i < (int) shown.size(); ++i)
            if (isCurrent (items[(size_t) shown[(size_t) i]])) { selected = i; break; }
        scrollTo (selected);
        refreshInfo();
        juce::Component::SafePointer<PresetBrowser> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->isShowing()) safe->search.grabKeyboardFocus(); });
    }
    void closeRestoring() { restore(); if (onClose) onClose(); }
    void putBack() { restore(); }
    // test hooks (namespace test, below)
    int testRows() const { return (int) shown.size(); }
    void testFind (const juce::String& t) { search.setText (t, false); similarTo.clear(); filter(); }   // (setText's own message comes later)
    void testSelect (int row) { selected = juce::jlimit (-1, (int) shown.size() - 1, row); refreshInfo(); repaint(); list.repaint(); }
    void testTry (int row) { audition (row); }
    void testPick (int row, int target) { testSelect (row); loadSelected (target == 1 ? Target::NewLayer : target == 2 ? Target::InPlace : Target::Whole); }
    int testAuditioned() const { return auditioned; }
    juce::Component* testList() { return &list; }
    juce::String testRowName (int row) const { return row >= 0 && row < (int) shown.size() ? items[(size_t) shown[(size_t) row]].name : juce::String(); }
    void testLock (bool kit, bool pattern) { lockKit.setToggleState (kit, juce::dontSendNotification); lockPattern.setToggleState (pattern, juce::dontSendNotification); }
    juce::Component* opener = nullptr;            // the button that opens the small window (a click on it toggles)

    // The small window closes, putting back what was there, at a click anywhere else in NeoBeat. Its own menus
    // are windows of their own and do not count.
    void visibilityChanged() override
    {
        if (isVisible() && mode == Mode::Patterns) { if (! watching) { juce::Desktop::getInstance().addGlobalMouseListener (this); watching = true; } }
        else { stopWatching(); if (! isVisible()) restore(); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* c = e.eventComponent;
        if (! watching || c == nullptr || c == this || isParentOf (c)) return;
        if (c->getTopLevelComponent() != getTopLevelComponent()) return;
        if (opener != nullptr && (c == opener || opener->isParentOf (c))) return;
        closeRestoring();
    }

    void refresh() override { if (isVisible()) repaint(); }
    void tick() override
    {
        // an audition plays NeoBeat's own transport for about a bar while the host is stopped
        if (auditionUntil > 0 && juce::Time::getMillisecondCounter() > auditionUntil) { ctx.proc.auditionRun.store (false); auditionUntil = 0; }
        if (snapshot != nullptr && ! inView()) restore();          // nothing stays tried once its list has gone, whatever took the list away
    }
    // the list can be seen: it and all it stands in are shown. (The window around it all is not asked: a test has none on a screen.)
    bool inView() const { for (const juce::Component* c = this; c->getParentComponent() != nullptr; c = c->getParentComponent()) if (! c->isVisible()) return false; return true; }

    // ---------------------------------------------------------------- layout and painting
    // Wide (the console's window): the details stand on the right. Narrow (the start screen): under the list.
    bool wide() const { return getWidth() >= 900; }
    void resized() override
    {
        if (start)
        {
            search.setBounds (4, 0, 420, 30); view.setBounds (0, 35, getWidth(), getHeight() - 35);
            list.setSize (std::max (10, getWidth() - 10), std::max (view.getHeight(), (int) shown.size() * rowH()));
            return;
        }
        auto r = getLocalBounds().reduced (26, 24);
        auto head = r.removeFromTop (32);
        if (closeBtn.isVisible()) { closeBtn.setBounds (head.removeFromRight (40)); head.removeFromRight (6); }
        auditionOn.setBounds (head.removeFromRight (100)); head.removeFromRight (6);
        if (mode == Mode::Full)
        {
            lockPattern.setBounds (head.removeFromRight (120)); head.removeFromRight (6);
            lockKit.setBounds (head.removeFromRight (90)); head.removeFromRight (6);
        }
        search.setBounds (head);
        r.removeFromTop (8);
        if (mode == Mode::Full)
        {
            auto row = r.removeFromTop (26);
            types.setBounds (row.removeFromLeft (std::min (360, row.getWidth() - 250))); row.removeFromLeft (8);
            source.setBounds (row.removeFromLeft (180)); row.removeFromLeft (8);
            favOnly.setBounds (row.removeFromLeft (54));
            r.removeFromTop (6);
        }
        auto row2 = r.removeFromTop (26);
        sort.setBounds (row2.removeFromLeft (std::min (320, row2.getWidth())));
        if (mode == Mode::Full)
        {
            row2.removeFromLeft (8);
            genreBtn.setBounds (row2.removeFromRight (std::min (170, row2.getWidth() / 3))); row2.removeFromRight (8);
            tempo.setBounds (row2);
        }
        r.removeFromTop (22);                   // room for the "like ..." line over the list
        if (mode == Mode::Full)
        {
            infoArea = wide() ? r.removeFromRight (232) : r.removeFromBottom (178);
            if (wide()) r.removeFromRight (10); else r.removeFromBottom (10);
            auto ia = infoArea.reduced (10);
            if (wide())
            {   // text on top, then the boxes, then the buttons
                for (auto* b : { &showFile, &similar, &inPlace, &asLayer, &loadBtn }) { b->setBounds (ia.removeFromBottom (26)); ia.removeFromBottom (4); }
                ia.removeFromBottom (6);
                editTags.setBounds (ia.removeFromBottom (24)); ia.removeFromBottom (4);
                notesEd.setBounds (ia.removeFromBottom (48)); ia.removeFromBottom (4);
                tagsEd.setBounds (ia.removeFromBottom (24));
                infoText = ia.withTrimmedBottom (6);
            }
            else
            {   // three columns: the text, the boxes, the buttons
                auto buttons = ia.removeFromRight (std::min (300, ia.getWidth() / 3)); ia.removeFromRight (10);
                const int bw = (buttons.getWidth() - 6) / 2;
                Pill* grid[] = { &loadBtn, &asLayer, &inPlace, &similar, &showFile, nullptr };
                for (int i = 0; i < 5; ++i) grid[i]->setBounds (buttons.getX() + (i % 2) * (bw + 6), buttons.getY() + (i / 2) * 32, bw, 26);
                auto boxes = ia.removeFromRight (ia.getWidth() / 2); ia.removeFromRight (10);
                tagsEd.setBounds (boxes.removeFromTop (24)); boxes.removeFromTop (4);
                editTags.setBounds (boxes.removeFromBottom (24)); boxes.removeFromBottom (4);
                notesEd.setBounds (boxes);
                infoText = ia;
            }
        }
        view.setBounds (r);
        list.setSize (std::max (10, r.getWidth() - 10), std::max (r.getHeight(), (int) shown.size() * rowH()));
    }

    void paint (juce::Graphics& g) override
    {
        if (start)
        {
            glass::on (glass::On::Glass); g.setColour (glass::ink (1)); g.setFont (glass::sans (13.0f));
            g.drawText (juce::String ((int) shown.size()) + (shown.size() == 1 ? " preset. " : " presets. ") + "Rest on one to hear it, double-click to open it", juce::Rectangle<int> (440, 0, getWidth() - 444, 30), juce::Justification::centredRight, true);
            return;
        }
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (12.0f));
        const auto over = juce::Rectangle<int> (view.getX() + 4, view.getY() - 19, view.getWidth(), 16);
        g.setFont (glass::sans (12.0f)); g.setColour (similarTo.isNotEmpty() ? C::amber() : glass::ink (1));
        if (similarTo.isNotEmpty()) g.drawText ("Like " + similarTo + ". Type or pick a filter to search again", over, juce::Justification::centredLeft, true);
        else g.drawText (juce::String ((int) shown.size()) + (mode == Mode::Full ? ". Rest on a name to hear it, click for its details, double-click or Return to load"
                                                                              : ". Rest on a name to hear it, click to load, Escape puts back what was there"), over, juce::Justification::centredLeft, true);
        if (mode != Mode::Full) return;
        // the chosen row's details
        paintWell (g, infoArea.toFloat(), 12.0f);
        auto ia = infoText;
        if (auto* it = current())
        {
            g.setColour (glass::ink (0)); g.setFont (glass::display (16.0f));
            g.drawFittedText (it->name, ia.removeFromTop (24), juce::Justification::topLeft, 1);
            g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
            juce::StringArray lines;
            lines.add (juce::String (it->type == "preset" ? "A whole preset" : it->type == "layer" ? "A layer" : it->type == "kit" ? "A kit and its sequence" : "A pattern")
                       + (it->stock ? ", NeoBeat's own" : ", yours"));
            if (it->genre.isNotEmpty()) lines.add ("Genre: " + it->genre);
            if (it->tempo > 0.0) lines.add (juce::String (it->tempo, std::abs (it->tempo - std::round (it->tempo)) < 0.05 ? 0 : 1) + " bpm, swing " + juce::String (juce::roundToInt (it->swing * 100.0f)) + "%");
            if (! it->layers.isEmpty()) lines.add ("Layers: " + it->layers.joinIntoString (", "));
            if (it->stock && ! it->tags.isEmpty()) lines.add ("#" + it->tags.joinIntoString (" #"));
            g.drawFittedText (lines.joinIntoString ("\n"), ia, juce::Justification::topLeft, 8, 1.0f);
        }
        else
        {
            g.setColour (glass::ink (1)); g.setFont (glass::sans (12.5f));
            g.drawFittedText ("Click a row to see it here. Your own presets take tags and notes; stock ones are as they come.", ia, juce::Justification::topLeft, 4);
        }
    }

    void genreMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < (int) genres.size(); ++i) m.addItem (i + 1, genres[(size_t) i], true, i == genre);
        juce::Component::SafePointer<PresetBrowser> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&genreBtn), [safe] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            safe->genre = r - 1; safe->similarTo.clear();
            safe->genreBtn.setButtonText ("GENRE: " + juce::String (safe->genres[(size_t) safe->genre]).toUpperCase());
            safe->filter();
        });
    }

    // ---------------------------------------------------------------- what the list holds
    void scan()
    {
        items.clear();
        ratings = NeoBeatProcessor::loadRatings();
        if (mode == Mode::Full)
        {
            for (const auto& f : ctx.proc.njqFiles())
            {
                Item it; it.kind = Item::File; it.file = f; it.stock = false; it.key = f.getFileName(); it.modified = f.getLastModificationTime();
                NeoBeatProcessor::PresetInfo info;
                if (! infoOf (f, info)) continue;
                it.name = f.getFileNameWithoutExtension();      // the file's own name: what Save numbered, and unique
                it.genre = info.genre; it.type = info.type; it.notes = info.notes;
                it.tags = info.tags; it.layers = info.layers; it.tempo = info.tempo; it.swing = info.swing;
                items.push_back (it);
            }
            auto kits = nb::kitsHere();
            std::stable_partition (kits.begin(), kits.end(), [] (int k) { return k >= nb::kFirstKit; });      // the newer kits first, the older ones after them
            for (int k : kits)
            {
                Item it; it.kind = Item::StockKit; it.index = k; it.name = juce::String (nb::kits()[(size_t) k].name); it.type = "kit";
                it.key = "kit:" + juce::String (k); it.tags = { "kit" };
                items.push_back (it);
            }
        }
        for (int i : nb::patternsHere())
        {
            const auto p = nb::patternPreset (i);
            Item it; it.kind = Item::StockPattern; it.index = i; it.name = nb::patternLabel (i);
            it.genre = juce::String (p.family); it.type = "pattern"; it.tempo = p.tempo; it.swing = p.swing; it.key = "stock:" + juce::String (i);
            items.push_back (it);
        }
        const auto mine = ctx.proc.userPresets ("Pattern");
        for (int i = 0; i < mine.size(); ++i)
        {
            Item it; it.kind = Item::MinePattern; it.index = i; it.name = "MINE | " + mine[i]; it.type = "pattern"; it.stock = false; it.key = "mine:" + mine[i];
            items.push_back (it);
        }
        // the genres found, NeoBeat's families first
        genres.clear(); genres.push_back ("ANY");
        for (const auto& it : items)
            if (it.genre.isNotEmpty() && std::find (genres.begin(), genres.end(), it.genre) == genres.end()) genres.push_back (it.genre);
        genre = juce::jlimit (0, (int) genres.size() - 1, genre);
        genreBtn.setButtonText ("GENRE: " + juce::String (genres[(size_t) genre]).toUpperCase());
    }

    void filter()
    {
        shown.clear();
        auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
        words.removeEmptyStrings();
        const int type = mode == Mode::Full ? types.getSelected() : 0;
        const int src = mode == Mode::Full ? source.getSelected() : 0;
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& it = items[(size_t) i];
            if (similarTo.isNotEmpty()) { if (similarScore (it) <= 0) continue; }
            else
            {
                if (type == 1 && it.type != "preset") continue;
                if (type == 2 && it.type != "layer") continue;
                if (type == 3 && it.type != "kit") continue;
                if (type == 4 && it.type != "pattern") continue;
                if (src == 1 && ! it.stock) continue;
                if (src == 2 && it.stock) continue;
                if (mode == Mode::Full && favOnly.getToggleState() && ! ratingOf (it).favourite) continue;
                if (mode == Mode::Full && genre > 0 && it.genre != genres[(size_t) genre]) continue;
                if (mode == Mode::Full && ! tempoIn (tempo.getSelected(), it.tempo) && tempo.getSelected() > 0) continue;
                const auto hay = (it.name + " " + it.genre + " " + it.type + " " + juce::String (juce::roundToInt (it.tempo))).toLowerCase();
                bool all = true;
                for (const auto& w : words)
                {
                    if (w.startsWithChar ('#')) { if (! it.tags.contains (w.substring (1), true)) { all = false; break; } }
                    else if (! hay.contains (w) && ! it.tags.contains (w, true)) { all = false; break; }
                }
                if (! all) continue;
            }
            shown.push_back (i);
        }
        const int s = sort.getSelected();
        std::stable_sort (shown.begin(), shown.end(), [this, s] (int a, int b)
        {
            const auto& x = items[(size_t) a]; const auto& y = items[(size_t) b];
            if (similarTo.isNotEmpty()) return similarScore (x) > similarScore (y);
            switch (s)
            {
                case 1: if (x.genre != y.genre) return x.genre.compareNatural (y.genre) < 0; break;
                case 2: if (x.tempo != y.tempo) return x.tempo < y.tempo; break;
                case 3: if (x.modified != y.modified) return x.modified > y.modified; break;
                case 4: if (ratingOf (x).stars != ratingOf (y).stars) return ratingOf (x).stars > ratingOf (y).stars; break;
                default: break;
            }
            if (x.stock != y.stock) return ! x.stock;                  // yours before the stock ones
            const bool xp = x.kind == Item::StockPattern, yp = y.kind == Item::StockPattern;                  // the patterns as they are counted, genre by genre, and then the kits
            if (xp != yp) return xp; if (xp) return x.index < y.index;
            return x.name.compareNatural (y.name) < 0;
        });
        selected = juce::jlimit (-1, (int) shown.size() - 1, selected);
        list.setSize (std::max (10, view.getWidth() - 10), std::max (view.getHeight(), (int) shown.size() * rowH()));
        list.repaint();
        refreshInfo();
        repaint();
    }

    // ---------------------------------------------------------------- trying and loading
    enum class Target { Whole, NewLayer, InPlace };

    // The row the pointer has rested on (or the arrows reached): heard now, if auditions are on.
    void audition (int row)
    {
        if (! auditionOn.getToggleState() || row < 0 || row >= (int) shown.size()) return;
        if (row == auditioned) return;
        auditioned = row;
        const auto& it = items[(size_t) shown[(size_t) row]];
        takeSnapshot();
        juce::String err;
        switch (it.kind)
        {
            case Item::StockPattern:
                if (mode == Mode::Patterns && ! ctx.firstDrums()) { ctx.pat().load (nb::patternPreset (it.index).pattern); }
                else ctx.proc.loadPreset (it.index, true);
                break;
            case Item::StockKit: ctx.proc.loadKit (it.index, true); break;
            case Item::File: ctx.proc.openPreset (it.file, NeoBeatProcessor::Apply::Audition, lockBits(), err); break;
            case Item::MinePattern: loadMine (it, true); break;
        }
        ctx.changed (false);
        if (! ctx.proc.hostSynced.load())
        {   // the host stopped: NeoBeat's own transport, for about a bar
            ctx.proc.auditionRun.store (true);
            auditionUntil = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jlimit (800, 6000, (int) (4.0 * 60000.0 / std::max (40.0, ctx.proc.displayBpm.load())));
        }
    }

    void loadSelected (Target target)
    {
        auto* itp = current();
        if (itp == nullptr && ! shown.empty()) { selected = 0; itp = current(); }
        if (itp == nullptr) return;
        const Item it = *itp;
        juce::String err;
        bool ok = true;
        // what was being tried goes first: the load starts from what you had, Lock and all
        restore();
        if (target == Target::Whole)
            switch (it.kind)
            {
                case Item::StockPattern:
                    if (mode == Mode::Patterns || ctx.layer == nb::kLayerDrums || ctx.layer < 0) ctx.loadPreset (it.index);
                    else ctx.proc.loadPreset (it.index);
                    break;
                case Item::StockKit: ctx.proc.loadKit (it.index); break;
                case Item::File: ok = ctx.proc.openPreset (it.file, NeoBeatProcessor::Apply::Preset, lockBits(), err); break;
                case Item::MinePattern: ok = loadMine (it, false); break;
            }
        else
        {
            const int open = nb::drumsIndex (ctx.layer);
            const int into = target == Target::NewLayer ? -1 : std::max (0, open);
            switch (it.kind)
            {
                case Item::File: ok = ctx.proc.kitIntoLayer (it.file, into, err); break;
                case Item::StockKit:
                {
                    int d = into < 0 ? ctx.proc.addDrumsLayer() : into;
                    if (d < 0) { ok = false; err = "There are four Drums layers already."; break; }
                    ctx.proc.loadKitInto (d, it.index);
                    break;
                }
                case Item::StockPattern:
                {
                    int d = into < 0 ? ctx.proc.addDrumsLayer() : into;
                    if (d < 0) { ok = false; err = "There are four Drums layers already."; break; }
                    ctx.proc.loadPresetInto (d, it.index);
                    break;
                }
                default: ok = false; err = "A pattern of yours loads into the scene being edited."; break;
            }
            if (ok) { const int d = into < 0 ? (int) ctx.P().drums.size() : into; ctx.drums = d; ctx.layer = nb::drumsLayer (d); }
        }
        ctx.proc.auditionRun.store (false); auditionUntil = 0;
        if (! ok) { ctx.noticesShown.removeString ("browser"); ctx.notify ("browser", "COULD NOT LOAD", err); return; }
        ctx.changed();
        ctx.commit();
        if (onLoaded) onLoaded (it);
        if (onClose) onClose();
    }

    // ---------------------------------------------------------------- keys
    struct Keys final : juce::KeyListener
    {
        PresetBrowser* owner = nullptr;
        bool keyPressed (const juce::KeyPress& k, juce::Component*) override
        {
            if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::upKey))
            {
                const int n = (int) owner->shown.size();
                if (n == 0) return true;
                owner->selected = juce::jlimit (0, n - 1, owner->selected + (k.isKeyCode (juce::KeyPress::downKey) ? 1 : -1));
                owner->scrollTo (owner->selected);
                owner->refreshInfo(); owner->list.repaint(); owner->repaint();
                owner->tryAfter (owner->selected, 150);      // held down, only where it stops is heard
                return true;
            }
            return false;
        }
    };

private:
    void stopWatching() { if (watching) { juce::Desktop::getInstance().removeGlobalMouseListener (this); watching = false; } }
    bool watching = false;
    // ---------------------------------------------------------------- the snapshot that makes browsing free
    void takeSnapshot()
    {
        if (snapshot != nullptr) return;
        if (mode == Mode::Full) { snapshot = ctx.proc.stateXml(); ctx.proc.keepForHost (snapshot.get()); }
        else
        {
            ctx.proc.keepForHost (ctx.proc.stateXml().get());
            snapshot = std::make_unique<juce::XmlElement> ("PATTERN");
            nb::Pattern pat; ctx.pat().snapshot (pat);
            io::writePattern (*snapshot, pat);
            snapshot->setAttribute ("preset", ctx.presetShown());
        }
        snapNjq = ctx.proc.currentNjq; snapName = ctx.proc.presetName;
        ctx.proc.browsing = true;
    }
    void restore()
    {
        // The row the pointer has only just come to rest on is not tried any more. (It was, a quarter of a second after a quick double-click
        // had opened it: all that was done from then on counted as trying. It was no step for Undo, Ableton saved the set without it, and the
        // next visit to the start screen took it away.)
        stopTimer(); pendingRow = -1;
        auditioned = -1;
        if (snapshot == nullptr) return;
        if (mode == Mode::Full) ctx.proc.applyState (*snapshot, NeoBeatProcessor::Apply::Audition);
        else
        {
            nb::Pattern pat; io::readPattern (*snapshot, pat); ctx.pat().load (pat);
            if (auto* c = ctx.copy()) c->preset = snapshot->getIntAttribute ("preset", -1);
            else ctx.proc.currentPreset.store (snapshot->getIntAttribute ("preset", 0));
        }
        ctx.proc.endAudition();
        ctx.proc.currentNjq = snapNjq; ctx.proc.presetName = snapName;
        snapshot.reset(); ctx.proc.keepForHost (nullptr);
        ctx.proc.browsing = false;
        ctx.proc.auditionRun.store (false); auditionUntil = 0;
        ctx.changed (false);
    }

    bool loadMine (const Item& it, bool quietly)
    {
        const auto name = it.name.fromFirstOccurrenceOf ("MINE | ", false, false);
        auto xml = juce::XmlDocument::parse (NeoBeatProcessor::userRoot().getChildFile ("Pattern").getChildFile (name + ".nbp"));
        auto* pe = xml != nullptr ? xml->getChildByName ("PATTERN") : nullptr;
        if (pe == nullptr) return false;
        nb::Pattern pat; io::readPattern (*pe, pat); ctx.pat().load (pat);
        if (ctx.firstDrums())
        {
            const auto how = quietly ? NeoBeatProcessor::Apply::Audition : NeoBeatProcessor::Apply::Preset;
            ctx.proc.setQuietly ("swing", (float) nsr::numberIn (*pe, "swing", 0.64), how);
            ctx.proc.setQuietly ("tempo", (float) nsr::numberIn (*pe, "tempo", 120.0), how);
        }
        return true;
    }

    uint32_t lockBits() const
    {
        return (lockKit.getToggleState() ? NeoBeatProcessor::kLockKit : 0u) | (lockPattern.getToggleState() ? NeoBeatProcessor::kLockPattern : 0u);
    }
    bool isCurrent (const Item& it) const
    {
        if (it.kind == Item::File) return it.file.getFullPathName() == ctx.proc.currentNjq;
        if (it.kind == Item::StockPattern) return ctx.proc.currentNjq.isEmpty() && it.index == ctx.presetShown();
        return false;
    }
    const Item* current() const { return selected >= 0 && selected < (int) shown.size() ? &items[(size_t) shown[(size_t) selected]] : nullptr; }
    NeoBeatProcessor::Rating ratingOf (const Item& it) const { auto f = ratings.find (it.key); return f == ratings.end() ? NeoBeatProcessor::Rating() : f->second; }
    void setRating (const Item& it, int stars, int fav)
    {
        ratings = NeoBeatProcessor::loadRatings();                  // (another NeoBeat may have rated others meanwhile)
        auto& r = ratings[it.key];
        if (stars >= 0) r.stars = r.stars == stars ? 0 : stars;     // the same star again takes the rating off
        if (fav >= 0) r.favourite = fav != 0;
        NeoBeatProcessor::saveRatings (ratings);
        list.repaint();
    }
    // shared tags count one each, the same genre one more
    int similarScore (const Item& it) const
    {
        const Item* base = nullptr;
        for (const auto& x : items) if (x.key == similarKey) base = &x;
        if (base == nullptr || it.key == similarKey) return 0;
        int n = 0;
        for (const auto& t : it.tags) if (base->tags.contains (t, true)) ++n;
        if (it.genre.isNotEmpty() && it.genre == base->genre) ++n;
        return n;
    }
    void showSimilar()
    {
        auto* it = current();
        if (it == nullptr) return;
        similarTo = it->name; similarKey = it->key;
        selected = -1;
        filter();
    }
    void saveTags()
    {
        auto* itp = current();
        if (itp == nullptr || itp->kind != Item::File) return;
        NeoBeatProcessor::PresetInfo info;
        info.name = itp->name;
        info.notes = notesEd.getText();
        if (renaming >= 0)
        {   // Rename (the row's menu) borrowed the tags box for the new name
            info.name = tagsEd.getText().trim();
            info.tags = itp->tags; info.notes = itp->notes;
            renaming = -1; editTags.setButtonText ("KEEP TAGS AND NOTES");
            if (info.name.isEmpty()) { refreshInfo(); return; }
        }
        else
        {
            info.tags = juce::StringArray::fromTokens (tagsEd.getText().replace ("#", " "), " ,", "");
            info.tags.removeEmptyStrings(); info.tags.removeDuplicates (true);
        }
        juce::File f = itp->file;
        juce::String err;
        if (! ctx.proc.editPresetInfo (f, info, err)) { ctx.notify ("browser", "COULD NOT SAVE THE TAGS", err); return; }
        infoCache.erase (itp->file.getFullPathName());
        const auto key = f.getFileName();
        scan(); filter();
        for (int i = 0; i < (int) shown.size(); ++i) if (items[(size_t) shown[(size_t) i]].key == key) selected = i;
        refreshInfo(); repaint();
    }
    void refreshInfo()
    {
        if (mode != Mode::Full) return;
        auto* it = current();
        const bool file = it != nullptr && it->kind == Item::File;
        const bool layerable = it != nullptr && it->type != "pattern" ? true : (it != nullptr && it->kind == Item::StockPattern);
        loadBtn.setEnabled (it != nullptr);
        asLayer.setEnabled (layerable && it->kind != Item::MinePattern && (int) ctx.P().drums.size() < nb::kMaxDrums - 1);
        inPlace.setEnabled (layerable && it->kind != Item::MinePattern);
        similar.setEnabled (it != nullptr);
        showFile.setEnabled (file);
        editTags.setEnabled (file); tagsEd.setEnabled (file); notesEd.setEnabled (file);
        tagsEd.setText (file ? "#" + it->tags.joinIntoString (" #") : juce::String(), false);
        if (file && it->tags.isEmpty()) tagsEd.clear();
        notesEd.setText (file ? it->notes : juce::String(), false);
        const int open = nb::drumsIndex (ctx.layer);
        inPlace.setButtonText (open > 0 ? "In place of Drums " + juce::String (open + 1) : juce::String ("In place of Drums"));
    }
    void scrollTo (int row)
    {
        if (row < 0) return;
        const int h = rowH(), y = row * h;
        if (y < view.getViewPositionY()) view.setViewPosition (0, y);
        else if (y + h > view.getViewPositionY() + view.getHeight()) view.setViewPosition (0, y + h - view.getHeight());
    }
    // a file's details, read once and kept while the file is unchanged
    bool infoOf (const juce::File& f, NeoBeatProcessor::PresetInfo& info)
    {
        const auto key = f.getFullPathName();
        const auto t = f.getLastModificationTime();
        if (auto c = infoCache.find (key); c != infoCache.end() && c->second.first == t) { info = c->second.second; return true; }
        if (! NeoBeatProcessor::readPresetInfo (f, info)) return false;
        infoCache[key] = { t, info };
        return true;
    }

    // This row is tried once it has been rested on for so long. The time is measured here as well: on a computer that is very busy a timer
    // can come early (it counts the time that its own thread was held up), and the rows a pointer only passes over were heard.
    void tryAfter (int row, int ms) { pendingRow = row; restFor = ms; restFrom = juce::Time::getMillisecondCounter(); startTimer (ms); }
    void timerCallback() override
    {
        stopTimer();
        if (const int rested = (int) (juce::Time::getMillisecondCounter() - restFrom); rested < restFor - 5) { startTimer (restFor - rested); return; }
        // still on the same row: it is heard. Moved on meanwhile, or the list has gone: nothing (only the last row rested on loads)
        if (inView() && pendingRow >= 0 && (pendingRow == list.hover || pendingRow == selected)) audition (pendingRow);
        pendingRow = -1;
    }

    // ---------------------------------------------------------------- the rows
    struct List final : public juce::Component
    {
        PresetBrowser* owner = nullptr;
        int hover = -1;
        static juce::Rectangle<int> starRect (const juce::Rectangle<int>& row, int k) { return { row.getRight() - 110 + k * 14, row.getCentreY() - 6, 12, 12 }; }
        static juce::Rectangle<int> favRect (const juce::Rectangle<int>& row) { return { row.getRight() - 28, row.getCentreY() - 7, 14, 14 }; }
        juce::Rectangle<int> rowRect (int i) const { const int h = owner->rowH(); return { 4, i * h, getWidth() - 8, h - (owner->start ? 0 : 2) }; }
        void paint (juce::Graphics& g) override
        {
            const auto& o = *owner; const int h = o.rowH();
            glass::on (o.start ? glass::On::Glass : glass::On::Page);
            const auto clip = g.getClipBounds();
            for (int i = std::max (0, clip.getY() / h); i < (int) o.shown.size() && i * h < clip.getBottom(); ++i)
            {
                const auto& it = o.items[(size_t) o.shown[(size_t) i]];
                const auto r = rowRect (i); const bool on = i == o.selected || i == hover;
                if (on) { g.setColour (glass::veil (i == o.selected ? 0.13f : 0.07f)); g.fillRoundedRectangle (r.toFloat(), (float) r.getHeight() * 0.5f); }
                if (i == o.auditioned) { g.setColour (glass::tint (nb::kLayerDrums)); g.fillEllipse ((float) r.getX() + 6.0f, (float) r.getCentreY() - 3.0f, 6.0f, 6.0f); }
                if (o.start)
                {   // the start screen's list, over the lanes: each column begins just after one of the board's gold pads
                    auto column = [&] (int x, int w) { return juce::Rectangle<int> (r.getX() + x, r.getY(), w, r.getHeight()); };
                    const auto name = it.kind == Item::StockPattern ? juce::String (nb::patternPreset (it.index).name) : it.name.replace ("MINE | ", ""); const int in = i == o.auditioned ? 18 : 6;
                    g.setFont (glass::sans (13.5f)); g.setColour (glass::ink (0)); g.drawText (name, column (in, 154 - in), juce::Justification::centredLeft, true);
                    g.setColour (glass::ink (1)); const auto kind = it.type == "pattern" ? it.genre : it.type == "kit" ? juce::String ("A kit") : it.type == "layer" ? juce::String ("A layer") : it.genre.isNotEmpty() ? it.genre : juce::String ("A preset");
                    g.drawText (kind, column (171, 150), juce::Justification::centredLeft, true);
                    if (it.tempo > 0.0) g.drawText (juce::String (juce::roundToInt (it.tempo)) + " bpm", column (339, 72), juce::Justification::centredLeft, false);
                    juce::StringArray more; if (! it.stock) more.add ("yours"); for (const auto& t : it.tags) more.add ("#" + t);
                    for (int k = 0; k < std::min (5, more.size()); ++k) g.drawText (more[k], column (423 + 84 * k, 76), juce::Justification::centredLeft, true);
                    continue;
                }
                const auto col = it.type == "preset" ? glass::tint (nb::kLayerDrums) : it.type == "layer" ? glass::tint (nb::kLayerDrums2) : it.type == "kit" ? glass::tint (nb::kLayerMatrix) : glass::ink (2);
                g.setColour (col); g.fillRoundedRectangle ((float) r.getX() + 16.0f, (float) r.getY() + 7.0f, 3.0f, (float) r.getHeight() - 14.0f, 1.5f);
                g.setColour (glass::ink (on ? 0 : 1)); g.setFont (glass::sans (13.5f));
                const int nameW = r.getWidth() - 264;
                g.drawText (it.name, r.withTrimmedLeft (26).withWidth (nameW), juce::Justification::centredLeft, true);
                g.setColour (glass::ink (1)); g.setFont (glass::sans (12.0f));
                g.drawText (it.genre, r.withX (r.getX() + 26 + nameW).withWidth (86), juce::Justification::centredLeft, true);
                if (it.tempo > 0.0) g.drawText (juce::String (juce::roundToInt (it.tempo)), r.withX (r.getRight() - 148).withWidth (32), juce::Justification::centredRight, false);
                const auto rt = o.ratingOf (it);
                for (int k = 0; k < 5; ++k)
                {
                    const auto sr = starRect (r, k).toFloat();
                    g.setColour (k < rt.stars ? C::amber() : glass::veil (0.25f));
                    g.fillEllipse (sr.reduced (3.0f));
                }
                const auto fr = favRect (r).toFloat();
                juce::Path star; star.addStar (fr.getCentre(), 5, 3.0f, 7.0f, 0.0f);
                g.setColour (rt.favourite ? C::amber() : glass::veil (0.25f)); g.fillPath (star);
            }
            if (o.shown.empty())
            {
                g.setColour (glass::ink (1)); g.setFont (glass::sans (13.5f));
                g.drawText (o.start ? "No preset matches. Try a genre, like swingbeat." : "Nothing matches.", getLocalBounds().withHeight (40).withTrimmedLeft (o.start ? 6 : 0), o.start ? juce::Justification::topLeft : juce::Justification::centred, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = e.y / owner->rowH();
            if (h != hover) { hover = h; repaint(); }
            // rested on its name for a quarter of a second: heard. The stars and the favourite never audition
            const auto r = rowRect (h);
            const bool onName = owner->start || e.x < r.getRight() - 116;
            if (onName && h >= 0 && h < (int) owner->shown.size()) owner->tryAfter (h, 250);
            else { owner->stopTimer(); owner->pendingRow = -1; }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; owner->stopTimer(); owner->pendingRow = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = e.y / owner->rowH();
            if (i < 0 || i >= (int) owner->shown.size()) return;
            const auto& it = owner->items[(size_t) owner->shown[(size_t) i]];
            const auto r = rowRect (i);
            if (! owner->start) for (int k = 0; k < 5; ++k) if (starRect (r, k).expanded (1).contains (e.getPosition())) { owner->setRating (it, k + 1, -1); return; }
            if (! owner->start && favRect (r).expanded (2).contains (e.getPosition())) { owner->setRating (it, -1, owner->ratingOf (it).favourite ? 0 : 1); return; }
            owner->selected = i; owner->refreshInfo(); owner->repaint(); repaint();
            if (e.mods.isPopupMenu()) { owner->rowMenu (i); return; }
            if (e.getNumberOfClicks() > 1 || owner->mode == Mode::Patterns) owner->loadSelected (Target::Whole);
        }
    };

    void rowMenu (int row)
    {
        auto* itp = current();
        if (itp == nullptr) return;
        const Item it = *itp;
        juce::PopupMenu m;
        m.addItem (1, "Load");
        if (mode == Mode::Full && it.kind != Item::MinePattern) m.addItem (2, "Add as a new Drums layer", (int) ctx.P().drums.size() < nb::kMaxDrums - 1);
        m.addItem (3, ratingOf (it).favourite ? "Not a favourite" : "Favourite");
        if (it.kind == Item::File)
        {
            if (! start) m.addItem (4, "Rename...");
            m.addItem (5, kShowFile);
            m.addItem (6, kToBin);
        }
        juce::Component::SafePointer<PresetBrowser> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, it, row] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& b = *safe;
            if (r == 1) b.loadSelected (Target::Whole);
            if (r == 2) b.loadSelected (Target::NewLayer);
            if (r == 3) b.setRating (it, -1, b.ratingOf (it).favourite ? 0 : 1);
            if (r == 4) { b.renaming = row; b.tagsEd.setText (it.name, false); b.tagsEd.grabKeyboardFocus(); b.tagsEd.selectAll(); b.editTags.setButtonText ("RENAME"); }
            if (r == 5) it.file.revealToUser();
            if (r == 6) { b.restore(); it.file.moveToTrash(); NeoBeatProcessor::moveRating (it.key, {}); b.infoCache.erase (it.file.getFullPathName()); b.scan(); b.filter(); }
        });
    }

    int rowH() const { return start ? 22 : 26; }
    Ctx& ctx;
    Mode mode;
    bool start;                                  // the start screen's list
    juce::TextEditor search, tagsEd, notesEd;
    juce::Viewport view;
    List list;
    Keys keys;
    Segmented types, source, sort, tempo;
    Pill auditionOn { "AUDITION", true }, favOnly { "FAV", true }, lockKit { "LOCK KIT", true }, lockPattern { "LOCK PATTERN", true },
         genreBtn { "GENRE: ANY" }, closeBtn { "X" }, loadBtn { "LOAD" }, asLayer { "AS A NEW LAYER" }, inPlace { "In place of Drums" }, similar { "SIMILAR" }, editTags { "KEEP TAGS AND NOTES" }, showFile { juce::String (kShowFile).toUpperCase() };
    std::vector<Item> items;
    std::vector<int> shown;                      // indices into items, filtered and sorted
    std::vector<juce::String> genres;
    int genre = 0, selected = -1, auditioned = -1, pendingRow = -1, renaming = -1;
    juce::uint32 auditionUntil = 0, restFrom = 0; int restFor = 0;
    juce::String similarTo, similarKey;
    juce::Rectangle<int> infoArea, infoText;
    NeoBeatProcessor::Ratings ratings;
    std::map<juce::String, std::pair<juce::Time, NeoBeatProcessor::PresetInfo>> infoCache;
    std::unique_ptr<juce::XmlElement> snapshot;
    juce::String snapNjq, snapName;
};

std::unique_ptr<juce::Component> makeBrowser (Ctx& c, bool patternsOnly, bool closable)
{
    return std::make_unique<PresetBrowser> (c, patternsOnly ? PresetBrowser::Mode::Patterns : PresetBrowser::Mode::Full, closable);
}
void browserRestore (juce::Component* b) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->putBack(); }

// for the host test and the snapshots: what a person does, without a display that can take a menu
namespace test
{
int rows (juce::Component* b) { auto* p = dynamic_cast<PresetBrowser*> (b); return p != nullptr ? p->testRows() : -1; }
void find (juce::Component* b, const juce::String& text) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->testFind (text); }
void select (juce::Component* b, int row) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->testSelect (row); }
void tryRow (juce::Component* b, int row) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->testTry (row); }
void pick (juce::Component* b, int row, int target) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->testPick (row, target); }
int auditioned (juce::Component* b) { auto* p = dynamic_cast<PresetBrowser*> (b); return p != nullptr ? p->testAuditioned() : -2; }
juce::Component* list (juce::Component* b) { auto* p = dynamic_cast<PresetBrowser*> (b); return p != nullptr ? p->testList() : nullptr; }
juce::String rowName (juce::Component* b, int row) { auto* p = dynamic_cast<PresetBrowser*> (b); return p != nullptr ? p->testRowName (row) : juce::String(); }
void lock (juce::Component* b, bool kit, bool pattern) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->testLock (kit, pattern); }
}
void browserOpen (juce::Component* b) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->open(); }
void browserClose (juce::Component* b) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->closeRestoring(); }
void browserOnClose (juce::Component* b, std::function<void()> f) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->onClose = std::move (f); }
void browserSetOpener (juce::Component* b, juce::Component* opener) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->opener = opener; }
void browserOnLoaded (juce::Component* b, std::function<void()> f) { if (auto* p = dynamic_cast<PresetBrowser*> (b)) p->onLoaded = [f] (const PresetBrowser::Item&) { f(); }; }
} // namespace ui
