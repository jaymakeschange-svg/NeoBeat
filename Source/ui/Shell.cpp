// NeoBeat 3.1 — the shell: the glass box itself, its lights, what stands along its top (tempo and swing, the preset's
// name, Undo to Save, the sound chain's chips, play), and which rooms, windows and overlays are up. The layers, the levers
// and keys, the start screen and the whole-preset rooms are in Frame.cpp.
#include "UI.h"
#include "Blocks.h"

namespace ui
{
// ================================================================== header
// SAVE: a click saves at once; a right-click opens the other ways to save, and what the old FILE menu held.
// (A TextButton of its own, because a Pill cannot tell a right-click from a click.)
class SaveButton final : public juce::TextButton
{
public:
    SaveButton() : juce::TextButton ("SAVE") {}
    // Not JUCE's own onClick: that is called for a right-click as well, after this. (Each look at the menu saved the preset once more.)
    std::function<void()> onSave, onRightClick;
    void clicked (const juce::ModifierKeys& m) override { if (auto& f = m.isPopupMenu() ? onRightClick : onSave) f(); }
};

DragText::DragText (Ctx& c) : ctx (c) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
void DragText::attach (juce::RangedAudioParameter* p)
{
    param = p; const auto r = p->getNormalisableRange(); lo = r.start; hi = r.end; def = p->convertFrom0to1 (p->getDefaultValue());
    get = [p] { return p->convertFrom0to1 (p->getValue()); };
    set = [p] (float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); };
}
void DragText::tick() { const auto t = text ? text() : juce::String(); if (t != shown) { shown = t; repaint(); } }
void DragText::paint (juce::Graphics& g)
{
    glass::stand (*this);
    g.setFont (glass::sans (size)); g.setColour (glass::ink (hot || held || strong ? 0 : 1));
    g.drawText (shown, getLocalBounds(), where, true);
}
void DragText::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; }
    if (! get || ! canDrag()) return;
    from = get(); held = true; if (param != nullptr) param->beginChangeGesture(); repaint();
}
void DragText::mouseDrag (const juce::MouseEvent& e)
{
    if (! held) return;
    set (juce::jlimit (lo, hi, from - (float) e.getDistanceFromDragStartY() * (hi - lo) / (e.mods.isShiftDown() ? 1600.0f : 320.0f))); tick();
}
void DragText::mouseUp (const juce::MouseEvent&) { if (held && param != nullptr) param->endChangeGesture(); held = false; repaint(); }
void DragText::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! set || ! canDrag()) return;
    if (param != nullptr) param->beginChangeGesture(); set (def); if (param != nullptr) param->endChangeGesture(); tick();
}
void DragText::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float up = nsr::wheelUp (w); if (! set || ! canDrag() || up == 0.0f) return;
    if (param != nullptr && ! held) param->beginChangeGesture(); set (juce::jlimit (lo, hi, get() + up * (hi - lo) * 0.05f)); if (param != nullptr && ! held) param->endChangeGesture(); tick();
}

class Header final : public juce::Component, public Part
{
    // the sign on the clear button at the right: a triangle, or two bars while it plays
    struct Play final : public juce::Component, public juce::SettableTooltipClient
    {
        bool on = false, over = false; std::function<void()> onClick;
        bool hitTest (int x, int y) override { return juce::Point<int> (x, y).getDistanceFrom (getLocalBounds().getCentre()) < getWidth() / 2; }
        void paint (juce::Graphics& g) override
        {
            glass::stand (*this);
            const auto c = getLocalBounds().toFloat().getCentre().translated (1.3f, -1.5f); const bool dark = glass::darkInk() && glass::choice().day;
            juce::Path p;
            if (on) { p.addRectangle (c.x - 7.0f, c.y - 8.0f, 4.5f, 16.0f); p.addRectangle (c.x + 2.5f, c.y - 8.0f, 4.5f, 16.0f); }
            else p.addTriangle (c.x - 5.5f, c.y - 9.5f, c.x + 9.0f, c.y, c.x - 5.5f, c.y + 9.5f);
            g.setColour ((dark ? juce::Colour (0xff0a100e) : juce::Colour (0xfffafffc)).withAlpha (over ? 1.0f : .88f)); g.fillPath (p);
        }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    };
    // the preset's name: a click opens the browser
    struct Title final : public juce::Component, public juce::SettableTooltipClient
    {
        juce::String name; std::function<void()> onClick; bool over = false;
        Title() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            glass::stand (*this);
            auto f = glass::display (25.0f, true); const float w = nsui::textW (f, name), room = (float) getWidth();
            if (w > room) f = glass::display (std::max (17.0f, 25.0f * room / w), true);
            g.setFont (f); g.setColour (glass::ink (0)); g.drawText (name, getLocalBounds(), juce::Justification::centredLeft, true);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); }
    };

public:
    explicit Header (Ctx& c) : ctx (c), tempo (c), swing (c), master (c)
    {
        for (auto* b : std::initializer_list<juce::Button*> { &home, &undo, &redo, &toneButton, &skins, &save }) { addAndMakeVisible (b); glass::bare (*b); }
        save.getProperties().set ("strong", true);
        home.onClick = [this] { ctx.home = true; if (ctx.refreshAll) ctx.refreshAll(); };
        home.setTooltip ("Back to the start screen: pick a function, or a preset");
        save.onSave = [this] { saveNow(); };
        save.onRightClick = [this] { saveMenu(); };
        save.setTooltip ("Save the preset as it is, every layer and its sounds, under the next free name. Then type a name and #tags beside it if you like. "
                         "Right-click: save a layer alone, the kit for Batchcut, open a file, import, export, MIDI out");
        undo.onClick = [this] { ctx.proc.undo (ctx.room); if (ctx.refreshAll) ctx.refreshAll(); };
        redo.onClick = [this] { ctx.proc.redo (ctx.room); if (ctx.refreshAll) ctx.refreshAll(); };
        toneButton.onClick = [this] { openTone (! ctx.toneOpen); };
        toneButton.setTooltip ("Tone: the sound chain every sound passes through. Colour, the bus compressor, the transient designer, "
                               "the disperser and the mastering EQ. The chips at the top open it too");
        skins.onClick = [this] { ctx.skins = ! ctx.skins; if (ctx.refreshAll) ctx.refreshAll(); };
        skins.setTooltip ("The glass: night or day, how clear it is, and its colour");
        addAndMakeVisible (title);
        title.onClick = [this] { ctx.browsing = true; if (ctx.refreshAll) ctx.refreshAll(); };
        title.setTooltip ("The preset. Click to browse them all");
        for (auto* d : { &tempo, &swing, &master }) addAndMakeVisible (d);
        tempo.attach (ctx.proc.apvts.getParameter ("tempo"));
        tempo.text = [this] { const double b = ctx.proc.displayBpm.load(); return juce::String (b, std::abs (b - std::round (b)) < 0.05 ? 0 : 1) + " bpm"; };
        tempo.setTooltip (here ("The tempo. Ableton's while NeoBeat runs in it; on its own, drag up or down"));
        swing.attach (ctx.proc.apvts.getParameter ("swing"));
        swing.text = [this] { return "swing " + juce::String (juce::roundToInt (ctx.proc.getParam ("swing") * 100.0f)) + "%"; };
        swing.setTooltip ("How late every second step plays: 50% is straight. Drag up or down, double-click for the usual 64%");
        master.attach (ctx.proc.apvts.getParameter ("master"));
        master.text = [this] { return "Master " + juce::String (ctx.proc.getParam ("master"), 1) + " dB"; };
        master.where = juce::Justification::centredRight;
        master.setTooltip ("The volume of everything, after the sound chain's EQ and before the peak control. Drag up or down, double-click for 0 dB");
        addAndMakeVisible (play);
        play.onClick = [this] { ctx.proc.setParam ("run", ctx.proc.getParam ("run") > 0.5f ? 0.0f : 1.0f); tick(); };
        play.setTooltip (here ("Play NeoBeat's sequences without Ableton's transport, or stop them"));
        // the name and tags of what was just saved, in place of the preset's name for a few seconds
        for (auto* e : { &nameEd, &tagsEd })
        {
            addChildComponent (e);
            e->setFont (glass::sans (14.0f)); e->setIndents (12, 5);
            e->onReturnKey = [this] { renameSaved(); };
            e->onEscapeKey = [this] { savedUntil = 0; unfocusAllComponents(); };
            e->onTextChange = [this] { savedUntil = juce::Time::getMillisecondCounter() + 8000; };
        }
        nameEd.setTooltip ("The name it was saved under. Type another and press Return to rename the file");
        tagsEd.setTooltip ("Words to find it by in the browser, each with # or a space between. Return keeps them");
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        glass::on (glass::On::Glass);
        g.setFont (glass::sans (12.0f));
        if (note.isNotEmpty()) { g.setColour (glass::ink (1)); g.drawText (note, noteArea(), juce::Justification::centredLeft, true); }
        if (nameEd.isVisible())
        {
            g.setColour (glass::ink (1)); g.setFont (glass::sans (11.5f));
            g.drawText ("Saved. Return renames it", nameEd.getX() + 12, 2, 220, 14, juce::Justification::centredLeft);
            g.drawText ("#tags, Return keeps them", tagsEd.getX() + 12, 2, 220, 14, juce::Justification::centredLeft);
        }
        if (touched.isNotEmpty())
        {   // a lever being touched: what it moves (step 5)
            auto r = juce::Rectangle<int> (titleX, 12, titleW, 24); g.setColour (glass::ink (0)); g.setFont (glass::display (20.0f, true)); g.drawText (touched, r, juce::Justification::centredLeft, true);
            g.setColour (glass::ink (1)); g.setFont (glass::sans (13.0f)); g.drawText (moves, r.translated (0, 23).withHeight (18), juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        tempo.setBounds (23, 22, 66, 26);
        swing.setBounds (93, 22, 90, 26);
        // the buttons end where the gold pair comes up on its way to the chain
        int x = kRight; const auto f = glass::sans (13.0f);
        for (auto* b : std::initializer_list<juce::Button*> { &save, &skins, &toneButton, &redo, &undo, &home })
        {
            const int w = (int) std::ceil (nsui::textW (f, glass::say (b->getButtonText()))) + 16;
            b->setBounds (x - w, 19, w, 30); x -= w + 1;
        }
        titleX = 222; titleW = x - titleX - 6;
        title.setBounds (titleX, 16, titleW, 36); titleW = kRight - titleX;
        nameEd.setBounds (222, 18, 236, 30);
        tagsEd.setBounds (466, 18, 236, 30);
        master.setBounds (1130, 41, 131, 17);
        play.setBounds (1267, 8, 54, 54);
    }
    juce::Rectangle<int> noteArea() const { return { 223, 51, 490, 16 }; }          // under the preset's name

    void refresh() override
    {
        toneButton.setToggleState (ctx.toneOpen, juce::dontSendNotification);
        skins.setToggleState (ctx.skins, juce::dontSendNotification);
        tagsEd.setTextToShowWhenEmpty ("#tags", glass::ink (1));
        resized(); tick();
    }

    // the chips of the sound chain are clicked through the header
    static juce::Rectangle<int> chip (int i) { return { 818 + 57 * i - 44 - 24, 12, 48, 54 }; }
    int chipAt (juce::Point<int> p) const { for (int i = 0; i < 7; ++i) if (chip (i).contains (p)) return i; return -1; }
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (e.eventComponent == this && chipAt (e.getPosition()) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == this && chipAt (e.getPosition()) >= 0) openTone (! ctx.toneOpen); }

    void tick() override
    {
        const auto n = shownName(); if (n != title.name) { title.name = n; title.repaint(); }
        for (auto* d : { &tempo, &swing, &master }) d->tick();
        // the name and tags strip stays while it is being typed in, and goes as soon as that is over: Return, Escape or a click anywhere
        // else. (It lies over Home, Undo and Save, and stayed there for up to eight seconds.)
        const bool editing = nameEd.hasKeyboardFocus (false) || tagsEd.hasKeyboardFocus (false);
        if (wasEditing && ! editing) savedUntil = 0;
        wasEditing = editing;
        const bool strip = savedFile != juce::File() && (editing || juce::Time::getMillisecondCounter() < savedUntil), lever = ctx.litLever >= 0;
        const juce::String t = lever ? juce::String (ctx.P().levers[(size_t) ctx.litLever].name) + "  " + leverValueText (ctx.proc.getParam ("lever" + juce::String (ctx.litLever + 1))) : juce::String();
        if (strip != nameEd.isVisible() || t != touched)
        {
            touched = t; moves = lever ? leverLine (ctx.P(), ctx.litLever) : juce::String();
            nameEd.setVisible (strip); tagsEd.setVisible (strip);
            for (auto* c : std::initializer_list<juce::Component*> { &title, &home, &undo, &redo, &toneButton, &skins, &save }) c->setVisible (! strip && ! lever);
            repaint();
        }
        auto& r = ctx.proc.renderer();
        juce::String s;
        if (ctx.proc.exporting()) s = "Exporting, " + juce::String (juce::roundToInt (ctx.proc.exportProgress() * 100.0f)) + "%";
        else if (r.busy()) s = "Preparing " + juce::String (r.jobsDone()) + " of " + juce::String (r.jobsTotal()) + ": " + juce::String (r.currentJob());
        if (s != note) { note = s; repaint (noteArea()); }
        const bool on = ctx.proc.getParam ("run") > 0.5f || ctx.proc.hostSynced.load();
        if (on != play.on) { play.on = on; play.repaint(); }
        const bool cu = ctx.proc.canUndo (ctx.room), cr = ctx.proc.canRedo (ctx.room);
        undo.setEnabled (cu); redo.setEnabled (cr);
        undo.setTooltip (cu ? "Undo: " + ctx.proc.undoLabel (ctx.room) + "  (" + juce::String (kCtrl) + "+Z). Each room keeps its own history." : juce::String ("Nothing to undo in this room"));
        redo.setTooltip (cr ? "Redo: " + ctx.proc.redoLabel (ctx.room) + "  (" + juce::String (kCtrl) + "+Shift+Z)" : juce::String ("Nothing to redo in this room"));
    }

private:
    static constexpr int kRight = 712;
    void openTone (bool open) { if (open) ctx.shutWindows(); ctx.toneOpen = open; if (ctx.refreshAll) ctx.refreshAll(); }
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
        savedUntil = 0; unfocusAllComponents();                      // done: the new name stands at the top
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
            if (r == 4 || r == 5) { ctx.shutWindows(); ctx.overlay = r == 4 ? 1 : 2; if (ctx.refreshAll) ctx.refreshAll(); }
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
    Title title;
    Pill home { "HOME" }, undo { "UNDO" }, redo { "REDO" }, toneButton { "TONE" }, skins { "SKINS" };
    SaveButton save;
    DragText tempo, swing, master;
    Play play;
    int titleX = 0, titleW = 0;
    juce::String note, touched, moves;
    juce::TextEditor nameEd, tagsEd;
    juce::File savedFile;
    NeoBeatProcessor::PresetInfo savedInfo;
    juce::uint32 savedUntil = 0;
    bool wasEditing = false;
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

    // In the MOD room (step 3) the sources sit in rows of five, with the selected one's settings under them.
    juce::Rectangle<int> tileRect (int i) const
    {
        const int cols = 5, w = (getWidth() - 28 - (cols - 1) * 8) / cols;
        return { 14 + (i % cols) * (w + 8), 36 + (i / cols) * 92, w, 84 };
    }
    juce::Rectangle<int> editorArea() const { return { 14, 228, std::min (520, getWidth() - 140), 124 }; }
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
        listAll.setBounds (getWidth() - 110, editorArea().getY(), 96, 28);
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
        glass::on (glass::On::Page);
        g.setColour (C::dim()); g.setFont (font (12.0f));
        g.drawFittedText ("Drag a source onto a knob on the right to move it. Click one to set it up here; right-click a knob to take a source off it.", juce::Rectangle<int> (14, 8, getWidth() - 28, 20), juce::Justification::centredLeft, 1, 0.8f);
        auto& m = ctx.P().mod;
        for (int i = 0; i < nb::kDockSources; ++i)
        {
            const auto s = (nb::ModSrc) i;
            auto r = tileRect (i).toFloat();
            const bool sel = s == ctx.dockSrc && ctx.modLever < 0;      // a lever picked below is what the rows show
            paintPearl (g, r, 12.0f, sel);
            g.setColour (C::mod (s)); g.fillEllipse (r.getX() + 8, r.getY() + 9, 8, 8);
            paintLabel (g, nb::modSrcName (s), juce::Rectangle<int> ((int) r.getX() + 20, (int) r.getY() + 6, (int) r.getWidth() - 22, 14), juce::Justification::centredLeft, 6.5f);
            // its shape
            auto sh = r.reduced (10, 4).withTrimmedTop (18).withTrimmedBottom (18);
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
            g.setColour (C::mod (s)); g.strokePath (p, juce::PathStrokeType (2.0f));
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
        paintRows (g);
    }

    void paintRows (juce::Graphics& g)
    {
        const auto ra = routesArea();
        const auto& rs = ctx.P().mod.routes;
        const bool lever = ctx.modLever >= 0;
        const auto& lv = ctx.P().levers[(size_t) std::max (0, ctx.modLever)];
        g.setColour (C::label()); g.setFont (font (12.0f));
        g.drawText (lever ? "Where lever " + juce::String (ctx.modLever + 1) + ", " + juce::String (lv.name) + ", goes, and how far at the top"
                          : "Where " + juce::String (nb::modSrcName (ctx.dockSrc)) + " goes, and how far", ra.withHeight (16).translated (0, -3), juce::Justification::centredLeft, true);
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
            g.drawText (juce::String ((int) rowRoute.size() - shown) + " more in List all", ra.getX() + 14, ra.getY() + 18 + shown * kRowH, 200, 14, juce::Justification::centredLeft);
        }
        // the levers, read-only here: they are played on the keys strip and set up by right-clicking a knob
        const auto la = leversArea();
        g.setColour (C::label()); g.setFont (font (12.0f)); g.drawText ("The levers, left of the keys. Click one to set it up", la.withHeight (16).translated (0, -3), juce::Justification::centredLeft, true);
        const int lh = leverRowH();
        for (int l = 0; l < nb::kLevers; ++l)
        {
            const int y = la.getY() + 18 + l * lh;
            if (y + lh > la.getBottom() + 2) break;
            if (l == ctx.modLever) { g.setColour (C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + l)).withAlpha (0.18f)); g.fillRoundedRectangle (la.getX() - 4.0f, (float) y, la.getWidth() + 4.0f, (float) lh, 4.0f); }
            g.setColour (C::mod ((nb::ModSrc) ((int) nb::ModSrc::Lever1 + l))); g.fillEllipse ((float) la.getX() + 2.0f, (float) y + lh * 0.5f - 3.5f, 7.0f, 7.0f);
            g.setColour (C::text()); g.setFont (font (10.5f, true));
            g.drawText (juce::String (l + 1) + " " + juce::String (ctx.P().levers[(size_t) l].name), la.getX() + 14, y, 86, lh, juce::Justification::centredLeft, true);
            g.setColour (C::dim()); g.setFont (font (10.5f));
            g.drawFittedText (leverLine (ctx.P(), l), la.getX() + 102, y, la.getWidth() - 102, lh, juce::Justification::centredLeft, 1, 0.75f);
        }
    }

    int leverRowH() const { return std::max (13, std::min (18, (leversArea().getHeight() - 18) / nb::kLevers)); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < nb::kDockSources; ++i)
            if (tileRect (i).contains (e.getPosition())) { ctx.dockSrc = (nb::ModSrc) i; ctx.modLever = -1; dragTile = i; refresh(); return; }
        if (leversArea().contains (e.getPosition()))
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
        glass::on (glass::On::Page); glass::sheet (g, *this, getLocalBounds().toFloat().reduced (12.0f));
        paintLabel (g, "EVERY ROUTE | SOURCE TO DESTINATION | DEPTH", { 18, 18, 600, 16 }, juce::Justification::centredLeft, 9.0f);
        auto& rs = ctx.P().mod.routes;
        if (rs.empty())
        {
            g.setColour (C::dim()); g.setFont (font (14.0f));
            g.drawText ("No routes yet. Drag a source onto any knob.", getLocalBounds().withTrimmedTop (60).withHeight (40), juce::Justification::centred);
        }
        for (size_t i = 0; i < rs.size(); ++i)
        {
            const int y = 60 + (int) i * 28;
            if (y > getHeight() - 30) break;
            g.setColour (C::mod (rs[i].src)); g.fillEllipse (20, (float) y + 8, 9, 9);
            g.setColour (C::text()); g.setFont (font (13.0f, true));
            g.drawText (nb::modSrcName (rs[i].src), 36, y, 130, 24, juce::Justification::centredLeft);
            g.setFont (font (13.0f));
            g.drawText (destLabel (rs[i].dest), 170, y, 250, 24, juce::Justification::centredLeft);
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
// what is behind an open window, a little further away; clicks go through it to the instrument
struct Dim final : public juce::Component
{
    Dim() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { g.fillAll (glass::choice().day ? juce::Colour (0xffeef2f0).withAlpha (0.45f) : juce::Colour (0xff050706).withAlpha (0.5f)); }
};
Shell::Shell (NeoBeatProcessor& p) : ctx (p)
{
    shapes = std::make_unique<LaneShapes> (p); ctx.shapes = shapes.get();
    header = makeHeader (ctx); layers = makeLayerPanel (ctx); names = makeRoomNames (ctx); inspector = makeInspector (ctx); strip = makeKeyStrip (ctx); start = makeStartScreen (ctx); skins = makeSkins (ctx);
    rooms[0] = makeKitRoom (ctx); rooms[1] = makeMatrixRoom (ctx); rooms[2] = makeGridRoom (ctx); rooms[3] = makeKeyMapRoom (ctx); rooms[4] = makeJackRoom (ctx);
    rooms[5] = makeFxRoom (ctx); rooms[6] = makeModRoom (ctx); rooms[7] = makeMixRoom (ctx); rooms[8] = makeStereoRoom (ctx);
    fsWindow = makeFrictionWindow (ctx); bdWindow = makeBounceWindow (ctx); bandsWindow = makeBandsWindow (ctx); toneWindow = makeToneWindow (ctx); chainsWindow = makeChainsWindow (ctx); routeList = makeRouteList (ctx);
    overlays[0] = makeExportPanel (ctx); overlays[1] = makeMidiPanel (ctx); overlays[2] = makeImportPanel (ctx); overlays[3] = makeDefaultPrompt (ctx); overlays[4] = makeNotice (ctx);
    addAndMakeVisible (*header);
    addAndMakeVisible (*names);          // under the rooms, so that a window opened in one of them lies over the names; the Drums room lets clicks through to them
    for (auto& r : rooms) addChildComponent (r.get());
    for (auto* c : { layers.get(), inspector.get(), strip.get() }) addAndMakeVisible (c);
    dim = std::make_unique<Dim>(); addChildComponent (*dim);
    for (auto* c : { fsWindow.get(), bdWindow.get(), bandsWindow.get(), toneWindow.get(), chainsWindow.get(), routeList.get() }) addChildComponent (c);
    for (auto& o : overlays) { addChildComponent (o.get()); if (auto* part = dynamic_cast<Part*> (o.get())) parts.push_back (part); }
    addMouseListener (this, true);       // every child's mouse-up ends a gesture
    setWantsKeyboardFocus (true);
    lateSeen = ctx.proc.lateHits();
    for (auto* c : { header.get(), layers.get(), names.get(), inspector.get(), strip.get(), fsWindow.get(), bdWindow.get(), bandsWindow.get(), toneWindow.get(), chainsWindow.get(), routeList.get() })
        if (auto* part = dynamic_cast<Part*> (c)) parts.push_back (part);
    for (auto& r : rooms) if (auto* part = dynamic_cast<Part*> (r.get())) { parts.push_back (part); behind.push_back (part); }
    if (auto* part = dynamic_cast<Part*> (layers.get())) behind.push_back (part);
    // the console's preset window (fix 7), over the rooms and their windows
    browser = makeBrowser (ctx, false, true);
    addChildComponent (*browser);
    if (auto* part = dynamic_cast<Part*> (browser.get())) parts.push_back (part);
    browserOnClose (browser.get(), [this] { ctx.browsing = false; browser->setVisible (false); shownBrowser = false; if (ctx.refreshAll) ctx.refreshAll(); });
    addChildComponent (*skins);
    if (auto* part = dynamic_cast<Part*> (skins.get())) parts.push_back (part);
    addChildComponent (*start);                               // over everything but the overlays
    if (auto* part = dynamic_cast<Part*> (start.get())) parts.push_back (part);
    design = nb::kPresetDesign ? makeDesignRoom (ctx) : std::make_unique<juce::Component>();
    addChildComponent (*design);                              // over the start screen
    if (auto* part = dynamic_cast<Part*> (design.get())) parts.push_back (part);
    // what each part's lettering lies on: the glass over the board, or the display's own colour
    for (auto* c : { header.get(), layers.get(), names.get(), inspector.get(), strip.get(), rooms[0].get(), start.get() }) c->getProperties().set ("on", 0);
    for (size_t i = 1; i < rooms.size(); ++i) rooms[i]->getProperties().set ("on", 1);
    for (auto* c : { fsWindow.get(), bdWindow.get(), bandsWindow.get(), toneWindow.get(), chainsWindow.get(), routeList.get(), browser.get(), skins.get(), design.get() }) c->getProperties().set ("on", 1);
    for (auto& o : overlays) o->getProperties().set ("on", 1);
    ctx.home = p.showStart.load();
    if (ctx.home) p.startFresh();
    ctx.layer = 0;
    ctx.refreshAll = [this] { triggerAsyncUpdate(); };
    ctx.refreshNow = [this] { cancelPendingUpdate(); refresh(); };
    setSize (1440, 900);
    refresh();
    startTimerHz (60);
}

Shell::~Shell()
{
    stopTimer();
    cancelPendingUpdate();
    removeMouseListener (this);
    juce::PopupMenu::dismissAllActiveMenus();   // their callbacks get 0 and touch nothing
    ctx.refreshAll = nullptr; ctx.refreshNow = nullptr;
}

// ------------------------------------------------------------------ the box and its lights
namespace
{
// The board's own traces, where the picture has them (tools/glass/lay.py): sixteen lanes into the main chip, one pair out
// of it, under the display and on through the sound chain to play.
struct Trace
{
    std::vector<juce::Point<float>> p; std::vector<float> d;
    void to (float x, float y) { d.push_back (p.empty() ? 0.0f : d.back() + p.back().getDistanceFrom ({ x, y })); p.push_back ({ x, y }); }
    float length() const { return d.empty() ? 0.0f : d.back(); }
    juce::Path part (float a, float b) const
    {
        juce::Path q; a = std::max (0.0f, a); b = std::min (length(), b); if (b <= a) return q;
        auto at = [this] (float s, size_t k) { const float u = (s - d[k - 1]) / std::max (1.0e-3f, d[k] - d[k - 1]); return p[k - 1] + (p[k] - p[k - 1]) * u; };
        size_t k = 1; while (k + 1 < d.size() && d[k] < a) ++k;
        q.startNewSubPath (at (a, k)); while (k + 1 < d.size() && d[k] < b) { q.lineTo (p[k]); ++k; } q.lineTo (at (b, k)); return q;
    }
};
struct Traces
{
    std::array<Trace, 16> lane; std::array<Trace, 2> in, out;
    Traces()
    {
        constexpr float quarter = juce::MathConstants<float>::halfPi;
        for (int i = 0; i < 16; ++i)
        {
            const float y = 389.0f + 22.0f * (float) i, x = 199.5f - 5.0f * (float) i, R = 14.0f + 4.6f * (float) i; auto& t = lane[(size_t) i];
            t.to (251.0f, y); t.to (x + R, y);
            for (int k = 1; k <= 24; ++k) { const float a = quarter * (float) k / 24.0f; t.to (x + R - R * std::pow (std::sin (a), 0.86f), y - R + R * std::pow (std::max (0.0f, std::cos (a)), 0.86f)); }
            t.to (x, 377.0f);
        }
        for (int s = 0; s < 2; ++s)
        {
            const float o = s == 0 ? -3.0f : 3.0f, x = 764.0f + o, Y = 59.0f + o, R = 16.0f - o; auto& i = in[(size_t) s]; auto& t = out[(size_t) s];
            i.to (219.0f, 320.0f + o); i.to (261.0f, 320.0f + o);
            t.to (x, 88.0f); t.to (x, Y + R);
            for (int k = 1; k <= 12; ++k) { const float a = quarter * (float) k / 12.0f; t.to (x + R - R * std::cos (a), Y + R - R * std::sin (a)); }
            t.to (1310.0f, Y);
        }
    }
};
const Traces& traces() { static const Traces t; return t; }
const juce::Rectangle<int> kRim[] = { { 0, 0, 1440, 44 }, { 0, 852, 1440, 48 }, { 0, 44, 58, 808 }, { 1382, 44, 58, 808 } };
const juce::Rectangle<int> kChip { 82, 240, 160, 160 }, kPlay { 1290, 10, 96, 98 }, kLanes { 112, 376, 146, 352 }, kPairIn { 214, 312, 50, 16 }, kPairOut { 756, 50, 560, 42 };
juce::Rectangle<int> lampArea (int lane) { return { 74, 299 + 22 * lane, 420, 180 }; }
}

void Shell::paint (juce::Graphics& g)
{
    using namespace glass;
    on (On::Glass); accent (juce::jlimit (0, nb::kNumLayers - 1, ctx.layer >= 0 ? ctx.layer : nb::drumsLayer (ctx.drums)));
    const bool drums = ctx.room == 0; const int li = accent();
    paintBox (g, drums ? Box::Drums : Box::Room, ctx.wired);
    const float pale = darkInk() ? 0.55f : 1.0f;
    if (rimShown > 0.01f)
    {
        juce::Graphics::ScopedSaveState keep (g); juce::RectangleList<int> edge; for (const auto& r : kRim) edge.add (r);
        g.reduceClipRegion (edge); shine (g, Light::Rim, getLocalBounds().toFloat(), rimShown * pale, li);
    }
    if (playShown > 0.01f) shine (g, Light::Play, kPlay.toFloat(), playShown, li);
    {   // the lamps of the lanes; where the display is tall, only what is left of it is lit
        juce::Graphics::ScopedSaveState keep (g);
        if (! drums) g.reduceClipRegion (0, 0, 261, 900);
        for (int i = 0; i < 16; ++i) if (laneShown[(size_t) i] > 0.015f) shine (g, Light::Lane, lampArea (i).toFloat(), laneShown[(size_t) i], li, i);
        if (chipShown > 0.02f)
        {
            juce::ColourGradient q (lamp (li).withAlpha (0.24f * chipShown), 162.0f, 320.0f, lamp (li).withAlpha (0.0f), 162.0f, 400.0f, true); q.addColour (0.5, lamp (li).withAlpha (0.08f * chipShown));
            g.setGradientFill (q); g.fillRect (kChip);
        }
    }
    if (! ctx.runs.empty())
    {   // light running along the gold: from a lane's lamp to the chip, under the display, through the chain
        const float f = 1.0f - clear(); const auto& T = traces();
        auto glint = [&] (const Trace& t, float head, float tail, float a)
        {
            for (int q = 0; q < 4; ++q)
            {
                const auto path = t.part (head - tail * (float) (q + 1) / 4.0f, std::min (head, t.length())); if (path.isEmpty()) continue;
                g.setColour ((q == 0 ? juce::Colours::white : juce::Colour (0xffffe9bd)).withAlpha (juce::jlimit (0.0f, 1.0f, a * 0.3f * (1.0f - 0.86f * f))));
                g.strokePath (path, juce::PathStrokeType (1.9f + 6.0f * f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        };
        for (const auto& r : ctx.runs)
        {
            const float t = (float) (ctx.now - r.at), a = std::min (1.0f, 0.25f + r.vel * 0.8f);
            if (t < 0.26f) { const auto& l = T.lane[(size_t) r.lane]; glint (l, t / 0.17f * l.length(), 60.0f + l.length() * 0.3f, a); }
            if (t > 0.16f && t < 0.30f) for (const auto& p : T.in) glint (p, (t - 0.16f) / 0.05f * p.length(), 34.0f, a * 0.8f);
            if (t > 0.27f && t < 0.98f) for (const auto& p : T.out) glint (p, (t - 0.27f) / 0.5f * (p.length() + 40.0f), 110.0f, a * 0.6f);
        }
    }
}

// Sixty times a second: where every sequence is, and how bright each light has become. Only what has changed is drawn again.
void Shell::moveLights()
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = (float) juce::jlimit (0.0, 0.1, t - lastMove); lastMove = t; ctx.now = t;
    auto& P = ctx.P(); auto& ws = ctx.proc.workstation();
    bool running = false;
    for (int d = 0; d < nb::kMaxDrums; ++d)
    {
        const int step = d == 0 ? ctx.proc.playStep.load() : d <= (int) P.drums.size() ? ws.copyStep[(size_t) d - 1].load() : -1;
        auto& h = ctx.heads[(size_t) d]; running = running || step >= 0;
        if (step == h.step) continue;
        // a step is seen up to an audio block late: the line keeps to its own pace and is only drawn towards what it sees
        const double due = h.since + ctx.stepSeconds() * 2.0 * (h.step % 2 == 0 ? (double) ctx.swing() : 1.0 - (double) ctx.swing());
        h.since = h.step >= 0 && step >= 0 && std::abs (t - due) < 0.06 ? due + 0.25 * (t - due) : t; h.step = step;
    }
    const int shown = ctx.firstDrums() ? 0 : ctx.drums;
    for (int d = 0; d <= (int) P.drums.size(); ++d)
        for (int p = 0; p < 16; ++p)
        {
            static_assert (nb::kNumPads == 16);
            const auto n = ctx.proc.hitCountOf (d, p); auto& seen = hitsSeen[(size_t) d][(size_t) p]; const bool hit = n != seen && hitsOf; seen = n;
            if (! hit) continue;
            const int step = ctx.heads[(size_t) d].step; const float vel = step >= 0 ? std::max (0.3f, (float) ctx.proc.patternOf (d).get (p, step).vel / 127.0f) : 0.85f;
            if (d == shown) ctx.light (p, vel);
            auto& l = ctx.layerLight[(size_t) nb::drumsLayer (d)]; l = std::max (l, vel);
        }
    hitsOf = true;
    // the other layers light their plates by what they play
    if (const int c = ws.gridCol.load(); c != gridSeen) { gridSeen = c; if (c >= 0 && P.grid.play) ctx.layerLight[nb::kLayerGrid] = std::max (ctx.layerLight[nb::kLayerGrid], 0.5f); }
    if (ws.activeMarks() > 0) ctx.layerLight[nb::kLayerMatrix] = std::max (ctx.layerLight[nb::kLayerMatrix], 0.45f);
    for (auto& r : ctx.runs) if (! r.landed && t - r.at >= 0.15) { r.landed = true; ctx.chip = std::min (1.0f, ctx.chip + 0.4f * r.vel); }
    ctx.runs.erase (std::remove_if (ctx.runs.begin(), ctx.runs.end(), [t] (const Ctx::Run& r) { return t - r.at > 1.0; }), ctx.runs.end());
    const float lev = juce::jlimit (0.0f, 1.0f, std::pow (juce::jlimit (0.0f, 1.0f, ctx.proc.outLevel.load()), 0.6f));
    ctx.level += (lev - ctx.level) * (lev > ctx.level ? 0.6f : 1.0f - std::exp (-dt * 5.0f));
    ctx.playing += ((running ? 1.0f : 0.0f) - ctx.playing) * (1.0f - std::exp (-dt * 9.0f));
    ctx.chip *= std::exp (-dt * 6.0f);
    for (auto& l : ctx.laneLight) l *= std::exp (-dt * 5.0f);
    for (auto& l : ctx.layerLight) l *= std::exp (-dt * 6.0f);
    if (ctx.home || ctx.designing) return;                       // (the box is covered)
    auto near = [] (float a, float b, float e) { return std::abs (a - b) < e && (b > 0.0f || a < 0.012f); };
    if (beats % 2 == 0)
    {
        const float rim = std::min (0.8f, ctx.level * 0.7f), ring = ctx.playing * (0.72f + 0.28f * ctx.level);
        if (! near (rimShown, rim, 0.025f)) { rimShown = rim < 0.012f ? 0.0f : rim; for (const auto& r : kRim) repaint (r); }
        if (! near (playShown, ring, 0.02f)) { playShown = ring < 0.012f ? 0.0f : ring; repaint (kPlay); }
        const int right = ctx.room == 0 ? 1440 : 262;
        for (int i = 0; i < 16; ++i)
        {
            const float a = std::min (1.0f, ctx.laneLight[(size_t) i]); auto& s = laneShown[(size_t) i];
            if (! near (s, a, 0.03f)) { s = a < 0.02f ? 0.0f : a; repaint (lampArea (i).withRight (std::min (lampArea (i).getRight(), right))); }
        }
        const float c = ctx.chip * 0.8f; if (! near (chipShown, c, 0.03f)) { chipShown = c < 0.02f ? 0.0f : c; repaint (kChip); }
    }
    if (! ctx.runs.empty() || runsShown)
    {
        runsShown = ! ctx.runs.empty(); bool lanes = false, in = false, out = false;
        for (const auto& r : ctx.runs) { const double a = t - r.at; lanes = lanes || a < 0.30; in = in || (a > 0.14 && a < 0.34); out = out || a > 0.25; }
        if (lanes) repaint (kLanes); if (in) repaint (kPairIn); if (out || ! runsShown) repaint (kPairOut);
    }
}

void Shell::resized()
{
    header->setBounds (lay::header()); layers->setBounds (lay::layers()); inspector->setBounds (lay::inspector()); strip->setBounds (lay::strip());
    for (int i = 0; i < (int) rooms.size(); ++i) rooms[(size_t) i]->setBounds (i == 0 ? lay::drums() : lay::room());
    dim->setBounds (getLocalBounds()); start->setBounds (getLocalBounds()); design->setBounds (getLocalBounds()); skins->setBounds (462, 76, 294, 484);
    fsWindow->setBounds (130, 82, 1180, 738);        // (under the preset's name and the master level, over the room)
    bdWindow->setBounds (130, 82, 1180, 738);
    bandsWindow->setBounds (70, 32, 1300, 836);      // the shared BANDS panel is laid out at 1280 x 736
    toneWindow->setBounds (53, 94, 1334, 322);
    chainsWindow->setBounds (170, 110, 1100, 600);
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
    if (k.isKeyCode (juce::KeyPress::escapeKey)) return closeTop();
    return false;
}
bool Shell::closeTop()
{
    if (ctx.skins) { ctx.skins = false; refresh(); return true; }
    for (auto* w : { overlays[4].get(), overlays[3].get(), overlays[2].get(), overlays[1].get(), overlays[0].get(), design.get(), start.get(), routeList.get(), chainsWindow.get(), toneWindow.get(), bandsWindow.get(), bdWindow.get(), fsWindow.get() })
        if (w != nullptr && w->isVisible())
            for (auto* c : w->getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->isVisible() && juce::StringArray ({ "CLOSE", "CANCEL", "DONE", "NOT NOW", "OK", "CONTINUE", "BACK" }).contains (b->getButtonText(), true)) { b->triggerClick(); return true; }
    return false;
}

void Shell::filesDropped (const juce::StringArray& files, int, int)
{
    if (ctx.designing || ctx.overlay != 0 || openIfPreset (ctx, files)) return;
    const auto sounds = NeoBeatProcessor::soundsIn (files); const auto one = sounds.isEmpty() ? juce::File() : sounds[0]; auto& P = ctx.P(); auto& zones = P.keymap.zones;
    const auto path = one.getFullPathName().toStdString(), name = one.getFileNameWithoutExtension().toStdString(); bool taken = false, meant = true;          // (meant: something here takes sounds)
    if (ctx.room == 2) taken = ctx.proc.addGridSounds (sounds, ctx.gridRow) > 0;
    else if (ctx.sel.kind == Sel::Zone)
    {
        const int i = ctx.sel.index;
        if (i >= 0 && i < (int) zones.size() && zones[(size_t) i].src == nb::ZoneSource::Sample && ctx.proc.loadFile (one) != nullptr) { zones[(size_t) i].file = path; zones[(size_t) i].name = name; taken = true; }
    }
    else if (ctx.room == 1 && P.matrix.view == 2) { if (ctx.proc.loadFile (one) != nullptr) { P.matrix.sample.file = path; taken = true; } }
    else if (importIfFolder (ctx, files)) return;
    else if (ctx.room == 0 || ctx.sel.kind == Sel::Pad) taken = ctx.loadSample (ctx.pad, one);
    else meant = false;
    if (taken) { ctx.changed(); ctx.commit(); } else if (meant && ! (ctx.sel.kind == Sel::Zone && ctx.proc.loadFile (one) != nullptr)) ctx.noSoundIn (files);
}
void Shell::mouseUp (const juce::MouseEvent& e)
{
    // a click anywhere else puts the skins away
    if (ctx.skins && e.originalComponent != nullptr && ! skins->isParentOf (e.originalComponent) && e.originalComponent != skins.get() && ! header->isParentOf (e.originalComponent)) { ctx.skins = false; if (ctx.refreshAll) ctx.refreshAll(); }
    // after the handlers that this mouse-up runs (and any change they make) are done
    juce::Component::SafePointer<Shell> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->ctx.commit(); safe->sinceCommit = 0; } });
}

void Shell::refresh()
{
    if (ctx.layer >= 0 && nb::layerKind (ctx.layer) != nb::kLayerSampler) ctx.roomLayer = ctx.layer;
    glass::accent (juce::jlimit (0, nb::kNumLayers - 1, ctx.layer >= 0 ? ctx.layer : nb::drumsLayer (ctx.drums)));
    start->setVisible (ctx.home && ! ctx.designing);          // (hidden, it puts back what its browser was trying)
    if (start->isVisible()) start->toFront (false);
    for (int i = 0; i < (int) rooms.size(); ++i) rooms[(size_t) i]->setVisible (i == ctx.room);
    // the rooms' names: beside the scenes in the Drums room, at the display's top in the others
    names->getProperties().set ("on", ctx.room == 0 ? 0 : 1);
    names->setBounds (ctx.room == 0 ? juce::Rectangle<int> (456, 343, 442, 30) : juce::Rectangle<int> (276, 98, 812, 28));
    fsWindow->setVisible (ctx.fsOpen);
    bdWindow->setVisible (ctx.bdOpen);
    bandsWindow->setVisible (ctx.bandsOpen);
    toneWindow->setVisible (ctx.toneOpen);
    if (ctx.chainTab >= 0 && ctx.chainTab != nb::kTabWhole && ! nb::layerExists (ctx.P(), ctx.chainTab)) ctx.chainTab = -1;      // its layer was taken away
    chainsWindow->setVisible (ctx.chainTab >= 0);
    routeList->setVisible (ctx.listOpen);
    const bool opens = ! dim->isVisible();
    dim->setVisible (ctx.fsOpen || ctx.bdOpen || ctx.bandsOpen || ctx.toneOpen || ctx.chainTab >= 0 || ctx.listOpen || ctx.browsing || ctx.overlay > 0 || ctx.noticeText.isNotEmpty());
    if (dim->isVisible()) dim->toFront (false);
    if (opens && dim->isVisible() && isShowing() && ! hasKeyboardFocus (true)) grabKeyboardFocus();          // (opened from a menu, which leaves the keys with nobody: Escape would not reach it)
    if (ctx.fsOpen) fsWindow->toFront (false);
    if (ctx.bdOpen) bdWindow->toFront (false);
    if (ctx.bandsOpen) bandsWindow->toFront (false);
    if (ctx.toneOpen) toneWindow->toFront (false);
    if (ctx.chainTab >= 0) chainsWindow->toFront (false);
    if (ctx.listOpen) routeList->toFront (false);
    if (ctx.home || ctx.designing) ctx.browsing = false;     // the start screen has the browser in it already
    browser->setVisible (ctx.browsing);
    if (ctx.browsing) { browser->toFront (false); if (! shownBrowser) browserOpen (browser.get()); }
    shownBrowser = ctx.browsing;
    skins->setVisible (ctx.skins); if (ctx.skins) skins->toFront (false);
    design->setVisible (ctx.designing);
    if (ctx.designing) design->toFront (false);
    for (int i = 0; i < 4; ++i) { overlays[(size_t) i]->setVisible (ctx.overlay == i + 1); if (ctx.overlay == i + 1) overlays[(size_t) i]->toFront (false); }
    overlays[4]->setVisible (ctx.noticeText.isNotEmpty());
    if (ctx.noticeText.isNotEmpty()) overlays[4]->toFront (false);
    for (auto* p : parts) p->refresh();
    repaint();                                               // the box may be another one, or in another layer's light
}

void Shell::timerCallback()
{
    ++beats;
    if (glassSeen != glass::version()) { glassSeen = glass::version(); house->read(); sendLookAndFeelChange(); refresh(); }
    moveLights();
    // behind an open window little shows, and dimly: ten times a second is enough there, and the window's own picture runs
    // the smoother for it
    const bool rests = dim->isVisible() && beats % 6 != 0;
    for (auto* p : parts) if (! rests || std::find (behind.begin(), behind.end(), p) == behind.end()) p->move();
    if (glass::late()) repaint();
    if (! ctx.skins && beats % 180 == 0) glass::rest();
    if (beats % 2 != 0) return;
    for (auto* p : parts) p->tick();
    // anything that changed without a mouse-up (a menu's choice, a key, a dropped file) still becomes an undo step. The
    // whole preset is written out for that, so only when something has been touched; every ten seconds in any case.
    if (++sinceCommit >= 15 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        sinceCommit = 0;
        if (const auto now = ctx.proc.editStamp(); now != stamp || ++unasked >= 20) { stamp = now; unasked = 0; ctx.commit(); }
    }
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
