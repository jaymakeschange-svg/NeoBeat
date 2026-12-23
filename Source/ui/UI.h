// NeoBeat 3.1 — the interface: a box of clear plastic with a circuit board in it (Glass.h). In every room:
//   top        tempo and swing, the preset's name, Undo to Save, the sound chain's chips, play
//   left       the preset's layers, each a plate standing on the glass
//   middle     the room, on the display. The Drums room keeps the display low and has its sixteen lanes on the board
//   right      the inspector: whatever is chosen, in four tabs
//   bottom     the eight levers and the keys
//
// The words, everywhere:
//   Room    one of the names over the lanes, or at the display's top.   Lane   one of the 16 rows of the sequencer, and its sound.
//   Node    a hit in the sequencer. A node can be sent to an effect; until it is, it is Init.
//   Send    to give a node, a lane or a row an effect.     Scene  one of the four patterns, A to D.
// The effects' windows open over the box, on a sheet of the display's own colour.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../plugin/PluginProcessor.h"
#include "../neobeat/shared/Ui.h"
#include "Glass.h"

namespace ui
{
// what this kind of computer calls its keys and places
#if JUCE_MAC
constexpr const char* kCtrl = "Cmd"; constexpr const char* kShowFile = "Show in Finder"; constexpr const char* kToBin = "Move to the Trash"; constexpr const char* kBin = "the Trash";
#else
constexpr const char* kCtrl = "Ctrl"; constexpr const char* kShowFile = "Show in folder"; constexpr const char* kToBin = "Delete (to the bin)"; constexpr const char* kBin = "the bin";
#endif

// The words speak of Ableton, which is what NeoBeat was made for. A tester may have another music program.
inline juce::String here (const char* words)
{
    juce::String t (words); if (! nb::kTester) return t;
    if (t.startsWith ("Ableton")) t = "Your music program" + t.substring (7);
    return t.replace (". Ableton", ". Your music program").replace ("Ableton", "your music program");
}

class LaneShapes;

// The window's parts, in its own 1440 x 900. The board, the chips, the lamps and the keys in the picture of the box are
// placed by the same numbers (tools/glass/lay.py), so nothing here moves without a new render.
namespace lay
{
    inline juce::Rectangle<int> window() { return { 0, 0, 1440, 900 }; }
    inline juce::Rectangle<int> header() { return { 44, 24, 1352, 68 }; }
    inline juce::Rectangle<int> layers() { return { 44, 74, 216, 664 }; }
    inline juce::Rectangle<int> drums() { return { 244, 90, 860, 648 }; }          // the Drums room: the display, a row, the lanes
    inline juce::Rectangle<int> display() { return { 266, 94, 832, 244 }; }
    inline juce::Rectangle<int> tall() { return { 266, 94, 832, 640 }; }           // the display in every other room
    inline juce::Rectangle<int> room() { return { 272, 128, 820, 602 }; }          // a room on it, under the rooms' names
    inline juce::Rectangle<int> inspector() { return { 1106, 88, 274, 650 }; }
    inline juce::Rectangle<int> strip() { return { 44, 748, 1352, 104 }; }
    constexpr int kRow0 = 378, kRowH = 22, kGridX = 426, kGridW = 672;
}

// ------------------------------------------------------------------ colours and drawing
//
// The look is the glass box (Glass.h, 22 December 2026). It reaches the rooms through the shared drawing code that
// Batchcut and MidiJaQ draw with too (Ui.h): NeoBeat installs a Painter there, and "a well here, a knob there" comes
// out in glass.
//
// What stays here is what is NeoBeat's alone: the colours of its effect families and mod sources, and its
// own Knob, which is a mod destination as well as a control.
using nsui::Skin;
using nsui::skin;
using nsui::setSkin;
using nsui::font;
using nsui::caps;
using nsui::textW;
using nsui::paintChassis;
using nsui::paintPlate;
using nsui::paintWell;
using nsui::paintPearl;
using nsui::paintLcd;
using nsui::paintGem;
using nsui::paintLabel;
using nsui::paintTile;
using nsui::Pill;
using nsui::Segmented;

namespace C
{
    using nsui::C::text;
    using nsui::C::label;
    using nsui::C::dim;
    using nsui::C::teal;
    using nsui::C::glow;
    using nsui::C::lcdText;
    using nsui::C::lcdDim;
    using nsui::C::amber;
    juce::Colour family (const juce::String& fam);
    juce::Colour fxColour (const nb::CellFx& fx);
    juce::Colour mod (nb::ModSrc s);
}

juce::String fxName (const nb::CellFx& fx);
bool leverMoves (const nb::Project& P, int lever, const juce::String& dest);
bool leverMovesExactly (const nb::Project& P, int lever, const juce::String& dest);
juce::String leverLine (const nb::Project& P, int lever);
juce::String leverValueText (float v);
bool leverOnlyDest (const juce::String& dest);
juce::String leverTargetText (const juce::String& dest);      // one thing a lever moves, in words: "Tone, on every lane"
juce::String fxShort (const nb::CellFx& fx);
juce::String fxFamily (const nb::CellFx& fx);
nb::CellFx fxFromIndex (int i);   // 0..23 library, 24 Friction Stretch, 25 Bounce Delay
int fxIndex (const nb::CellFx& fx);
juce::StringArray fxMenuNames();
juce::String noteName (int note);

// ------------------------------------------------------------------ shared state
struct Sel
{
    enum Kind { None, Pad, Cell, SampleOp, Mark, Zone, Grid, Node };   // Node: index = lane * 512 + step, in the scene shown
    Kind kind = Pad;
    int index = 0;
    bool operator== (const Sel& o) const { return kind == o.kind && index == o.index; }
};

struct Ctx
{
    explicit Ctx (NeoBeatProcessor& p) : proc (p) {}
    NeoBeatProcessor& proc;
    nb::Project& P() { return proc.project; }
    int room = 0;            // 0 SEQUENCER (Drums), 1 MATRIXXXER, 2 LAYERMAX, 3 KEY MAP (Sampler), 4 JACK, 5 FX, 6 MOD, 7 MIX
    int layer = 0;           // the layer card open in the layer panel (Rt.h, Layer); -1: a whole-preset room
    bool home = false;       // the start screen is up
    bool browsing = false;   // the console's preset window is up (step 7)
    bool designing = false;  // the Preset Design room is up, over the start screen (step 9)
    juce::File designFolder; // a folder dropped on its tile: the room listens to it when it opens
    bool skins = false;      // the glass's colours are open
    bool wired = true;       // the inspector shows a lane's knobs, which stand on the board's wires
    int roomLayer = -1;      // the last layer opened that has a room of its own: the first of the rooms' names
    int gridRow = 0;         // the Layermax row last touched (the inspector shows what it follows)
    // ---- the Drums layer the Drums room shows (step 4): 0 the first (Ableton's lanes), 1..3 the ones after it.
    // Everything the room and the inspector do to "the lanes" and "the pattern" goes through here.
    int drums = 0;
    int litLever = -1;      // the lever being touched: its targets light up and the status line says what it moves
    int stereoSel = 0;      // the node chosen in the Stereoroom (Project.h: kStageNodes)
    int modLever = -1;      // a lever picked in the Mod room's list: its rows show what it moves, with how far
    int sampler = 0;         // the Sampler layer last opened: a sample dropped on the keys goes to it
    bool firstDrums() const { return drums <= 0 || drums > (int) proc.project.drums.size(); }
    nb::DrumsCopy* copy() { return firstDrums() ? nullptr : &proc.project.drums[(size_t) drums - 1]; }
    PatternStore& pat() { return proc.patternOf (firstDrums() ? 0 : drums); }
    const PatternStore& pat() const { return const_cast<NeoBeatProcessor&> (proc).patternOf (firstDrums() ? 0 : drums); }
    float lane (int pad, const char* name) const { return proc.laneValue (firstDrums() ? 0 : drums, pad, name); }
    void setLane (int pad, const char* name, float v) { proc.setLaneValue (firstDrums() ? 0 : drums, pad, name, v); }
    bool laneMuted (int pad) const { return lane (pad, "mute") > 0.5f; }
    void toggleLaneMute (int pad) { setLane (pad, "mute", laneMuted (pad) ? 0.0f : 1.0f); }
    juce::String laneName (int pad) const { return proc.laneName (firstDrums() ? 0 : drums, pad); }
    void audition (int pad, float vel) { proc.auditionLane (firstDrums() ? 0 : drums, pad, vel); }
    nb::SongSettings& song() { return firstDrums() ? proc.project.song : copy()->song; }
    int playStep() const { return firstDrums() ? proc.playStep.load() : proc.workstation().copyStep[(size_t) drums - 1].load(); }
    int playScene() const { return firstDrums() ? proc.playScene.load() : proc.workstation().copyScene[(size_t) drums - 1].load(); }
    int queuedScene() const { return firstDrums() ? proc.queuedScene.load() : -1; }
    int mode() const { return firstDrums() ? (int) proc.apvts.getRawParameterValue ("mode")->load() : proc.project.drums[(size_t) drums - 1].mode; }
    void setMode (int m) { if (firstDrums()) proc.setParam ("mode", (float) m); else { copy()->mode = m; proc.projectChanged(); } }
    void setScene (int s)
    {
        if (firstDrums()) { proc.setScene (s); return; }
        pat().edit.store (juce::jlimit (0, nb::kNumScenes - 1, s)); copy()->scene = pat().scene(); proc.projectChanged();
    }
    void loadKit (int k) { proc.loadKitInto (firstDrums() ? 0 : drums, k); }
    // the sequence keys of the Drums layer shown (step 8)
    nb::SeqKeys& keys() { return firstDrums() ? proc.project.keys : copy()->keys; }
    int kitShown() const { return firstDrums() ? proc.currentKit.load() : proc.project.drums[(size_t) drums - 1].kit; }
    int presetShown() const { return firstDrums() ? proc.currentPreset.load() : proc.project.drums[(size_t) drums - 1].preset; }
    int playLink() const { return firstDrums() ? proc.playLink.load() : -1; }
    bool laneUsesSample (int pad) const { return firstDrums() ? proc.padUsesSample (pad) : ! proc.project.drums[(size_t) drums - 1].pads[(size_t) pad].file.empty(); }
    bool loadSample (int pad, const juce::File& f)
    {
        if (firstDrums()) { if (! proc.loadSample (pad, f)) return false; proc.matchLevel (pad); proc.teachLane (pad); return true; }
        return proc.loadSampleInto (drums, pad, f);
    }
    void clearSample (int pad)
    {
        if (firstDrums()) { proc.clearSample (pad); return; }
        setLane (pad, "sound", lane (pad, "sound"));          // the library sound again: setting it lets go of the file
    }
    void loadPreset (int i) { proc.loadPresetInto (firstDrums() ? 0 : drums, i); }
    void clearScene (int s)
    {
        if (firstDrums()) { proc.clearScene (s); return; }
        nb::Pattern empty; empty.length = pat().lengthOf (s); pat().loadScene (s, empty);
    }
    void copySceneTo (int from, int to)
    {
        if (firstDrums()) { proc.copyScene (from, to); return; }
        nb::Pattern p; pat().snapshotScene (from, p); pat().loadScene (to, p);
    }
    int scene() const { return pat().scene(); }
    float swing() const { return juce::jlimit (0.5f, 0.75f, proc.getParam ("swing")); }
    // a step's place in time, in steps: every second one is late by the swing
    float swung (int step) const { return (float) step + (step % 2 != 0 ? 2.0f * swing() - 1.0f : 0.0f); }
    // where the sequence of a Drums layer is now, in steps with the part of one it has played; -1 while it is not playing
    struct Head { int step = -1; double since = 0.0; };
    std::array<Head, nb::kMaxDrums> heads {};
    float playAt (int d) const
    {
        const auto& h = heads[(size_t) juce::jlimit (0, nb::kMaxDrums - 1, d)];
        if (h.step < 0) return -1.0f;
        const double len = stepSeconds() * 2.0 * (h.step % 2 == 0 ? (double) swing() : 1.0 - (double) swing());
        const float from = swung (h.step), to = swung (h.step + 1);
        return from + (to - from) * (float) juce::jlimit (0.0, 1.0, (now - h.since) / std::max (0.01, len));
    }
    double stepSeconds() const { return 15.0 / juce::jlimit (20.0, 400.0, proc.displayBpm.load()); }
    // ---- what glows (the shell moves it, sixty times a second)
    double now = 0.0;                                        // seconds
    std::array<float, 16> laneLight {};                      // the lamps of the lanes shown
    std::array<float, nb::kNumLayers> layerLight {};         // a layer's plate, as it plays
    float level = 0.0f, chip = 0.0f, playing = 0.0f;         // the output; the main chip; the ring round play
    struct Run { int lane; double at; float vel; bool landed; };
    std::vector<Run> runs;                                   // light on its way along the board's traces
    void light (int lane, float vel)
    {
        laneLight[(size_t) juce::jlimit (0, 15, lane)] = std::max (laneLight[(size_t) juce::jlimit (0, 15, lane)], 0.35f + 0.65f * vel);
        runs.push_back ({ lane, now, vel, false }); if (runs.size() > 24) runs.erase (runs.begin());
    }
    LaneShapes* shapes = nullptr;                            // the lanes' sounds, as blocks (Blocks.h)
    // the part of the scene the step grids show: `viewBars` bars from bar `viewBar`
    int viewBar = 0, viewBars = 2;
    bool follow = true;      // the view turns its pages with the playhead
    int firstStep() const { return viewBar * 16; }
    int shownSteps() const { return std::max (1, std::min (viewBars * 16, pat().length() - viewBar * 16)); }
    // overlays: 0 none, 1 export, 2 MIDI out, 3 import a folder, 4 "make this a default sequence?"
    int overlay = 0;
    juce::String overlayFile;
    // a node's effect, copied
    nb::CellFx clipFx; nb::Step clipStep; int clipSpan = 2; float clipHeight = 0.5f; bool clipHas = false;
    // something worth saying once (a notice over the shell)
    juce::StringArray noticesShown; juce::String noticeTitle, noticeText;
    void notify (const juce::String& key, const juce::String& title, const juce::String& text)
    {
        if (noticesShown.contains (key)) return;
        noticesShown.add (key); noticeTitle = title; noticeText = text;
        if (refreshAll) refreshAll();
    }
    // What was dropped can't be played: say so, and what can. (Nothing happened, and nothing said why.)
    void noSoundIn (const juce::StringArray& files)
    {
        if (files.isEmpty()) return;
        const juce::File f (files[0]); noticesShown.removeString ("no sound");
        notify ("no sound", "NO SOUND IN THAT", (f.isDirectory() ? "There is no sound in the folder " : files.size() > 1 ? "None of these files can be read as a sound. The first is " : "This file can't be read as a sound: ") + f.getFileName()
              #if JUCE_MAC
                + ".\n\nNeoBeat reads WAV, AIFF, FLAC, OGG and MP3, and what an iPhone or Voice Memos records (M4A).");
              #else
                + ".\n\nNeoBeat reads WAV, AIFF, FLAC, OGG and MP3.");
              #endif
    }
    // what changed since the last call becomes one undo step in this room
    void commit() { proc.undoCommit (room); }
    int pad = 0;             // the pad the kit room and the inspector follow
    Sel sel;
    int tab = 0;             // inspector tab: 0 SOUND, 1 FX, 2 MOD
    nb::ModSrc dockSrc = nb::ModSrc::Lfo1;
    int fsSlot = 0, bdSlot = 0;
    bool fsOpen = false, bdOpen = false, listOpen = false, bandsOpen = false, toneOpen = false;
    int chainTab = -1, chainRow = 0, chainSlot = 0;      // the effect chains window: which tab's (a layer, or nb::kTabWhole; -1 shut), and the effect chosen in it
    // one window at a time: what is open goes away before another comes
    void shutWindows() { fsOpen = bdOpen = bandsOpen = toneOpen = false; chainTab = -1; if (overlay == 1 || overlay == 2) overlay = 0; }
    // which effect the two windows show: one of their own slots, or one that sits somewhere else
    struct WinHome { enum Kind { Slot, Cell, Insert, Zone } kind = Slot; int index = 0; };      // (an insert: lane * kNumInserts + its place)
    WinHome winHome;
    std::unique_ptr<juce::FileChooser> chooser;       // the one open now, if any: it goes with the window
    int brush = 3;           // One Shot / Sample brush: an fxIndex
    int markBrush = 0;       // Sequencer view: 0 dot, 1 dash, 2 warble, 3 tick, 4 spray, 5 erase, 6 select
    // Rebuild the inspector, tree and rooms once the current event is over. A button or knob that
    // calls this is usually inside the panel being rebuilt, so the rebuild never deletes it mid-callback;
    // several requests in one event make one rebuild.
    std::function<void()> refreshAll;
    std::function<void()> refreshNow;      // the same, immediately (tools that draw right after a change)
    void changed (bool rebuild = true) { proc.projectChanged(); if (rebuild && refreshAll) refreshAll(); }
    void select (Sel s, int newTab = -1) { sel = s; if (s.kind == Sel::Pad) { pad = s.index; proc.selectedPad.store (s.index); } if (newTab >= 0) tab = newTab; if (refreshAll) refreshAll(); }
    void openWindow (bool fs, int slot);
    void openEffect (WinHome where);                 // ... the window of a Friction Stretch or Bounce Delay that is on a node, a lane or a zone
    nb::CellFx* effectIn (WinHome where);            // nullptr: gone, or a slot
};

// ------------------------------------------------------------------ widgets
// A knob with its label and value, a mod destination (rings for the routes that reach it, and a drop
// target for the dock's sources). Values are plain (not normalised); `toText` formats them.
class Knob final : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    Knob (Ctx& c, juce::String label, float lo, float hi, float def, bool logScale = false);
    std::function<void (float)> onChange;
    std::function<juce::String (float)> toText;
    std::function<void()> onDragEnd;
    void setValue (float v, bool notify = false);
    float getValue() const noexcept { return value; }
    void setDest (const juce::String& d) { dest = d; repaint(); }
    void setMain (bool m) { main = m; repaint(); }
    void setDefault (float v) { defV = v; }           // where a double-click puts it
    void setLabel (const juce::String& l) { label = l; repaint(); }
    void setRange (float lo, float hi, bool logScale) { minV = lo; maxV = hi; isLog = logScale; repaint(); }
    void attach (juce::RangedAudioParameter* p);      // follow a host parameter
    // a lane's own effect: it is on or off as well as so much, and its name is the switch
    void setSwitch (bool on);
    std::function<void (bool)> onSwitch;
    void mouseEnter (const juce::MouseEvent&) override { hot = true; if (effect) repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; if (effect) repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void syncFromParam();

private:
    float toNorm (float v) const;
    float fromNorm (float n) const;
    Ctx& ctx;
    juce::String label, dest;
    float minV, maxV, defV, value;
    bool isLog = false, main = false, dropHover = false, gesture = false;
    bool effect = false, on = true, hot = false, gripped = false, onName = false;
    float dragStartNorm = 0.0f;
    juce::RangedAudioParameter* param = nullptr;
};

// A value written out as words, dragged up and down like a knob: "118 bpm", "swing 65%", "Bands 20%".
class DragText final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragText (Ctx&);
    std::function<juce::String()> text;
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<bool()> canDrag = [] { return true; };
    std::function<void()> onRightClick;
    juce::Justification where = juce::Justification::centredLeft;
    float lo = 0.0f, hi = 1.0f, def = 0.0f, size = 13.0f;
    bool strong = false;                              // written as brightly as what is chosen
    void attach (juce::RangedAudioParameter*);        // the host's parameter: its range, its default and its gestures
    void tick();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    Ctx& ctx;
    juce::RangedAudioParameter* param = nullptr;
    juce::String shown;
    float from = 0.0f;
    bool hot = false, held = false;
};

class LcdBox final : public juce::Component
{
public:
    juce::String line1, line2;
    void set (const juce::String& a, const juce::String& b = {}) { if (a != line1 || b != line2) { line1 = a; line2 = b; repaint(); } }
    void paint (juce::Graphics&) override;
};

// ------------------------------------------------------------------ the shell's parts
// every part is a Component and a Part (the shell refreshes and ticks them)
struct Part
{
    virtual ~Part() = default;
    virtual void refresh() {}
    virtual void tick() {}               // thirty times a second
    virtual void move() {}               // sixty times a second, for what has to run smoothly
};

class Shell final : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::Timer, private juce::AsyncUpdater
{
public:
    explicit Shell (NeoBeatProcessor&);
    ~Shell() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    // files dropped where no part of the window takes them itself: a preset opens; a sound goes to what is chosen, a lane or a zone
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;
    Ctx ctx;

private:
    void timerCallback() override;
    void handleAsyncUpdate() override { refresh(); }
    void moveLights();
    juce::SharedResourcePointer<glass::House> house;      // before anything that draws
    std::unique_ptr<LaneShapes> shapes;
    bool keyPressed (const juce::KeyPress&) override;
    bool closeTop();                                      // Escape: the window on top goes away, as a click on its own way out does it
    void mouseUp (const juce::MouseEvent&) override;      // (every child's: the end of a gesture is an undo step)
    std::unique_ptr<juce::Component> header, layers, names, inspector, strip, start, design, routeList, fsWindow, bdWindow, bandsWindow, toneWindow, chainsWindow, browser, skins, dim;
    std::array<std::unique_ptr<juce::Component>, 9> rooms;
    std::array<std::unique_ptr<juce::Component>, 5> overlays;   // export, MIDI, import, default prompt, notice
    std::vector<Part*> parts, behind;               // behind: those a window covers
    int sinceCommit = 0, beats = 0, glassSeen = 0, unasked = 0; uint64_t stamp = 0;
    double lastMove = 0.0;
    float rimShown = 0.0f, chipShown = 0.0f, playShown = 0.0f;
    std::array<float, 16> laneShown {};
    std::array<std::array<uint32_t, 16>, nb::kMaxDrums> hitsSeen {};
    bool hitsOf = false;                                  // (the first look only learns the counts)
    int gridSeen = -1;
    bool runsShown = false;
    uint32_t lateSeen = 0;
    bool shownBrowser = false;
};

std::unique_ptr<juce::Component> makeHeader (Ctx&);
std::unique_ptr<juce::Component> makeInspector (Ctx&);
std::unique_ptr<juce::Component> makeDock (Ctx&);
std::unique_ptr<juce::Component> makeKitRoom (Ctx&);
std::unique_ptr<juce::Component> makeMatrixRoom (Ctx&);
std::unique_ptr<juce::Component> makeGridRoom (Ctx&);
std::unique_ptr<juce::Component> makeKeyMapRoom (Ctx&);
std::unique_ptr<juce::Component> makeJackRoom (Ctx&);
std::unique_ptr<juce::Component> makeFrictionWindow (Ctx&);
std::unique_ptr<juce::Component> makeBounceWindow (Ctx&);
std::unique_ptr<juce::Component> makeBandsWindow (Ctx&);
std::unique_ptr<juce::Component> makeToneWindow (Ctx&);
std::unique_ptr<juce::Component> makeChainsWindow (Ctx&);
// a tab's effects (ChainsWindow.cpp): the items for its right-click menu, what they do, and what it has, in words
void addTabFxMenu (juce::PopupMenu&, Ctx&, int tab, int idBase);              // ids idBase .. idBase + 99
bool tabFxMenu (Ctx&, int tab, int idBase, int result);                       // true when the result was one of them
int tabFxCount (const nb::Project&, int tab);
juce::String tabFxLine (const nb::Project&, int tab);                         // "CloudCoat, TapeDelay > kPlate"
juce::String tabName (int tab);
// the frame (Frame.cpp)
std::unique_ptr<juce::Component> makeLayerPanel (Ctx&);
std::unique_ptr<juce::Component> makeRoomNames (Ctx&);
std::unique_ptr<juce::Component> makeSkins (Ctx&);
std::unique_ptr<juce::Component> makeKeyStrip (Ctx&);
std::unique_ptr<juce::Component> makeStartScreen (Ctx&);
std::unique_ptr<juce::Component> makeDesignRoom (Ctx&);                 // Preset Design (DesignRoom.cpp)
std::unique_ptr<juce::Component> makeFxRoom (Ctx&);
std::unique_ptr<juce::Component> makeModRoom (Ctx&);
std::unique_ptr<juce::Component> makeMixRoom (Ctx&);
std::unique_ptr<juce::Component> makeStereoRoom (Ctx&);
// the preset browser (Browser.cpp): the whole one the console opens, or a Drums layer's pattern window
std::unique_ptr<juce::Component> makeBrowser (Ctx&, bool patternsOnly, bool closable = false);
void browserRestore (juce::Component*);                                // put back what was there, and stay open
void browserOpen (juce::Component*);                                   // fill it and put the cursor in its search
void browserClose (juce::Component*);                                  // put back what was there before browsing
void browserOnClose (juce::Component*, std::function<void()>);
void browserSetOpener (juce::Component*, juce::Component* opener);
namespace test   // the host test and the snapshots drive the browser through these (Browser.cpp)
{
int rows (juce::Component*);                                  // -1: not a browser
void find (juce::Component*, const juce::String&);
void select (juce::Component*, int row);
void tryRow (juce::Component*, int row);
void pick (juce::Component*, int row, int target);            // 0 load, 1 as a new layer, 2 in place
int auditioned (juce::Component*);
juce::Component* list (juce::Component*);
juce::String rowName (juce::Component*, int row);
void lock (juce::Component*, bool kit, bool pattern);
}
void browserOnLoaded (juce::Component*, std::function<void()>);
std::vector<int> shownLayers (const nb::Project& P);     // the layers a preset holds, in the panel's order
juce::Colour layerColour (int layer);                    // as ink, on what is being drawn on
void openRoom (Ctx&, int room);                          // a room of the whole preset (Key map, FX, Mod, Jack, Mix, Stereo)
juce::String gridSoundsText (const nb::GridState&);                // where Layermax's rows get their sounds, in a line
int addKeySounds (Ctx&, const juce::Array<juce::File>& sounds, int key, int layer);      // a key each, from this one upwards
bool openIfPreset (Ctx&, const juce::StringArray& files);          // a preset dropped anywhere opens: true when that was it
bool importIfFolder (Ctx&, const juce::StringArray& files);        // a folder dropped on the lanes: the import asks, all of it or the most musical
// Asks for a name in a small window of its own. `done` gets it when SAVE is clicked, unless the part that asked has been
// closed by then (Ableton can close NeoBeat's window while the question is still open).
void askName (juce::Component& asker, const juce::String& title, const juce::String& text, const juce::String& start, std::function<void (const juce::String&)> done);
void openLayer (Ctx&, int layer);
void loadSampleOnto (Ctx&, int lane);
void laneMenu (Ctx&, int lane);                          // a lane's right-click: load a sample, mute, send it to a window
juce::PopupMenu soundList (Ctx&, int lane);             // the library's sounds, by group: the newer ones first, the older in a menu of their own (item: the sound's number, from 1)
juce::PopupMenu kitList (int now);                      // the stock kits the same way (now: the one that is on, or -1)
void soundMenu (Ctx&, int lane, juce::Component* from);  // the library's sounds, by group
std::unique_ptr<juce::Component> makeRouteList (Ctx&);
std::unique_ptr<juce::Component> makeExportPanel (Ctx&);
std::unique_ptr<juce::Component> makeMidiPanel (Ctx&);
std::unique_ptr<juce::Component> makeImportPanel (Ctx&);
std::unique_ptr<juce::Component> makeDefaultPrompt (Ctx&);
std::unique_ptr<juce::Component> makeNotice (Ctx&);

// nodes: a hit in the scene shown, and the effect it is sent to
int nodeCell (Ctx&, int lane, int step);                       // the index of its effect cell, or -1 (Init)
void sendNode (Ctx&, int lane, int step, int fxIdx);           // fxIdx: an fxIndex, or -1 for Init (no effect)
void addSendMenu (juce::PopupMenu&, int idBase, int current);  // "Send to": ids idBase (Init) and idBase + 1 + fxIndex
void copyNode (Ctx&, int lane, int step);
void pasteNode (Ctx&, int lane, int step);

// shared helpers for the parts
void addRoute (Ctx&, nb::ModSrc src, const juce::String& dest, float depth = 0.3f);
juce::String destLabel (const juce::String& dest);
juce::String sourceLabel (const nb::Project&, const nb::SlotSource&);
juce::PopupMenu sourceMenu (const nb::Project&, int idBase);   // ids: base + kind * 1000 + index
nb::SlotSource sourceFromMenu (int result, int idBase);
} // namespace ui
