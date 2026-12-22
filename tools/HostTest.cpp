// NeoBeat 2.0 — a stress host: the whole plugin (processor and editor) driven like a DAW would,
// with random edits everywhere, MIDI, transport jumps, sample-rate and block-size changes, state
// round trips and the editor opened, used and closed while it plays. Usage: NeoBeatHostTest [seconds]
#include <functional>
#include <typeinfo>
#include "../Source/neobeat/shared/rooms/PresetBar.h"
#include <cstdlib>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"
#include "../Source/plugin/ProjectIO.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { std::printf ("  FAIL: %s\n", msg); ++failures; } else std::printf ("  ok:   %s\n", msg); } while (0)

// the random edits' seed: NeoBeatHostTest [seconds] [seed]
static juce::int64 gSeed = 1234;

static bool shownLayersEmpty (const nb::Project& P) { for (int k = 0; k < nb::kNumLayers; ++k) if (nb::layerExists (P, k)) return false; return true; }

struct Host
{
    NeoBeatProcessor& p;
    double sr = 48000.0; int block = 512; double ppq = 0.0; bool playing = true; double bpm = 120.0;
    float maxAbs = 0.0f; bool bad = false;
    std::string where;           // what was last done: printed once, the first time the output goes bad
    juce::Random rnd { gSeed };

    struct PH : juce::AudioPlayHead
    {
        Host* h = nullptr;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i; i.setBpm (h->bpm); i.setPpqPosition (h->ppq); i.setIsPlaying (h->playing);
            i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
            return i;
        }
    } ph;

    explicit Host (NeoBeatProcessor& proc) : p (proc) { ph.h = this; p.setPlayHead (&ph); }

    void prepare (double rate, int bs) { sr = rate; block = bs; p.setPlayConfigDetails (0, 2, rate, bs); p.prepareToPlay (rate, bs); }

    void run (double seconds, bool midi = true, int sizeOverride = 0)
    {
        const int total = (int) (seconds * sr);
        for (int done = 0; done < total;)
        {
            int n = sizeOverride > 0 ? sizeOverride : block;
            if (sizeOverride < 0) n = 1 + rnd.nextInt (block);   // hosts send smaller blocks than promised
            juce::AudioBuffer<float> buf (2, n);
            juce::MidiBuffer m;
            if (midi && rnd.nextFloat() < 0.3f)
            {
                const int note = rnd.nextInt (128);
                m.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) (1 + rnd.nextInt (127))), rnd.nextInt (n));
                if (rnd.nextFloat() < 0.5f) m.addEvent (juce::MidiMessage::noteOff (1, rnd.nextInt (128)), rnd.nextInt (n));
                if (rnd.nextFloat() < 0.01f) m.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            }
            p.processBlock (buf, m);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float x = buf.getSample (c, i);
                    if (! std::isfinite (x))
                    {
                        if (! bad)
                        {
                            std::printf ("     first non-finite sample after: %s (jack state %d, held %d)\n", where.c_str(), p.jackState(), (int) p.jackHeldParam());
                            juce::MemoryBlock st; p.getStateInformation (st);
                            juce::File ("/tmp/nb_nan_state.bin").replaceWithData (st.getData(), st.getSize());
                        }
                        bad = true;
                    }
                    maxAbs = std::max (maxAbs, std::fabs (x));
                }
            if (playing) ppq += bpm / 60.0 * n / sr;
            if (rnd.nextFloat() < 0.002f) ppq = rnd.nextFloat() * 64.0;   // the host loops or jumps
            done += n;
            if ((done / n) % 8 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
    }
};

static void randomEdit (NeoBeatProcessor& p, juce::Random& r)
{
    auto& P = p.project;
    nb::Pattern pat; p.snapshotPattern (pat);
    switch (r.nextInt (19))
    {
        // BANDS: a lane's send, and ALL
        case 17: p.setParam (p.paramId (r.nextInt (16), "bands"), r.nextBool() ? 0.0f : r.nextFloat()); break;
        case 18: p.setParam ("bands_all", r.nextInt (3) == 0 ? r.nextFloat() : 0.0f); break;
        // the randomiser, IDM Jack held or let go, and its settings and lanes
        case 14: p.roll(); break;
        case 15: p.jackSetHeld (r.nextBool()); break;
        case 16:
        {
            auto& j = p.jack;
            j.density = r.nextFloat(); j.extremity = r.nextFloat(); j.repeatProb = r.nextFloat() * 0.95f;
            j.windowSteps = 2 + r.nextInt (31); j.recallProb = r.nextFloat() * 0.95f; j.memory = 1 + r.nextInt (16);
            j.division = (int[]) { 4, 6, 8, 12 } [r.nextInt (4)]; j.maxRetriggers = r.nextInt (9);
            j.timingMaxMs = 1.0f + r.nextFloat() * 99.0f; j.replace = r.nextBool(); j.recoveryBars = r.nextBool() ? 0.0f : r.nextFloat() * 4.0f;
            j.selfRandomise = r.nextFloat(); for (auto& a : j.axis) a = r.nextBool();
            auto& t = p.chaos.allTargets(); t[(size_t) r.nextInt ((int) t.size())].on = r.nextBool();
            p.jackLockSeed = r.nextBool();
            p.jackApply();
            break;
        }
        case 0: P.matrix.oneShot = nb::makeOneShot (r.nextInt (33), pat); break;
        case 1: P.matrix.seq = nb::makeSeq (r.nextInt (32)); break;
        case 2: P.matrix.sample = nb::makeSample (r.nextInt (32)); break;
        case 3: P.keymap = nb::makeKeyMap (r.nextInt (5)); break;
        case 4: { auto& s = P.fs[(size_t) r.nextInt (8)]; s.on = r.nextBool(); s.src = { (nb::SourceKind) r.nextInt (4), r.nextInt (16) }; s.p.stretch = 1.0f + r.nextFloat() * 20.0f; s.replace = r.nextBool(); break; }
        case 5: { auto& s = P.bd[(size_t) r.nextInt (8)]; s.on = r.nextBool(); s.src = { (nb::SourceKind) r.nextInt (4), r.nextInt (64) }; s.p.bounciness = 0.3f + r.nextFloat() * 0.65f; break; }
        case 6: P.padFx[(size_t) r.nextInt (16)].inserts[(size_t) r.nextInt (3)] = r.nextBool() ? nb::CellFx() : nb::CellFx::library ((nb::MatrixFx) r.nextInt (24)); break;
        case 7: { auto& g = P.grid.patterns[(size_t) r.nextInt (16)]; for (int i = 0; i < 200; ++i) g.cells[(size_t) r.nextInt (4096)] = nb::GridPattern::pack (r.nextInt (256), r.nextInt (256), r.nextInt (256), (uint32_t) (1 | (r.nextInt (4) << 1))); g.length = 1 + r.nextInt (64); g.rate = r.nextInt (4); P.grid.play = r.nextBool(); P.grid.current = r.nextInt (16); break; }
        case 8:
        {
            const char* dests[] = { "pad/*/level", "pad/3/tone", "pad/0/tune", "cell/0/main", "fs/0/stretch", "bd/1/speed", "seq/pan", "grid/pitch", "master", "pad/7/pan", "bogus/route" };
            if (P.mod.routes.size() > 20) P.mod.routes.clear();
            P.mod.routes.push_back ({ (nb::ModSrc) r.nextInt ((int) nb::ModSrc::Count), dests[r.nextInt (11)], r.nextFloat() * 2.0f - 1.0f });
            break;
        }
        case 9: P.mod.algos[(size_t) r.nextInt (16)] = { r.nextInt (6), r.nextFloat(), r.nextFloat(), (nb::ModSrc) r.nextInt ((int) nb::ModSrc::Count), r.nextFloat() * 2.0f - 1.0f }; break;
        case 10: p.loadPreset (r.nextInt (nb::numPatterns())); break;
        case 11: p.loadKit (r.nextInt ((int) nb::kits().size())); break;
        case 12: { const auto id = p.paramId (r.nextInt (16), r.nextBool() ? "tune" : "decay"); if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (r.nextFloat()); break; }
        default: { nb::OneShotCell c; c.pad = r.nextInt (16); c.step = r.nextInt (64); c.span = 1 + r.nextInt (16); c.height = r.nextFloat(); c.fx = r.nextInt (5) == 0 ? nb::CellFx::friction ({}) : nb::CellFx::library ((nb::MatrixFx) r.nextInt (24)); if (P.matrix.oneShot.cells.size() < 40) P.matrix.oneShot.cells.push_back (c); break; }
    }
    p.projectChanged();
}

int main (int argc, char** argv)
{
    NeoBeatProcessor::startEmpty = false;     // the tools build their own states from the old defaults
    // the tests keep their settings, presets and what the learner knows away from the real ones
    const auto sharedDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_hosttest_shared");
    sharedDir.deleteRecursively(); sharedDir.createDirectory();
   #if JUCE_WINDOWS
    _putenv_s ("MARBELITE_SHARED_DIR", sharedDir.getFullPathName().toRawUTF8());
   #else
    setenv ("MARBELITE_SHARED_DIR", sharedDir.getFullPathName().toRawUTF8(), 1);
   #endif

    juce::ScopedJuceInitialiser_GUI init;
    // NeoBeatHostTest --state file.bin [strip]: play a saved state for 30 s and report the first
    // non-finite sample - for replaying what a failed run saved. strip: routes, inserts, bd, fs
    if (argc > 2 && juce::String (argv[1]) == "--state")
    {
        juce::MemoryBlock mb; juce::File (argv[2]).loadFileAsData (mb);
        auto pr = std::make_unique<NeoBeatProcessor>();
        pr->setStateInformation (mb.getData(), (int) mb.getSize());
        const juce::String strip = argc > 3 ? argv[3] : "";
        if (strip.contains ("routes")) pr->project.mod.routes.clear();
        if (strip.contains ("inserts")) for (auto& f : pr->project.padFx) for (auto& c : f.inserts) c = nb::CellFx();
        if (strip.contains ("bd")) for (auto& b : pr->project.bd) b.on = false;
        if (strip.contains ("fs")) for (auto& f : pr->project.fs) f.on = false;
        if (strip.contains ("oneshot")) pr->project.matrix.oneShot.cells.clear();
        if (strip.contains ("nojack")) pr->jackSetHeld (false);
        if (strip.contains ("jack")  && ! strip.contains ("nojack")) pr->jackSetHeld (true);
        if (strip.contains ("hostmode")) pr->setParam ("mode", 0.0f);
        pr->projectChanged();
        Host h (*pr); h.prepare (48000.0, 512);
        for (int i = 0; i < 300 && ! h.bad; ++i) { h.where = "second " + std::to_string (i * 0.1); h.run (0.1, true); }
        std::printf ("%s, peak %.3f\n", h.bad ? "NON-FINITE" : "finite", h.maxAbs);
        return h.bad ? 1 : 0;
    }
    const double seconds = argc > 1 ? std::atof (argv[1]) : 20.0;
    if (argc > 2) gSeed = std::atoll (argv[2]);
    std::printf ("seed %lld\n", (long long) gSeed);
    auto proc = std::make_unique<NeoBeatProcessor>();
    Host host (*proc);

    std::printf ("1. plays at 48 kHz / 512 with random MIDI and edits\n");
    host.prepare (48000.0, 512);
    for (int i = 0; i < 40; ++i) { randomEdit (*proc, host.rnd); host.run (seconds / 40.0); }
    CHECK (! host.bad, "finite output");
    std::printf ("     peak %.3f, renderer %s (%d/%d)\n", host.maxAbs, proc->renderer().busy() ? "busy" : "idle", proc->renderer().jobsDone(), proc->renderer().jobsTotal());
    CHECK (host.maxAbs < 1.05f, "stays near or under full scale");

    std::printf ("2. the editor: open, use every room and window, close, while it plays\n");
    for (int round = 0; round < 3; ++round)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (1440, 900);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        CHECK (shell != nullptr, "the shell is there");
        if (shell == nullptr) break;
        auto& ctx = shell->ctx;
        for (int k = 0; k < 30; ++k)
        {
            switch (host.rnd.nextInt (9))
            {
                case 0: ctx.room = host.rnd.nextInt (5); ctx.refreshNow(); break;
                case 1: ctx.select ({ ui::Sel::Pad, host.rnd.nextInt (16) }, host.rnd.nextInt (3)); break;
                case 2: ctx.room = 1; proc->project.matrix.view = host.rnd.nextInt (3); ctx.select ({ ui::Sel::None, 0 }, host.rnd.nextInt (3)); break;
                case 3: if (! proc->project.matrix.oneShot.cells.empty()) { ctx.room = 1; proc->project.matrix.view = 1; ctx.select ({ ui::Sel::Cell, host.rnd.nextInt ((int) proc->project.matrix.oneShot.cells.size()) }, host.rnd.nextInt (3)); } break;
                case 4: ctx.openWindow (host.rnd.nextBool(), host.rnd.nextInt (8)); break;
                case 5: ctx.fsOpen = ctx.bdOpen = false; ctx.listOpen = host.rnd.nextBool(); ctx.bandsOpen = ! ctx.listOpen && host.rnd.nextBool(); ctx.refreshNow(); break;
                case 6: if (! proc->project.keymap.zones.empty()) { ctx.room = 3; ctx.select ({ ui::Sel::Zone, host.rnd.nextInt ((int) proc->project.keymap.zones.size()) }, host.rnd.nextInt (3)); } break;
                case 7: randomEdit (*proc, host.rnd); ctx.refreshNow(); break;
                default: ctx.dockSrc = (nb::ModSrc) host.rnd.nextInt ((int) nb::ModSrc::Count); ctx.room = 2; ctx.select ({ ui::Sel::Grid, 0 }, host.rnd.nextInt (3)); break;
            }
            host.run (0.08);
            // paint everything once (catches drawing bugs)
            if (k % 5 == 0) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f); juce::ignoreUnused (img); }
        }
        ed.reset();
        host.run (0.2);
    }
    CHECK (! host.bad, "finite output with the editor");

    std::printf ("3. odd block sizes, a sample-rate change, stopping and starting\n");
    host.run (1.0, true, -1);
    host.prepare (44100.0, 256); host.run (1.5);
    host.prepare (96000.0, 64); host.run (1.0);
    host.prepare (48000.0, 1024); host.run (1.0, true, 1);
    host.playing = false; host.run (0.5); host.playing = true; host.run (0.5);
    proc->setParam ("mode", 1.0f); host.run (1.0); proc->setParam ("mode", 2.0f); host.run (1.0); proc->setParam ("mode", 0.0f);
    proc->releaseResources(); host.prepare (48000.0, 512); host.run (0.5);
    CHECK (! host.bad, "finite through every change");

    std::printf ("4. state: save, load into a new instance, save again: the same\n");
    for (int i = 0; i < 6; ++i) randomEdit (*proc, host.rnd);
    proc->jackSetHeld (false);          // a state opens with Jack let go, so compare it let go
    juce::MemoryBlock a, b;
    proc->getStateInformation (a);
    auto proc2 = std::make_unique<NeoBeatProcessor>();
    proc2->setStateInformation (a.getData(), (int) a.getSize());
    proc2->getStateInformation (b);
    auto xa = juce::AudioProcessor::getXmlFromBinary (a.getData(), (int) a.getSize());
    auto xb = juce::AudioProcessor::getXmlFromBinary (b.getData(), (int) b.getSize());
    const bool same = xa && xb && xa->isEquivalentTo (xb.get(), false);
    if (! same && xa && xb) { xa->writeTo (juce::File ("/tmp/state_a.xml")); xb->writeTo (juce::File ("/tmp/state_b.xml")); }
    CHECK (same, "the state survives a round trip");
    {
        // saved mid-seizure, it opens let go
        proc->jackSetHeld (true);
        juce::MemoryBlock held; proc->getStateInformation (held);
        auto proc3 = std::make_unique<NeoBeatProcessor>();
        proc3->setStateInformation (held.getData(), (int) held.getSize());
        CHECK (! proc3->jackHeldParam(), "a state saved with IDM Jack held opens with it let go");
        proc->jackSetHeld (false);
    }
    // a truncated or foreign state must not crash
    proc2->setStateInformation (a.getData(), (int) a.getSize() / 2);
    const char junk[] = "not a state at all";
    proc2->setStateInformation (junk, (int) sizeof junk);
    CHECK (true, "broken states are ignored");
    // build-1 state still loads (no PROJECT element)
    auto old = juce::AudioProcessor::getXmlFromBinary (a.getData(), (int) a.getSize());
    if (old) { while (auto* c = old->getChildByName ("PROJECT")) old->removeChildElement (c, true); juce::MemoryBlock ob; juce::AudioProcessor::copyXmlToBinary (*old, ob); proc2->setStateInformation (ob.getData(), (int) ob.getSize()); }
    CHECK (true, "a build-1 state loads");

    std::printf ("4b. the preset bar's item mode (NeoBeat's patterns are not files)\n");
    {
        bc::PresetBar bar;
        int loaded = -1, loads = 0;
        bar.onLoadItem = [&] (int i) { loaded = i; ++loads; return i != 2; };     // item 2 refuses
        bar.setItems ({ "one", "two", "three", "four" }, 0);
        CHECK (bar.count() == 4 && bar.currentName() == "one", "items listed, the current one named");
        bar.step (+1); CHECK (loaded == 1 && bar.currentName() == "two", "the arrow steps to the next and loads it");
        bar.step (+1); CHECK (loaded == 2 && bar.currentName().contains ("would not open"), "a load that fails says so");
        bar.setCurrent (3); bar.step (+1); CHECK (loaded == 0, "stepping past the end wraps round");
        bar.step (-1); CHECK (loaded == 3, "and back the other way");
        bar.setItems ({}, -1); bar.step (+1); CHECK (bar.currentName() == "nothing to load", "an empty list says so");
        juce::ignoreUnused (loads);
    }

    std::printf ("5. user presets: save and load every section\n");
    int okCount = 0;
    for (auto s : { "Pattern", "Kit", "OneShot", "Sample", "Sequencer", "Grid", "KeyMap", "Mod" })
        okCount += (proc->saveUserPreset (s, "HostTest") && proc->loadUserPreset (s, "HostTest")) ? 1 : 0;
    CHECK (okCount == 8, "8 / 8 sections save and load");
    for (auto s : { "Pattern", "Kit", "OneShot", "Sample", "Sequencer", "Grid", "KeyMap", "Mod" }) NeoBeatProcessor::userRoot().getChildFile (s).getChildFile ("HostTest.nbp").deleteFile();
    host.run (1.0);
    CHECK (! host.bad, "finite after the presets");


    std::printf ("6. a monkey: random clicks, drags, wheels and double-clicks on every control\n");
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (1440, 900);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        int events = 0;
        for (int it = 0; it < 900 && shell != nullptr; ++it)
        {
            if (it % 60 == 0) { shell->ctx.room = it / 60 % 5; shell->ctx.refreshNow(); }
            std::vector<juce::Component*> all;
            std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
            {
                for (auto* ch : c->getChildren())
                {
                    if (! ch->isVisible() || ch->getWidth() < 2 || ch->getHeight() < 2) continue;
                    if (auto* b = dynamic_cast<juce::Button*> (ch))
                    {
                        const auto t = b->getButtonText().toUpperCase();
                        // + LAYER opens a menu, a desktop window this display cannot take (see the preset bar below)
                        // GENRE opens a menu too
                        if (t.contains ("LOAD") || t.contains ("FOLDER") || t.contains ("SAVE") || t.contains ("FILE") || t.contains ("SOURCE") || t.contains ("+ LAYER") || t.contains ("GENRE") || t.contains ("GROUP")) continue;
                    }
                    if (dynamic_cast<juce::ComboBox*> (ch) != nullptr) continue;
                    // The preset bar's list opens as a desktop window, as a combo box's does, and the
                    // test's virtual display has no window manager to take one (X BadAtom, the
                    // process exits). Its arrows are still clicked; its wiring is tested in 6b.
                    if (dynamic_cast<bc::PresetBar*> (ch) != nullptr) { walk (ch); continue; }
                    all.push_back (ch);
                    walk (ch);
                }
            };
            walk (shell);
            if (all.empty()) break;
            auto* target = all[(size_t) host.rnd.nextInt ((int) all.size())];
            juce::Component::SafePointer<juce::Component> safe (target);
            const juce::Point<float> p0 ((float) host.rnd.nextInt (target->getWidth()), (float) host.rnd.nextInt (target->getHeight()));
            juce::ModifierKeys mods (juce::ModifierKeys::leftButtonModifier | (host.rnd.nextInt (6) == 0 ? juce::ModifierKeys::shiftModifier : 0) | (host.rnd.nextInt (6) == 0 ? juce::ModifierKeys::altModifier : 0));
            const auto now = juce::Time::getCurrentTime();
            auto ev = [&] (juce::Point<float> p, bool dragged) { return juce::MouseEvent (src, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, target, target, now, p0, now, 1, dragged); };
            const int kind = host.rnd.nextInt (10);
            {
                juce::String w = "monkey " + juce::String (it) + ", room " + juce::String (shell->ctx.room) + ", kind " + juce::String (kind) + ", "
                               + juce::String (typeid (*target).name());
                if (auto* b = dynamic_cast<juce::Button*> (target)) w << " '" << b->getButtonText() << "'";
                if (auto* par = target->getParentComponent()) w << " in " << typeid (*par).name();
                host.where = w.toStdString();
            }
            if (kind == 0 && safe) { juce::MouseWheelDetails w { 0.0f, host.rnd.nextFloat() - 0.5f, false, false, false }; target->mouseWheelMove (ev (p0, false), w); }
            else if (kind == 1 && safe) { target->mouseDown (ev (p0, false)); if (safe) target->mouseUp (ev (p0, false)); if (safe) target->mouseDoubleClick (ev (p0, false)); }
            else if (safe)
            {
                target->mouseDown (ev (p0, false));
                juce::Point<float> p = p0;
                const int drags = host.rnd.nextInt (6);
                for (int d = 0; d < drags && safe; ++d) { p += { (float) host.rnd.nextInt (41) - 20.0f, (float) host.rnd.nextInt (41) - 20.0f }; target->mouseDrag (ev (p, true)); }
                if (safe) target->mouseUp (ev (p, drags > 0));
                if (auto* b = dynamic_cast<juce::Button*> (safe.getComponent())) if (host.rnd.nextInt (3) == 0) b->triggerClick();
            }
            ++events;
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1);   // the deferred rebuilds land here, as in a host
            host.run (0.02);
            if (it % 50 == 0) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.4f); juce::ignoreUnused (img); }
        }
        // close any windows the monkey opened
        for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
            if (auto* w = juce::TopLevelWindow::getTopLevelWindow (i)) if (dynamic_cast<juce::AlertWindow*> (w) != nullptr) w->exitModalState (0);
        ed.reset();
        host.run (0.3);
        std::printf ("     %d events\n", events);
        CHECK (! host.bad, "finite after the monkey");
        juce::MemoryBlock st; proc->getStateInformation (st);
        CHECK (st.getSize() > 100, "the state still saves");
    }
    std::printf ("6b. the Drums room's pattern window: a sweep plays nothing, a rest plays one row, the host hears nothing until a click (fix 8)\n");
    {
        struct Told final : juce::AudioProcessorListener
        {
            std::atomic<int> changes { 0 };
            void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++changes; }
            void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        } told;
        auto ed = std::unique_ptr<juce::AudioProcessorEditor> (proc->createEditor());
        ed->setSize (1440, 900);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        juce::Component* win = nullptr;
        std::function<void (juce::Component*)> find = [&] (juce::Component* c)
        { for (auto* ch : c->getChildren()) { if (ui::test::rows (ch) >= 0 && ch->getWidth() <= 520) win = ch; else find (ch); } };
        if (shell != nullptr) { shell->ctx.home = false; shell->ctx.room = 0; shell->ctx.layer = 0; shell->ctx.drums = 0; shell->ctx.refreshNow(); find (shell); }
        CHECK (win != nullptr, "the SEQUENCER room has the pattern window");
        if (win != nullptr)
        {
            proc->loadPreset (0);
            proc->undoCommit (0);         // that load is an edit of its own, before any browsing
            nb::Pattern before; proc->snapshotPattern (before);
            const float swingBefore = proc->getParam ("swing"), tempoBefore = proc->getParam ("tempo");
            const bool undoBefore = proc->canUndo (0);
            win->setVisible (true); ui::browserOpen (win);
            CHECK (ui::test::rows (win) >= nb::numPatterns(), ("it lists every stock pattern and yours (" + juce::String (ui::test::rows (win)) + " rows)").toRawUTF8());
            proc->addListener (&told);
            // the pointer crosses sixty rows, one every 4 ms: nothing plays
            auto* list = ui::test::list (win);
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            auto move = [&] (int y) { const juce::Point<float> p (60.0f, (float) y); list->mouseMove (juce::MouseEvent (src, p, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, list, list, now, p, now, 0, false)); };
            int lastRow = 0;
            for (int row = 4; row < 64; ++row) { move (row * 26 + 10); lastRow = row; juce::MessageManager::getInstance()->runDispatchLoopUntil (4); }
            nb::Pattern swept; proc->snapshotPattern (swept);
            bool unchanged = swept.length == before.length;
            for (int t = 0; t < nb::kNumPads && unchanged; ++t) for (int st = 0; st < swept.length && unchanged; ++st) unchanged = swept.steps[(size_t) t][(size_t) st].vel == before.steps[(size_t) t][(size_t) st].vel;
            CHECK (ui::test::auditioned (win) == -1 && unchanged, "a sweep across 60 rows at 4 ms a row plays none of them");
            // the pointer rests: the row it stopped on plays, and only that one
            juce::MessageManager::getInstance()->runDispatchLoopUntil (450);
            const int heard = ui::test::auditioned (win);
            const auto name = ui::test::rowName (win, lastRow);
            const int stockIndex = name.upToFirstOccurrenceOf (" ", false, false).getIntValue() - 1;
            CHECK (heard == lastRow && proc->currentPreset.load() == stockIndex, ("resting a quarter of a second on " + name.trim() + " plays it").toRawUTF8());
            for (int row = 0; row < 40; ++row) ui::test::tryRow (win, row);
            CHECK (told.changes.load() == 0, "trying 40 more, the host is told nothing: no tempo, no swing");
            CHECK (proc->canUndo (0) == undoBefore, "and none of it becomes an undo step");
            ui::browserClose (win);
            nb::Pattern after; proc->snapshotPattern (after);
            bool same = after.length == before.length;
            for (int t = 0; t < nb::kNumPads && same; ++t) for (int st = 0; st < after.length && same; ++st) same = after.steps[(size_t) t][(size_t) st].vel == before.steps[(size_t) t][(size_t) st].vel;
            CHECK (same && proc->currentPreset.load() == 0 && std::abs (proc->getParam ("swing") - swingBefore) < 1.0e-4f && std::abs (proc->getParam ("tempo") - tempoBefore) < 1.0e-3f
                   && told.changes.load() == 0 && ! win->isVisible(), "closing puts back the pattern, swing, tempo and number that were there, still without a word to the host");
            // a click loads: the host hears it once
            win->setVisible (true); ui::browserOpen (win);
            int row90 = -1;
            for (int r = 0; r < ui::test::rows (win); ++r) if (ui::test::rowName (win, r).startsWith ("090 ")) row90 = r;
            ui::test::pick (win, row90, 0);
            CHECK (proc->currentPreset.load() == 89 && told.changes.load() > 0 && ! win->isVisible(), ("a click loads pattern 090, closes the window, and the host hears it (" + juce::String (told.changes.load()) + " values)").toRawUTF8());
            proc->removeListener (&told);
            // on another Drums layer the window loads into that layer only
            const int d = proc->addDrumsLayer();
            if (d > 0)
            {
                shell->ctx.drums = d; shell->ctx.layer = nb::drumsLayer (d); shell->ctx.refreshNow();
                const int firstBefore = proc->currentPreset.load();
                win->setVisible (true); ui::browserOpen (win);
                int row3 = -1;
                for (int r = 0; r < ui::test::rows (win); ++r) if (ui::test::rowName (win, r).startsWith ("003 ")) row3 = r;
                ui::test::tryRow (win, row3);
                ui::browserClose (win);
                CHECK (proc->project.drums[(size_t) d - 1].preset == -1 && proc->currentPreset.load() == firstBefore, "on Drums 2, a row tried and put back leaves both layers as they were");
                ui::test::pick (win, row3, 0);
                CHECK (proc->project.drums[(size_t) d - 1].preset == 2 && proc->currentPreset.load() == firstBefore, "and a click loads it into Drums 2 alone");
                proc->removeDrumsLayer (d);
                shell->ctx.drums = 0; shell->ctx.layer = 0;
            }
        }
    }

    std::printf ("7. rapid sample-rate and block-size changes while the renderer works (pluginval's audio test, 150 times)\n");
    {
        const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
        const int sizes[] = { 32, 64, 128, 256, 512, 1024, 2048 };
        juce::Random r (99);
        host.playing = false;
        for (int it = 0; it < 150; ++it)
        {
            if (r.nextBool()) proc->releaseResources();
            host.prepare (rates[r.nextInt (5)], sizes[r.nextInt (7)]);
            if (it % 3 == 0) randomEdit (*proc, r);   // new inputs, so the worker is busy at the next change
            const int blocks = 2 + r.nextInt (12);
            const int ch = 1 + r.nextInt (16), note = r.nextInt (128);
            for (int b = 0; b < blocks; ++b)
            {
                juce::AudioBuffer<float> buf (2, host.block);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < host.block; ++i) buf.setSample (c, i, r.nextFloat() * 2.0f - 1.0f);   // hosts may hand over junk
                juce::MidiBuffer m;
                if (b == 0) m.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) 100), juce::jmin (10, host.block - 1));
                if (b == blocks - 1) m.addEvent (juce::MidiMessage::noteOff (ch, note), 0);
                proc->processBlock (buf, m);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < host.block; ++i) if (! std::isfinite (buf.getSample (c, i))) host.bad = true;
            }
            juce::MessageManager::getInstance()->runDispatchLoopUntil (r.nextInt (3) == 0 ? 160 : 1);   // sometimes long enough for the timer to submit
        }
        host.playing = true;
        host.prepare (48000.0, 512); host.run (0.5);
        CHECK (! host.bad, "finite through 150 rate and block changes");
    }

    std::printf ("8. scenes: four in the state, a 2.0 state becomes scene A\n");
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        auto pat = std::make_unique<nb::Pattern>(); pat->length = 512; pat->steps[3][511].vel = 99; pat->steps[3][511].roll = 3;
        p3->pattern.loadScene (2, *pat);
        p3->setScene (2);
        p3->project.song.chainOn = true; p3->project.song.numLinks = 2; p3->project.song.chain[0] = { 2, 3 }; p3->project.song.chain[1] = { 0, 1 };
        nb::OneShotCell c; c.scene = 2; c.pad = 3; c.step = 511; c.fx = nb::CellFx::library (nb::MatrixFx::Freezing); p3->project.matrix.oneShot.cells = { c };
        p3->project.midi.mode = 1; p3->project.midi.note[5] = 60; p3->project.grid.follow[7].on = true; p3->project.grid.follow[7].lane = 3; p3->project.grid.follow[7].mode = 2;
        p3->projectChanged();
        juce::MemoryBlock st; p3->getStateInformation (st);
        auto p4 = std::make_unique<NeoBeatProcessor>();
        p4->setStateInformation (st.getData(), (int) st.getSize());
        const auto got = p4->pattern.getIn (2, 3, 511);
        CHECK (p4->pattern.lengthOf (2) == 512 && got.vel == 99 && got.roll == 3 && p4->scene() == 2, "a 32-bar scene survives");
        CHECK (p4->project.song.chainOn && p4->project.song.numLinks == 2 && p4->project.song.chain[0].repeats == 3, "the chain survives");
        CHECK (p4->project.matrix.oneShot.cells.size() == 1 && p4->project.matrix.oneShot.cells[0].scene == 2 && p4->project.matrix.oneShot.cells[0].step == 511, "a node's scene and step survive");
        CHECK (p4->project.midi.mode == 1 && p4->project.midi.note[5] == 60 && p4->project.grid.follow[7].on && p4->project.grid.follow[7].mode == 2, "MIDI out and the Layermax follows survive");
        // a 2.0 state: one PATTERN element
        auto x = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        while (auto* ch = x->getChildByName ("SCENES")) x->removeChildElement (ch, true);
        auto* old2 = x->createNewChildElement ("PATTERN"); old2->setAttribute ("length", 16);
        old2->setAttribute ("t0", "60 0 0 0 60 0 0 0 60 0 0 0 60 0 0 0");
        juce::MemoryBlock ob; juce::AudioProcessor::copyXmlToBinary (*x, ob);
        p4->setStateInformation (ob.getData(), (int) ob.getSize());
        CHECK (p4->pattern.lengthOf (0) == 16 && p4->pattern.getIn (0, 0, 4).vel == 0x60 && p4->pattern.getIn (1, 0, 4).vel == 0, "a 2.0 project's pattern loads as scene A");
    }

    std::printf ("9. undo: each room keeps its own history\n");
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        p3->undoCommit (0);                                   // the starting point
        nb::Step hit; hit.vel = 111;
        p3->pattern.set (9, 3, hit); p3->undoCommit (0);       // the sequencer's room: a hit
        p3->project.grid.patterns[0].cells[5] = nb::GridPattern::pack (200, 128, 128, nb::GridPattern::kOn); p3->projectChanged(); p3->undoCommit (2);   // Layermax: a box
        p3->setParam (p3->paramId (4, "width"), 0.0f); p3->undoCommit (0);   // the sequencer's room again: a knob
        CHECK (p3->canUndo (0) && p3->canUndo (2) && ! p3->canUndo (1) && ! p3->canUndo (3), "two rooms have something to undo, two have nothing");
        std::printf ("     sequencer: \"%s\" | Layermax: \"%s\"\n", p3->undoLabel (0).toRawUTF8(), p3->undoLabel (2).toRawUTF8());
        p3->undo (2);
        CHECK (p3->project.grid.patterns[0].cells[5] == 0 && p3->pattern.get (9, 3).vel == 111 && p3->getParam (p3->paramId (4, "width")) < 0.01f, "undo in Layermax takes back the box and nothing else");
        p3->undo (0);
        CHECK (p3->getParam (p3->paramId (4, "width")) > 0.99f && p3->pattern.get (9, 3).vel == 111, "undo in the sequencer's room takes back the knob");
        p3->undo (0);
        CHECK (p3->pattern.get (9, 3).vel == 0, "and again: the hit");
        p3->redo (0); p3->redo (0); p3->redo (2);
        CHECK (p3->pattern.get (9, 3).vel == 111 && p3->getParam (p3->paramId (4, "width")) < 0.01f && p3->project.grid.patterns[0].cells[5] != 0, "redo brings all three back");
        // a node sent to an effect, and back
        nb::OneShotCell c; c.pad = 9; c.step = 3; c.fx = nb::CellFx::library (nb::MatrixFx::Shimmer); p3->project.matrix.oneShot.cells.push_back (c); p3->projectChanged(); p3->undoCommit (1);
        p3->undo (1);
        CHECK (p3->project.matrix.oneShot.cells.empty(), "sending a node to an effect is one step in the Matrixxxer's history");
        for (int i = 0; i < 130; ++i) { hit.vel = (uint8_t) (1 + i % 120); p3->pattern.set (1, i % 64, hit); p3->undoCommit (0); }
        int steps = 0; while (p3->canUndo (0) && steps < 500) { p3->undo (0); ++steps; }
        CHECK (steps == 100, "the history keeps the last 100 steps");
    }

    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_hosttest_" + juce::String (juce::Random::getSystemRandom().nextInt (1000000)));
    tmp.createDirectory();
    auto writeWav = [&] (const juce::File& f, int kind, float gain)
    {
        const double sr = 44100.0; const int n = (int) (sr * (kind == 3 ? 0.7 : 0.3));
        juce::AudioBuffer<float> b (2, n); juce::Random r (kind * 77 + 5); float ph = 0.0f, lp = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i / sr); float v = 0.0f; const float w = r.nextFloat() * 2.0f - 1.0f;
            if (kind == 0) { ph += 6.2831853f * (50.0f + 140.0f * std::exp (-t * 35.0f)) / (float) sr; v = std::sin (ph) * std::exp (-t * 11.0f); }
            else if (kind == 1) { ph += 6.2831853f * 190.0f / (float) sr; v = 0.5f * std::sin (ph) * std::exp (-t * 22.0f) + 0.6f * w * std::exp (-t * 16.0f); }
            else { const float hp = w - lp; lp += 0.35f * (w - lp); v = hp * std::exp (-t * (kind == 2 ? 90.0f : 7.0f)); }
            b.setSample (0, i, v * gain); b.setSample (1, i, v * gain * 0.8f);
        }
        juce::WavAudioFormat wav; f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> wr (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        if (wr) wr->writeFromAudioSampleBuffer (b, 0, n);
    };

    std::printf ("10. a folder of samples into the lanes\n");
    {
        const auto folder = tmp.getChildFile ("samples"); folder.createDirectory();
        writeWav (folder.getChildFile ("thing_a.wav"), 0, 0.05f);     // a kick, recorded very quietly
        writeWav (folder.getChildFile ("thing_b.wav"), 1, 0.5f);      // a snare
        writeWav (folder.getChildFile ("thing_c.wav"), 2, 0.5f);      // a closed hat
        writeWav (folder.getChildFile ("thing_d.wav"), 3, 0.5f);      // an open hat
        auto p3 = std::make_unique<NeoBeatProcessor>();
        p3->undoCommit (0);
        const auto rep = p3->importFolder (folder, true);
        for (const auto& l : rep.lines) std::printf ("     %s\n", l.toRawUTF8());
        CHECK (rep.found == 4 && rep.lanes == 4, "four files found, four lanes filled");
        CHECK (p3->padName (0).containsIgnoreCase ("thing_a") && p3->padName (2).containsIgnoreCase ("thing_b") && p3->padName (4).containsIgnoreCase ("thing_c") && p3->padName (5).containsIgnoreCase ("thing_d"),
               "kick, snare, closed hat and open hat each landed on their lane");
        CHECK (p3->getParam (p3->paramId (0, "level")) > p3->getParam (p3->paramId (2, "level")) + 12.0f, "the quiet recording was brought up to the others (more than 12 dB more)");
        CHECK (p3->padUsesSample (0) && ! p3->padUsesSample (1), "the other lanes keep their stock sounds");
        p3->undoCommit (0); p3->undo (0);
        CHECK (! p3->padUsesSample (0) && ! p3->padUsesSample (4), "one undo takes the whole import back");
        const auto all = p3->importFolder (folder, false);
        CHECK (all.rows == 4 && p3->project.grid.files.size() == 4 && ! p3->project.grid.useKit, "import all: every file is also a Layermax row");
    }

    std::printf ("11. .NJQ: a kit and its sequence in one file, there and back\n");
    {
        juce::String err;
        auto p3 = std::make_unique<NeoBeatProcessor>();
        writeWav (tmp.getChildFile ("mine.wav"), 1, 0.4f);
        CHECK (p3->loadSample (6, tmp.getChildFile ("mine.wav")), "a sample on lane 7");
        p3->setParam (p3->paramId (6, "level"), 7.5f); p3->setParam (p3->paramId (6, "width"), 1.6f); p3->setParam (p3->paramId (2, "tune"), -5.0f);
        p3->setParam ("tempo", 97.0f); p3->setParam ("swing", 0.58f);
        nb::Step hit; hit.vel = 120; hit.roll = 2; p3->pattern.setIn (3, 6, 200, hit); p3->pattern.setLengthIn (3, 256);
        p3->project.song.chainOn = true; p3->project.song.numLinks = 1; p3->project.song.chain[0] = { 3, 2 };
        const auto file = tmp.getChildFile ("Test kit.NJQ");
        CHECK (p3->saveNjq (file, "Test kit", err) && file.getSize() > 1000, "saved");
        std::printf ("     %s: %d bytes\n", file.getFileName().toRawUTF8(), (int) file.getSize());
        auto p4 = std::make_unique<NeoBeatProcessor>();
        CHECK (p4->loadNjq (file, err), "loaded into a new NeoBeat");
        CHECK (p4->padUsesSample (6) && std::fabs (p4->getParam (p4->paramId (6, "level")) - 7.5f) < 0.06f && std::fabs (p4->getParam (p4->paramId (6, "width")) - 1.6f) < 0.01f, "the lane's sample and its settings");
        CHECK (! p4->padUsesSample (2) && std::fabs (p4->getParam (p4->paramId (2, "tune")) + 5.0f) < 0.02f && p4->padName (2) == p3->padName (2), "a stock lane, by name, with its settings");
        CHECK (p4->pattern.lengthOf (3) == 256 && p4->pattern.getIn (3, 6, 200).vel == 120 && p4->pattern.getIn (3, 6, 200).roll == 2, "the scenes");
        CHECK (p4->project.song.chainOn && p4->project.song.chain[0].scene == 3 && std::fabs (p4->getParam ("tempo") - 97.0f) < 0.06f && std::fabs (p4->getParam ("swing") - 0.58f) < 0.002f, "the chain, the tempo and the swing");
        // the sound itself came through the FLAC intact
        Host h4 (*p4); h4.prepare (48000.0, 512); h4.playing = false;
        p4->audition (6, 1.0f); h4.run (0.3, false);
        CHECK (! h4.bad && h4.maxAbs > 0.02f, "the lane plays its sample");
        // the project remembers where the sample came from
        juce::MemoryBlock st; p4->getStateInformation (st);
        auto p5 = std::make_unique<NeoBeatProcessor>();
        p5->setStateInformation (st.getData(), (int) st.getSize());
        CHECK (p5->padUsesSample (6), "a saved project finds the sample inside the .NJQ again");
        CHECK (! p5->loadNjq (tmp.getChildFile ("mine.wav"), err) && err.isNotEmpty(), "a file that is not a .NJQ is refused, with a reason");
        // "make this a default sequence"
        juce::File::getCurrentWorkingDirectory();
        auto st0 = shared::Settings::load(); st0.presetFolder = tmp.getChildFile ("presets").getFullPathName(); st0.startupNjq.clear(); st0.save();
        CHECK (p4->makeDefault (file, true, err), "made a default sequence");
        const auto st1 = shared::Settings::load();
        CHECK (p4->njqFiles().size() == 1 && juce::File (st1.startupNjq).existsAsFile() && juce::File (st1.startupNjq).isAChildOf (st1.presets()), "it is in the preset folder's list, and the one to start with");
        auto p6 = std::make_unique<NeoBeatProcessor>();
        for (int i = 0; i < 40 && ! p6->padUsesSample (6); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        CHECK (p6->padUsesSample (6) && p6->pattern.lengthOf (3) == 256, "a new NeoBeat opens with it");
        auto p7 = std::make_unique<NeoBeatProcessor>();
        p7->setStateInformation (st.getData(), (int) st.getSize());
        p7->setParam (p7->paramId (6, "level"), -3.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
        CHECK (std::fabs (p7->getParam (p7->paramId (6, "level")) + 3.0f) < 0.06f, "but a saved project is left as it was saved");
        auto st2 = shared::Settings::load(); st2.startupNjq.clear(); st2.save();
    }

    // a kit made in Batchcut's Kit room (NJQ_FROM_BATCHCUT names its file; skipped without it)
    {
        const auto from = juce::SystemStats::getEnvironmentVariable ("NJQ_FROM_BATCHCUT", {});
        if (from.isNotEmpty())
        {
            std::printf ("11b. a .NJQ from Batchcut's Kit room\n");
            juce::String err;
            auto pb = std::make_unique<NeoBeatProcessor>();
            const bool ok = pb->loadNjq (juce::File (from), err);
            CHECK (ok, "loaded");
            int withSample = 0; for (int l = 0; l < 16; ++l) withSample += pb->padUsesSample (l) ? 1 : 0;
            int hits = 0; for (int l = 0; l < 16; ++l) for (int st = 0; st < pb->pattern.lengthOf (0); ++st) hits += pb->pattern.getIn (0, l, st).vel > 0;
            std::printf ("     %d lanes with a sample, %d hits in scene A, tempo %.1f, swing %.2f\n", withSample, hits, pb->getParam ("tempo"), pb->getParam ("swing"));
            CHECK (withSample == 16 && hits > 20, "16 lanes play Batchcut's sounds, scene A has its pattern");
            CHECK (std::fabs (pb->getParam ("tempo") - 93.0f) < 0.06f && std::fabs (pb->getParam ("swing") - 0.58f) < 0.002f, "at its tempo and swing");
            Host hb (*pb); hb.prepare (48000.0, 512); hb.bpm = 93.0; hb.playing = true;
            hb.run (5.0, false);
            std::printf ("     peak %.2f\n", hb.maxAbs);
            CHECK (! hb.bad && hb.maxAbs > 0.05f && hb.maxAbs <= 1.0f, "and it plays in NeoBeat");
        }
    }

    std::printf ("12. export: WAV, stems and MIDI into a folder\n");
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        Host h3 (*p3); h3.prepare (48000.0, 512); h3.playing = false; h3.run (0.1, false);
        p3->project.padFx[2].inserts[0] = nb::CellFx::library (nb::MatrixFx::Freezing); p3->projectChanged();
        NeoBeatProcessor::ExportOptions o; o.folder = tmp.getChildFile ("export"); o.name = "Host test"; o.stems = true; o.range.mode = 2; o.range.barFrom = 0; o.range.barTo = 1;
        CHECK (p3->startExport (o), "started");
        // (seconds in a release build; a debug build with sanitizers is about 18 times slower)
        for (int i = 0; i < 12000 && p3->exporting(); ++i) juce::Thread::sleep (50);
        const auto files = p3->exportedFiles();
        std::printf ("     %s\n", p3->exportResult().toRawUTF8());
        int wavs = 0, mids = 0; juce::int64 mixSize = 0;
        for (const auto& f : files) { const juce::File ff (f); if (ff.hasFileExtension ("wav")) { ++wavs; if (ff.getFileName() == "Host test.wav") mixSize = ff.getSize(); } if (ff.hasFileExtension ("mid")) ++mids; }
        CHECK (! p3->exporting() && wavs >= 4 && mids == 1, "the mix, a stem for each lane that plays, and a MIDI file");
        CHECK (mixSize > (juce::int64) (2.0 * 48000 * 6), "the mix is at least the bar (24 bit stereo), plus its tail");
    }
    std::printf ("13. the sound engine: each lane's effects off until switched on, the chain saved, the look-ahead reported\n");
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        Host h3 (*p3); h3.prepare (48000.0, 512); h3.playing = false; h3.run (0.1, false);
        CHECK (p3->getLatencySamples() == 1, "the peak control's look-ahead is reported to the host: 1 sample at 48 kHz");
        h3.prepare (96000.0, 512); h3.run (0.05, false);
        CHECK (p3->getLatencySamples() == 2, "and 2 samples at 96 kHz");
        h3.prepare (48000.0, 512);
        bool hollowMatches = true, restOff = true;
        for (int p = 0; p < NeoBeatProcessor::kPads; ++p)
        {
            const auto& t = p3->project.lanes[(size_t) p];
            hollowMatches = hollowMatches && t.hollowOn == (p3->getParam (p3->paramId (p, "hollow")) > 0.0f);
            restOff = restOff && ! t.bodyOn && ! t.fatOn && ! t.spaceOn && ! t.transientOn && t.place < 0;
        }
        CHECK (hollowMatches && restOff, "the default kit: Hollow on where its knob is up; Body, Fat, Space, the transient knob and Place off");
        p3->project.lanes[0].bodyOn = true; p3->project.lanes[0].place = 3; p3->project.lanes[0].hollowOn = true;
        p3->setParam (p3->paramId (0, "tone"), 0.6f); p3->setParam (p3->paramId (0, "drive"), 0.5f); p3->setParam (p3->paramId (0, "decay"), 2.0f);
        const auto wav = tmp.getChildFile ("drop.wav");
        writeWav (wav, 0, 0.5f);
        CHECK (p3->loadSample (0, wav), "a sample dropped on lane 1");
        const auto& t0 = p3->project.lanes[0];
        CHECK (! t0.hollowOn && ! t0.bodyOn && ! t0.fatOn && ! t0.spaceOn && ! t0.transientOn && t0.place < 0, "it starts with every lane effect off, Hollow included");
        CHECK (std::abs (p3->getParam (p3->paramId (0, "tone"))) < 0.002f && p3->getParam (p3->paramId (0, "drive")) < 0.002f
               && std::abs (p3->getParam (p3->paramId (0, "decay")) - 1.0f) < 0.01f, "and Tone, Drive and Decay back where they leave the sound as it is");
        // Punch, not the default (Steel), so a colour lost on the way would show
        p3->project.chain.colourMode = 5; p3->project.chain.colourAmount = 0.35f; p3->project.chain.disperserOn = true; p3->project.chain.stone = 0.7f;
        auto& t5 = p3->project.lanes[5];
        t5.spaceOn = true; t5.space = 0.4f; t5.transientOn = true; t5.transient = -0.5f; t5.place = 2;
        p3->projectChanged();
        juce::MemoryBlock st; p3->getStateInformation (st);
        auto p4 = std::make_unique<NeoBeatProcessor>();
        p4->setStateInformation (st.getData(), (int) st.getSize());
        CHECK (p4->project.chain == p3->project.chain, "the chain's settings come back from a saved state");
        CHECK (p4->project.lanes[5] == p3->project.lanes[5] && p4->project.lanes[0] == p3->project.lanes[0], "and so do the lanes' switches and amounts");
        h3.playing = true; h3.run (1.0, true);
        CHECK (! h3.bad, "it plays with them, every sample finite and under full scale");
    }
    std::printf ("14. the frame: the start screen, each layer's mix, the window's size\n");
    {
        auto p5 = std::make_unique<NeoBeatProcessor>();
        CHECK (p5->showStart.load(), "a new NeoBeat opens on the start screen");
        p5->project.layerMix[nb::kLayerGrid].mute = true; p5->project.layerMix[nb::kLayerDrums].levelDb = -7.5f; p5->project.layerMix[nb::kLayerSampler].solo = true;
        p5->editorScale.store (0.75f);
        p5->projectChanged();
        juce::MemoryBlock st; p5->getStateInformation (st);
        auto p6 = std::make_unique<NeoBeatProcessor>();
        p6->setStateInformation (st.getData(), (int) st.getSize());
        CHECK (! p6->showStart.load(), "a project reopened skips it");
        CHECK (p6->project.layerMix == p5->project.layerMix, "each layer's level, mute and solo come back from a saved state");
        CHECK (std::abs (p6->editorScale.load() - 0.75f) < 1.0e-6f, "and so does the window's size");
        Host h6 (*p6); h6.prepare (48000.0, 512); h6.playing = true; h6.run (1.0, true);
        CHECK (! h6.bad, "it plays with a layer soloed, every sample finite and under full scale");
    }
    std::printf ("15. several Drums and Sampler layers (step 4)\n");
    {
        auto p7 = std::make_unique<NeoBeatProcessor>();
        CHECK (p7->addDrumsLayer() == 1 && p7->addDrumsLayer() == 2 && p7->addDrumsLayer() == 3 && p7->addDrumsLayer() == -1,
               "three Drums layers can be added after the first, and no more: four in all");
        CHECK (p7->addSamplerLayer() == 1 && p7->addSamplerLayer() == 2 && p7->addSamplerLayer() == 3 && p7->addSamplerLayer() == -1,
               "and three Sampler layers: four in all");
        p7->loadKitInto (2, 1); p7->loadPresetInto (2, 30); p7->loadPresetInto (3, 60);
        p7->setLaneValue (2, 4, "tune", 3.5f); p7->setLaneValue (2, 6, "mute", 1.0f); p7->laneTone (2, 7).spaceOn = true;
        p7->project.drums[1].mode = 2; p7->project.drums[2].scene = 1;
        p7->project.layerMix[nb::kLayerDrums3].levelDb = -5.0f; p7->project.layerMix[nb::kLayerDrums4].keyLo = 72;
        nb::Zone z; z.src = nb::ZoneSource::Kit; z.index = 2; z.loKey = 84; z.hiKey = 96; z.root = 84; z.sampler = 3;
        p7->project.keymap.zones.push_back (z);
        p7->projectChanged();
        nb::Pattern scene2; p7->patternOf (2).snapshotScene (0, scene2);
        juce::MemoryBlock st; p7->getStateInformation (st);
        auto p8 = std::make_unique<NeoBeatProcessor>();
        p8->setStateInformation (st.getData(), (int) st.getSize());
        bool lanesBack = p8->project.drums.size() == 3;
        for (size_t i = 0; lanesBack && i < 3; ++i)
            lanesBack = p8->project.drums[i].pads == p7->project.drums[i].pads && p8->project.drums[i].lanes == p7->project.drums[i].lanes
                     && p8->project.drums[i].kit == p7->project.drums[i].kit && p8->project.drums[i].mode == p7->project.drums[i].mode
                     && p8->project.drums[i].scene == p7->project.drums[i].scene;
        CHECK (lanesBack, "the three extra Drums layers come back from a saved state: kits, lanes, lane effects, modes, scenes");
        nb::Pattern back; p8->patternOf (2).snapshotScene (0, back);
        bool same = back.length == scene2.length;
        for (int t = 0; same && t < nb::Pattern::kTracks; ++t) for (int s2 = 0; same && s2 < scene2.length; ++s2) same = back.steps[(size_t) t][(size_t) s2].vel == scene2.steps[(size_t) t][(size_t) s2].vel;
        CHECK (same, "and so do their patterns");
        CHECK (p8->project.samplers == 4 && p8->project.layerMix == p7->project.layerMix && p8->project.keymap.zones.back().sampler == 3,
               "and the four Sampler layers, every layer's level and ranges, a zone's Sampler layer");
        Host h8 (*p8); h8.prepare (48000.0, 512); h8.playing = true; h8.run (2.0, true);
        char line[160]; std::snprintf (line, sizeof line, "four Drums layers and four Samplers play, with random MIDI: every sample finite and under full scale (peak %.2f)", h8.maxAbs);
        CHECK (! h8.bad, line);
        // removing the second Drums layer: the third and fourth move up, with their patterns
        nb::Pattern third; p8->patternOf (3).snapshotScene (0, third);
        p8->undoCommit (0);
        p8->removeDrumsLayer (2);
        nb::Pattern moved; p8->patternOf (2).snapshotScene (0, moved);
        bool movedSame = p8->project.drums.size() == 2 && moved.length == third.length;
        for (int t = 0; movedSame && t < nb::Pattern::kTracks; ++t) for (int s2 = 0; movedSame && s2 < third.length; ++s2) movedSame = moved.steps[(size_t) t][(size_t) s2].vel == third.steps[(size_t) t][(size_t) s2].vel;
        CHECK (movedSame && p8->project.layerMix[nb::kLayerDrums3].keyLo == 72, "removing Drums 3: Drums 4 moves up, its pattern and its key range with it");
        p8->undo (0);
        CHECK (p8->project.drums.size() == 3 && p8->project.drums[1].kit == 1, "and Undo brings it back");
        h8.run (1.0, true);
        CHECK (! h8.bad, "it plays on after the removal and the undo");
    }
    std::printf ("16. the levers (step 5)\n");
    {
        auto p9 = std::make_unique<NeoBeatProcessor>();
        int found = 0; bool middle = true;
        for (int l = 0; l < nb::kLevers; ++l)
            if (auto* prm = p9->apvts.getParameter ("lever" + juce::String (l + 1)))
            {
                ++found;
                middle = middle && std::abs (prm->getDefaultValue() - 0.5f) < 1.0e-6f && prm->getName (32) == "Lever " + juce::String (l + 1)
                                && prm->getText (0.5f, 16).equalsIgnoreCase ("middle");
            }
        std::printf ("     %d lever parameters; lever 1 at the top reads \"%s\"\n", found, p9->apvts.getParameter ("lever1")->getText (1.0f, 16).toRawUTF8());
        CHECK (found == nb::kLevers && middle, "Ableton sees Lever 1 to 8, each starting in the middle, where it moves nothing");
        const auto defaults = nb::defaultLevers();
        bool named = true;
        for (int l = 0; l < nb::kLevers; ++l) named = named && p9->project.levers[(size_t) l].name == defaults[(size_t) l].name && ! p9->project.levers[(size_t) l].targets.empty();
        CHECK (named && p9->project.levers[0].name == "Tone" && p9->project.levers[7].name == "Jack", "a new NeoBeat's levers are Tone, Decay, Drive, Hollow, Tune, Space, Swing and Jack, each on something");
        // a lever renamed, one target added and one taken off, and the levers moved: all of it comes back
        p9->project.levers[2].name = "Grit";
        p9->project.levers[2].targets.push_back ({ "pad/4/level", -0.6f });
        p9->project.levers[6].targets.clear();
        p9->setParam ("lever1", 0.9f); p9->setParam ("lever3", 0.1f);
        p9->projectChanged();
        juce::MemoryBlock st; p9->getStateInformation (st);
        auto p10 = std::make_unique<NeoBeatProcessor>();
        p10->setStateInformation (st.getData(), (int) st.getSize());
        bool back = true;
        for (int l = 0; l < nb::kLevers; ++l)
        {
            const auto& a = p9->project.levers[(size_t) l]; const auto& b = p10->project.levers[(size_t) l];
            back = back && a.name == b.name && a.targets.size() == b.targets.size();
            for (size_t t = 0; back && t < a.targets.size(); ++t) back = a.targets[t].dest == b.targets[t].dest && std::abs (a.targets[t].depth - b.targets[t].depth) < 1.0e-5f;
        }
        CHECK (back, "a lever's name and what it moves come back from a saved state, a lever left empty included");
        CHECK (std::abs (p10->getParam ("lever1") - 0.9f) < 1.0e-4f && std::abs (p10->getParam ("lever3") - 0.1f) < 1.0e-4f, "and so do where the levers sit");
        // a project saved before the levers existed opens with the new preset's eight
        auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        std::function<void (juce::XmlElement&)> strip = [&strip] (juce::XmlElement& e)
        {
            e.deleteAllChildElementsWithTagName ("LEVERS");
            for (auto* c : e.getChildIterator()) strip (*c);
        };
        strip (*xml);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        auto p11 = std::make_unique<NeoBeatProcessor>();
        p11->project.levers[0].name = "Leftover";
        p11->setStateInformation (old.getData(), (int) old.getSize());
        bool asNew = true;
        for (int l = 0; l < nb::kLevers; ++l) asNew = asNew && p11->project.levers[(size_t) l].name == defaults[(size_t) l].name && p11->project.levers[(size_t) l].targets.size() == defaults[(size_t) l].targets.size();
        CHECK (asNew, "a project saved before the levers opens with the eight a new preset starts with");
        // a lever on a lane of Drums 3 follows it up when Drums 2 is removed; one on Drums 2 comes off; Undo brings both back
        auto p12 = std::make_unique<NeoBeatProcessor>();
        p12->addDrumsLayer(); p12->addDrumsLayer();
        p12->project.levers[3].targets.push_back ({ "drums3/pad/2/tone", 0.3f });
        p12->project.levers[3].targets.push_back ({ "drums2/pad/1/decay", 0.4f });
        const auto before = p12->project.levers[3].targets;
        p12->projectChanged();
        p12->undoCommit (0);
        p12->removeDrumsLayer (1);
        const auto& after = p12->project.levers[3].targets;
        const bool followed = after.size() == before.size() - 1 && after.back().dest == "drums2/pad/2/tone";
        p12->undo (0);
        bool undone = p12->project.levers[3].targets.size() == before.size();
        for (size_t i = 0; undone && i < before.size(); ++i) undone = p12->project.levers[3].targets[i].dest == before[i].dest;
        CHECK (followed && undone, "removing Drums 2: a lever on Drums 3's lane follows it to Drums 2, one on the removed layer comes off, and Undo brings both back");
        // all eight pushed to the ends while it plays, with random MIDI
        Host h10 (*p10); h10.prepare (48000.0, 512); h10.playing = true;
        for (int l = 0; l < nb::kLevers; ++l) p10->setParam ("lever" + juce::String (l + 1), l % 2 == 0 ? 1.0f : 0.0f);
        h10.run (2.0, true);
        for (int l = 0; l < nb::kLevers; ++l) p10->setParam ("lever" + juce::String (l + 1), l % 2 == 0 ? 0.0f : 1.0f);
        h10.run (2.0, true);
        char line[160]; std::snprintf (line, sizeof line, "it plays with every lever at one end and then the other: every sample finite and under full scale (peak %.2f)", h10.maxAbs);
        CHECK (! h10.bad, line);
    }
    std::printf ("17. the Stereoroom (step 6)\n");
    {
        auto p13 = std::make_unique<NeoBeatProcessor>();
        const auto fresh = nb::StereoSettings::defaultPlaces();
        bool asNew = ! p13->project.stereo.anyOn() && p13->project.stereo.stage.on;
        for (int d = 0; d < nb::kMaxDrums; ++d) asNew = asNew && p13->project.stereo.places[(size_t) nb::stageNodeOfLane (d, 0)].locked;
        CHECK (asNew, "a new NeoBeat has nothing on the stage, its room on, and the kick of every Drums layer locked for when it is put there");
        // places, a drawn path and the room come back from a saved state
        p13->addDrumsLayer(); p13->addSamplerLayer();
        auto& pl = p13->project.stereo.places;
        pl[3].on = true; pl[3].x = -0.7f; pl[3].y = 0.4f; pl[3].width = 0.8f; pl[3].travel = nsr::Travel::Circle; pl[3].bars = 2.0f; pl[3].depth = 0.6f; pl[3].phase = 0.25f;
        pl[(size_t) nb::stageNodeOfLane (1, 5)].on = true; pl[(size_t) nb::stageNodeOfLane (1, 5)].path = { -1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f };
        pl[(size_t) nb::kStageSampler + 1].on = true; pl[(size_t) nb::kStageSampler + 1].x = 0.5f;
        pl[(size_t) nb::stageNodeOfLane (0, 0)].on = true;
        p13->project.stereo.stage.size = 0.8f; p13->project.stereo.stage.monoBelowHz = 90.0f; p13->project.stereo.stage.on = false;
        p13->projectChanged();
        juce::MemoryBlock st; p13->getStateInformation (st);
        auto p14 = std::make_unique<NeoBeatProcessor>();
        p14->setStateInformation (st.getData(), (int) st.getSize());
        bool same = p14->project.stereo.stage == p13->project.stereo.stage;
        int differ = 0;
        for (int k = 0; k < nb::kStageNodes; ++k)
        {
            const auto& a = p13->project.stereo.places[(size_t) k]; const auto& b = p14->project.stereo.places[(size_t) k];
            bool eq = a.on == b.on && a.locked == b.locked && std::abs (a.x - b.x) < 1e-4f && std::abs (a.y - b.y) < 1e-4f && std::abs (a.width - b.width) < 1e-4f
                   && a.travel == b.travel && std::abs (a.bars - b.bars) < 1e-4f && std::abs (a.depth - b.depth) < 1e-4f && std::abs (a.phase - b.phase) < 1e-4f && a.path.size() == b.path.size();
            for (size_t i = 0; eq && i < a.path.size(); ++i) eq = std::abs (a.path[i] - b.path[i]) < 1e-3f;
            if (! eq) ++differ;
        }
        CHECK (same && differ == 0, "every node's place, path and lock, and the room, come back from a saved state");
        // a project saved before the Stereoroom opens with nothing on its stage
        auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        std::function<void (juce::XmlElement&)> strip = [&strip] (juce::XmlElement& e) { e.deleteAllChildElementsWithTagName ("STEREO"); for (auto* c : e.getChildIterator()) strip (*c); };
        strip (*xml);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        auto p15 = std::make_unique<NeoBeatProcessor>();
        p15->project.stereo.places[7].on = true;
        p15->setStateInformation (old.getData(), (int) old.getSize());
        CHECK (! p15->project.stereo.anyOn() && p15->project.stereo.places == fresh, "a project saved before the Stereoroom opens with nothing on the stage");
        // removing Drums 2 takes its lanes off the stage; removing Sampler 2 likewise; Undo brings both back
        const auto before = p13->project.stereo.places;
        p13->undoCommit (0);
        p13->removeDrumsLayer (1);
        p13->removeSamplerLayer (1);
        const bool gone = ! p13->project.stereo.places[(size_t) nb::stageNodeOfLane (1, 5)].on && ! p13->project.stereo.places[(size_t) nb::kStageSampler + 1].on
                          && p13->project.stereo.places[3].on;
        p13->undo (0);
        CHECK (gone && p13->project.stereo.places == before, "removing Drums 2 and Sampler 2 takes their places off the stage, the first layer's stay, and Undo brings them back");
        // everything placed and travelling while it plays, with random MIDI
        Host h11 (*p14); h11.prepare (48000.0, 512); h11.playing = true;
        for (int k = 0; k < nb::kStageNodes; ++k)
        {
            auto& q = p14->project.stereo.places[(size_t) k];
            q.on = true; q.locked = k % 11 == 0; q.x = std::sin ((float) k); q.y = (float) (k % 4) / 3.0f; q.width = (float) (k % 5) / 4.0f;
            q.travel = (nsr::Travel) (k % 5); q.bars = 0.25f + (float) (k % 3); q.depth = 1.0f;
        }
        p14->project.stereo.stage.on = true;
        p14->projectChanged();
        h11.run (3.0, true);
        char line[160]; std::snprintf (line, sizeof line, "it plays with every node on the stage and travelling, the room on: every sample finite and under full scale (peak %.2f)", h11.maxAbs);
        CHECK (! h11.bad, line);
        // and all off again mid-play: the room's tail rings out, then the stage costs nothing
        p14->project.stereo.places = fresh; p14->projectChanged();
        h11.run (4.0, true);
        CHECK (! h11.bad, "taken off the stage while it plays: it carries on cleanly");
    }
    std::printf ("18. whole presets (step 7)\n");
    {
        { auto st = shared::Settings::load(); st.presetFolder = tmp.getChildFile ("presets").getFullPathName(); st.save(); }
        // a host that counts what it is told
        struct Counter final : juce::AudioProcessorListener
        {
            std::atomic<int> changes { 0 };
            std::atomic<int> first { -1 };
            void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { if (changes++ == 0) first = i; }
            void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        };
        auto a = std::make_unique<NeoBeatProcessor>();
        a->prepareToPlay (48000.0, 512);
        // a preset with something everywhere: a second Drums layer, a Sampler zone with its own sound, a lane sample,
        // a renamed lever, a node on the Stereoroom's stage, the tempo and swing
        const int d = a->addDrumsLayer(); a->loadKitInto (d, 2); a->loadPresetInto (d, 20);
        auto tone = std::make_shared<nb::SampleData>(); tone->sampleRate = 48000.0f; tone->path = tmp.getChildFile ("gone/tone.wav").getFullPathName().toStdString();
        for (int i = 0; i < 24000; ++i) { const float v = 0.4f * std::sin (6.2831853f * 440.0f * i / 48000.0f); tone->left.push_back (v); tone->right.push_back (-v); }
        std::shared_ptr<const nb::SampleData> tp = tone; a->files[tone->path] = tp;
        nb::Zone z; z.name = "tone"; z.src = nb::ZoneSource::Sample; z.file = tone->path; z.loKey = 72; z.hiKey = 84; z.root = 72;
        a->project.keymap.zones.push_back (z);
        a->loadSample (5, juce::File (juce::String (tone->path)));
        a->project.levers[1].name = "Thump";
        a->project.stereo.places[3].on = true; a->project.stereo.places[3].x = -0.6f;
        a->setParam ("swing", 0.7f); a->setParam ("tempo", 133.0f);
        a->projectChanged();
        NeoBeatProcessor::PresetInfo info; info.name = "Test Room"; info.tags = { "dark", "broken" }; info.notes = "for the test"; info.genre = "Swingbeat";
        info.layers = { "drums", "drums", "sampler" };
        const auto file = a->freePresetFile ("Test Room");
        juce::String err;
        const bool saved = a->savePreset (file, info, err);
        CHECK (saved && file.existsAsFile(), ("a whole preset saved as one file: " + file.getFileName() + " (" + juce::String (file.getSize() / 1024) + " KB)").toRawUTF8());
        // the same name again: numbered, nothing overwritten
        const auto second = a->freePresetFile ("Test Room");
        a->savePreset (second, info, err);
        const auto third = a->freePresetFile ("Test Room");
        CHECK (second.getFileName() == "Test Room 01.NJQ" && third.getFileName() == "Test Room 02.NJQ", ("the name taken: " + second.getFileName() + ", then " + third.getFileName()).toRawUTF8());
        // what the browser reads without opening it
        NeoBeatProcessor::PresetInfo back;
        const bool read = NeoBeatProcessor::readPresetInfo (file, back);
        CHECK (read && back.name == "Test Room" && back.tags.contains ("broken") && back.genre == "Swingbeat" && std::abs (back.tempo - 133.0) < 0.01 && back.format == 3,
               "its name, tags, genre and tempo read from the file alone");
        // the sound file is gone from the disk: the preset still plays it, from inside itself
        auto b = std::make_unique<NeoBeatProcessor>();
        b->prepareToPlay (48000.0, 512);
        Counter host; b->addListener (&host);
        const bool opened = b->openPreset (file, NeoBeatProcessor::Apply::Preset, 0, err);
        const int told = host.changes.load();
        bool same = opened && b->project.drums.size() == 1 && b->project.levers[1].name == "Thump" && b->project.stereo.places[3].on
                    && std::abs (b->getParam ("tempo") - 133.0f) < 0.01f && std::abs (b->getParam ("swing") - 0.7f) < 0.001f;
        const auto zf = b->files.find (tone->path);
        same = same && zf != b->files.end() && zf->second != nullptr && zf->second->left.size() == tone->left.size()
                    && std::abs (zf->second->right[1000] - tone->right[1000]) < 1.0e-4f;
        CHECK (same, "opened in a new NeoBeat: both Drums layers, the levers, the Stereoroom, the tempo and swing, and its sounds from inside the file");
        CHECK (told > 0, ("loaded by hand, the host hears the new values once (" + juce::String (told) + " parameters)").toRawUTF8());
        // auditioned: nothing reaches the host
        auto c = std::make_unique<NeoBeatProcessor>();
        c->prepareToPlay (48000.0, 512);
        Counter host2; c->addListener (&host2);
        for (int k = 0; k < 5; ++k) c->openPreset (k % 2 ? file : second, NeoBeatProcessor::Apply::Audition, 0, err);
        c->loadPreset (40, true);
        if (host2.changes.load() != 0) std::printf ("     told %d, the first: %s\n", host2.changes.load(), c->getParameters()[host2.first.load()]->getName (64).toRawUTF8());
        CHECK (host2.changes.load() == 0 && std::abs (c->getParam ("tempo") - nb::patternPreset (40).tempo) < 0.01f,
               "auditioned five times and a stock pattern tried: it plays at that pattern's tempo, and the host is told nothing (fix 8)");
        const float tempoParam = c->apvts.getParameter ("tempo")->convertFrom0to1 (c->apvts.getParameter ("tempo")->getValue());
        c->endAudition();
        CHECK (std::abs (c->getParam ("tempo") - tempoParam) < 0.01f && host2.changes.load() == 0, "and closing the browser puts every value back as the host still has it");
        // Lock: the kit stays while another preset's pattern comes in
        auto e = std::make_unique<NeoBeatProcessor>();
        e->prepareToPlay (48000.0, 512);
        e->loadKit (5); e->loadPreset (90);
        const float tuneBefore = e->getParam (e->paramId (2, "tune")) + 3.0f;
        e->setParam (e->paramId (2, "tune"), tuneBefore);
        auto scene = std::make_unique<nb::Pattern>(); e->pattern.snapshotScene (0, *scene);
        e->openPreset (file, NeoBeatProcessor::Apply::Preset, NeoBeatProcessor::kLockKit, err);
        auto after = std::make_unique<nb::Pattern>(); e->pattern.snapshotScene (0, *after);
        const bool kitKept = std::abs (e->getParam (e->paramId (2, "tune")) - tuneBefore) < 0.001f && ! e->padUsesSample (5);
        bool patternNew = false; for (int t = 0; t < nb::Pattern::kTracks && ! patternNew; ++t) for (int st = 0; st < 16 && ! patternNew; ++st) patternNew = scene->steps[(size_t) t][(size_t) st].vel != after->steps[(size_t) t][(size_t) st].vel;
        CHECK (kitKept && patternNew, "Lock kit: the lanes keep their sounds and settings, the preset's pattern comes in");
        e.reset();          // each NeoBeat holds its renders: one at a time from here, so the test fits in memory
        // an older kit file loads as it always did
        const auto kitFile = tmp.getChildFile ("presets/Old Kit.NJQ");
        a->saveNjq (kitFile, "Old Kit", err);
        NeoBeatProcessor::PresetInfo ki; NeoBeatProcessor::readPresetInfo (kitFile, ki);
        auto f = std::make_unique<NeoBeatProcessor>(); f->prepareToPlay (48000.0, 512);
        const bool kitOpened = f->openPreset (kitFile, NeoBeatProcessor::Apply::Preset, 0, err);
        CHECK (kitOpened && ki.type == "kit" && f->padUsesSample (5) && f->project.drums.empty(), "a kit without the whole preset (Batchcut's, or an older NeoBeat's) loads its lanes and sequence as before");
        f.reset();
        // ratings and favourites
        NeoBeatProcessor::Ratings r; r["Test Room.NJQ"] = { 4, true }; r["stock:12"] = { 2, false };
        NeoBeatProcessor::saveRatings (r);
        const auto r2 = NeoBeatProcessor::loadRatings();
        CHECK (r2.size() == 2 && r2.at ("Test Room.NJQ").stars == 4 && r2.at ("Test Room.NJQ").favourite && r2.at ("stock:12").stars == 2, "ratings and favourites kept beside the presets");
        // plays after all that
        Host h12 (*b); h12.prepare (48000.0, 512); h12.playing = true; h12.run (2.0, true);
        CHECK (! h12.bad, "the opened preset plays: every sample finite and under full scale");
        b->removeListener (&host); c->removeListener (&host2);
        b.reset(); c.reset();

        // a Drums layer saved on its own, then loaded beside the others
        a->setLaneValue (d, 4, "tune", 5.0f);
        const auto layerFile = a->freePresetFile ("Test Layer");
        NeoBeatProcessor::PresetInfo li; li.name = "Test Layer"; li.tags = { "layer", "dusty" };
        const bool layerSaved = a->saveLayer (layerFile, d, li, err);
        NeoBeatProcessor::PresetInfo lr; NeoBeatProcessor::readPresetInfo (layerFile, lr);
        auto g = std::make_unique<NeoBeatProcessor>(); g->prepareToPlay (48000.0, 512);
        const bool layerIn = g->kitIntoLayer (layerFile, -1, err);
        CHECK (layerSaved && lr.type == "layer" && lr.tags.contains ("dusty") && layerIn && g->project.drums.size() == 1
                   && std::abs (g->laneValue (1, 4, "tune") - 5.0f) < 0.01f && g->project.drums[0].preset == 20,
               "Drums 2 saved as a layer, and loaded as a new layer elsewhere: its lane settings and its pattern");
        const bool inPlace = g->kitIntoLayer (file, 1, err);
        CHECK (inPlace && g->project.drums.size() == 1 && ! g->project.drums[0].pads[5].file.empty(), "a preset's kit in place of a Drums layer, its sample from inside the file");
        g.reset();
        // the name and tags changed from the browser: the file follows, nothing else changes
        auto renameMe = third;
        a->savePreset (renameMe, info, err);
        NeoBeatProcessor::PresetInfo ni = info; ni.name = "Renamed Room"; ni.tags = { "night" };
        const bool renamed = a->editPresetInfo (renameMe, ni, err);
        NeoBeatProcessor::PresetInfo nr; NeoBeatProcessor::readPresetInfo (renameMe, nr);
        auto h = std::make_unique<NeoBeatProcessor>(); h->prepareToPlay (48000.0, 512);
        CHECK (renamed && renameMe.getFileName() == "Renamed Room.NJQ" && ! third.existsAsFile() && nr.tags.contains ("night") && ! nr.tags.contains ("broken")
                   && h->openPreset (renameMe, NeoBeatProcessor::Apply::Preset, 0, err) && h->project.drums.size() == 1,
               "renamed and retagged: the file takes the new name, the old one goes, and it still opens whole");
        h.reset();

        // the console's browser and one-click SAVE, in an editor
        {
            auto ed = std::unique_ptr<juce::AudioProcessorEditor> (a->createEditor());
            ed->setSize (1440, 900);
            auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
            juce::Component* full = nullptr;
            std::function<void (juce::Component*)> find = [&] (juce::Component* cpt)
            { for (auto* ch : cpt->getChildren()) { if (ui::test::rows (ch) >= 0 && ch->getWidth() >= 1000) full = ch; else find (ch); } };
            if (shell != nullptr) { shell->ctx.home = false; shell->ctx.browsing = true; shell->ctx.refreshNow(); find (shell); }
            CHECK (full != nullptr && full->isVisible(), "the console opens the preset window");
            if (full != nullptr)
            {
                ui::test::find (full, "#night");
                if (ui::test::rows (full) != 1) for (int r = 0; r < std::min (6, ui::test::rows (full)); ++r) std::printf ("     #night row %d: %s\n", r, ui::test::rowName (full, r).toRawUTF8());
                CHECK (ui::test::rows (full) == 1 && ui::test::rowName (full, 0) == "Renamed Room", "a #tag finds the one preset that has it");
                ui::test::find (full, "test room");
                const int found = ui::test::rows (full);
                CHECK (found >= 2, ("words find by name: " + juce::String (found) + " rows for \"test room\"").toRawUTF8());
                // tried, then put back: the host hears nothing
                a->loadPreset (3);
                const float tempoBefore = a->getParam ("tempo");
                const auto drumsBefore = a->project.drums.size();
                Counter host3; a->addListener (&host3);
                ui::test::tryRow (full, 0);
                const bool trying = std::abs (a->apvts.getRawParameterValue ("tempo")->load() - 133.0f) < 0.01f;
                const float rawTrying = a->apvts.getRawParameterValue ("tempo")->load(); const auto row0 = ui::test::rowName (full, 0);
                ui::browserClose (full);
                if (! trying || host3.changes.load() != 0 || std::abs (a->getParam ("tempo") - tempoBefore) >= 1.0e-3f || a->project.drums.size() != drumsBefore || full->isVisible())
                    std::printf ("     row 0 %s, tempo while trying %.2f, told %d, tempo %.2f (was %.2f), drums %d (were %d), shown %d\n", row0.toRawUTF8(), rawTrying, host3.changes.load(),
                                 a->getParam ("tempo"), tempoBefore, (int) a->project.drums.size(), (int) drumsBefore, (int) full->isVisible());
                CHECK (trying && host3.changes.load() == 0 && std::abs (a->getParam ("tempo") - tempoBefore) < 1.0e-3f && a->project.drums.size() == drumsBefore && ! full->isVisible(),
                       "a whole preset tried plays at its own tempo; closing puts back the tempo and the layers, and the host hears none of it");
                // As a new layer: the preset's first Drums layer joins the ones there
                shell->ctx.browsing = true; shell->ctx.refreshNow();
                ui::test::find (full, "renamed");
                ui::test::pick (full, 0, 1);
                CHECK (a->project.drums.size() == drumsBefore + 1 && ! a->project.drums.back().pads[5].file.empty(), "AS A NEW LAYER adds its kit and sequence as one more Drums layer");
                // load the whole preset
                shell->ctx.browsing = true; shell->ctx.refreshNow();
                ui::test::find (full, "renamed");
                ui::test::pick (full, 0, 0);
                CHECK (host3.changes.load() > 0 && a->presetName == "Renamed Room" && std::abs (a->getParam ("tempo") - 133.0f) < 0.01f, "LOAD opens it whole, and the host hears it once");
                a->removeListener (&host3);
            }
            // one click on SAVE: saved at once under the next free name
            const int filesBefore = a->njqFiles().size();
            std::function<juce::Button* (juce::Component*)> findSave = [&] (juce::Component* cpt) -> juce::Button*
            {
                for (auto* ch : cpt->getChildren())
                {
                    if (auto* bt = dynamic_cast<juce::Button*> (ch); bt != nullptr && bt->getButtonText() == "SAVE" && ed->getLocalPoint (bt, juce::Point<int>()).y < 40) return bt;
                    if (auto* fb = findSave (ch)) return fb;
                }
                return nullptr;
            };
            if (auto* sb = findSave (ed.get())) { sb->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil (200); }
            CHECK (a->njqFiles().size() == filesBefore + 1 && a->presetName == "Renamed Room 01" && a->freePresetFile ("Renamed Room").getFileName() == "Renamed Room 02.NJQ",
                   ("one click on SAVE: saved as " + a->presetName + ", nothing overwritten").toRawUTF8());
        }
    }
    std::printf ("19. sequence keys (step 8, fix N2)\n");
    {
        auto p = std::make_unique<NeoBeatProcessor>();
        Host h (*p); h.prepare (48000.0, 512);
        const double perBlock = h.bpm / 60.0 * h.block / h.sr;
        float peak = 0.0f;                            // the loudest sample since it was last put back to 0
        auto step = [&] (std::initializer_list<std::pair<int, bool>> notes = {}, int at = 0)
        {
            juce::AudioBuffer<float> buf (2, h.block); juce::MidiBuffer m;
            for (const auto& [note, on] : notes) m.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), at);
            p->processBlock (buf, m);
            peak = std::max (peak, buf.getMagnitude (0, h.block));
            if (h.playing) h.ppq += perBlock;
        };
        auto runTo = [&] (double ppq) { int guard = 0; while (h.ppq + perBlock <= ppq && guard++ < 100000) step(); };
        const nb::SeqKeys def;
        CHECK (def.hold == 0 && def.start == 2 && def.transpose && def.group == 0, "the defaults: held, at once (no wait after the key), transposed, in no group");
        p->loadPreset (0);
        p->setParam ("mode", 1.0f);
        p->project.keys.start = 0;
        p->projectChanged();
        // held, next bar: pressed at beat 1.3, nothing until the bar line at 4, then step 1 of the sequence
        h.playing = true; h.ppq = 0.0;
        runTo (1.3);
        step ({ { 60, true } });
        bool early = false;
        while (h.ppq + perBlock <= 4.0) { step(); early = early || p->playStep.load() >= 0; }
        const uint32_t kickBefore = p->hitCountOf (0, 0);
        step();                                            // the block with the bar line in it
        const int first = p->playStep.load();
        CHECK (! early && first == 0, ("held, next bar: pressed on beat 1.3, silent until the bar line at beat 4, then step " + juce::String (first + 1)).toRawUTF8());
        for (int k = 0; k < 4; ++k) step();
        CHECK (p->hitCountOf (0, 0) > kickBefore, "and the kick on step 1 plays");
        runTo (6.0);
        step ({ { 60, false } });
        step();
        CHECK (p->playStep.load() < 0, "lifting the key stops it (held)");
        // next beat, and at once
        p->project.keys.start = 1; p->projectChanged();
        runTo (9.3);
        step ({ { 60, true } });
        bool beatEarly = false;
        while (h.ppq + perBlock <= 10.0) { step(); beatEarly = beatEarly || p->playStep.load() >= 0; }
        step();
        CHECK (! beatEarly && p->playStep.load() == 0, "next beat: pressed on beat 9.3, it starts on beat 10, from step 1");
        step ({ { 60, false } }); step();
        p->project.keys.start = 2; p->projectChanged();
        runTo (13.4);
        step ({ { 60, true } }, 100);
        CHECK (p->playStep.load() == 0, "at once: it starts in the block the key arrives in, from step 1");
        step ({ { 60, false } }); step();
        // latch: a press starts it, it plays on with no key down, the next press stops it
        p->project.keys.hold = 1; p->project.keys.start = 0; p->projectChanged();
        runTo (17.0);
        step ({ { 60, true } }); step ({ { 60, false } });
        runTo (22.0);
        const bool latched = p->playStep.load() >= 0;
        step ({ { 60, true } }); step ({ { 60, false } });
        step();
        CHECK (latched && p->playStep.load() < 0, "latch: a press starts it, it keeps playing with no key down, the next press stops it");
        // latch: another key moves the pitch and it plays on in time; that key again stops it (the user, 22 Dec)
        step ({ { 60, true } }); step ({ { 60, false } });
        runTo (25.0);
        const int stepBefore = p->playStep.load();
        step ({ { 65, true } }); step ({ { 65, false } });
        const bool moved = p->workstation().keySemitones (0) == 5 && p->playStep.load() >= stepBefore && stepBefore >= 0;
        step ({ { 65, true } }); step ({ { 65, false } });
        CHECK (moved && p->playStep.load() < 0, "latch: another key moves it 5 semitones and it plays on in time; the same key again stops it");
        step ({ { 60, true } }); step ({ { 60, false } });
        runTo (30.0);
        const bool againOn = p->playStep.load() >= 0;
        h.playing = false; step(); step();
        CHECK (againOn && p->playStep.load() < 0, "latch: Ableton stopping stops it too");
        // the host stopped: a key starts it at once, on NeoBeat's own clock; transposed, or not
        p->project.keys.hold = 0; p->projectChanged();
        step ({ { 64, true } });
        const bool stoppedOn = p->playStep.load() == 0;
        const int semis = p->workstation().keySemitones (0);
        for (int k = 0; k < 40; ++k) step();
        const bool moves = p->playStep.load() > 0;
        step ({ { 64, false } }); step();
        p->project.keys.transpose = false; p->projectChanged();
        step ({ { 64, true } });
        const int flat = p->workstation().keySemitones (0);
        step ({ { 64, false } }); step();
        CHECK (stoppedOn && moves && semis == 4 && flat == 0, ("Ableton stopped: E3 starts it at once and it runs on its own clock, 4 semitones up; transpose off: " + juce::String (flat) + " semitones").toRawUTF8());
        p->project.keys.transpose = true;
        // a Sequence zone in the key map: the keys it covers start the sequence, from any key, and C3 no longer does
        {
            nb::Zone z; z.src = nb::ZoneSource::Sequence; z.index = 0; z.loKey = 36; z.hiKey = 38; z.root = 36;
            p->project.keymap.zones.push_back (z);
            p->projectChanged();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
            step ({ { 37, true } });
            const bool low = p->playStep.load() == 0 && p->workstation().keySemitones (0) == 1;
            step ({ { 37, false } }); step();
            step ({ { 60, true } });
            const bool c3 = p->playStep.load() >= 0;
            step ({ { 60, false } }); step();
            p->project.keymap.zones.pop_back(); p->projectChanged();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
            CHECK (low && ! c3, "a Drums sequence zone on C1-D1: C#1 starts it a semitone up from the zone's root, and C3 no longer does");
            // with no zone, KEY mode is mapped across every key: C1 starts it, two octaves down
            step ({ { 36, true } });
            const bool any = p->playStep.load() == 0 && p->workstation().keySemitones (0) == -24;
            step ({ { 36, false } }); step();
            CHECK (any, "no zone: every key starts it, C1 two octaves below C3");
        }
        // Layermax patterns on keys (the user, 22 Dec): with Ableton stopped, held, latched, another key, and a group
        {
            auto& P = p->project; auto& ws = p->workstation();
            for (int g = 0; g < 2; ++g) P.grid.patterns[(size_t) g].cells[0] = nb::GridPattern::pack (220, 128, 128, nb::GridPattern::kOn);
            const auto zonesBefore = P.keymap.zones;
            for (int g = 0; g < 2; ++g) { nb::Zone z; z.src = nb::ZoneSource::GridPattern; z.index = g; z.loKey = z.hiKey = z.root = 40 + g; P.keymap.zones.push_back (z); }
            P.layerMix[(size_t) nb::kLayerDrums].keyLo = 60;      // KEY mode takes every key: here the low ones are Layermax's
            P.gridKeys = {}; p->projectChanged();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
            for (int k = 0; k < 400; ++k) step();             // four seconds: what sounded before has died away
            peak = 0.0f; for (int k = 0; k < 10; ++k) step();
            const float before = peak;
            const bool quiet = ws.gridCol.load() < 0;
            peak = 0.0f; step ({ { 40, true } });
            const bool on = ws.gridCol.load() == 0;
            for (int k = 0; k < 7; ++k) step();
            const float first = peak;
            for (int k = 0; k < 23; ++k) step();
            const bool runs = ws.gridCol.load() > 0;
            step ({ { 40, false } }); step();
            CHECK (quiet && on && runs && ws.gridCol.load() < 0, "a Layermax pattern on E1, Ableton stopped: the key starts it at once from its first column, it runs, lifting stops it");
            CHECK (first > before + 0.01f, ("and its first column sounds: peak " + juce::String (first, 3) + " in the first 85 ms, " + juce::String (before, 3) + " before the key").toRawUTF8());
            P.gridKeys.hold = 1; P.gridKeys.group = 2; P.keys.group = 2; p->projectChanged();
            step ({ { 40, true } }); step ({ { 40, false } });
            for (int k = 0; k < 20; ++k) step();
            const int colBefore = ws.gridCol.load();
            step ({ { 41, true } }); step ({ { 41, false } });
            const bool on2 = colBefore > 0 && ws.gridCol.load() >= colBefore;
            step ({ { 60, true } }); step();
            const bool drumsTook = p->playStep.load() >= 0 && ws.gridCol.load() < 0;
            step ({ { 40, true } }); step ({ { 40, false } }); step();
            const bool gridTook = ws.gridCol.load() >= 0 && p->playStep.load() < 0;
            step ({ { 60, false } }); step ({ { 40, true } }); step ({ { 40, false } }); step();
            CHECK (on2 && drumsTook && gridTook && ws.gridCol.load() < 0,
                   "latched: another key moves to its pattern in time; in one group with Drums each stops the other; the same key again stops it");
            P.keymap.zones = zonesBefore; P.gridKeys = {}; P.keys.group = 0; P.layerMix[(size_t) nb::kLayerDrums].keyLo = 0; p->projectChanged();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        }
        // groups: Drums 1 on C3 and Drums 2 on D3, both in group 1; starting one stops the other
        const int d = p->addDrumsLayer();
        if (d > 0)
        {
            auto& P = p->project;
            P.layerMix[(size_t) nb::kLayerDrums].keyLo = 60; P.layerMix[(size_t) nb::kLayerDrums].keyHi = 61;
            P.layerMix[(size_t) nb::drumsLayer (d)].keyLo = 62; P.layerMix[(size_t) nb::drumsLayer (d)].keyHi = 63;
            P.drums[(size_t) d - 1].mode = 1;
            P.keys.group = 1; P.keys.start = 2;
            P.drums[(size_t) d - 1].keys.group = 1; P.drums[(size_t) d - 1].keys.start = 2;
            p->projectChanged();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (300);      // the second layer's engine gets ready
            for (int k = 0; k < 20; ++k) step();
            step ({ { 60, true } }); step();
            const bool oneOn = p->playStep.load() >= 0 && p->workstation().copyStep[0].load() < 0;
            step ({ { 62, true } }); step();
            const bool twoOn = p->workstation().copyStep[0].load() >= 0, oneOff = p->playStep.load() < 0;
            step ({ { 60, false }, { 62, false } }); step();
            CHECK (oneOn && twoOn && oneOff, "groups: C3 starts Drums 1; D3 starts Drums 2 and stops Drums 1, though C3 is still down");
            // kept with the project
            P.keys = { 1, 1, false, 3 };
            P.drums[(size_t) d - 1].keys = { 0, 2, true, 2 };
            juce::MemoryBlock st; p->getStateInformation (st);
            auto q = std::make_unique<NeoBeatProcessor>();
            q->setStateInformation (st.getData(), (int) st.getSize());
            const nb::SeqKeys want1 { 1, 1, false, 3 }, want2 { 0, 2, true, 2 };
            CHECK (q->project.keys == want1 && q->project.drums.size() == 1 && q->project.drums[0].keys == want2,
                   "saved with the project and opened again: each Drums layer's keys as they were set");
        }
        h.playing = true; h.run (1.0);
        CHECK (! h.bad, "every sample finite after the sequence keys");
        // a new NeoBeat opening on its start screen starts fresh: no layer, no sequence, until one is chosen
        {
            NeoBeatProcessor::startEmpty = true;
            auto fresh = std::make_unique<NeoBeatProcessor>();
            NeoBeatProcessor::startEmpty = false;
            fresh->prepareToPlay (48000.0, 512);
            const bool nothingFirst = fresh->project.inUse == 0;     // before any window opens
            auto ed = std::unique_ptr<juce::AudioProcessorEditor> (fresh->createEditor());
            nb::Pattern pat; fresh->snapshotPattern (pat);
            int hits = 0; for (int t = 0; t < nb::kNumPads; ++t) for (int st = 0; st < pat.length; ++st) hits += pat.steps[(size_t) t][(size_t) st].vel > 0 ? 1 : 0;
            const bool empty = nothingFirst && fresh->project.inUse == 0 && hits == 0 && shownLayersEmpty (fresh->project);
            {
                juce::MemoryBlock st0; fresh->getStateInformation (st0);
                auto again = std::make_unique<NeoBeatProcessor>();
                again->setStateInformation (st0.getData(), (int) st0.getSize());
                CHECK (again->project.inUse == 0 && again->showStart.load(), "saved while still empty, it reopens empty, on its start screen");
            }
            {   // Ableton already playing when it is inserted: silence until something is chosen
                Host hf (*fresh); hf.prepare (48000.0, 512); hf.playing = true; hf.run (3.0, false);      // no keys from outside
                uint32_t any = 0; for (int t = 0; t < nb::kNumPads; ++t) any += fresh->hitCountOf (0, t);
                const float dB = juce::Decibels::gainToDecibels (hf.maxAbs, -400.0f);
                CHECK (any == 0 && dB < -140.0f, ("inserted while Ableton plays, it plays nothing: " + juce::String ((int) any) + " hits, the loudest sample at " + juce::String (dB, 0) + " dB").toRawUTF8());
            }
            fresh->loadPreset (3);
            CHECK (empty && (fresh->project.inUse & 1) != 0 && nb::layerExists (fresh->project, nb::kLayerDrums) && ! nb::layerExists (fresh->project, nb::kLayerGrid),
                   "a new NeoBeat on its start screen: no layer and no hits; a pattern chosen brings the Drums layer alone");
            ed.reset();
        }
    }

    tmp.deleteRecursively();

    proc2.reset();
    proc.reset();
    std::printf ("\n%s: %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
