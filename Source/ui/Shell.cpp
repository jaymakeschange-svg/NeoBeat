// NeoBeat 3.1 — the shell: the five regions of the frame (top bar, layer panel, room, inspector, keyboard strip),
// the start screen over them, the windows and the overlays. The frame's own parts are in Frame.cpp.
#include "UI.h"

namespace ui
{
// ================================================================== header
// SAVE: a click saves at once; a right-click opens the other ways to save, and what the old FILE menu held.
// (A TextButton of its own, because a Pill cannot tell a right-click from a click.)
class SaveButton final : public juce::TextButton
{
public:
    SaveButton() : juce::TextButton ("SAVE") {}
    std::function<void()> onRightClick;
    void clicked (const juce::ModifierKeys& m) override
    {
        if (m.isPopupMenu()) { if (onRightClick) onRightClick(); }
        else juce::TextButton::clicked (m);
    }
};

class Header final : public juce::Component, public Part
{
public:
    explicit Header (Ctx& c) : ctx (c), master (c, "MASTER", -30.0f, 6.0f, 0.0f)
    {
        addAndMakeVisible (lcd);
        lcd.setInterceptsMouseClicks (false, false);      // the console is clicked through the header (mouseDown)
        for (auto* b : std::initializer_list<juce::Button*> { &home, &save, &undo, &redo, &toneButton }) addAndMakeVisible (b);
        home.onClick = [this] { ctx.home = true; if (ctx.refreshAll) ctx.refreshAll(); };
        home.setTooltip ("Back to the start screen: pick a function, or a preset");
        save.onClick = [this] { saveNow(); };
        save.onRightClick = [this] { saveMenu(); };
        save.setTooltip ("Save the preset as it is, every layer and its sounds, under the next free name. Then type a name and #tags beside it if you like. "
                         "Right-click: save a layer alone, the kit for Batchcut, open a file, import, export, MIDI out");
        undo.onClick = [this] { ctx.proc.undo (ctx.room); if (ctx.refreshAll) ctx.refreshAll(); };
        redo.onClick = [this] { ctx.proc.redo (ctx.room); if (ctx.refreshAll) ctx.refreshAll(); };
        toneButton.onClick = [this] { ctx.toneOpen = ! ctx.toneOpen; if (ctx.toneOpen) ctx.fsOpen = ctx.bdOpen = ctx.bandsOpen = false; if (ctx.refreshAll) ctx.refreshAll(); };
        toneButton.setTooltip ("TONE: the sound chain every sound passes through - Colour, the bus compressor, the transient designer, "
                               "the disperser and the mastering EQ");
        addAndMakeVisible (status);
        addAndMakeVisible (master);
        master.attach (ctx.proc.apvts.getParameter ("master"));
        master.toText = [] (float v) { return juce::String (v, 1) + " dB"; };
        master.setDest ("master");
        addAndMakeVisible (play);
        play.setClickingTogglesState (true);
        play.onClick = [this] { ctx.proc.setParam ("run", play.getToggleState() ? 1.0f : 0.0f); };
        play.setTooltip ("Standalone: run the sequencer without a host transport");
        // the name and tags of what was just saved, in place of the status line for a few seconds
        for (auto* e : { &nameEd, &tagsEd })
        {
            addChildComponent (e);
            e->setFont (font (12.5f));
            e->onReturnKey = [this] { renameSaved(); };
            e->onEscapeKey = [this] { savedUntil = 0; };
            e->onTextChange = [this] { savedUntil = juce::Time::getMillisecondCounter() + 8000; };
        }
        nameEd.setTooltip ("The name it was saved under. Type another and press Return to rename the file");
        tagsEd.setTextToShowWhenEmpty ("#tags", C::lcdDim());
        tagsEd.setTooltip ("Words to find it by in the browser, each with # or a space between. Return keeps them");
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        paintChassis (g, getLocalBounds().toFloat());
        g.setColour (juce::Colour (0xff7f8b85)); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
        auto brand = juce::Rectangle<float> (12, 10, 138, 52);
        paintPearl (g, brand, 14.0f);
        paintGem (g, { brand.getX() + 12, brand.getCentreY() - 5, 10, 10 });
        g.setFont (caps (16.0f)); g.setColour (C::text());
        g.drawText ("NEOBEAT", brand.toNearestInt().withTrimmedLeft (28).withTrimmedBottom (14), juce::Justification::centredLeft);
        paintLabel (g, "3.1 | NJS WORKSTATION", brand.toNearestInt().withTrimmedLeft (28).withTrimmedTop (30), juce::Justification::centredLeft, 6.0f);
        paintLabel (g, "THE PRESET | CLICK TO BROWSE", { 234, 0, 300, 12 }, juce::Justification::centredLeft, 6.5f, C::dim());
        paintLabel (g, "THIS ROOM", { 612, 4, 104, 12 }, juce::Justification::centred, 6.5f, C::dim());
        if (nameEd.isVisible())
            paintLabel (g, "SAVED AS | RETURN RENAMES                    #TAGS | RETURN KEEPS THEM", { nameEd.getX(), 4, 440, 12 }, juce::Justification::centredLeft, 6.5f, C::amber().darker (0.35f));
    }

    void resized() override
    {
        home.setBounds (160, 18, 66, 36);
        lcd.setBounds (234, 12, 300, 48);
        save.setBounds (542, 18, 62, 36);
        undo.setBounds (612, 18, 50, 36); redo.setBounds (666, 18, 50, 36);
        status.setBounds (728, 18, 360, 36);
        nameEd.setBounds (728, 22, 220, 30);
        tagsEd.setBounds (954, 22, 270, 30);
        toneButton.setBounds (1236, 18, 72, 36);
        master.setBounds (1316, 4, 64, 66);
        play.setBounds (1390, 16, 40, 40);
    }

    void refresh() override
    {
        toneButton.setToggleState (ctx.toneOpen, juce::dontSendNotification);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // the console opens the preset browser (fix 7: a window, not a dropdown)
        if (e.eventComponent == this && lcd.getBounds().contains (e.getPosition())) { ctx.browsing = true; if (ctx.refreshAll) ctx.refreshAll(); }
    }

    void tick() override
    {
        const int idx = ctx.proc.currentPreset.load();
        const auto mode = (int) ctx.proc.apvts.getRawParameterValue ("mode")->load();
        const juce::String m = mode == 0 ? (ctx.proc.hostSynced.load() ? "HOST PLAYING" : "HOST") : mode == 1 ? "KEY" : "PADS";
        const bool file = ctx.proc.currentNjq.isNotEmpty() || ctx.proc.presetName.isNotEmpty();
        lcd.set ((file ? juce::String ("NJQ") : juce::String (idx + 1).paddedLeft ('0', 3)) + "  " + shownName().toUpperCase(),
                 juce::String (ctx.proc.displayBpm.load(), 1) + " BPM | SWING " + juce::String (juce::roundToInt (ctx.proc.apvts.getRawParameterValue ("swing")->load() * 100)) + "% | " + m);
        // the name and tags strip stays while it is being typed in
        const bool editing = nameEd.hasKeyboardFocus (false) || tagsEd.hasKeyboardFocus (false);
        const bool strip = savedFile != juce::File() && (editing || juce::Time::getMillisecondCounter() < savedUntil);
        if (strip != nameEd.isVisible()) { nameEd.setVisible (strip); tagsEd.setVisible (strip); status.setVisible (! strip); repaint(); }
        auto& r = ctx.proc.renderer();
        const int fx = ctx.proc.workstation().activeUnits();
        if (ctx.litLever >= 0)      // a lever being touched: what it moves (step 5)
            status.set ("LEVER " + juce::String (ctx.litLever + 1) + " | " + juce::String (ctx.P().levers[(size_t) ctx.litLever].name).toUpperCase()
                            + " | " + leverValueText (ctx.proc.getParam ("lever" + juce::String (ctx.litLever + 1))),
                        leverLine (ctx.P(), ctx.litLever).toUpperCase());
        else if (ctx.proc.exporting()) status.set ("EXPORTING", juce::String (juce::roundToInt (ctx.proc.exportProgress() * 100.0f)) + " %");
        else if (r.busy()) status.set ("PREPARING " + juce::String (r.jobsDone()) + "/" + juce::String (r.jobsTotal()), juce::String (r.currentJob()).toUpperCase());
        else status.set ("LIVE", "VOICES " + juce::String (ctx.proc.workstation().kit().activeVoices() + ctx.proc.workstation().activePlayers()) + " | FX " + juce::String (fx));
        master.syncFromParam();
        play.setToggleState (ctx.proc.apvts.getRawParameterValue ("run")->load() > 0.5f, juce::dontSendNotification);
        play.setButtonText (play.getToggleState() ? "||" : ">");
        const bool cu = ctx.proc.canUndo (ctx.room), cr = ctx.proc.canRedo (ctx.room);
        undo.setEnabled (cu); redo.setEnabled (cr);
        undo.setTooltip (cu ? "Undo: " + ctx.proc.undoLabel (ctx.room) + "  (Ctrl+Z). Each room keeps its own history." : juce::String ("Nothing to undo in this room"));
        redo.setTooltip (cr ? "Redo: " + ctx.proc.redoLabel (ctx.room) + "  (Ctrl+Shift+Z)" : juce::String ("Nothing to redo in this room"));
    }

private:
    // what the console calls the preset: the name it was saved or opened under, else the stock pattern's
    juce::String shownName() const
    {
        if (ctx.proc.presetName.isNotEmpty()) return ctx.proc.presetName;
        if (ctx.proc.currentNjq.isNotEmpty()) return juce::File (ctx.proc.currentNjq).getFileNameWithoutExtension();
        return juce::String (nb::patternPreset (juce::jlimit (0, nb::numPatterns() - 1, ctx.proc.currentPreset.load())).name);
    }
    static juce::String layerWord (int l)
    {
        if (const int d = nb::drumsIndex (l); d >= 0) return d == 0 ? juce::String ("drums") : "drums" + juce::String (d + 1);
        if (l == nb::kLayerMatrix) return "matrixxxer";
        if (l == nb::kLayerGrid) return "layermax";
        if (const int s = nb::samplerIndex (l); s >= 0) return "sampler" + juce::String (s + 1);
        return {};
    }
    // the details a save starts with: the genre of the stock pattern under it, the tags NeoBeat can tell, and
    // the tags the loaded preset already had
    NeoBeatProcessor::PresetInfo startingInfo (const juce::String& name)
    {
        NeoBeatProcessor::PresetInfo info;
        info.name = name;
        const int idx = juce::jlimit (0, nb::numPatterns() - 1, ctx.proc.currentPreset.load());
        info.genre = juce::String (nb::patternPreset (idx).family);
        info.tags = ctx.proc.autoTags();
        if (ctx.proc.currentNjq.isNotEmpty())
        {
            NeoBeatProcessor::PresetInfo was;
            if (NeoBeatProcessor::readPresetInfo (juce::File (ctx.proc.currentNjq), was))
            {
                info.tags.addArray (was.tags); info.notes = was.notes;
                if (was.genre.isNotEmpty()) info.genre = was.genre;
            }
        }
        info.tags.removeDuplicates (true); info.tags.removeEmptyStrings();
        for (int l : shownLayers (ctx.P())) if (auto w = layerWord (l); w.isNotEmpty()) info.layers.add (w);
        return info;
    }

    // One click: saved at once under the next free name (nothing is overwritten), then the strip to rename and tag.
    void saveNow()
    {
        auto info = startingInfo (shownName());
        const auto f = ctx.proc.freePresetFile (info.name);
        info.name = f.getFileNameWithoutExtension();
        juce::String err;
        if (! ctx.proc.savePreset (f, info, err)) { ctx.noticesShown.removeString ("save"); ctx.notify ("save", "COULD NOT SAVE", err); return; }
        showSaved (f, info);
        ctx.commit();
    }
    void saveLayerNow (int drums)
    {
        auto info = startingInfo (shownName() + " Drums " + juce::String (drums + 1));
        info.type = "layer";
        const auto f = ctx.proc.freePresetFile (info.name);
        info.name = f.getFileNameWithoutExtension();
        juce::String err;
        if (! ctx.proc.saveLayer (f, drums, info, err)) { ctx.noticesShown.removeString ("save"); ctx.notify ("save", "COULD NOT SAVE", err); return; }
        showSaved (f, info);
    }
    void showSaved (const juce::File& f, const NeoBeatProcessor::PresetInfo& info)
    {
        savedFile = f; savedInfo = info;
        nameEd.setText (info.name, false);
        tagsEd.setText (info.tags.isEmpty() ? juce::String() : "#" + info.tags.joinIntoString (" #"), false);
        savedUntil = juce::Time::getMillisecondCounter() + 8000;
        tick();
        nameEd.grabKeyboardFocus(); nameEd.selectAll();
    }
    void renameSaved()
    {
        if (! savedFile.existsAsFile()) return;
        auto info = savedInfo;
        info.name = nameEd.getText().trim();
        info.tags = juce::StringArray::fromTokens (tagsEd.getText().replace ("#", " "), " ,", "");
        info.tags.removeEmptyStrings(); info.tags.removeDuplicates (true);
        juce::String err;
        if (! ctx.proc.editPresetInfo (savedFile, info, err)) { ctx.noticesShown.removeString ("save"); ctx.notify ("save", "COULD NOT RENAME", err); return; }
        savedInfo = info; savedInfo.name = savedFile.getFileNameWithoutExtension();
        nameEd.setText (savedInfo.name, false);
        savedUntil = juce::Time::getMillisecondCounter() + 1500;     // done: the status line comes back shortly
        unfocusAllComponents();
    }

    void saveAs()
    {
        const auto st2 = shared::Settings::load();
        const juce::String suggested = ctx.proc.freePresetFile (shownName() + " kit").getFileName();
        chooser = std::make_unique<juce::FileChooser> ("Save the kit for Batchcut and MidiJaQ (the first Drums layer, its kit and its four scenes)", st2.presets().getChildFile (suggested), "*.NJQ");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("NJQ");
            juce::String err;
            if (ctx.proc.saveNjq (f, f.getFileNameWithoutExtension(), err)) afterNjq (f); else { ctx.noticesShown.removeString ("njq"); ctx.notify ("njq", "COULD NOT SAVE", err); }
        });
    }
    void afterNjq (const juce::File& f)
    {
        if (shared::Settings::load().askDefault) { ctx.overlay = 4; ctx.overlayFile = f.getFullPathName(); }
        ctx.commit();
        if (ctx.refreshAll) ctx.refreshAll();
    }

    // Right-click SAVE: the other saves, then what the FILE button held (it went with fix 7).
    void saveMenu()
    {
        const auto st = shared::Settings::load();
        const int drums = nb::drumsIndex (ctx.layer);
        juce::PopupMenu m;
        m.addSectionHeader ("SAVE");
        m.addItem (1, "Save the preset (as a click does)");
        m.addItem (2, drums >= 0 ? "Save Drums " + juce::String (drums + 1) + " on its own, as a layer" : juce::String ("Save a Drums layer on its own (open one first)"), drums >= 0);
        m.addItem (3, "Save the kit for Batchcut and MidiJaQ, as .NJQ...");
        m.addItem (7, "Make this a default sequence...", ctx.proc.currentNjq.isNotEmpty());
        m.addItem (8, "Start with the stock pattern again", st.startupNjq.isNotEmpty());
        m.addSectionHeader ("FILES");
        m.addItem (9, "Open a .NJQ file...");
        m.addItem (6, "Preset folder: " + st.presets().getFullPathName() + " ...");
        m.addItem (10, "Import a folder of samples into the lanes...");
        m.addSectionHeader ("OUT");
        m.addItem (4, "Export the pattern as WAV and MIDI...");
        m.addItem (5, "MIDI out: NeoBeat as a sequencer...");
        juce::Component::SafePointer<Header> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&save), [safe, drums] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& h = *safe;
            auto& ctx = h.ctx;
            const auto st2 = shared::Settings::load();
            if (r == 1) h.saveNow();
            if (r == 2) h.saveLayerNow (drums);
            if (r == 3) h.saveAs();
            if (r == 9)
            {
                h.chooser = std::make_unique<juce::FileChooser> ("Open a preset or a kit", st2.presets(), "*.njq;*.NJQ");
                h.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (safe == nullptr || ! f.existsAsFile()) return;
                    juce::String err;
                    if (safe->ctx.proc.openPreset (f, NeoBeatProcessor::Apply::Preset, 0, err)) safe->afterNjq (f);
                    else { safe->ctx.noticesShown.removeString ("njq"); safe->ctx.notify ("njq", "COULD NOT LOAD", err); }
                });
            }
            if (r == 10)
            {
                h.chooser = std::make_unique<juce::FileChooser> ("A folder of samples", st2.importFolder.isNotEmpty() ? juce::File (st2.importFolder) : juce::File());
                h.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr || ! fc.getResult().isDirectory()) return;
                    safe->ctx.overlay = 3; safe->ctx.overlayFile = fc.getResult().getFullPathName();
                    if (safe->ctx.refreshAll) safe->ctx.refreshAll();
                });
            }
            if (r == 4 || r == 5) { ctx.overlay = r == 4 ? 1 : 2; if (ctx.refreshAll) ctx.refreshAll(); }
            if (r == 6)
            {
                h.chooser = std::make_unique<juce::FileChooser> ("The folder your presets and .NJQ kits live in (Batchcut saves there too)", st2.presets());
                h.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [] (const juce::FileChooser& fc)
                {
                    if (! fc.getResult().isDirectory()) return;
                    auto st3 = shared::Settings::load(); st3.presetFolder = fc.getResult().getFullPathName(); st3.save();
                });
            }
            if (r == 7) { ctx.overlay = 4; ctx.overlayFile = ctx.proc.currentNjq; if (ctx.refreshAll) ctx.refreshAll(); }
            if (r == 8) { auto st3 = shared::Settings::load(); st3.startupNjq.clear(); st3.save(); }
        });
    }

    Ctx& ctx;
    LcdBox lcd, status;
    Pill home { "HOME" }, undo { "UNDO" }, redo { "REDO" }, toneButton { "TONE" }, play;
    SaveButton save;
    Knob master;
    juce::TextEditor nameEd, tagsEd;
    juce::File savedFile;
    NeoBeatProcessor::PresetInfo savedInfo;
    juce::uint32 savedUntil = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ================================================================== mod dock
class Dock final : public juce::Component, public Part
{
public:
    explicit Dock (Ctx& c) : ctx (c), rate (c, "RATE", 0.0625f, 16.0f, 1.0f, true), envA (c, "ATTACK", 0.0005f, 1.0f, 0.004f, true),
                             envD (c, "DECAY", 0.01f, 4.0f, 0.35f, true), scope ({ "KIT", "LANE", "NODE" })
    {
        for (auto* k : { &rate, &envA, &envD }) addChildComponent (k);
        addChildComponent (shape); addChildComponent (sync); addChildComponent (scope);
        shape.addItemList ({ "SINE", "TRIANGLE", "SAW", "SQUARE", "DRAWN" }, 1);
        shape.onChange = [this] { if (auto* l = lfo()) { l->shape = shape.getSelectedId() - 1; ctx.changed (false); repaint(); } };
        sync.setButtonText ("SYNC"); sync.setClickingTogglesState (true);
        sync.onClick = [this] { if (auto* l = lfo()) { l->sync = sync.getToggleState(); ctx.changed (false); refresh(); } };
        scope.onSelect = [this] (int i)
        {
            if (auto* l = lfo()) l->scope = (nb::Scope) i;
            else if (ctx.dockSrc == nb::ModSrc::Random) ctx.P().mod.randScope = (nb::Scope) i;
            ctx.changed (false);
        };
        rate.onChange = [this] (float v)
        {
            if (auto* l = lfo()) { if (l->sync) l->beats = v; else l->hz = v; }
            else if (ctx.dockSrc == nb::ModSrc::Random) ctx.P().mod.randBeats = v;
            ctx.changed (false);
        };
        envA.onChange = [this] (float v) { ctx.P().mod.envA = v; ctx.changed (false); };
        envD.onChange = [this] (float v) { ctx.P().mod.envD = v; ctx.changed (false); };
        envA.toText = envD.toText = [] (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s"; };
        addAndMakeVisible (listAll); listAll.setButtonText ("LIST ALL");
        listAll.onClick = [this] { ctx.listOpen = ! ctx.listOpen; if (ctx.refreshAll) ctx.refreshAll(); };
        refresh();
    }

    nb::LfoSpec* lfo() { return ctx.dockSrc == nb::ModSrc::Lfo1 ? &ctx.P().mod.lfo1 : ctx.dockSrc == nb::ModSrc::Lfo2 ? &ctx.P().mod.lfo2 : nullptr; }

    // In the MOD room (step 3) the sources sit in rows of five, with the selected one's settings under them; the
    // old strip layout stays for a window wide and low enough.
    bool strip() const { return getWidth() >= 1200 && getHeight() < 200; }
    juce::Rectangle<int> tileRect (int i) const
    {
        if (strip()) return { 106 + i * 92, 10, 86, getHeight() - 20 };
        const int cols = 5, w = (getWidth() - 28 - (cols - 1) * 8) / cols;
        return { 14 + (i % cols) * (w + 8), 110 + (i / cols) * 128, w, 120 };
    }
    juce::Rectangle<int> editorArea() const { return strip() ? juce::Rectangle<int> { 1032, 6, 286, getHeight() - 12 } : juce::Rectangle<int> { 14, 382, std::min (520, getWidth() - 140), 130 }; }
    // Under the editor (step 5): where the selected source goes, each with its depth, and the eight levers.
    juce::Rectangle<int> routesArea() const { const int top = editorArea().getBottom() + 16; return { 14, top, (getWidth() - 28) / 2 - 10, getHeight() - top - 10 }; }
    juce::Rectangle<int> leversArea() const { const auto r = routesArea(); return { r.getRight() + 20, r.getY(), getWidth() - 14 - r.getRight() - 20, r.getHeight() }; }
    static constexpr int kRowH = 26;
    int rowsThatFit() const { return std::max (0, (routesArea().getHeight() - 18) / kRowH); }

    void refresh() override
    {
        auto* l = lfo();
        const auto src = ctx.dockSrc;
        const bool isRand = src == nb::ModSrc::Random, isEnv = src == nb::ModSrc::Env1;
        shape.setVisible (l != nullptr); sync.setVisible (l != nullptr); scope.setVisible (l != nullptr || isRand);
        rate.setVisible (l != nullptr || isRand); envA.setVisible (isEnv); envD.setVisible (isEnv);
        if (l != nullptr)
        {
            shape.setSelectedId (l->shape + 1, juce::dontSendNotification);
            sync.setToggleState (l->sync, juce::dontSendNotification);
            scope.setSelected ((int) l->scope);
            if (l->sync) { rate.setRange (0.0625f, 16.0f, true); rate.setValue (l->beats); rate.toText = [] (float v) { return v >= 1.0f ? juce::String (v, v < 4 ? 2 : 0) + " beats" : "1/" + juce::String (juce::roundToInt (4.0f / v)); }; }
            else { rate.setRange (0.02f, 20.0f, true); rate.setValue (l->hz); rate.toText = [] (float v) { return juce::String (v, 2) + " Hz"; }; }
            rate.setDest ({});
        }
        if (isRand) { rate.setRange (0.0625f, 4.0f, true); rate.setValue (ctx.P().mod.randBeats); scope.setSelected ((int) ctx.P().mod.randScope); }
        if (isEnv) { envA.setValue (ctx.P().mod.envA); envD.setValue (ctx.P().mod.envD); }
        listAll.setToggleState (ctx.listOpen, juce::dontSendNotification);
        buildRows();
        resized();
        repaint();
    }

    // One row per route from the selected source: its depth to drag and X to take it off. Rebuilt on refresh,
    // never while a depth is being dragged (dragging calls changed (false), which refreshes nothing).
    void buildRows()
    {
        depthS.clear(); removeP.clear(); rowRoute.clear();
        if (strip()) return;
        if (ctx.modLever >= 0)
        {   // a lever picked in the list beside: what it moves, each with how far at the top
            const auto& ts = ctx.P().levers[(size_t) ctx.modLever].targets;
            const auto col = C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + ctx.modLever));
            for (size_t i = 0; i < ts.size(); ++i)
            {
                rowRoute.push_back (i);
                auto* sl = depthS.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
                sl->setRange (-100.0, 100.0, 1.0); sl->setValue (ts[i].depth * 100.0, juce::dontSendNotification);
                sl->setDoubleClickReturnValue (true, 50.0);
                sl->setColour (juce::Slider::trackColourId, col);
                sl->setTooltip ("How far the lever moves it at the top (as far the other way at the bottom). Left of the middle turns it around. Double-click for 50 %.");
                const int l = ctx.modLever;
                sl->onValueChange = [this, l, i, sl] { auto& t = ctx.P().levers[(size_t) l].targets; if (i < t.size()) { t[i].depth = (float) sl->getValue() / 100.0f; ctx.changed (false); repaint(); } };
                addAndMakeVisible (sl);
                auto* x = removeP.add (new Pill ("X"));
                x->setTooltip ("Take it off this lever");
                x->onClick = [this, l, i] { auto& t = ctx.P().levers[(size_t) l].targets; if (i < t.size()) { t.erase (t.begin() + (long) i); ctx.changed(); } };
                addAndMakeVisible (x);
            }
            return;
        }
        const auto& rs = ctx.P().mod.routes;
        for (size_t i = 0; i < rs.size(); ++i)
        {
            if (rs[i].src != ctx.dockSrc) continue;
            rowRoute.push_back (i);
            auto* sl = depthS.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
            sl->setRange (-100.0, 100.0, 1.0); sl->setValue (rs[i].depth * 100.0, juce::dontSendNotification);
            sl->setDoubleClickReturnValue (true, 0.0);
            sl->setColour (juce::Slider::trackColourId, C::mod (rs[i].src));
            sl->setTooltip ("How far the source moves it. Left of the middle moves it the other way. Double-click for none.");
            sl->onValueChange = [this, i, sl] { auto& r2 = ctx.P().mod.routes; if (i < r2.size()) { r2[i].depth = (float) sl->getValue() / 100.0f; ctx.changed (false); repaint(); } };
            addAndMakeVisible (sl);
            auto* x = removeP.add (new Pill ("X"));
            x->setTooltip ("Take this source off that knob");
            x->onClick = [this, i] { auto& r2 = ctx.P().mod.routes; if (i < r2.size()) { r2.erase (r2.begin() + (long) i); ctx.changed(); } };
            addAndMakeVisible (x);
        }
    }

    void resized() override
    {
        auto e = editorArea();
        auto top = e.removeFromTop (28);
        shape.setBounds (top.removeFromLeft (110).reduced (0, 2));
        sync.setBounds (top.removeFromLeft (64).reduced (3, 2));
        scope.setBounds (top.reduced (0, 1));
        auto row = e.withTrimmedTop (4);
        rate.setBounds (row.removeFromLeft (76));
        envA.setBounds (e.withWidth (76).withTrimmedTop (-28));
        envD.setBounds (e.withWidth (76).withX (e.getX() + 80).withTrimmedTop (-28));
        listAll.setBounds (strip() ? juce::Rectangle<int> (getWidth() - 84, getHeight() / 2 - 16, 74, 32) : juce::Rectangle<int> (getWidth() - 110, 382, 96, 32));
        const auto ra = routesArea();
        for (int i = 0; i < depthS.size(); ++i)
        {
            const int y = ra.getY() + 18 + i * kRowH;
            const bool fits = i < rowsThatFit();
            depthS[i]->setBounds (ra.getRight() - 150, y + 2, 112, kRowH - 4);
            removeP[i]->setBounds (ra.getRight() - 32, y + 2, 30, kRowH - 4);
            depthS[i]->setVisible (fits); removeP[i]->setVisible (fits);
        }
    }

    void paint (juce::Graphics& g) override
    {
        paintPlate (g, getLocalBounds().toFloat());
        paintLabel (g, strip() ? "MOD DOCK" : "MOD | WHAT MOVES THE KNOBS", { 14, 14, 300, 12 }, juce::Justification::centredLeft, 8.0f);
        g.setColour (C::dim()); g.setFont (font (10.5f));
        if (strip()) g.drawFittedText ("Drag a source onto any knob. Right-click a knob to remove.", juce::Rectangle<int> (14, 30, 86, 70), juce::Justification::topLeft, 5);
        else g.drawFittedText ("Drag a source onto a knob in the inspector to move it. Click a source to set it up below; right-click a knob to take a source off it. "
                               "LIST ALL shows every route.", juce::Rectangle<int> (14, 34, getWidth() - 28, 60), juce::Justification::topLeft, 3);
        auto& m = ctx.P().mod;
        for (int i = 0; i < nb::kDockSources; ++i)
        {
            const auto s = (nb::ModSrc) i;
            auto r = tileRect (i).toFloat();
            const bool sel = s == ctx.dockSrc && ctx.modLever < 0;      // a lever picked below is what the rows show
            paintPearl (g, r, 12.0f, sel);
            if (sel) { g.setColour (C::mod (s)); g.drawRoundedRectangle (r.expanded (1.0f), 13.0f, 2.0f); }
            g.setColour (C::mod (s)); g.fillEllipse (r.getX() + 8, r.getY() + 9, 8, 8);
            paintLabel (g, nb::modSrcName (s), juce::Rectangle<int> ((int) r.getX() + 20, (int) r.getY() + 6, (int) r.getWidth() - 22, 14), juce::Justification::centredLeft, 6.5f);
            // its shape
            auto sh = r.reduced (8).withTrimmedTop (16).withTrimmedBottom (26);
            juce::Path p;
            for (int k = 0; k <= 40; ++k)
            {
                const float t = k / 40.0f;
                float y = 0.0f;
                switch (s)
                {
                    case nb::ModSrc::Lfo1: y = nb::lfoShape (m.lfo1.shape, t * 2.0, m.table); break;
                    case nb::ModSrc::Lfo2: y = nb::lfoShape (m.lfo2.shape, t, m.table); break;
                    case nb::ModSrc::Env1: y = 2.0f * (t < 0.08f ? t / 0.08f : std::exp (-(t - 0.08f) * 5.0f)) - 1.0f; break;
                    case nb::ModSrc::Random: y = nb::hashUnit ((uint32_t) (t * 8) * 77u + 3u); break;
                    case nb::ModSrc::Velocity: y = 2.0f * t - 1.0f; break;
                    case nb::ModSrc::Key: y = 2.0f * (std::floor (t * 12) / 11.0f) - 1.0f; break;
                    case nb::ModSrc::Height: y = nb::hashUnit ((uint32_t) (t * 10) * 31u + 9u) * 0.8f; break;
                    case nb::ModSrc::Step: y = 2.0f * ((int) (t * 8) % 4) / 3.0f - 1.0f; break;
                    case nb::ModSrc::XyX: y = 2.0f * m.xyX - 1.0f; break;
                    default: y = 2.0f * m.xyY - 1.0f; break;
                }
                const float px = sh.getX() + t * sh.getWidth(), py = sh.getCentreY() - y * sh.getHeight() * 0.45f;
                if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            g.setColour (C::mod (s)); g.strokePath (p, juce::PathStrokeType (1.8f));
            int n = 0; for (const auto& r2 : m.routes) n += r2.src == s ? 1 : 0;
            g.setColour (C::dim()); g.setFont (font (10.0f));
            g.drawText (n == 0 ? juce::String ("not used") : juce::String (n) + (n == 1 ? " target" : " targets"), r.reduced (8, 4).removeFromBottom (14).toNearestInt(), juce::Justification::centredLeft);
        }
        // the editor of the selected source
        auto e = editorArea().toFloat();
        paintWell (g, e.expanded (4, 2), 10.0f);
        const auto s = ctx.dockSrc;
        if (s == nb::ModSrc::Lfo2)
        {
            tableRect = editorArea().withTrimmedTop (34).withTrimmedLeft (84).reduced (2);
            paintLcd (g, tableRect.toFloat(), 6.0f);
            juce::Path p;
            for (int k = 0; k < 64; ++k)
            {
                const float px = tableRect.getX() + (k + 0.5f) * tableRect.getWidth() / 64.0f, py = tableRect.getCentreY() - m.table[(size_t) k] * tableRect.getHeight() * 0.42f;
                if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            g.setColour (juce::Colour (0xffffd1f3)); g.strokePath (p, juce::PathStrokeType (2.0f));
            paintLabel (g, "DRAW", tableRect.reduced (4).removeFromTop (10), juce::Justification::topRight, 6.5f, C::lcdDim());
        }
        else tableRect = {};
        if (s == nb::ModSrc::XyX || s == nb::ModSrc::XyY)
        {
            xyRect = editorArea().reduced (6).withWidth (150);
            paintLcd (g, xyRect.toFloat(), 6.0f);
            const float px = xyRect.getX() + m.xyX * xyRect.getWidth(), py = xyRect.getBottom() - m.xyY * xyRect.getHeight();
            g.setColour (C::lcdText().withAlpha (0.3f)); g.drawHorizontalLine ((int) py, (float) xyRect.getX(), (float) xyRect.getRight()); g.drawVerticalLine ((int) px, (float) xyRect.getY(), (float) xyRect.getBottom());
            g.setColour (C::lcdText()); g.fillEllipse (px - 5, py - 5, 10, 10);
            g.setColour (C::dim()); g.setFont (font (11.0f));
            g.drawFittedText ("X " + juce::String (juce::roundToInt (m.xyX * 100)) + "  Y " + juce::String (juce::roundToInt (m.xyY * 100)) + "\nDrag the point while it plays.",
                              editorArea().withTrimmedLeft (160), juce::Justification::centredLeft, 3);
        }
        else xyRect = {};
        if (s == nb::ModSrc::Velocity || s == nb::ModSrc::Key || s == nb::ModSrc::Height || s == nb::ModSrc::Step)
        {
            const char* what[] = { "How hard each hit is (0 to 1).", "The key that played it, around C3 (-1 to 1).",
                                   "A node's height (0 to 1). Height already sets each node's main control; route it to reach a second knob.",
                                   "Where the hit sits in the main pattern (0 to 1)." };
            const int wi = s == nb::ModSrc::Velocity ? 0 : s == nb::ModSrc::Key ? 1 : s == nb::ModSrc::Height ? 2 : 3;
            g.setColour (C::text()); g.setFont (font (12.0f));
            g.drawFittedText (what[wi], editorArea().reduced (10), juce::Justification::centredLeft, 4);
        }
        if (s == nb::ModSrc::Env1)
        {
            g.setColour (C::dim()); g.setFont (font (11.0f));
            g.drawFittedText ("Restarts on every hit.", editorArea().withTrimmedLeft (166).reduced (6), juce::Justification::centredLeft, 3);
        }
        if (! strip()) paintRows (g);
    }

    void paintRows (juce::Graphics& g)
    {
        const auto ra = routesArea();
        const auto& rs = ctx.P().mod.routes;
        const bool lever = ctx.modLever >= 0;
        const auto& lv = ctx.P().levers[(size_t) std::max (0, ctx.modLever)];
        paintLabel (g, lever ? "WHERE LEVER " + juce::String (ctx.modLever + 1) + " | " + juce::String (lv.name).toUpperCase() + " GOES | AT THE TOP"
                             : "WHERE " + juce::String (nb::modSrcName (ctx.dockSrc)).toUpperCase() + " GOES | DEPTH", ra.withHeight (12), juce::Justification::centredLeft, 7.5f);
        if (rowRoute.empty())
        {
            g.setColour (C::dim()); g.setFont (font (11.0f));
            g.drawFittedText (lever ? "Nothing on it yet. Right-click a knob and choose Put on a lever." : "Nothing yet. Drag its tile onto a knob in the inspector.",
                              ra.withTrimmedTop (18).withHeight (36), juce::Justification::topLeft, 2);
        }
        const int shown = std::min ((int) rowRoute.size(), rowsThatFit());
        for (int i = 0; i < shown; ++i)
        {
            const size_t k = rowRoute[(size_t) i];
            const auto col = lever ? C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + ctx.modLever)) : C::mod (rs[k].src);
            const juce::String what = lever ? leverTargetText (lv.targets[k].dest) : destLabel (rs[k].dest);
            const float depth = lever ? lv.targets[k].depth : rs[k].depth;
            const int y = ra.getY() + 18 + i * kRowH;
            g.setColour (col); g.fillEllipse ((float) ra.getX() + 2.0f, (float) y + 9.0f, 7.0f, 7.0f);
            g.setColour (C::text()); g.setFont (font (11.5f));
            g.drawFittedText (what, ra.getX() + 14, y, ra.getWidth() - 214, kRowH, juce::Justification::centredLeft, 1, 0.8f);
            g.setColour (C::dim()); g.setFont (font (10.5f));
            const int q = juce::roundToInt (depth * 100.0f);
            g.drawText ((q > 0 ? "+" : "") + juce::String (q) + " %", ra.getRight() - 200, y, 46, kRowH, juce::Justification::centredRight);
        }
        if ((int) rowRoute.size() > shown)
        {
            g.setColour (C::dim()); g.setFont (font (10.5f));
            g.drawText (juce::String ((int) rowRoute.size() - shown) + " more in LIST ALL", ra.getX() + 14, ra.getY() + 18 + shown * kRowH, 200, 14, juce::Justification::centredLeft);
        }
        // the levers, read-only here: they are played on the keys strip and set up by right-clicking a knob
        const auto la = leversArea();
        paintLabel (g, "THE LEVERS | LEFT OF THE KEYS | CLICK ONE TO SET IT UP", la.withHeight (12), juce::Justification::centredLeft, 7.5f);
        const int lh = leverRowH();
        for (int l = 0; l < nb::kLevers; ++l)
        {
            const int y = la.getY() + 18 + l * lh;
            if (y + lh > la.getBottom() + 2) break;
            if (l == ctx.modLever) { g.setColour (C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + l)).withAlpha (0.18f)); g.fillRoundedRectangle (la.getX() - 4.0f, (float) y, la.getWidth() + 4.0f, (float) lh, 4.0f); }
            g.setColour (C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + l))); g.fillEllipse ((float) la.getX() + 2.0f, (float) y + lh * 0.5f - 3.5f, 7.0f, 7.0f);
            g.setColour (C::text()); g.setFont (font (10.5f, true));
            g.drawText (juce::String (l + 1) + " " + juce::String (ctx.P().levers[(size_t) l].name).toUpperCase(), la.getX() + 14, y, 86, lh, juce::Justification::centredLeft, true);
            g.setColour (C::dim()); g.setFont (font (10.5f));
            g.drawFittedText (leverLine (ctx.P(), l), la.getX() + 102, y, la.getWidth() - 102, lh, juce::Justification::centredLeft, 1, 0.75f);
        }
    }

    int leverRowH() const { return std::max (13, std::min (18, (leversArea().getHeight() - 18) / nb::kLevers)); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < nb::kDockSources; ++i)
            if (tileRect (i).contains (e.getPosition())) { ctx.dockSrc = (nb::ModSrc) i; ctx.modLever = -1; dragTile = i; refresh(); return; }
        if (! strip() && leversArea().contains (e.getPosition()))
        {
            const int l = (e.y - leversArea().getY() - 18) / leverRowH();
            if (l >= 0 && l < nb::kLevers) { ctx.modLever = ctx.modLever == l ? -1 : l; refresh(); return; }
        }
        dragTile = -1;
        drawTable (e);
        dragXY (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragTile >= 0 && e.getDistanceFromDragStart() > 6)
        {
            if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
            {
                juce::Image img (juce::Image::ARGB, 60, 26, true);
                juce::Graphics g (img);
                g.setColour (C::mod ((nb::ModSrc) dragTile)); g.fillRoundedRectangle (0, 0, 60, 26, 13);
                g.setColour (juce::Colours::white); g.setFont (caps (7.5f)); g.drawText (nb::modSrcName ((nb::ModSrc) dragTile), 0, 0, 60, 26, juce::Justification::centred);
                dc->startDragging ("mod:" + juce::String (dragTile), this, juce::ScaledImage (img), true);
            }
            dragTile = -1;
            return;
        }
        drawTable (e);
        dragXY (e);
    }

private:
    void drawTable (const juce::MouseEvent& e)
    {
        if (tableRect.isEmpty() || ! tableRect.contains (e.getPosition())) return;
        const int k = juce::jlimit (0, 63, (int) ((e.x - tableRect.getX()) * 64 / tableRect.getWidth()));
        const float v = juce::jlimit (-1.0f, 1.0f, (tableRect.getCentreY() - e.y) / (tableRect.getHeight() * 0.42f));
        auto& t = ctx.P().mod.table;
        t[(size_t) k] = v;
        if (k > 0) t[(size_t) k - 1] = 0.5f * (t[(size_t) k - 1] + v);
        ctx.changed (false); repaint();
    }
    void dragXY (const juce::MouseEvent& e)
    {
        if (xyRect.isEmpty() || ! xyRect.expanded (6).contains (e.getPosition())) return;
        ctx.P().mod.xyX = juce::jlimit (0.0f, 1.0f, (float) (e.x - xyRect.getX()) / xyRect.getWidth());
        ctx.P().mod.xyY = juce::jlimit (0.0f, 1.0f, (float) (xyRect.getBottom() - e.y) / xyRect.getHeight());
        ctx.changed (false); repaint();
    }
    Ctx& ctx;
    Knob rate, envA, envD;
    juce::ComboBox shape;
    Pill sync, listAll;
    Segmented scope;
    juce::Rectangle<int> tableRect, xyRect;
    int dragTile = -1;
    juce::OwnedArray<juce::Slider> depthS;
    juce::OwnedArray<Pill> removeP;
    std::vector<size_t> rowRoute;      // which route (or lever target) each row shows
};

// ================================================================== route list (LIST ALL)
class RouteList final : public juce::Component, public Part
{
public:
    explicit RouteList (Ctx& c) : ctx (c) { addAndMakeVisible (close); close.setButtonText ("CLOSE"); close.onClick = [this] { ctx.listOpen = false; if (ctx.refreshAll) ctx.refreshAll(); }; }

    void refresh() override
    {
        sliders.clear(); removes.clear();
        auto& rs = ctx.P().mod.routes;
        for (size_t i = 0; i < rs.size(); ++i)
        {
            auto* s = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
            s->setRange (-100.0, 100.0, 1.0); s->setValue (rs[i].depth * 100.0, juce::dontSendNotification);
            s->setColour (juce::Slider::trackColourId, C::mod (rs[i].src));
            s->onValueChange = [this, i, s] { auto& r2 = ctx.P().mod.routes; if (i < r2.size()) { r2[i].depth = (float) s->getValue() / 100.0f; ctx.changed (false); repaint(); } };
            addAndMakeVisible (s);
            auto* b = removes.add (new Pill ("X"));
            b->onClick = [this, i] { auto& r2 = ctx.P().mod.routes; if (i < r2.size()) { r2.erase (r2.begin() + (long) i); ctx.changed(); } };
            addAndMakeVisible (b);
        }
        resized(); repaint();
    }

    void resized() override
    {
        close.setBounds (getWidth() - 96, 12, 80, 30);
        for (int i = 0; i < sliders.size(); ++i)
        {
            const int y = 60 + i * 28;
            sliders[i]->setBounds (430, y, 300, 24);
            removes[i]->setBounds (744, y + 1, 30, 22);
            sliders[i]->setVisible (y < getHeight() - 30); removes[i]->setVisible (y < getHeight() - 30);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0x66000000));
        auto r = getLocalBounds().toFloat();
        paintPlate (g, r);
        paintLabel (g, "EVERY ROUTE | SOURCE TO DESTINATION | DEPTH", { 18, 18, 600, 16 }, juce::Justification::centredLeft, 9.0f);
        auto& rs = ctx.P().mod.routes;
        if (rs.empty())
        {
            g.setColour (C::dim()); g.setFont (font (14.0f));
            g.drawText ("No routes yet. Drag a source from the dock onto any knob.", getLocalBounds().withTrimmedTop (60).withHeight (40), juce::Justification::centred);
        }
        for (size_t i = 0; i < rs.size(); ++i)
        {
            const int y = 60 + (int) i * 28;
            if (y > getHeight() - 30) break;
            g.setColour (C::mod (rs[i].src)); g.fillEllipse (20, (float) y + 8, 9, 9);
            g.setColour (C::text()); g.setFont (font (13.0f, true));
            g.drawText (nb::modSrcName (rs[i].src), 36, y, 130, 24, juce::Justification::centredLeft);
            g.setFont (font (13.0f));
            g.drawText ("-> " + destLabel (rs[i].dest), 170, y, 250, 24, juce::Justification::centredLeft);
            g.drawText (juce::String (juce::roundToInt (rs[i].depth * 100)) + " %", 780, y, 60, 24, juce::Justification::centredRight);
        }
    }

private:
    Ctx& ctx;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<Pill> removes;
    Pill close;
};

std::unique_ptr<juce::Component> makeHeader (Ctx& c) { return std::make_unique<Header> (c); }
std::unique_ptr<juce::Component> makeDock (Ctx& c) { return std::make_unique<Dock> (c); }
std::unique_ptr<juce::Component> makeRouteList (Ctx& c) { return std::make_unique<RouteList> (c); }

// ================================================================== the shell
Shell::Shell (NeoBeatProcessor& p) : ctx (p)
{
    // NeoBeat's own values for the shared look, so merging the drawing code changes nothing on screen
    nsui::setSkin (nsui::lookFor (nsui::skins::chromePearlDeep()));
    look.apply();
    setLookAndFeel (&look);
    header = makeHeader (ctx); tree = makeLayerPanel (ctx); inspector = makeInspector (ctx); strip = makeKeyStrip (ctx); start = makeStartScreen (ctx);
    rooms[0] = makeKitRoom (ctx); rooms[1] = makeMatrixRoom (ctx); rooms[2] = makeGridRoom (ctx); rooms[3] = makeKeyMapRoom (ctx); rooms[4] = makeJackRoom (ctx);
    rooms[5] = makeFxRoom (ctx); rooms[6] = makeModRoom (ctx); rooms[7] = makeMixRoom (ctx); rooms[8] = makeStereoRoom (ctx);
    fsWindow = makeFrictionWindow (ctx); bdWindow = makeBounceWindow (ctx); bandsWindow = makeBandsWindow (ctx); toneWindow = makeToneWindow (ctx); routeList = makeRouteList (ctx);
    overlays[0] = makeExportPanel (ctx); overlays[1] = makeMidiPanel (ctx); overlays[2] = makeImportPanel (ctx); overlays[3] = makeDefaultPrompt (ctx); overlays[4] = makeNotice (ctx);
    for (auto* c : { header.get(), tree.get(), inspector.get(), strip.get() }) addAndMakeVisible (c);
    addChildComponent (unfold);
    unfold.onClick = [this] { ctx.inspectorFolded = false; refresh(); resized(); };
    unfold.setTooltip ("Bring the inspector back");
    for (auto& r : rooms) addChildComponent (r.get());
    for (auto* c : { fsWindow.get(), bdWindow.get(), bandsWindow.get(), toneWindow.get(), routeList.get() }) addChildComponent (c);
    for (auto& o : overlays) { addChildComponent (o.get()); if (auto* part = dynamic_cast<Part*> (o.get())) parts.push_back (part); }
    addMouseListener (this, true);       // every child's mouse-up ends a gesture
    setWantsKeyboardFocus (true);
    lateSeen = ctx.proc.lateHits();
    for (auto* c : { header.get(), tree.get(), inspector.get(), strip.get(), fsWindow.get(), bdWindow.get(), bandsWindow.get(), toneWindow.get(), routeList.get() })
        if (auto* part = dynamic_cast<Part*> (c)) parts.push_back (part);
    for (auto& r : rooms) if (auto* part = dynamic_cast<Part*> (r.get())) parts.push_back (part);
    // the console's preset window (fix 7), over the rooms and their windows
    browser = makeBrowser (ctx, false, true);
    addChildComponent (*browser);
    if (auto* part = dynamic_cast<Part*> (browser.get())) parts.push_back (part);
    browserOnClose (browser.get(), [this] { ctx.browsing = false; browser->setVisible (false); shownBrowser = false; if (ctx.refreshAll) ctx.refreshAll(); });
    addChildComponent (*start);                               // over everything but the overlays
    if (auto* part = dynamic_cast<Part*> (start.get())) parts.push_back (part);
    ctx.home = p.showStart.load();
    if (ctx.home) p.startFresh();
    ctx.layer = 0;
    ctx.refreshAll = [this] { triggerAsyncUpdate(); };
    ctx.refreshNow = [this] { cancelPendingUpdate(); refresh(); };
    setSize (1440, 900);
    refresh();
    startTimerHz (30);
}

Shell::~Shell()
{
    stopTimer();
    cancelPendingUpdate();
    removeMouseListener (this);
    juce::PopupMenu::dismissAllActiveMenus();   // their callbacks get 0 and touch nothing
    ctx.refreshAll = nullptr; ctx.refreshNow = nullptr;
    setLookAndFeel (nullptr);
}

void Shell::paint (juce::Graphics& g) { paintChassis (g, getLocalBounds().toFloat()); }

void Shell::resized()
{
    // the five regions; the inspector and the keyboard strip fold away, and the room takes their space
    const int top = 84, stripH = ctx.stripFolded ? 40 : 116, bottom = 900 - 16 - stripH - 12;
    const int roomW = ctx.inspectorFolded ? 1424 - 244 - 34 : 820;
    header->setBounds (0, 0, 1440, 72);
    tree->setBounds (16, top, 216, bottom - top);
    for (auto& r : rooms) r->setBounds (244, top, roomW, bottom - top);
    inspector->setBounds (1076, top, 348, bottom - top);
    inspector->setVisible (! ctx.inspectorFolded);
    unfold.setVisible (ctx.inspectorFolded);
    unfold.setBounds (1424 - 28, top, 28, 120);
    strip->setBounds (16, 900 - 16 - stripH, 1408, stripH);
    start->setBounds (getLocalBounds());
    fsWindow->setBounds (130, 60, 1180, 760);
    bdWindow->setBounds (130, 60, 1180, 760);
    bandsWindow->setBounds (70, 52, 1300, 836);      // the shared BANDS panel is laid out at 1280 x 736
    toneWindow->setBounds (16, 76, 1408, 330);
    routeList->setBounds (250, 120, 880, 560);
    browser->setBounds (150, 78, 1140, 756);
    overlays[0]->setBounds (390, 150, 660, 520);
    overlays[1]->setBounds (300, 96, 840, 700);
    overlays[2]->setBounds (390, 150, 660, 560);
    overlays[3]->setBounds (420, 250, 600, 300);
    overlays[4]->setBounds (420, 270, 600, 260);
}

bool Shell::keyPressed (const juce::KeyPress& k)
{
    const int code = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
    if (k.getModifiers().isCommandDown() && code == 'z')
    {
        if (k.getModifiers().isShiftDown()) ctx.proc.redo (ctx.room); else ctx.proc.undo (ctx.room);
        refresh();
        return true;
    }
    if (k.getModifiers().isCommandDown() && code == 'y') { ctx.proc.redo (ctx.room); refresh(); return true; }
    return false;
}

void Shell::mouseUp (const juce::MouseEvent&)
{
    // after the handlers that this mouse-up runs (and any change they make) are done
    juce::Component::SafePointer<Shell> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->ctx.commit(); safe->sinceCommit = 0; } });
}

void Shell::refresh()
{
    // the folds change the regions' sizes
    if (inspector->isVisible() == ctx.inspectorFolded || (strip->getHeight() == 40) != ctx.stripFolded) resized();
    start->setVisible (ctx.home);
    if (ctx.home) start->toFront (false);
    for (int i = 0; i < (int) rooms.size(); ++i) rooms[(size_t) i]->setVisible (i == ctx.room);
    fsWindow->setVisible (ctx.fsOpen);
    bdWindow->setVisible (ctx.bdOpen);
    bandsWindow->setVisible (ctx.bandsOpen);
    toneWindow->setVisible (ctx.toneOpen);
    routeList->setVisible (ctx.listOpen);
    if (ctx.fsOpen) fsWindow->toFront (false);
    if (ctx.bdOpen) bdWindow->toFront (false);
    if (ctx.bandsOpen) bandsWindow->toFront (false);
    if (ctx.toneOpen) toneWindow->toFront (false);
    if (ctx.listOpen) routeList->toFront (false);
    if (ctx.home) ctx.browsing = false;                  // the start screen has the browser in it already
    browser->setVisible (ctx.browsing);
    if (ctx.browsing) { browser->toFront (false); if (! shownBrowser) browserOpen (browser.get()); }
    shownBrowser = ctx.browsing;
    for (int i = 0; i < 4; ++i) { overlays[(size_t) i]->setVisible (ctx.overlay == i + 1); if (ctx.overlay == i + 1) overlays[(size_t) i]->toFront (false); }
    overlays[4]->setVisible (ctx.noticeText.isNotEmpty());
    if (ctx.noticeText.isNotEmpty()) overlays[4]->toFront (false);
    for (auto* p : parts) p->refresh();
}

void Shell::timerCallback()
{
    for (auto* p : parts) p->tick();
    // anything that changed without a mouse-up (a menu's choice, a key, a dropped file) still becomes an undo step
    if (++sinceCommit >= 15 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) { sinceCommit = 0; ctx.commit(); }
    // the one case a hit has to be late: say so, once
    const uint32_t late = ctx.proc.lateHits();
    if (late != lateSeen)
    {
        lateSeen = late;
        ctx.notify ("late", "ONE HIT NEEDED A SHORT BUFFER",
                    "A hit played by hand (a key, a click) went through a spectral effect before NeoBeat had a copy of that lane's sound ready, or through several spectral effects in a row. "
                    "Those effects need the sound 43 ms ahead, so that hit sounded late by up to that much per effect.\n\n"
                    "Hits the sequencer plays are never late (it sees them coming), and neither are hand-played hits through one spectral effect once the lane's sound is prepared, which takes a moment after you change it.");
    }
}
} // namespace ui
