// Goes through NeoBeat's window the way a hand would, one line of text at a time, and takes the manual's pictures on the way. Every
// step in docs/manual is done here as it is written there: the mouse goes to a place in the window, presses, drags or drops a file,
// and what the step promises is looked at (a sound, a name, a number of hits). So a picture in the manual is of a step that works.
//
//   NeoBeatWalk <folder for the pictures> < steps.txt       (tools/manual/*.txt)
//
//   fresh                       a new NeoBeat, as it opens the first time
//   host play|stop|none         Ableton's transport (none: NeoBeat as its own program)
//   at x y                      the pointer goes there (the window counted as 1440 x 900)
//   click|rclick|dclick x y     a click, a right-click, a double click; with shift:, alt: or cmd: in front of it
//   drag x y x2 y2              press, move, let go
//   wheel x y n                 so many notches of the wheel over a place, up positive
//   drop x y file ...           files dropped from outside
//   pick text                   the entry of the open menu that begins with this
//   menu                        what the open menu holds, written down
//   key text | type text        a key by its name ("escape", "command + z"), or letters
//   note n on|off [velocity]    a key of a keyboard plugged in
//   wait ms                     nothing, for as long as this
//   hush                        starts listening afresh; `heard` writes down how loud it was since
//   shot name [x y w h]         a picture of the window, or a part of it, with any menu that is open
//   state                       what is there now, in words
//   expect <word> ...           sound | silence | name <text> | lane n <text> | hits n k | layers n | room n | file <ending> n | text <words on a button or menu>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/ui/UI.h"
#include "../Source/plugin/PluginEditor.h"
#include "../Source/plugin/PluginProcessor.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <thread>
#if JUCE_LINUX
 #include <dlfcn.h>
#endif

namespace
{
// The hand itself: what the display is told is what a mouse would tell it (XTest), so menus, buttons and the window are none the
// wiser. Linux only, on a display of its own (xvfb-run).
struct Hand
{
    void* d = nullptr; int (*move) (void*, int, int, int, unsigned long) = nullptr; int (*button) (void*, unsigned, int, unsigned long) = nullptr; int (*key) (void*, unsigned, int, unsigned long) = nullptr;
    int (*sync) (void*, int) = nullptr; unsigned char (*code) (void*, unsigned long) = nullptr;
    Hand()
    {
       #if JUCE_LINUX
        auto* x = dlopen ("libX11.so.6", RTLD_LAZY); auto* t = dlopen ("libXtst.so.6", RTLD_LAZY); if (x == nullptr || t == nullptr) return;
        d = reinterpret_cast<void* (*) (const char*)> (dlsym (x, "XOpenDisplay")) (nullptr); sync = reinterpret_cast<decltype (sync)> (dlsym (x, "XSync")); code = reinterpret_cast<decltype (code)> (dlsym (x, "XKeysymToKeycode"));
        move = reinterpret_cast<decltype (move)> (dlsym (t, "XTestFakeMotionEvent")); button = reinterpret_cast<decltype (button)> (dlsym (t, "XTestFakeButtonEvent")); key = reinterpret_cast<decltype (key)> (dlsym (t, "XTestFakeKeyEvent"));
       #endif
    }
    void to (juce::Point<int> p) { if (d != nullptr) { move (d, -1, p.x, p.y, 0); sync (d, 0); } }
    void press (unsigned b, bool down) { if (d != nullptr) { button (d, b, down ? 1 : 0, 0); sync (d, 0); } }
    void hold (unsigned long sym, bool down) { if (d != nullptr) { key (d, code (d, sym), down ? 1 : 0, 0); sync (d, 0); } }
};

struct Transport final : juce::AudioPlayHead
{
    std::atomic<double> ppq { 0.0 }; std::atomic<bool> playing { false };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq.load()); i.setIsPlaying (playing.load()); i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 }); return i;
    }
};

struct Walk
{
    std::unique_ptr<NeoBeatProcessor> proc; std::unique_ptr<juce::AudioProcessorEditor> ed; Transport host;
    std::thread audio; std::atomic<bool> go { false }; std::atomic<float> peak { 0.0f }; juce::MidiBuffer notes; juce::CriticalSection noteLock;
    juce::File out; juce::Point<float> now { 700.0f, 20.0f }; int wrong = 0, line = 0;

    ~Walk() { close(); }
    void close() { go = false; if (audio.joinable()) audio.join(); ed.reset(); proc.reset(); }
    void fresh()
    {
        close(); NeoBeatProcessor::startEmpty = true; proc = std::make_unique<NeoBeatProcessor>(); proc->setPlayConfigDetails (0, 2, 48000.0, 512); proc->prepareToPlay (48000.0, 512); host.ppq = 0.0;
        ed.reset (proc->createEditorIfNeeded()); ed->setSize (1440, 900); ed->setTopLeftPosition (0, 0); ed->addToDesktop (0); ed->setVisible (true); ed->toFront (true); peak = 0.0f; go = true;
        audio = std::thread ([this]
        {
            juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; auto next = std::chrono::steady_clock::now();
            while (go)
            {
                { const juce::ScopedLock l (noteLock); m.swapWith (notes); notes.clear(); }
                b.clear(); proc->processBlock (b, m); m.clear(); peak = std::max (peak.load(), b.getMagnitude (0, 512)); if (host.playing) host.ppq = host.ppq + 512.0 / 48000.0 * 2.0;
                next += std::chrono::microseconds (10667); std::this_thread::sleep_until (next);
            }
        });
        wait (1200);
    }
    static void wait (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

    // ---- the hand
    Hand hand;
    static void keys (Hand& h, int flags, bool down)
    {
        if (flags & juce::ModifierKeys::shiftModifier) h.hold (0xffe1, down);
        if (flags & juce::ModifierKeys::altModifier) h.hold (0xffe9, down);
        if (flags & juce::ModifierKeys::commandModifier) h.hold (0xffe3, down);
    }
    void move (juce::Point<float> to) { const auto from = now; for (int i = 1; i <= 8; ++i) { hand.to ((from + (to - from) * ((float) i / 8.0f)).roundToInt()); wait (12); } now = to; }
    void press (juce::Point<float> at, int flags, int times = 1)
    {
        move (at); wait (120); const unsigned b = (flags & juce::ModifierKeys::rightButtonModifier) ? 3u : 1u; keys (hand, flags, true); if (flags & (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier)) wait (40);
        for (int i = 0; i < times; ++i) { hand.press (b, true); wait (45); hand.press (b, false); wait (45); }
        keys (hand, flags, false); wait (250);
    }
    void drag (juce::Point<float> a, juce::Point<float> b, int flags)
    {
        move (a); wait (100); keys (hand, flags, true); hand.press (1, true); wait (90); for (int i = 1; i <= 30; ++i) { hand.to ((a + (b - a) * ((float) i / 30.0f)).roundToInt()); wait (16); }
        now = b; wait (90); hand.press (1, false); keys (hand, flags, false); wait (250);
    }

    // ---- what is on the screen
    static void each (juce::Component& c, const std::function<void (juce::Component&)>& f) { f (c); for (auto* k : c.getChildren()) if (k->isVisible()) each (*k, f); }
    static juce::String titleOf (juce::Component& c)
    {
        if (auto* b = dynamic_cast<juce::Button*> (&c)) return b->getButtonText();
        if (auto* l = dynamic_cast<juce::Label*> (&c)) return l->getText();
        if (auto* h = c.getAccessibilityHandler()) return h->getTitle(); return {};
    }
    std::vector<juce::Component*> above() const { std::vector<juce::Component*> v; auto& d = juce::Desktop::getInstance(); for (int i = 0; i < d.getNumComponents(); ++i) if (auto* c = d.getComponent (i); c != ed.get() && c->isVisible()) v.push_back (c); return v; }
    void menu() { for (auto* w : above()) each (*w, [] (juce::Component& c) { if (const auto t = titleOf (c); t.isNotEmpty() && c.getNumChildComponents() == 0) std::printf ("     menu: %s\n", t.toRawUTF8()); }); }
    bool pick (const juce::String& text)
    {
        juce::Component* found = nullptr; for (auto* w : above()) each (*w, [&] (juce::Component& c) { if (found == nullptr && titleOf (c).startsWithIgnoreCase (text)) found = &c; });
        if (found == nullptr) { bad ("there is no menu entry \"" + text + "\""); menu(); return false; }
        press (found->getScreenBounds().getCentre().toFloat(), juce::ModifierKeys::leftButtonModifier); return true;
    }
    bool seen (const juce::String& text) { bool there = false; auto look = [&] (juce::Component& c) { there = there || titleOf (c).containsIgnoreCase (text); }; each (*ed, look); for (auto* w : above()) each (*w, look); return there; }
    void shot (const juce::String& name, juce::Rectangle<int> part)
    {
        constexpr float big = 2.0f; if (part.isEmpty()) part = { 0, 0, 1440, 900 };
        juce::Image img (juce::Image::RGB, (int) (big * 1440), (int) (big * 900), true);
        {
            juce::Graphics g (img); g.addTransform (juce::AffineTransform::scale (big)); ed->paintEntireComponent (g, false);
            for (auto* w : above()) { juce::Graphics::ScopedSaveState s (g); g.setOrigin (w->getScreenPosition()); w->paintEntireComponent (g, false); }
        }
        const auto f = out.getChildFile (name + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img.getClippedImage (part * (int) big), os); std::printf ("     picture %s\n", f.getFileName().toRawUTF8());
    }
    void bad (const juce::String& what) { ++wrong; std::printf ("  NOT AS WRITTEN, line %d: %s\n", line, what.toRawUTF8()); }

    ui::Ctx* ctx() const { if (auto* s = dynamic_cast<ui::Shell*> (ed->getChildComponent (0))) return &s->ctx; return nullptr; }
    int hitsOn (int lane) const { auto p = std::make_unique<nb::Pattern>(); proc->snapshotPattern (*p); int n = 0; for (int s = 0; s < p->length; ++s) n += p->steps[(size_t) lane][(size_t) s].vel > 0 ? 1 : 0; return n; }
    void state()
    {
        const auto* c = ctx(); juce::StringArray lanes; for (int l = 0; l < 16; ++l) lanes.add (juce::String (l + 1) + " " + proc->laneName (0, l) + " x" + juce::String (hitsOn (l)));
        juce::StringArray layers; for (int k = 0; k < nb::kNumLayers; ++k) if (nb::layerExists (proc->project, k)) layers.add (nb::layerName (k));
        std::printf ("     %s, room %d, layer %d, tab %d, %s, preset \"%s\", pattern %s, kit %s, tempo %.0f swing %.0f%%, mode %d, run %d\n     layers: %s\n     lanes: %s\n", c->home ? "start screen" : "in the rooms", c->room, c->layer, c->tab, c->browsing ? "browser open" : "browser closed",
                     proc->presetName.toRawUTF8(), nb::patternPreset (std::max (0, proc->currentPreset.load())).name.c_str(), nb::kits()[(size_t) proc->currentKit.load()].name.c_str(), proc->getParam ("tempo"), proc->getParam ("swing") * 100.0f, (int) proc->getParam ("mode"), (int) proc->getParam ("run"),
                     layers.joinIntoString (", ").toRawUTF8(), lanes.joinIntoString ("; ").toRawUTF8());
        juce::StringArray back; for (int r = 0; r < NeoBeatProcessor::kRooms; ++r) if (proc->canUndo (r)) back.add ("room " + juce::String (r) + ": " + proc->undoLabel (r)); std::printf ("     undo would take back: %s%s\n", back.isEmpty() ? "nothing" : back.joinIntoString ("; ").toRawUTF8(), proc->browsing ? " (still trying)" : "");
    }

    void step (juce::String text)
    {
        ++line; text = text.upToFirstOccurrenceOf ("//", false, false).trim(); if (text.isEmpty()) return; std::printf ("%s\n", text.toRawUTF8());
        int extra = 0; for (;;) { if (text.startsWith ("shift:")) { extra |= juce::ModifierKeys::shiftModifier; text = text.substring (6); } else if (text.startsWith ("alt:")) { extra |= juce::ModifierKeys::altModifier; text = text.substring (4); } else if (text.startsWith ("cmd:")) { extra |= juce::ModifierKeys::commandModifier; text = text.substring (4); } else break; }
        auto w = juce::StringArray::fromTokens (text, " ", "\""); w.removeEmptyStrings(); const auto verb = w[0]; const auto rest = text.fromFirstOccurrenceOf (" ", false, false).trim();
        auto pt = [&] (int i) { return juce::Point<float> (w[i].getFloatValue(), w[i + 1].getFloatValue()); };
        const int left = juce::ModifierKeys::leftButtonModifier | extra, right = juce::ModifierKeys::rightButtonModifier | extra;
        if (verb == "fresh") { fresh(); return; }
        if (proc == nullptr) fresh();
        if (verb == "host") { proc->setPlayHead (w[1] == "none" ? nullptr : &host); host.ppq = 0.0; host.playing = w[1] == "play"; wait (60); }
        else if (verb == "at") { move (pt (1)); wait (100); }
        else if (verb == "click") press (pt (1), left);
        else if (verb == "rclick") press (pt (1), right);
        else if (verb == "dclick") press (pt (1), left, 2);
        else if (verb == "drag") drag (pt (1), pt (3), left);
        else if (verb == "wheel") { move (pt (1)); wait (80); const int n = w[3].getIntValue(); for (int i = 0; i < std::abs (n); ++i) { hand.press (n > 0 ? 4u : 5u, true); hand.press (n > 0 ? 4u : 5u, false); wait (60); } wait (120); }
        else if (verb == "drop")
        {
            juce::ComponentPeer::DragInfo d; d.position = (pt (1)).roundToInt(); for (int i = 3; i < w.size(); ++i) d.files.add (juce::File::getCurrentWorkingDirectory().getChildFile (w[i].unquoted()).getFullPathName());
            auto* peer = ed->getPeer(); peer->handleDragMove (d); wait (150); if (lingers) shot ("while_dropping", {}); peer->handleDragDrop (d); wait (400);
        }
        else if (verb == "pick") pick (rest);
        else if (verb == "menu") menu();
        else if (verb == "key") { const auto k = juce::KeyPress::createFromDescription (rest); auto over = above(); auto* peer = (over.empty() ? (juce::Component*) ed.get() : over.back())->getPeer(); peer->handleKeyPress (k); wait (200); }
        else if (verb == "type") { auto over = above(); auto* peer = (over.empty() ? (juce::Component*) ed.get() : over.back())->getPeer(); for (auto p = rest.getCharPointer(); ! p.isEmpty();) { const auto ch = p.getAndAdvance(); peer->handleKeyPress (juce::KeyPress ((int) ch, {}, ch)); wait (15); } wait (200); }
        else if (verb == "note") { const int n = w[1].getIntValue(); const juce::ScopedLock l (noteLock); notes.addEvent (w[2] == "on" ? juce::MidiMessage::noteOn (1, n, (juce::uint8) (w.size() > 3 ? w[3].getIntValue() : 110)) : juce::MidiMessage::noteOff (1, n), 0); }
        else if (verb == "wait") wait (w[1].getIntValue());
        else if (verb == "hush") peak = 0.0f;
        else if (verb == "heard") std::printf ("     the loudest: %.1f dB\n", juce::Decibels::gainToDecibels (peak.load(), -200.0f));
        else if (verb == "shot") shot (w[1], w.size() > 5 ? juce::Rectangle<int> (w[2].getIntValue(), w[3].getIntValue(), w[4].getIntValue(), w[5].getIntValue()) : juce::Rectangle<int>());
        else if (verb == "state") state();
        else if (verb == "expect") expect (w, rest);
        else bad ("a word this doesn't know: " + verb);
    }
    void expect (const juce::StringArray& w, const juce::String& rest)
    {
        const auto what = w[1]; const auto words = rest.fromFirstOccurrenceOf (" ", false, false).trim().unquoted(); auto* c = ctx();
        if (what == "sound") { if (peak.load() < 0.01f) bad ("nothing is heard"); }
        else if (what == "silence") { if (peak.load() > 1.0e-4f) bad ("something is heard, " + juce::String (juce::Decibels::gainToDecibels (peak.load()), 1) + " dB"); }
        else if (what == "name") { const auto n = proc->presetName.isNotEmpty() ? proc->presetName : juce::String (nb::patternPreset (std::max (0, proc->currentPreset.load())).name); if (n != words) bad ("the preset is called " + n); }
        else if (what == "lane") { const auto n = proc->laneName (c->drums, w[2].getIntValue() - 1); if (! n.startsWithIgnoreCase (words.fromFirstOccurrenceOf (" ", false, false).trim().unquoted())) bad ("lane " + w[2] + " is " + n); }
        else if (what == "hits") { const int n = hitsOn (w[2].getIntValue() - 1); if (n != w[3].getIntValue()) bad ("lane " + w[2] + " has " + juce::String (n) + " hits"); }
        else if (what == "layers") { int n = 0; for (int k = 0; k < nb::kNumLayers; ++k) n += nb::layerExists (proc->project, k); if (n != w[2].getIntValue()) bad (juce::String (n) + " layers"); }
        else if (what == "room") { if (c->room != w[2].getIntValue()) bad ("room " + juce::String (c->room)); }
        else if (what == "param") { const float v = proc->getParam (w[2]); if (std::abs (v - w[3].getFloatValue()) > (w.size() > 4 ? w[4].getFloatValue() : 0.001f)) bad (w[2] + " is " + juce::String (v, 3)); }
        else if (what == "text") { if (! seen (words)) bad ("nowhere to be read: " + words); }
        else bad ("expect what? " + rest);
    }
    bool lingers = false;
};
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
   #if JUCE_LINUX
    // (a bare X server knows no window manager's words, and its own answer to that is to end the program)
    if (auto* x = dlopen ("libX11.so.6", RTLD_LAZY)) if (auto* set = reinterpret_cast<void* (*) (int (*) (void*, void*))> (dlsym (x, "XSetErrorHandler"))) set ([] (void*, void*) { return 0; });
   #endif
    Walk w; w.out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "walk"); w.out.createDirectory();
    std::setvbuf (stdout, nullptr, _IOLBF, 0);
    for (std::string l; std::getline (std::cin, l);) w.step (juce::String (juce::CharPointer_UTF8 (l.c_str())));
    std::printf (w.wrong == 0 ? "Everything went as it is written.\n" : "%d steps did not go as they are written.\n", w.wrong); const int r = w.wrong == 0 ? 0 : 1; w.close(); return r;
}
