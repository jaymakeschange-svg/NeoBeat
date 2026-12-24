// NeoBeat 2.0 — a stress host: the whole plugin (processor and editor) driven like a DAW would,
// with random edits everywhere, MIDI, transport jumps, sample-rate and block-size changes, state
// round trips and the editor opened, used and closed while it plays. Usage: NeoBeatHostTest [seconds]
#include <thread>
#include <functional>
#include <typeinfo>
#include "../Source/neobeat/shared/rooms/PresetBar.h"
#include <cstdlib>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"
#include "../Source/plugin/ProjectIO.h"
#include "../Source/plugin/PresetDesigner.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { std::printf ("  FAIL: %s\n", msg); ++failures; } else std::printf ("  ok:   %s\n", msg); } while (0)

// the random edits' seed: NeoBeatHostTest [seconds] [seed]
static juce::int64 gSeed = 1234;

// One block, as a host plays it. With the watcher loaded in front (tools/rtguard.c) every block says when it begins and
// ends, and whatever the audio thread must not do inside it is written down.
#if JUCE_LINUX
 #include <dlfcn.h>
 #include <malloc.h>
 #include <ctime>
#endif
static void playBlock (juce::AudioProcessor& p, juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
   #if JUCE_LINUX
    static const auto watch = reinterpret_cast<void (*) (int)> (dlsym (RTLD_DEFAULT, "rt_guard"));
    if (watch != nullptr) watch (1);
    p.processBlock (b, m);
    if (watch != nullptr) watch (0);
   #else
    p.processBlock (b, m);
   #endif
}

// (a bare X server knows no window manager's words, and its own answer to that is to end the program)
static void calmX()
{
   #if JUCE_LINUX
    if (auto* x = dlopen ("libX11.so.6", RTLD_LAZY)) if (auto* set = reinterpret_cast<void* (*) (int (*) (void*, void*))> (dlsym (x, "XSetErrorHandler"))) set ([] (void*, void*) { return 0; });
   #endif
}

// A new NeoBeat empties its history once it has settled: half a second in, on a slow Mac a little later. Whoever tries its undo waits for that.
static void settled (const NeoBeatProcessor& p) { for (int k = 0; k < 100 && ! p.historyBegun(); ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (100); }

static bool shownLayersEmpty (const nb::Project& P) { for (int k = 0; k < nb::kNumLayers; ++k) if (nb::layerExists (P, k)) return false; return true; }

struct Host
{
    NeoBeatProcessor& p;
    double sr = 48000.0; int block = 512; double ppq = 0.0; bool playing = true; double bpm = 120.0;
    float maxAbs = 0.0f; bool bad = false;
    std::string where;           // what was last done: printed once, the first time the output goes bad
    juce::Random rnd { gSeed }; juce::MidiBuffer notes;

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
            auto& m = notes; m.clear();                       // one buffer for every block, as a host has it
            if (midi && rnd.nextFloat() < 0.3f)
            {
                const int note = rnd.nextInt (128);
                m.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) (1 + rnd.nextInt (127))), rnd.nextInt (n));
                if (rnd.nextFloat() < 0.5f) m.addEvent (juce::MidiMessage::noteOff (1, rnd.nextInt (128)), rnd.nextInt (n));
                if (rnd.nextFloat() < 0.01f) m.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            }
            playBlock (p, buf, m);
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

// the two big effects, with every control somewhere
// what a window listens to: nothing, a lane, a Layermax row, or a node of the Matrixxxer
static nb::SlotSource anySource (juce::Random& r)
{
    const auto kind = (nb::SourceKind) r.nextInt (4);
    return { kind, kind == nb::SourceKind::Pad ? r.nextInt (nb::kNumPads) : r.nextInt (64) };
}
static nb::StretchParams anyStretch (juce::Random& r)
{
    nb::StretchParams s; auto u = [&r] { return r.nextFloat(); };
    s.rate.tempo = r.nextInt (4) != 0; s.rate.beats = std::pow (2.0, (double) (r.nextInt (6) - 5)); s.rate.ms = 20.0 + 400.0 * u(); s.stretch = std::exp2 (5.0f * u()); s.creep = u(); s.holdFade = u(); s.snap = u(); s.slipMs = 1.0f + 150.0f * u(); s.grit = u(); s.tear = u(); s.tape = r.nextBool() ? 0.0f : u();
    s.peel = u(); s.freeze = u(); s.screechHz = 100.0f + 3500.0f * u(); s.adhesive = u(); s.grainMs = 1.0f + 50.0f * u(); s.rasp = u(); s.roll = u(); s.rollBody = r.nextInt (8); s.rollSize = 0.5f + 2.0f * u(); s.strip = u(); s.width = u(); s.gateBeats = r.nextBool() ? 0.0 : 4.0 * u(); s.decayMs = 20.0f + 1000.0f * u();
    s.rush = r.nextBool() ? 0.0f : 2.0f * u() - 1.0f; s.panRandom = u(); s.drive = r.nextBool() ? 0.0f : u(); s.lowCut = r.nextBool() ? 20.0f : 20.0f + 500.0f * u(); s.seed = (uint32_t) r.nextInt (1000);
    for (int k = r.nextInt (4); k > 0; --k) { nb::StretchLine l; l.fLo = 40.0f + 4000.0f * u(); l.fHi = l.fLo * (1.2f + 4.0f * u()); l.offset = u() - 0.5f; l.tilt = r.nextBool() ? 0.0f : u() - 0.5f; l.spray = r.nextBool() ? 0.0f : u(); l.pan = 2.0f * u() - 1.0f; s.lines.push_back (l); }
    return s;
}
static nb::BounceParams anyBounce (juce::Random& r)
{
    nb::BounceParams b; auto u = [&r] { return r.nextFloat(); };
    b.rate.tempo = r.nextInt (4) != 0; b.rate.beats = std::pow (2.0, (double) (r.nextInt (5) - 3)); b.rate.ms = 30.0 + 600.0 * u(); b.gridBeats = std::pow (2.0, (double) (r.nextInt (4) - 5)); b.gridMs = 10.0 + 100.0 * u(); b.bounciness = 0.3f + 0.65f * u(); b.maxBounces = 1 + r.nextInt (64);
    b.distStart = 0.3f + 20.0f * u(); b.distEnd = 0.3f + 39.0f * u(); b.speed = u(); b.panRandom = u(); b.panCenter = 2.0f * u() - 1.0f; b.width = u(); b.tail = 0.05f + 3.0f * u(); b.around = u(); b.space = r.nextBool() ? 0.0f : u(); b.surface = r.nextInt (nb::BounceSurface::kKinds); b.ring = u(); b.size = 0.33f + 2.0f * u();
    b.climb = r.nextBool() ? 0.0f : (float) (r.nextInt (25) - 12); b.lowCut = r.nextBool() ? 20.0f : 20.0f + 500.0f * u(); b.duck = u(); b.seed = (uint32_t) r.nextInt (1000);
    for (int k = r.nextInt (4); k > 0; --k) { const int which = r.nextInt (nb::BounceParams::kPlaced); if (r.nextBool()) b.placePan (which, 2.0f * u() - 1.0f); if (r.nextBool()) b.placeDist (which, 0.3f + 30.0f * u()); }
    return b;
}
static nb::CellFx anyFx (juce::Random& r)
{
    const int k = r.nextInt (6);
    return k == 0 ? nb::CellFx::friction (anyStretch (r)) : k == 1 ? nb::CellFx::bouncing (anyBounce (r)) : nb::CellFx::library ((nb::MatrixFx) r.nextInt (24));
}
static void randomEdit (NeoBeatProcessor& p, juce::Random& r)
{
    auto& P = p.project;
    nb::Pattern pat; p.snapshotPattern (pat);
    switch (r.nextInt (20))
    {
        // BANDS: a lane's send, and ALL
        case 17: p.setParam (p.paramId (r.nextInt (16), "bands"), r.nextBool() ? 0.0f : r.nextFloat()); break;
        case 18: p.setParam ("bands_all", r.nextInt (3) == 0 ? r.nextFloat() : 0.0f); break;
        // a tab's effects: one put somewhere, or a tab's all taken off
        case 19:
        {
            auto& T = P.tabFx[(size_t) (r.nextInt (3) == 0 ? nb::kTabWhole : r.nextInt (4))];
            if (r.nextInt (4) == 0) { T = {}; break; }
            auto& c = T.chains[(size_t) r.nextInt (nb::kTabChains)]; const int place = r.nextInt (nb::kTabSlots);
            c.levelDb = -6.0f - 12.0f * r.nextFloat(); auto& e = c.slots[(size_t) place]; e = nb::newTabEffect (1 + r.nextInt (nb::kNumTabKinds - 1), place);
            for (auto& v : e.p) if (r.nextBool()) v = r.nextFloat();
            e.free = r.nextBool();
            break;
        }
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
        case 4: { auto& s = P.fs[(size_t) r.nextInt (8)]; s.on = r.nextBool(); s.src = anySource (r); s.p = anyStretch (r); s.replace = r.nextBool(); break; }
        case 5: { auto& s = P.bd[(size_t) r.nextInt (8)]; s.on = r.nextBool(); s.src = anySource (r); s.p = anyBounce (r); s.replace = r.nextBool(); break; }
        case 6: P.padFx[(size_t) r.nextInt (16)].inserts[(size_t) r.nextInt (3)] = r.nextBool() ? nb::CellFx() : anyFx (r); break;
        case 7: { auto& g = P.grid.patterns[(size_t) r.nextInt (16)]; for (int i = 0; i < 200; ++i) g.cells[(size_t) r.nextInt (4096)] = nb::GridPattern::pack (r.nextInt (256), r.nextInt (256), r.nextInt (256), (uint32_t) (1 | (r.nextInt (4) << 1))); g.length = 1 + r.nextInt (64); g.rate = r.nextInt (4); P.grid.play = r.nextBool(); P.grid.current = r.nextInt (16); break; }
        case 8:
        {
            const char* dests[] = { "pad/*/level", "pad/3/tone", "pad/0/tune", "cell/0/main", "fs/0/stretch", "bd/1/speed", "seq/pan", "grid/pitch", "master", "pad/7/pan", "bogus/route", "pad/*/decay", "pad/4/hollow", "fs/0/rush", "fs/2/low cut", "bd/0/climb", "bd/3/size", "bd/1/distance end", "pad/*/space" };
            if (P.mod.routes.size() > 20) P.mod.routes.clear();
            P.mod.routes.push_back ({ (nb::ModSrc) r.nextInt ((int) nb::ModSrc::Count), dests[r.nextInt (19)], r.nextFloat() * 2.0f - 1.0f });
            break;
        }
        case 9: P.mod.algos[(size_t) r.nextInt (16)] = { r.nextInt (6), r.nextFloat(), r.nextFloat(), (nb::ModSrc) r.nextInt ((int) nb::ModSrc::Count), r.nextFloat() * 2.0f - 1.0f }; break;
        case 10: p.loadPreset (nb::patternsHere()[(size_t) r.nextInt ((int) nb::patternsHere().size())]); break;
        case 11: p.loadKit (nb::kitsHere()[(size_t) r.nextInt ((int) nb::kitsHere().size())]); break;
        case 12: { const auto id = p.paramId (r.nextInt (16), r.nextBool() ? "tune" : "decay"); if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (r.nextFloat()); break; }
        default: { nb::OneShotCell c; c.pad = r.nextInt (16); c.step = r.nextInt (64); c.span = 1 + r.nextInt (16); c.height = r.nextFloat(); c.fx = anyFx (r); if (P.matrix.oneShot.cells.size() < 40) P.matrix.oneShot.cells.push_back (c); break; }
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
    // NeoBeatHostTest --sounds <folder>: every sound in it, found as a dropped folder's are and opened onto a lane. For the Mac, where
    // the system reads what an iPhone or Voice Memos records (.m4a).
    if (argc > 2 && juce::String (argv[1]) == "--sounds")
    {
        auto pr = std::make_unique<NeoBeatProcessor>(); pr->prepareToPlay (48000.0, 512); int bad = 0;
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2])); const auto found = NeoBeatProcessor::soundsIn ({ dir.getFullPathName() });
        for (const auto& f : dir.findChildFiles (juce::File::findFiles, false))
        {
            const bool in = found.contains (f), opens = pr->loadSample (0, f); const auto s = opens ? pr->loadFile (f) : nullptr; double peak = 0.0; if (s != nullptr) for (float v : s->left) peak = std::max (peak, (double) std::abs (v));
            std::printf ("%s: %s, %s, %d samples, peak %.3f\n", f.getFileName().toRawUTF8(), in ? "found in its folder" : "NOT FOUND in its folder", opens ? "opens" : "DOES NOT OPEN", s != nullptr ? (int) s->left.size() : 0, peak); if (! in || ! opens || peak < 0.01) ++bad;
        }
        return bad;
    }
   #if JUCE_LINUX
    // NeoBeatHostTest --memory: how much one NeoBeat takes, step by step
    if (argc > 1 && juce::String (argv[1]) == "--memory")
    {
        auto mb = [] { const auto m = mallinfo2(); return (double) (m.uordblks + m.hblkhd) / 1048576.0; };
        double before = mb(); auto step = [&] (const char* what) { const double now = mb(); std::printf ("%8.1f MB  %s\n", now - before, what); before = now; };
        auto p = std::make_unique<NeoBeatProcessor>(); step ("made"); Host h (*p); h.prepare (48000.0, 512); step ("ready to play at 48 kHz"); h.run (4.0); step ("four seconds of the first pattern");
        { auto q = std::make_unique<NeoBeatProcessor>(); Host h2 (*q); h2.prepare (48000.0, 512); h2.run (4.0); step ("a second one, playing"); } step ("... and gone again");
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900); { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); juce::ignoreUnused (img); } step ("its window"); ed.reset(); step ("... and closed");
        p.reset(); step ("gone"); return 0;
    }
    // NeoBeatHostTest --sets <folder> make|play: sets as a host keeps them, for comparing two versions. "make" writes twenty-four of
    // them; both write what each sounds like (eight seconds from the top) and the set as it is saved again.
    if (argc > 3 && juce::String (argv[1]) == "--sets")
    {
        const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2]))); dir.createDirectory(); const bool make = juce::String (argv[3]) == "make"; const juce::String tag = make ? "old" : "new";
        auto loop = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        for (int k = 0; k < 24; ++k)
        {
            const auto file = dir.getChildFile ("set_" + juce::String (k).paddedLeft ('0', 2) + ".bin");
            if (make)
            {
                auto p = std::make_unique<NeoBeatProcessor>(); Host h (*p); h.prepare (48000.0, 512); juce::Random r (1000 + k);
                p->loadPreset ((k * 7) % 128); if (k % 3 == 1) p->addDrumsLayer(); if (k % 3 == 2) p->addSamplerLayer();
                for (int i = 0; i < 4 + k; ++i) randomEdit (*p, r);
                p->projectChanged(); h.run (0.1, false); juce::MemoryBlock m; p->getStateInformation (m); file.replaceWithData (m.getData(), m.getSize());
            }
            juce::MemoryBlock m; file.loadFileAsData (m);
            auto q = std::make_unique<NeoBeatProcessor>(); Host h (*q); h.prepare (48000.0, 512); q->setStateInformation (m.getData(), (int) m.getSize());
            h.playing = false; for (int i = 0; i < 100; ++i) { h.run (0.02, false); loop (20); if (i > 15 && ! q->renderer().busy()) break; }
            juce::MemoryBlock again; q->getStateInformation (again); dir.getChildFile (file.getFileNameWithoutExtension() + "." + tag + ".bin").replaceWithData (again.getData(), again.getSize());
            h.playing = true; h.ppq = 0.0; juce::MemoryOutputStream raw; juce::MidiBuffer none; const int n = 512;
            for (int b = 0; b < (int) (8.0 * 48000.0) / n; ++b)
            {
                juce::AudioBuffer<float> buf (2, n); none.clear(); q->processBlock (buf, none); for (int i = 0; i < n; ++i) { raw.writeFloat (buf.getSample (0, i)); raw.writeFloat (buf.getSample (1, i)); }
                h.ppq = (double) ((juce::int64) (b + 1) * n) * h.bpm / (60.0 * h.sr); if (b % 16 == 0) loop (1);
            }
            dir.getChildFile (file.getFileNameWithoutExtension() + "." + tag + ".f32").replaceWithData (raw.getData(), raw.getDataSize());
            std::printf ("%s %s\n", tag.toRawUTF8(), file.getFileName().toRawUTF8()); std::fflush (stdout);
        }
        return 0;
    }
    // NeoBeatHostTest --state <files>: opens each state (as a host keeps it, or as XML), plays three seconds and says whether
    // the sound stays a number
    if (argc > 2 && juce::String (argv[1]) == "--state")
    {
        for (int k = 2; k < argc; ++k)
        {
            auto p = std::make_unique<NeoBeatProcessor>(); Host h (*p); h.prepare (48000.0, 256); const juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[k]))); juce::MemoryBlock m;
            if (auto x = juce::XmlDocument::parse (f)) juce::AudioProcessor::copyXmlToBinary (*x, m); else f.loadFileAsData (m);
            p->setStateInformation (m.getData(), (int) m.getSize()); for (int i = 0; i < 12 && ! h.bad; ++i) h.run (0.25);
            std::printf ("%s  %s  peak %.3f\n", h.bad ? "NOT A NUMBER" : "fine", argv[k], h.maxAbs); std::fflush (stdout);
        }
        return 0;
    }
   #endif
   #if JUCE_LINUX || JUCE_MAC
    // NeoBeatHostTest --window [one of the names]: what the window costs while NeoBeat plays, room by room, and what a
    // step of undo takes
    if (argc > 1 && juce::String (argv[1]) == "--window")
    {
        auto cpu = [] { timespec s; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &s); return (double) s.tv_sec + 1.0e-9 * (double) s.tv_nsec; };
        auto p = std::make_unique<NeoBeatProcessor>(); Host h (*p); h.prepare (48000.0, 512); p->loadPreset (0); p->addDrumsLayer();
        h.playing = true;
        const juce::String only = argc > 2 ? argv[2] : "";
        auto spend = [&] (const char* what)
        {
            if (only.isNotEmpty() && only != what) return;
            for (int i = 0; i < 30; ++i) { h.run (0.01, false); juce::MessageManager::getInstance()->runDispatchLoopUntil (10); }
            double audio = 0.0, longest = 0.0; const double t0 = cpu(), w0 = juce::Time::getMillisecondCounterHiRes();
            while (juce::Time::getMillisecondCounterHiRes() - w0 < 3000.0)
            {
                double a = cpu(); h.run (0.010667, false); audio += cpu() - a;
                a = cpu(); juce::MessageManager::getInstance()->runDispatchLoopUntil (6); longest = std::max (longest, cpu() - a);
            }
            std::printf ("  %-18s %5.1f %% of a core for the window, the longest turn %4.1f ms; playing %4.1f %%\n", what, 100.0 * (cpu() - t0 - audio) / 3.0, longest * 1000.0, 100.0 * audio / 3.0);
        };
        spend ("no window");
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900);
        calmX();
        ed->addToDesktop (0); ed->setVisible (true);
        auto& ctx = dynamic_cast<ui::Shell*> (ed->getChildComponent (0))->ctx; ctx.home = false; ctx.refreshNow();
        static const char* rooms[] = { "Drums", "Layermax", "Matrixxxer", "Key map", "Mod", "Mix", "Stereoroom", "IDM Jack", "FX", "MIDI" };
        for (int room = 0; room < 8; ++room) { ctx.room = room; ctx.refreshNow(); spend (room < (int) std::size (rooms) ? rooms[room] : "?"); }
        ctx.room = 0; p->project.bd[0].on = true; p->project.bd[0].src = { nb::SourceKind::Pad, 0 }; p->project.fs[0].on = true; p->project.fs[0].src = { nb::SourceKind::Pad, 0 }; p->projectChanged();
        ctx.openWindow (false, 0); ctx.refreshNow(); spend ("Bounce Delay"); ctx.bdOpen = false; ctx.openWindow (true, 0); ctx.refreshNow(); spend ("Friction Stretch"); ctx.fsOpen = false; h.playing = false; ctx.refreshNow(); spend ("Drums, stopped");
        const double a = cpu(); for (int i = 0; i < 50; ++i) p->undoCommit (0); std::printf ("  looking for something to undo: %.2f ms\n", (cpu() - a) / 50.0 * 1000.0);
        ed.reset(); return 0;
    }
   #endif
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
    const int from = argc > 3 ? std::atoi (argv[3]) : 1;        // start at this section, for working on one of them: 6 to 23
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
                case 4:
                {   // one of the two big effects' windows: a slot's, or that of an effect on a lane, a node or a zone
                    const int what = host.rnd.nextInt (4); auto& P = proc->project;
                    if (what == 1) { const int at = host.rnd.nextInt (nb::kNumPads * nb::kNumInserts); P.padFx[(size_t) (at / nb::kNumInserts)].inserts[(size_t) (at % nb::kNumInserts)] = host.rnd.nextBool() ? nb::CellFx::friction (anyStretch (host.rnd)) : nb::CellFx::bouncing (anyBounce (host.rnd)); proc->projectChanged(); ctx.openEffect ({ ui::Ctx::WinHome::Insert, at }); }
                    else if (what == 2 && ! P.matrix.oneShot.cells.empty()) { const int at = host.rnd.nextInt ((int) P.matrix.oneShot.cells.size()); P.matrix.oneShot.cells[(size_t) at].fx = nb::CellFx::bouncing (anyBounce (host.rnd)); proc->projectChanged(); ctx.openEffect ({ ui::Ctx::WinHome::Cell, at }); }
                    else if (what == 3 && ! P.keymap.zones.empty()) { const int at = host.rnd.nextInt ((int) P.keymap.zones.size()); P.keymap.zones[(size_t) at].fx = nb::CellFx::friction (anyStretch (host.rnd)); proc->projectChanged(); ctx.openEffect ({ ui::Ctx::WinHome::Zone, at }); }
                    else ctx.openWindow (host.rnd.nextBool(), host.rnd.nextInt (8));
                    break;
                }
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


    if (from <= 6) std::printf ("6. a monkey: random clicks, drags, wheels and double-clicks on every control\n");
    if (from <= 6)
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
                        if ((bool) b->getProperties().getWithDefault ("menu", false)) continue;       // a click on it opens a menu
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
            auto rowOf = [&] (int number) { for (int r = 0; r < ui::test::rows (win); ++r) if (ui::test::rowName (win, r).trim() == juce::String (nb::patternLabel (number)).trim()) return r; return -1; };
            const auto& here = nb::patternsHere(); { bool inOrder = true; for (size_t i = 1; i < here.size(); ++i) inOrder = inOrder && rowOf (here[i]) == rowOf (here[i - 1]) + 1; CHECK (inOrder, "the patterns stand as they are counted, genre by genre"); }
            const int sweepTo = juce::jmin (64, ui::test::rows (win)), one = nb::kTester ? 27 : 89, other = nb::kTester ? 3 : 2;       // (a pattern to load, and another)
            CHECK (ui::test::rows (win) >= (int) here.size(), ("it lists every stock pattern and yours (" + juce::String (ui::test::rows (win)) + " rows)").toRawUTF8());
            proc->addListener (&told);
            // the pointer crosses sixty rows, one every 4 ms: nothing plays
            auto* list = ui::test::list (win);
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            auto move = [&] (int y) { const juce::Point<float> p (60.0f, (float) y); list->mouseMove (juce::MouseEvent (src, p, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, list, list, now, p, now, 0, false)); };
            int lastRow = 0; double stood = 0.0, before4 = juce::Time::getMillisecondCounterHiRes();          // (stood: the longest any row was under the pointer. On a busy machine that can be long enough to count as a rest)
            for (int row = 4; row < sweepTo; ++row) { move (row * 26 + 10); lastRow = row; juce::MessageManager::getInstance()->runDispatchLoopUntil (4); const double t4 = juce::Time::getMillisecondCounterHiRes(); stood = std::max (stood, t4 - before4); before4 = t4; }
            nb::Pattern swept; proc->snapshotPattern (swept);
            bool unchanged = swept.length == before.length;
            for (int t = 0; t < nb::kNumPads && unchanged; ++t) for (int st = 0; st < swept.length && unchanged; ++st) unchanged = swept.steps[(size_t) t][(size_t) st].vel == before.steps[(size_t) t][(size_t) st].vel;
            CHECK ((ui::test::auditioned (win) == -1 && unchanged) || stood > 200.0, ("a sweep across " + std::to_string (sweepTo - 4) + " rows at 4 ms a row plays none of them" + (stood > 200.0 ? " (not measured: this machine stood still for " + std::to_string ((int) stood) + " ms)" : std::string())).c_str());
            // the pointer rests: the row it stopped on plays, and only that one
            juce::MessageManager::getInstance()->runDispatchLoopUntil (450);
            const int heard = ui::test::auditioned (win);
            const auto name = ui::test::rowName (win, lastRow);
            int stockIndex = -1; for (int n : here) if (rowOf (n) == lastRow) stockIndex = n;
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
            win->setVisible (true); ui::browserOpen (win); move (rowOf (one) * 26 + 10);          // (the pointer has only just come to this row)
            ui::test::pick (win, rowOf (one), 0);
            CHECK (proc->currentPreset.load() == one && told.changes.load() > 0 && ! win->isVisible(), ("a click loads " + juce::String (nb::patternPreset (one).name) + ", closes the window, and the host hears it (" + juce::String (told.changes.load()) + " values)").toRawUTF8());
            proc->removeListener (&told);
            // on another Drums layer the window loads into that layer only
            const int d = proc->addDrumsLayer();
            if (d > 0)
            {
                shell->ctx.drums = d; shell->ctx.layer = nb::drumsLayer (d); shell->ctx.refreshNow();
                const int firstBefore = proc->currentPreset.load();
                win->setVisible (true); ui::browserOpen (win);
                const int row3 = rowOf (other);
                ui::test::tryRow (win, row3);
                ui::browserClose (win);
                CHECK (proc->project.drums[(size_t) d - 1].preset == -1 && proc->currentPreset.load() == firstBefore, "on Drums 2, a row tried and put back leaves both layers as they were");
                ui::test::pick (win, row3, 0);
                CHECK (proc->project.drums[(size_t) d - 1].preset == other && proc->currentPreset.load() == firstBefore, "and a click loads it into Drums 2 alone");
                proc->removeDrumsLayer (d);
                shell->ctx.drums = 0; shell->ctx.layer = 0;
            }
        }
    }

    if (from <= 7) std::printf ("7. rapid sample-rate and block-size changes while the renderer works (pluginval's audio test, 150 times)\n");
    if (from <= 7)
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
                playBlock (*proc, buf, m);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < host.block; ++i) if (! std::isfinite (buf.getSample (c, i))) host.bad = true;
            }
            juce::MessageManager::getInstance()->runDispatchLoopUntil (r.nextInt (3) == 0 ? 160 : 1);   // sometimes long enough for the timer to submit
        }
        host.playing = true;
        host.prepare (48000.0, 512); host.run (0.5);
        CHECK (! host.bad, "finite through 150 rate and block changes");
    }

    if (from <= 8) std::printf ("8. scenes: four in the state, a 2.0 state becomes scene A\n");
    if (from <= 8)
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
        {   // a host that saves and restores from a thread of its own, while the window's thread works on the same project
            juce::MemoryBlock whole; p4->getStateInformation (whole); juce::Random r4 (gSeed + 4); std::atomic<bool> over { false }; std::atomic<int> same { 0 };
            std::thread t ([&] { for (int k = 0; k < 12; ++k) { p4->setStateInformation (whole.getData(), (int) whole.getSize()); juce::MemoryBlock m; p4->getStateInformation (m); same += m.getSize() > whole.getSize() / 2; } over = true; });
            for (int k = 0; ! over && k < 20000; ++k) { randomEdit (*p4, r4); juce::MessageManager::getInstance()->runDispatchLoopUntil (2); }
            t.join(); CHECK (same == 12, "a host may save and restore from a thread of its own");
            p4->setStateInformation (whole.getData(), (int) whole.getSize());
        }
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

    if (from <= 9) std::printf ("9. undo: each room keeps its own history\n");
    if (from <= 9)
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

    if (from <= 10) std::printf ("10. a folder of samples into the lanes\n");
    if (from <= 10)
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
        {   // sounds that nothing names any more are let go, and read again when an undo or a redo brings them back
            Host h4 (*p3); h4.prepare (48000.0, 512); h4.run (0.2, false);
            settled (*p3); p3->importFolder (folder, true); p3->undoCommit (0); p3->undo (0);
            auto settle = [&] { for (int k = 0; k < 4; ++k) { h4.run (0.1, false); juce::MessageManager::getInstance()->runDispatchLoopUntil (150); p3->dropUnusedSounds(); } return p3->files.size(); };
            const size_t none = settle(); p3->redo (0); const bool again = p3->padUsesSample (0) && p3->padUsesSample (4);
            const auto other = tmp.getChildFile ("other.wav"); writeWav (other, 1, 0.5f);
            const int d = p3->addDrumsLayer(); p3->loadSampleInto (d, 3, other); p3->undoCommit (0); const size_t five = settle();
            p3->undo (0); const size_t four = settle(); p3->redo (0); const auto& l = p3->project.drums;                  // (the layer goes, and comes back)
            const bool there = l.size() == (size_t) d && p3->files.count (l.back().pads[3].file) == 1;
            std::printf ("     sounds in memory: %d after the undo, %d with the new layer, %d without it\n", (int) none, (int) five, (int) four);
            CHECK (none == 0 && again && five == 5 && four == 4 && there, "sounds nothing uses are let go of; an undo or redo that needs one reads it again");
            CHECK (! h4.bad, "finite with sounds coming and going"); p3->undo (0); p3->undo (0);
            p3->releaseResources();
        }
        const auto all = p3->importFolder (folder, false);
        CHECK (all.rows == 4 && p3->project.grid.files.size() == 4 && ! p3->project.grid.useKit, "import all: every file is also a Layermax row");
        {   // a sound whose file is not there: the lane keeps its name, looks inside the preset it came from, and finds it again
            const auto mine = tmp.getChildFile (juce::String (juce::CharPointer_UTF8 ("808s & dr\xc3\xbcms ^ 'n' more"))).getChildFile ("lost and found.wav"), away = tmp.getChildFile ("elsewhere.wav"); mine.getParentDirectory().createDirectory(); writeWav (mine, 1, 0.5f);
            auto a = std::make_unique<NeoBeatProcessor>(); a->undoCommit (0); a->loadSample (3, mine); const int d = a->addDrumsLayer(); a->loadSampleInto (d, 5, mine);
            juce::MemoryBlock set; a->getStateInformation (set);
            NeoBeatProcessor::PresetInfo info; info.name = "Carries its sounds"; juce::String err; const auto preset = tmp.getChildFile ("carries.NJQ");
            const bool saved = a->savePreset (preset, info, err); juce::MemoryBlock withPreset; a->getStateInformation (withPreset);
            mine.moveFileTo (away);
            auto b = std::make_unique<NeoBeatProcessor>(); b->setStateInformation (set.getData(), (int) set.getSize());
            const bool kept = ! b->padUsesSample (3) && b->padName (3) == "lost and found (not found)" && b->laneName (d, 5) == "lost and found (not found)" && b->laneSound (3) == mine.getFullPathName();
            juce::MemoryBlock again; b->getStateInformation (again); auto c = std::make_unique<NeoBeatProcessor>(); c->setStateInformation (again.getData(), (int) again.getSize());
            CHECK (kept && c->laneSound (3) == mine.getFullPathName(), "a sound that is not there keeps its name, also when the set is saved again meanwhile");
            auto e = std::make_unique<NeoBeatProcessor>(); e->setStateInformation (withPreset.getData(), (int) withPreset.getSize());
            CHECK (saved && e->padUsesSample (3) && e->padName (3) == "lost and found" && e->laneName (d, 5) == "lost and found", "a set made from a preset finds the sounds inside the preset when their files are gone");
            for (int k = 0; k < 3; ++k) e->dropUnusedSounds();
            e->undoCommit (0); e->clearSample (3); e->projectChanged(); e->undoCommit (0); for (int k = 0; k < 3; ++k) e->dropUnusedSounds(); e->undo (0);
            CHECK (e->padUsesSample (3), "and an undo still has them, long after they were taken out");
            away.moveFileTo (mine); { std::unique_ptr<juce::AudioProcessorEditor> ed (c->createEditor()); }
            CHECK (c->padUsesSample (3) && c->padName (3) == "lost and found" && c->laneName (d, 5) == "lost and found", "the file is back: the lanes have it as soon as the window opens");
            const auto before = c->files[mine.getFullPathName().toStdString()]; writeWav (mine, 0, 0.5f); mine.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime (5.0)); c->loadSample (3, mine);
            CHECK (c->files[mine.getFullPathName().toStdString()] != before, "a file written again under the same name is read again when it is loaded");
        }
        {   // the small presets: never over another, and two sounds with one name stay two sounds
            const auto one = tmp.getChildFile ("one").getChildFile ("kick.wav"), two = tmp.getChildFile ("two").getChildFile ("kick.wav"); one.getParentDirectory().createDirectory(); two.getParentDirectory().createDirectory(); writeWav (one, 0, 0.5f); writeWav (two, 1, 0.5f);
            auto q = std::make_unique<NeoBeatProcessor>(); q->undoCommit (0);
            for (const auto& f : { one, two }) { q->loadSample (0, f); q->saveUserPreset ("Kit", "HostTest twice"); }
            const auto dir = NeoBeatProcessor::userRoot().getChildFile ("Kit"); q->loadUserPreset ("Kit", "HostTest twice 02"); const auto second = q->laneSound (0); q->loadUserPreset ("Kit", "HostTest twice"); const auto first = q->laneSound (0);
            CHECK (first != second && juce::File (first).hasIdenticalContentTo (one) && juce::File (second).hasIdenticalContentTo (two), "saved twice under one name: two presets, each with its own kick.wav");
            for (const auto& f : { juce::File (first), juce::File (second), dir.getChildFile ("HostTest twice.nbp"), dir.getChildFile ("HostTest twice 02.nbp") }) f.deleteFile();
        }
    }

    if (from <= 11) std::printf ("11. .NJQ: a kit and its sequence in one file, there and back\n");
    if (from <= 11)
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

    if (from <= 12) std::printf ("12. export: WAV, stems and MIDI into a folder\n");
    if (from <= 12)
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        Host h3 (*p3); h3.prepare (48000.0, 512); h3.playing = false; h3.run (0.1, false);
        p3->project.padFx[2].inserts[0] = nb::CellFx::library (nb::MatrixFx::Freezing); p3->projectChanged();
        NeoBeatProcessor::ExportOptions o; o.folder = tmp.getChildFile ("export"); o.name = "Host test"; o.stems = true; o.range.mode = 2; o.range.barFrom = 0; o.range.barTo = 1;
        {   // the host's own export: it does not wait for anybody, so the prepared sounds have to be there at its first block
            auto q = std::make_unique<NeoBeatProcessor>(); nb::Pattern none; none.length = 32; for (int s = 0; s < nb::kNumScenes; ++s) q->pattern.loadScene (s, none);
            for (int st = 0; st < 64; st += 2) q->project.grid.patterns[0].cells[(size_t) st] = nb::GridPattern::pack (220, 128, 128, nb::GridPattern::kOn);
            q->project.grid.current = 0; q->project.grid.play = true; q->project.grid.useKit = true; q->projectChanged();
            auto bar = [&] (bool offline) { Host hq (*q); q->setNonRealtime (offline); hq.prepare (48000.0, 512); double sum = 0.0; juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer m;
                                            for (int k = 0; k < 90; ++k) { q->processBlock (buf, m); sum += std::pow (buf.getRMSLevel (0, 0, 512), 2.0); hq.ppq += 2.0 * 512.0 / 48000.0; } return sum; };
            const double exported = bar (true); juce::MessageManager::getInstance()->runDispatchLoopUntil (400); const double settled = bar (false);
            std::printf ("     the first bar of an export that starts at once: %.0f %% of the sound it should have\n", 100.0 * exported / juce::jmax (1.0e-9, settled));
            CHECK (settled > 1.0e-4 && std::fabs (exported / settled - 1.0) < 0.1, "a host's export has every prepared sound from its first bar on"); q->setNonRealtime (false); q->releaseResources();
        }
        CHECK (p3->startExport (o), "started");
        // (seconds in a release build; a debug build with sanitizers is about 18 times slower)
        for (int i = 0; i < 12000 && p3->exporting(); ++i) juce::Thread::sleep (50);
        const auto files = p3->exportedFiles();
        std::printf ("     %s\n", p3->exportResult().toRawUTF8());
        int wavs = 0, mids = 0; juce::int64 mixSize = 0;
        for (const auto& f : files) { const juce::File ff (f); if (ff.hasFileExtension ("wav")) { ++wavs; if (ff.getFileName() == "Host test.wav") mixSize = ff.getSize(); } if (ff.hasFileExtension ("mid")) ++mids; }
        CHECK (! p3->exporting() && wavs >= 4 && mids == 1, "the mix, a stem for each lane that plays, and a MIDI file");
        CHECK (mixSize > (juce::int64) (2.0 * 48000 * 6), "the mix is at least the bar (24 bit stereo), plus its tail");
        {   // a second Drums layer: its lanes are in the MIDI file and among the stems as well
            const int d = p3->addDrumsLayer(); auto st = p3->patternOf (d).get (0, 0); st.vel = 110; for (int k = 0; k < 16; k += 4) p3->patternOf (d).set (5, k, st); p3->projectChanged();
            auto o2 = o; o2.name = "Two layers"; o2.wav = false; p3->startExport (o2); for (int i = 0; i < 12000 && p3->exporting(); ++i) juce::Thread::sleep (50);
            juce::File stem; for (const auto& f : p3->exportedFiles()) if (juce::File (f).getFileName().startsWith ("Two layers - Drums 2 06 ")) stem = juce::File (f);
            juce::MemoryBlock mid; o.folder.getChildFile ("Two layers.mid").loadFileAsData (mid);
            const std::string raw ((const char*) mid.getData(), mid.getSize()); juce::AudioFormatManager fm; fm.registerBasicFormats(); float loud = 0.0f;
            if (std::unique_ptr<juce::AudioFormatReader> r { fm.createReaderFor (stem) }; r != nullptr) { juce::AudioBuffer<float> b (2, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, true); loud = b.getMagnitude (0, b.getNumSamples()); }
            CHECK (raw.find ("Drums 2 ") != std::string::npos && loud > 0.01f, "with a second Drums layer: its lanes are in the MIDI file, and each has a stem that sounds");
            p3->removeDrumsLayer (d);
        }
        o.wav = o.stems = false; p3->startExport (o); for (int i = 0; i < 2000 && p3->exporting(); ++i) juce::Thread::sleep (5);
        CHECK (p3->exportedFiles().size() == 1 && juce::File (p3->exportedFiles()[0]).getFileName() == "Host test 02.mid" && o.folder.getChildFile ("Host test.mid").existsAsFile(), "a second export gets a number of its own: the first is not written over");
    }
    if (from <= 13) std::printf ("13. the sound engine: each lane's effects off until switched on, the chain saved, the look-ahead reported\n");
    if (from <= 13)
    {
        auto p3 = std::make_unique<NeoBeatProcessor>();
        Host h3 (*p3); h3.prepare (48000.0, 512); h3.playing = false; h3.run (0.1, false);
        CHECK (p3->getLatencySamples() == 1, "the peak control's look-ahead is reported to the host: 1 sample at 48 kHz");
        h3.prepare (96000.0, 512); h3.run (0.05, false);
        CHECK (p3->getLatencySamples() == 2, "and 2 samples at 96 kHz");
        h3.prepare (48000.0, 512);
        {   // the number of a sound, read from its parameter: the one that is named is the one that plays
            const auto& snd = p3->library().sounds; juce::String wrong; int wrongs = 0;
            auto plays = [&] (NeoBeatProcessor& q, int lane) { return q.workstation().kit().pads[(size_t) lane].sound; };
            for (int p = 0; p < NeoBeatProcessor::kPads; ++p)
                if (const int s = plays (*p3, p); juce::String (snd[(size_t) s].name) != p3->apvts.getParameter (p3->paramId (p, "sound"))->getCurrentValueAsText()) wrong << " lane " << p + 1 << " plays " << snd[(size_t) s].name;
            CHECK (wrong.isEmpty(), ("a new NeoBeat plays the sounds its lanes name" + wrong).toRawUTF8());
            juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer none;
            for (int i = 0; i < (int) snd.size(); ++i) { p3->setParam (p3->paramId (0, "sound"), (float) i); b.clear(); p3->processBlock (b, none); wrongs += plays (*p3, 0) == i ? 0 : 1; }
            CHECK (wrongs == 0, ("each of its " + std::to_string (snd.size()) + " sounds, put on a lane, is the one that plays").c_str());
            // a set of 3.1.0, whose first kit read a hair under: it opens with what was heard then
            auto fresh = std::make_unique<NeoBeatProcessor>(); juce::MemoryBlock m; fresh->getStateInformation (m); auto x = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize());
            auto value = [&] (const char* id, const char* v) { for (auto* e : x->getChildWithTagNameIterator ("PARAM")) if (e->getStringAttribute ("id") == id) e->setAttribute ("value", v); };
            auto opened = [&] { juce::MemoryBlock o; juce::AudioProcessor::copyXmlToBinary (*x, o); auto q = std::make_unique<NeoBeatProcessor>(); Host h (*q); h.prepare (48000.0, 512); h.playing = false; q->setStateInformation (o.getData(), (int) o.getSize()); h.run (0.1, false); return std::array<int, 3> { plays (*q, 0), plays (*q, 1), plays (*q, 2) }; };
            value ("p1_sound", "0.9999999403953552"); value ("p2_sound", "13.99999904632568"); value ("p3_sound", "9.0"); x->getChildByName ("META")->setAttribute ("version", "3.1.0"); const auto then = opened();
            value ("p1_sound", "1.0"); value ("p2_sound", "14.0"); x->getChildByName ("META")->setAttribute ("version", "3.1.1"); const auto now = opened();
            CHECK ((then == std::array<int, 3> { 0, 13, 9 }) && (now == std::array<int, 3> { 1, 14, 9 }), "a set saved by 3.1.0 opens with the sounds that were heard in it, one saved now with the ones it names");
            p3->loadKit (nb::kStartKit);
        }
        {   // the host's own list of programs is the list of patterns that are here
            auto q = std::make_unique<NeoBeatProcessor>(); const auto& here = nb::patternsHere(); bool good = q->getNumPrograms() == (int) here.size(); std::vector<std::string> families;
            for (int i = 0; i < q->getNumPrograms(); ++i)
            {
                q->setCurrentProgram (i); const auto p = nb::patternPreset (here[(size_t) i]); nb::Pattern now; q->snapshotPattern (now); int off = 0;
                for (int l = 0; l < 16; ++l) for (int s = 0; s < p.pattern.length; ++s) off += now.steps[(size_t) l][(size_t) s].vel != p.pattern.steps[(size_t) l][(size_t) s].vel;
                good = good && off == 0 && now.length == p.pattern.length && q->getCurrentProgram() == i && q->getProgramName (i) == juce::String (p.name); families.push_back (p.family);
            }
            CHECK (good, ("the host's list of programs holds the " + std::to_string (here.size()) + " patterns that are here, and each loads its own").c_str());
            int least = 1000, kinds = 0; for (const auto& f : families) { least = std::min (least, (int) std::count (families.begin(), families.end(), f)); } { auto u = families; std::sort (u.begin(), u.end()); kinds = (int) (std::unique (u.begin(), u.end()) - u.begin()); }
            CHECK (kinds == 9 && least >= 5, ("there are at least " + std::to_string (least) + " of each of the " + std::to_string (kinds) + " genres").c_str());
        }
        if (nb::kTester)
        {   // a set from the whole NeoBeat, with a sound in it that this edition doesn't have
            auto q = std::make_unique<NeoBeatProcessor>(); Host h (*q); h.prepare (48000.0, 512); h.playing = false; const int gone = q->library().find ("forge/kick_deep");
            q->setParam (q->paramId (0, "sound"), (float) gone); h.run (0.2, false); h.maxAbs = 0.0f; q->audition (0, 1.0f); h.run (0.5, false); const float silent = h.maxAbs;
            h.maxAbs = 0.0f; q->audition (2, 1.0f); h.run (0.5, false); const float heard = h.maxAbs;
            juce::MemoryBlock m; q->getStateInformation (m); auto r = std::make_unique<NeoBeatProcessor>(); r->setStateInformation (m.getData(), (int) m.getSize());
            CHECK (gone > 0 && silent < 1.0e-6f && heard > 0.01f && q->padName (0) == nb::kNotHere && NeoBeatProcessor::whole (r->getParam (r->paramId (0, "sound"))) == gone,
                   "a lane that asks for a sound this edition doesn't have is silent, says so by its name, and keeps the sound's number when it is saved");
        }
        // what a lane's switches should be with the sound it has: Hollow where its knob is up, Space where the sound was made in a room of its own
        auto asItsSounds = [&] (const char* where)
        {
            int rooms = 0;
            for (int p = 0; p < NeoBeatProcessor::kPads; ++p)
            {
                const auto& t = p3->project.lanes[(size_t) p]; const bool roomy = p3->library().sounds[(size_t) (int) p3->getParam (p3->paramId (p, "sound"))].hasRoom;
                if (t.hollowOn != (p3->getParam (p3->paramId (p, "hollow")) > 0.0f) || t.bodyOn || t.fatOn || t.transientOn || t.place >= 0 || t.spaceOn != roomy || (roomy && t.space >= 0.0f)) { std::printf ("     %s, lane %d is not as its sound asks\n", where, p + 1); return -1; }
                rooms += roomy ? 1 : 0;
            }
            return rooms;
        };
        CHECK (asItsSounds ("the default kit") > 4, "the default kit: Hollow on where its knob is up, Space on where a sound has a room of its own, at that sound's amount; Body, Fat, the transient knob and Place off");
        {
            bool good = true; juce::String quiet; float loudest = 0.0f; h3.playing = true; p3->loadPreset (0);
            for (int k : nb::kitsHere())
            {
                p3->loadKit (k); const int rooms = asItsSounds (nb::kits()[(size_t) k].name.c_str()); good = good && (k < nb::kFirstKit ? rooms == 0 : rooms > 0);
                h3.maxAbs = 0.0f; h3.ppq = 0.0; h3.run (2.2, false); loudest = std::max (loudest, h3.maxAbs); if (h3.maxAbs < 0.05f || h3.maxAbs > 1.0f || h3.bad) quiet << nb::kits()[(size_t) k].name << " ";
            }
            CHECK (good, "every stock kit switches Space on for the sounds that have a room, and the four older kits have none");
            CHECK (quiet.isEmpty(), ("all " + std::to_string (nb::kitsHere().size()) + " stock kits are heard, whole and under full scale on the first pattern: the loudest sample is " + std::to_string (loudest) + (quiet.isEmpty() ? std::string() : " - not " + quiet.toStdString())).c_str());
            h3.playing = false; p3->loadKit (nb::kStartKit);
            {   // the menus: every sound and every kit once, under its own number, the older ones in a menu of their own
                ui::Ctx cx (*p3); const auto& snd = p3->library().sounds; std::vector<int> times (snd.size(), 0), kitTimes (nb::kits().size(), 0); juce::StringArray wrong; int ticked = 0;
                const auto sounds = ui::soundList (cx, 0), kits = ui::kitList (cx.kitShown());
                for (juce::PopupMenu::MenuItemIterator it (sounds, true); it.next();)
                    if (const auto& m = it.getItem(); m.itemID > 0) { if (m.itemID > (int) snd.size() || m.text != juce::String (snd[(size_t) m.itemID - 1].name)) wrong.add (m.text); else ++times[(size_t) m.itemID - 1]; if (m.isTicked) ticked = m.itemID; }
                for (juce::PopupMenu::MenuItemIterator it (kits, true); it.next();)
                    if (const auto& m = it.getItem(); m.itemID > 0) { if (m.itemID > (int) nb::kits().size() || m.text != juce::String (nb::kits()[(size_t) m.itemID - 1].name)) wrong.add (m.text); else ++kitTimes[(size_t) m.itemID - 1]; }
                int top = 0, under = 0; for (juce::PopupMenu::MenuItemIterator it (sounds, false); it.next();) { const auto& m = it.getItem(); if (m.subMenu == nullptr) continue; int n = 0; for (juce::PopupMenu::MenuItemIterator in (*m.subMenu, true); in.next();) n += in.getItem().itemID > 0 ? 1 : 0; (m.text == "Older sounds" ? under : top) += n; }
                bool once = true; int offered = 0; const auto& kh = nb::kitsHere();
                for (size_t i = 0; i < snd.size(); ++i) { once = once && times[i] == (snd[i].here ? 1 : 0); offered += times[i]; }
                for (size_t k = 0; k < kitTimes.size(); ++k) once = once && kitTimes[k] == (std::find (kh.begin(), kh.end(), (int) k) != kh.end() ? 1 : 0);
                CHECK (once && wrong.isEmpty() && ticked == NeoBeatProcessor::whole (p3->getParam (p3->paramId (0, "sound"))) + 1, ("the menus hold every sound and kit once, under its own name, with the lane's ticked" + (wrong.isEmpty() ? juce::String() : ": not " + wrong.joinIntoString (", "))).toRawUTF8());
                if (nb::kTester) CHECK (offered == 16 && top + under == 0, "the tester's edition offers its sixteen sounds in one plain list");
                else CHECK (under == p3->library().firstForge && top == (int) snd.size() - under, ("the " + std::to_string (top) + " newer sounds first, the " + std::to_string (under) + " older ones under Older sounds").c_str());
            }
            int rl = 2; while (rl < 15 && ! p3->library().sounds[(size_t) (int) p3->getParam (p3->paramId (rl, "sound"))].hasRoom) ++rl;        // a lane whose sound has a room
            const int older = p3->library().find ("round5/R5_08_rubber_snare"), roomy = (int) p3->getParam (p3->paramId (rl, "sound")); auto& rt = p3->project.lanes[(size_t) rl];
            p3->setLaneValue (0, rl, "sound", (float) older); const bool off = ! rt.spaceOn;
            p3->setLaneValue (0, rl, "sound", (float) roomy); const bool on = rt.spaceOn && rt.space < 0.0f;
            rt.space = 0.3f; p3->setLaneValue (0, rl, "sound", (float) older);
            CHECK (off && on && rt.spaceOn, "another sound on a lane brings or takes away its room; an amount set by hand stays");
            p3->loadKit (nb::kStartKit);
        }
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
    if (from <= 14) std::printf ("14. the frame: the start screen, each layer's mix, the window's size\n");
    if (from <= 14)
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
    if (from <= 15) std::printf ("15. several Drums and Sampler layers (step 4)\n");
    if (from <= 15)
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
        const auto zonesBefore = p8->project.keymap.zones;
        for (int k = 1; k < 4; ++k) { nb::Zone z; z.src = nb::ZoneSource::Sequence; z.index = k; z.loKey = z.hiKey = z.root = 100 + k; p8->project.keymap.zones.push_back (z); }
        p8->projectChanged(); p8->undoCommit (0);
        p8->removeDrumsLayer (2);
        {
            std::vector<std::pair<int, int>> plays; for (const auto& z : p8->project.keymap.zones) if (z.src == nb::ZoneSource::Sequence && z.loKey > 100) plays.push_back ({ z.loKey, z.index });
            CHECK (plays == (std::vector<std::pair<int, int>> { { 101, 1 }, { 103, 2 } }), "the keys that played Drums 3's sequence go with it, those of Drums 4 follow it up");
        }
        nb::Pattern moved; p8->patternOf (2).snapshotScene (0, moved);
        bool movedSame = p8->project.drums.size() == 2 && moved.length == third.length;
        for (int t = 0; movedSame && t < nb::Pattern::kTracks; ++t) for (int s2 = 0; movedSame && s2 < third.length; ++s2) movedSame = moved.steps[(size_t) t][(size_t) s2].vel == third.steps[(size_t) t][(size_t) s2].vel;
        CHECK (movedSame && p8->project.layerMix[nb::kLayerDrums3].keyLo == 72, "removing Drums 3: Drums 4 moves up, its pattern and its key range with it");
        p8->undo (0);
        CHECK (p8->project.drums.size() == 3 && p8->project.drums[1].kit == 1 && p8->project.keymap.zones.size() == zonesBefore.size() + 3, "and Undo brings it back, its keys too");
        p8->project.keymap.zones = zonesBefore; p8->projectChanged();
        h8.run (1.0, true);
        CHECK (! h8.bad, "it plays on after the removal and the undo");
    }
    if (from <= 16) std::printf ("16. the levers (step 5)\n");
    if (from <= 16)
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
    if (from <= 17) std::printf ("17. the Stereoroom (step 6)\n");
    if (from <= 17)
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
    if (from <= 18) std::printf ("18. whole presets (step 7)\n");
    if (from <= 18)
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
        { auto all = NeoBeatProcessor::loadRatings(); all[third.getFileName()].stars = 4; NeoBeatProcessor::saveRatings (all); }
        { auto st = shared::Settings::load(); st.startupNjq = third.getFullPathName(); st.save(); } const bool wasRecent = a->recent().contains (third);
        const bool renamed = a->editPresetInfo (renameMe, ni, err);
        {
            CHECK (wasRecent && a->recent().getFirst() == renameMe && ! a->recent().contains (third), "a renamed preset stays first among the recent ones, under its new name");
            auto st = shared::Settings::load(); CHECK (st.startupNjq == renameMe.getFullPathName(), "and if a new NeoBeat starts with it, it still does"); st.startupNjq.clear(); st.save();
            auto all = NeoBeatProcessor::loadRatings(); CHECK (all.count (third.getFileName()) == 0 && all[renameMe.getFileName()].stars == 4, "a renamed preset keeps its stars");
            NeoBeatProcessor::moveRating (renameMe.getFileName(), {}); CHECK (NeoBeatProcessor::loadRatings().count (renameMe.getFileName()) == 0, "and one that is deleted takes them with it");
        }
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
                    if (auto* bt = dynamic_cast<juce::Button*> (ch); bt != nullptr && bt->getButtonText() == "SAVE" && ed->getLocalPoint (bt, juce::Point<int>()).y < 60) return bt;
                    if (auto* fb = findSave (ch)) return fb;
                }
                return nullptr;
            };
            if (auto* sb = findSave (ed.get())) { sb->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil (200); }
            CHECK (a->njqFiles().size() == filesBefore + 1 && a->presetName == "Renamed Room 01" && a->freePresetFile ("Renamed Room").getFileName() == "Renamed Room 02.NJQ",
                   ("one click on SAVE: saved as " + a->presetName + ", nothing overwritten").toRawUTF8());
        }
    }
    // play and stop are the player's: a preset or a set neither starts nor stops anything
    if (from <= 18)
    {
        auto p = std::make_unique<NeoBeatProcessor>(); p->prepareToPlay (48000.0, 512); p->loadPreset (3); p->setParam ("run", 1.0f);
        NeoBeatProcessor::PresetInfo in; in.name = "Saved while it played"; juce::String err; const auto file = p->freePresetFile (in.name); const bool wrote = p->savePreset (file, in, err);
        juce::MemoryBlock set; p->getStateInformation (set);
        auto q = std::make_unique<NeoBeatProcessor>(); q->prepareToPlay (48000.0, 512); q->loadPreset (0);
        q->openPreset (file, NeoBeatProcessor::Apply::Preset, 0, err); const bool starts = q->getParam ("run") > 0.5f;
        q->setParam ("run", 0.0f); q->openPreset (file, NeoBeatProcessor::Apply::Audition, 0, err); const bool tries = q->apvts.getRawParameterValue ("run")->load() > 0.5f;
        p->setParam ("run", 0.0f); in.name = "Saved while it stood"; const auto still = p->freePresetFile (in.name); p->savePreset (still, in, err);
        q->setParam ("run", 1.0f); q->openPreset (still, NeoBeatProcessor::Apply::Preset, 0, err); const bool goesOn = q->getParam ("run") > 0.5f;
        auto r = std::make_unique<NeoBeatProcessor>(); r->prepareToPlay (48000.0, 512); r->setStateInformation (set.getData(), (int) set.getSize()); const bool wakes = r->getParam ("run") > 0.5f;
        CHECK (wrote && ! starts && ! tries && goesOn && ! wakes, (juce::String ("a preset saved while it played ") + (starts || tries ? "STARTS by itself" : "opens without starting") + ", one opened while it plays " + (goesOn ? "lets it play on" : "STOPS it")
               + ", and a set saved while it played opens " + (wakes ? "PLAYING" : "silent")).toRawUTF8());
        file.deleteFile(); still.deleteFile();
    }
    if (from <= 19) std::printf ("19. sequence keys (step 8, fix N2)\n");
    if (from <= 19)
    {
        auto p = std::make_unique<NeoBeatProcessor>();
        Host h (*p); h.prepare (48000.0, 512);
        const double perBlock = h.bpm / 60.0 * h.block / h.sr;
        float peak = 0.0f;                            // the loudest sample since it was last put back to 0
        auto step = [&] (std::initializer_list<std::pair<int, bool>> notes = {}, int at = 0)
        {
            juce::AudioBuffer<float> buf (2, h.block); juce::MidiBuffer m;
            for (const auto& [note, on] : notes) m.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), at);
            playBlock (*p, buf, m);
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
        // a row tried in the list of the start screen, and then something else chosen there: what was chosen stays
        {
            std::function<juce::Component* (juce::Component*, const juce::String&)> named = [&] (juce::Component* c, const juce::String& part) -> juce::Component*
            { for (auto* ch : c->getChildren()) { if (ch->isVisible() && juce::String (typeid (*ch).name()).contains (part)) return ch; if (auto* f = named (ch, part)) return f; } return nullptr; };
            auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto t0 = juce::Time::getCurrentTime();
            auto on = [&] (int what) -> juce::String      // 0: the Drums plate. 1: the first of the recent ones. 2: a folder dropped on the Drums plate
            {
                NeoBeatProcessor::startEmpty = true; auto q = std::make_unique<NeoBeatProcessor>(); NeoBeatProcessor::startEmpty = false; q->prepareToPlay (48000.0, 512);
                std::unique_ptr<juce::AudioProcessorEditor> ed (q->createEditor()); auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0)); if (shell == nullptr) return "no window";
                shell->ctx.refreshNow(); auto* start = named (shell, "StartScreen"); auto* list = start != nullptr ? named (start, "PresetBrowser") : nullptr; if (list == nullptr) return "no start screen";
                ui::test::tryRow (list, ui::test::rows (list) - 2); if (q->project.inUse == 0) return "the row was not tried";
                if (what < 2) { const juce::Point<float> at = what == 0 ? juce::Point<float> (340, 200) : juce::Point<float> (1150, 136); start->mouseDown (juce::MouseEvent (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, start, start, t0, at, t0, 1, false)); }
                else if (auto* d = dynamic_cast<juce::FileDragAndDropTarget*> (start)) d->filesDropped ({ juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_hosttest_shared").getFullPathName() }, 340, 200);
                shell->ctx.refreshNow(); nb::Pattern pat; q->snapshotPattern (pat); int hits = 0; for (int t = 0; t < nb::kNumPads; ++t) for (int st = 0; st < pat.length; ++st) hits += pat.steps[(size_t) t][(size_t) st].vel > 0 ? 1 : 0;
                const juce::String now = juce::String (nb::layerExists (q->project, nb::kLayerDrums) ? "Drums" : "no layer") + (hits > 0 ? ", a pattern" : ", empty") + (q->browsing ? ", still trying" : "") + (q->currentNjq.isNotEmpty() ? ", " + juce::File (q->currentNjq).getFileNameWithoutExtension() : juce::String());
                ed.reset(); return now;
            };
            const auto plate = on (0), folder = on (2); CHECK (plate == "Drums, empty" && folder == "Drums, empty", ("a row tried, then the Drums plate clicked, or a folder dropped on it: the Drums layer is there, empty (" + plate + "; " + folder + ")").toRawUTF8());
            { auto q = std::make_unique<NeoBeatProcessor>(); q->loadPreset (0); NeoBeatProcessor::PresetInfo in; in.name = "Kept"; juce::String err; q->savePreset (q->freePresetFile ("Kept"), in, err); }
            const auto recent = on (1); CHECK (recent.startsWith ("Drums, a pattern, Kept"), ("a row tried, then a recent preset clicked: the preset opens (" + recent + ")").toRawUTF8());
            // the pointer comes to a row and double-clicks at once, before the row has been heard. Then half a second goes by, and something is changed
            {
                NeoBeatProcessor::startEmpty = true; auto q = std::make_unique<NeoBeatProcessor>(); NeoBeatProcessor::startEmpty = false; q->prepareToPlay (48000.0, 512);
                std::unique_ptr<juce::AudioProcessorEditor> ed (q->createEditor()); auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0)); if (shell != nullptr) shell->ctx.refreshNow();
                auto* start = shell != nullptr ? named (shell, "StartScreen") : nullptr; auto* list = start != nullptr ? named (start, "PresetBrowser") : nullptr; auto* rows = list != nullptr ? ui::test::list (list) : nullptr;
                CHECK (rows != nullptr, "the start screen has its list");
                if (rows != nullptr)
                {
                    int row = -1; for (int r = 0; r < ui::test::rows (list) && row < 0; ++r) if (ui::test::rowName (list, r).trim() == juce::String (nb::patternLabel (nb::patternsHere().front())).trim()) row = r;
                    const juce::Point<float> at (60.0f, (float) (row * 22 + 11)); auto event = [&] (int clicks) { return juce::MouseEvent (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, rows, rows, t0, at, t0, clicks, false); };
                    rows->mouseMove (event (0)); rows->mouseDown (event (1)); rows->mouseDown (event (2)); juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
                    const bool opened = ! shell->ctx.home && q->currentPreset.load() == nb::patternsHere().front(), trying = q->browsing;
                    q->undoCommit (0); const int steps = q->undoDepth (0); auto hit = shell->ctx.pat().get (4, 1); hit.vel = 100; shell->ctx.pat().set (4, 1, hit); shell->ctx.changed(); q->undoCommit (0);
                    const bool step = q->undoDepth (0) == steps + 1;
                    juce::MemoryBlock saved; q->getStateInformation (saved); auto again = std::make_unique<NeoBeatProcessor>(); again->setStateInformation (saved.getData(), (int) saved.getSize());
                    nb::Pattern in; again->snapshotPattern (in); const bool kept = in.steps[4][1].vel == 100;
                    shell->ctx.home = true; shell->ctx.refreshNow(); shell->ctx.home = false; shell->ctx.refreshNow();
                    nb::Pattern after; q->snapshotPattern (after); const bool stays = after.steps[4][1].vel == 100;
                    CHECK (opened && ! trying && step && kept && stays, ("a pattern opened by a quick double-click: what is changed then " + juce::String (step ? "can be undone" : "is no step for Undo") + ", " + (kept ? "is saved with the set" : "is NOT saved with the set")
                           + ", " + (stays ? "and is still there after a look at the start screen" : "and is GONE after a look at the start screen") + (trying ? " (it still counts as trying)" : "")).toRawUTF8());
                }
                ed.reset();
            }
        }
    }

    if (from <= 20) std::printf ("20. a tab through reverbs and delays: the right-click menu, the chains window, save and undo\n");
    if (from <= 20)
    {
        auto p = std::make_unique<NeoBeatProcessor>();
        Host h (*p); h.prepare (48000.0, 512);
        p->showStart.store (false); p->project.inUse = 1; p->loadPreset (3); p->setParam ("mode", 0.0f);      // past the start screen, with a pattern to play
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        CHECK (shell != nullptr, "the shell is there");
        if (shell != nullptr)
        {
            auto& ctx = shell->ctx; auto& P = p->project;
            settled (*p); p->undoCommit (0);
            const int cloud = 100 + (int) nb::TabKind::CloudCoat, tape = 100 + (int) nb::TabKind::TapeDelay;
            const bool took = ui::tabFxMenu (ctx, 0, 100, cloud) && ui::tabFxMenu (ctx, 0, 100, tape) && ui::tabFxMenu (ctx, 0, 100, 140 + 9);
            const auto& T = P.tabFx[0];
            CHECK (took && T.chains[0].slots[0].kind == (int) nb::TabKind::CloudCoat && T.chains[1].slots[0].kind == (int) nb::TabKind::TapeDelay && ui::tabFxLine (P, 0) == "CloudCoat, TapeDelay, Tunnel",
                   ("three choices from Drums' menu are three chains side by side: " + ui::tabFxLine (P, 0)).toRawUTF8());
            const bool others = ! ui::tabFxMenu (ctx, 0, 100, 1) && ! ui::tabFxMenu (ctx, 0, 100, 0) && ! ui::tabFxMenu (ctx, 0, 100, 210);
            ui::tabFxMenu (ctx, 0, 100, cloud);
            CHECK (others && ! T.chains[0].used() && T.chains[1].used() && ui::tabFxCount (P, 0) == 2, "the same choice again takes that one off and leaves the others; the menu's other items are not its own");
            ui::tabFxMenu (ctx, 0, 100, cloud); ui::tabFxMenu (ctx, 0, 100, 100 + (int) nb::TabKind::Plate); ui::tabFxMenu (ctx, 0, 100, 100 + (int) nb::TabKind::Verbity);
            CHECK (ui::tabFxCount (P, 0) == 4, "a fifth is not taken: a tab has four chains");
            ui::tabFxMenu (ctx, nb::kTabWhole, 200, 200 + (int) nb::TabKind::ClearCoat);
            P.tabFx[0].chains[1].slots[1] = nb::newTabEffect ((int) nb::TabKind::Galactic, 1); P.tabFx[0].chains[1].slots[0].free = true; P.tabFx[0].chains[1].levelDb = -7.25f; P.tabFx[0].dryDb = -3.0f; P.tabFx[0].chains[2].on = false;
            p->projectChanged();
            h.playing = true; h.run (1.0); h.playing = false; h.maxAbs = 0.0f; h.run (0.4, false);
            CHECK (! h.bad && h.maxAbs > 1.0e-3f, ("it plays, and the chains ring on after the stop: peak " + juce::String (h.maxAbs, 3) + " in the next 0.4 s").toRawUTF8());
            // kept with the project, and by a preset file
            juce::MemoryBlock st; p->getStateInformation (st);
            auto q = std::make_unique<NeoBeatProcessor>(); q->setStateInformation (st.getData(), (int) st.getSize());
            bool same = true;
            for (int t = 0; t < nb::kNumTabs; ++t)
                for (int c = 0; c < nb::kTabChains; ++c)
                {
                    const auto& x = P.tabFx[(size_t) t]; const auto& y = q->project.tabFx[(size_t) t];
                    const auto& cx = x.chains[(size_t) c]; const auto& cy = y.chains[(size_t) c];
                    same = same && std::fabs (x.dryDb - y.dryDb) < 0.001f && cx.used() == cy.used() && (! cx.used() || (cx.on == cy.on && std::fabs (cx.levelDb - cy.levelDb) < 0.001f));
                    for (int s2 = 0; s2 < nb::kTabSlots; ++s2)
                    {
                        const auto& ex = cx.slots[(size_t) s2]; const auto& ey = cy.slots[(size_t) s2];
                        same = same && ex.kind == ey.kind && ex.on == ey.on && ex.free == ey.free;
                        for (int k = 0; k < nb::kTabKnobs; ++k) same = same && std::fabs (ex.p[(size_t) k] - ey.p[(size_t) k]) < 0.0001f;
                    }
                }
            CHECK (same, "saved and opened again: every chain, effect, knob and level as it was");
            // undo, room by room as the plugin does it
            ctx.commit(); const auto kept = P.tabFx[0];
            ui::tabFxMenu (ctx, 0, 100, 191);
            const bool gone = ! P.tabFx[0].used();
            p->undo (ctx.room);
            CHECK (gone && P.tabFx[0].used() && P.tabFx[0].chains[1].slots[1].kind == kept.chains[1].slots[1].kind, "taken off in one go, and undo brings them back");
            // the chains window: the tab's knobs, another tab, and nothing left behind when its layer goes
            ui::tabFxMenu (ctx, 0, 100, 190); ctx.chainRow = 1; ctx.refreshNow();
            { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f); juce::ignoreUnused (img); }
            const int d = p->addDrumsLayer(); ctx.commit();
            ui::tabFxMenu (ctx, nb::drumsLayer (d), 100, tape);
            ctx.chainTab = nb::drumsLayer (d); ctx.refreshNow();
            const bool shown = ctx.chainTab == nb::drumsLayer (d);
            h.playing = true; h.run (0.6);
            p->removeDrumsLayer (d); ctx.refreshNow(); h.run (0.4);
            CHECK (shown && ctx.chainTab == -1 && ! P.tabFx[(size_t) nb::drumsLayer (d)].used() && ! h.bad, "a second Drums tab has its own; taken away, its effects go with it and its window shuts");
        }
        ed.reset();
    }

    if (from <= 21) std::printf (nb::kPresetDesign ? "21. Preset Design (step 9): a folder in, sixty presets out, tried, opened, saved, and played from the keys\n" : "21. Preset Design isn't in this edition\n");
    if (from <= 21 && ! nb::kPresetDesign)
    {
        // four plates on the start screen, side by side over the whole width, and not one of them is Preset Design
        NeoBeatProcessor::startEmpty = true; auto q = std::make_unique<NeoBeatProcessor>(); NeoBeatProcessor::startEmpty = false; q->prepareToPlay (48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (q->createEditor()); auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        std::function<juce::Component* (juce::Component*, const juce::String&)> named = [&] (juce::Component* c, const juce::String& part) -> juce::Component*
        { for (auto* ch : c->getChildren()) { if (ch->isVisible() && juce::String (typeid (*ch).name()).contains (part)) return ch; if (auto* f = named (ch, part)) return f; } return nullptr; };
        auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto t0 = juce::Time::getCurrentTime(); juce::StringArray opened; bool designs = false;
        for (int x = 280; x < 1098; x += 104)
        {
            shell->ctx.home = true; shell->ctx.refreshNow(); auto* start = named (shell, "StartScreen"); if (start == nullptr) break;
            const juce::Point<float> at ((float) x, 200.0f); start->mouseDown (juce::MouseEvent (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, start, start, t0, at, t0, 1, false)); shell->ctx.refreshNow();
            designs = designs || shell->ctx.designing || shell->ctx.home; opened.addIfNotAlreadyThere (juce::String (nb::layerName (shell->ctx.layer)));
        }
        CHECK (opened.joinIntoString (", ") == "Drums, Layermax, Matrixxxer, Sampler" && ! designs, ("clicked from the left to the right, the start screen's plates open " + opened.joinIntoString (", ") + ", and nothing else").toRawUTF8());
    }
    if (from <= 21 && nb::kPresetDesign)
    {
        // ---- a folder: hits of every kind, a silent file, and a long take with nine hits in it
        const auto folder = tmp.getChildFile ("My Sounds"); folder.createDirectory();
        auto writeHit = [&] (const juce::String& name, int kind, int k, double sr)
        {
            juce::Random r (kind * 131 + k * 17 + 3);
            auto one = [&] (int what, int seed, juce::AudioBuffer<float>& b, int at, float gain)
            {
                static const double len[] = { 0.35, 0.28, 0.09, 0.6, 0.7, 0.3 };
                const int n = (int) (sr * len[what]); double ph = 0.0, lp = 0.0;
                for (int i = 0; i < n && at + i < b.getNumSamples(); ++i)
                {
                    const double t = i / sr, w = r.nextDouble() * 2.0 - 1.0; double hz = 0, body = 0, air = 0;
                    switch (what)
                    {
                        case 0: hz = 46.0 + 3.0 * seed + 130.0 * std::exp (-t * 34.0); body = std::exp (-t * (9.0 + seed)); break;
                        case 1: hz = 175.0 + 12.0 * seed; body = 0.55 * std::exp (-t * 24.0); air = 0.6 * std::exp (-t * (13.0 + seed)); break;
                        case 2: air = std::exp (-t * (70.0 + 9.0 * seed)); break;
                        case 3: air = std::exp (-t * (6.0 + seed)); break;
                        case 4: hz = 820.0 + 133.0 * seed; body = std::exp (-t * (6.0 + seed)); break;
                        default: hz = 330.0 + 25.0 * seed + 1000.0 * std::exp (-t * 22.0); body = std::exp (-t * 14.0); break;
                    }
                    ph += 6.283185307 * hz / sr; lp += (what == 1 ? 0.6 : 0.3) * (w - lp);
                    const float v = gain * (float) (std::sin (ph) * body + (what == 1 ? lp : w - lp) * air);
                    b.addSample (0, at + i, v); b.addSample (1, at + i, 0.9f * v);
                }
            };
            juce::AudioBuffer<float> b (2, (int) (sr * (kind == 9 ? 5.6 : 0.75))); b.clear();
            if (kind == 9) for (int i = 0; i < 9; ++i) one (i % 6, i, b, (int) (sr * (0.1 + 0.6 * i)), 0.5f);
            else if (kind < 6) one (kind, k, b, 0, 0.6f);
            const auto f = folder.getChildFile (name + ".wav"); f.deleteFile();
            juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> wr (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
            if (wr) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };
        for (int kind = 0; kind < 6; ++kind) for (int k = 0; k < 5; ++k) writeHit ("sound " + juce::String (kind * 5 + k + 1).paddedLeft ('0', 2), kind, k, k % 2 == 0 ? 44100.0 : 48000.0);
        writeHit ("nothing", 8, 0, 44100.0); writeHit ("long take", 9, 0, 48000.0);
        auto st = shared::Settings::load(); st.presetFolder = tmp.getChildFile ("designed").getFullPathName(); st.save();
        PresetDesigner::tasteFile().deleteFile();

        struct Told final : juce::AudioProcessorListener
        {
            std::atomic<int> changes { 0 };
            void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++changes; }
            void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        } told;
        auto p = std::make_unique<NeoBeatProcessor>();
        Host h (*p); h.prepare (48000.0, 512); h.playing = false;
        p->showStart.store (false); p->project.inUse = 1; p->loadPreset (5); p->setParam ("tempo", 101.0f); p->projectChanged();
        h.run (0.3, false);
        auto& d = p->designer();
        auto finish = [&] { for (int i = 0; i < 40000 && d.busy() != PresetDesigner::Busy::No; ++i) { juce::Thread::sleep (5); d.poll(); } return d.busy() == PresetDesigner::Busy::No; };
        d.listen (folder);
        CHECK (finish() && d.heard().files == 32 && d.heard().usable == 30, ("32 files heard, " + juce::String (d.heard().usable) + " of use, " + juce::String (d.heard().cuts) + " hits cut out of the long one").toRawUTF8());
        juce::String why; for (const auto& a2 : d.heard().aside) why << a2.first << ": " << a2.second << "; ";
        CHECK (d.heard().aside.size() == 2 && why.contains ("nothing: silent") && why.contains ("long take: ") && why.contains ("cut out of it") && d.heard().cuts >= 4, ("set aside, with the reason: " + why).toRawUTF8());
        d.choices.vibes = juce::StringArray ("Detroit"); d.seed = 7; d.design();
        const bool made = finish();
        auto files = [&] { auto f = juce::File (st.presetFolder).findChildFiles (juce::File::findFiles, false, "*.NJQ"); f.sort(); return f; };
        bool marked = d.row.size() == 60; for (int i = 0; i < 10 && marked; ++i) marked = d.row[(size_t) i].c.best && d.row[(size_t) i].file.existsAsFile();
        CHECK (made && marked && files().size() == 10 && files().getFirst().getFileName() == "My Sounds Detroit 01.NJQ" && files().getLast().getFileName() == "My Sounds Detroit 10.NJQ",
               ("sixty candidates, the ten best saved by themselves: " + files().getFirst().getFileNameWithoutExtension() + " to " + files().getLast().getFileNameWithoutExtension()).toRawUTF8());

        // ---- trying one: heard, and Ableton none the wiser
        p->addListener (&told);
        const auto before = p->stateXml()->toString(); juce::MemoryBlock saved, whileTrying, after; p->getStateInformation (saved);
        h.maxAbs = 0.0f; d.play (0); h.run (0.4, false); h.maxAbs = 0.0f; h.run (1.5, false);
        p->getStateInformation (whileTrying);
        CHECK (h.maxAbs > 0.02f && ! h.bad && p->auditionRun.load(), ("a click plays it with the host stopped: peak " + juce::String (h.maxAbs, 2)).toRawUTF8());
        CHECK (told.changes.load() == 0 && whileTrying == saved, "Ableton hears of no change, and would save what was there before, not what is being tried");
        d.stop(); h.run (0.6, false); h.maxAbs = 0.0f; h.run (0.4, false);
        CHECK (h.maxAbs < 0.05f, "a second click stops it");
        d.play (3); h.run (0.3, false); d.putBack(); h.run (0.1, false); p->getStateInformation (after);
        CHECK (p->stateXml()->toString() == before && after == saved && ! d.trying(), "leaving puts back exactly what was there");

        // ---- opening one
        juce::String err; const auto c1 = d.row[1].c;
        CHECK (d.open (1, err) && told.changes.load() > 0 && std::fabs (p->getParam ("tempo") - c1.bpm) < 0.01f && p->presetName == d.row[1].file.getFileNameWithoutExtension(), ("opened: " + p->presetName + " at " + juce::String (c1.bpm, 0) + " BPM, and now Ableton knows").toRawUTF8());
        auto equals = [&] (NeoBeatProcessor& q, const nsd::Candidate& c)
        {   // the candidate's hits, its sounds and its settings, as they stand in a NeoBeat
            juce::String off;
            for (size_t s = 0; s < c.scenes.size(); ++s)
                for (int l = 0; l < 16; ++l) for (int k = 0; k < c.scenes[s].length; ++k)
                    if (q.pattern.getIn ((int) s, l, k).vel != c.scenes[s].steps[(size_t) l][(size_t) k].vel) return juce::String ("a hit");
            for (int l = 0; l < 16; ++l)
            {
                if (q.padUsesSample (l) != (c.lanes[(size_t) l].sound >= 0)) return "lane " + juce::String (l + 1) + "'s sound";
                if (std::fabs (q.getParam (q.paramId (l, "tune")) - c.lanes[(size_t) l].v[nsd::Tune]) > 0.01f || std::fabs (q.getParam (q.paramId (l, "drive")) - c.lanes[(size_t) l].v[nsd::Drive]) > 0.01f) return "lane " + juce::String (l + 1) + "'s settings";
            }
            return off;
        };
        CHECK (equals (*p, c1).isEmpty(), ("it stands in NeoBeat as it was designed " + equals (*p, c1)).toRawUTF8());
        {
            auto q = std::make_unique<NeoBeatProcessor>(); const bool ok = q->openPreset (d.row[1].file, NeoBeatProcessor::Apply::Preset, 0, err);
            NeoBeatProcessor::PresetInfo info; NeoBeatProcessor::readPresetInfo (d.row[1].file, info);
            CHECK (ok && equals (*q, c1).isEmpty() && info.tags.contains ("detroit") && info.tags.contains ("designed"), ("its file opens as the same thing in another NeoBeat, tagged #" + info.tags.joinIntoString (" #") + " " + equals (*q, c1) + err).toRawUTF8());
            Host g (*q); g.prepare (44100.0, 256); q->showStart.store (false); g.maxAbs = 0.0f; g.run (2.0, false);
            CHECK (g.maxAbs > 0.02f && ! g.bad, ("and plays there: peak " + juce::String (g.maxAbs, 2)).toRawUTF8());
        }

        // ---- the row: save, rate, more like this, delete
        CHECK (d.save (20, err) && files().size() == 11 && d.save (20, err) && files().size() == 11, "saving another makes one more file, and saving it again none");
        d.rate (20, 5); d.rate (21, 1); d.rate (21, 0);
        nsd::Taste taste; taste.load (PresetDesigner::tasteFile().getFullPathName().toStdString());
        CHECK (taste.all.size() == 1 && taste.all[0].stars == 5 && NeoBeatProcessor::loadRatings()[d.row[20].file.getFileName()].stars == 5, "a rating is kept for the vibe, and the browser shows the same stars; one taken back is gone");
        const int liked = d.row[4].c.id; d.moreLike (4);
        const bool more = finish() && d.row.size() == 66; int beside = 0; for (int i = 5; i < 11; ++i) beside += more && d.row[(size_t) i].c.like == liked ? 1 : 0;
        CHECK (beside == 6 && files().size() == 11, "more like this: six more stand beside it, unsaved");
        const auto gone = d.row[0].file; d.play (0); d.play (12); d.remove (0);
        CHECK (! gone.exists() && d.row.size() == 65 && d.playing == 11, "deleting one takes its file out of the folder, and what is playing plays on");
        d.putBack();
        d.seed = 8; d.design(); finish();
        CHECK (d.row.size() == 60 && files().size() == 20 && files().getLast().getFileNameWithoutExtension().getTrailingIntValue() >= 20, ("sixty new ones: their ten files take the next numbers, up to " + files().getLast().getFileNameWithoutExtension()).toRawUTF8());

        // ---- Flux: order and chaos in turn, and held by a key or a lever
        d.choices.vibes = juce::StringArray ("Flux"); d.seed = 5; d.design(); finish();
        CHECK (d.open (0, err) && p->project.song.chainOn && p->project.keymap.zones.size() >= 2, "Flux: two scenes that take turns, and a key for each");
        h.playing = true; h.ppq = 0.0; h.bpm = 120.0; p->projectChanged(); h.run (0.05, false);
        auto key = [&] (int note) { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0); m.addEvent (juce::MidiMessage::noteOff (1, note), 200); playBlock (*p, b, m); h.ppq += h.bpm / 60.0 * 512 / h.sr; };
        auto to = [&] (double beats) { juce::MidiBuffer m; juce::AudioBuffer<float> b (2, 512); int guard = 0; while (h.ppq < beats && guard++ < 200000) { m.clear(); playBlock (*p, b, m); h.ppq += h.bpm / 60.0 * 512 / h.sr; if (guard % 40 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1); } };
        to (20.0); const int s1 = p->playScene.load(); to (36.0); const int s2 = p->playScene.load(); to (60.0); const int s3 = p->playScene.load();
        CHECK (s1 == 0 && s2 == 1 && s3 == 0, ("left alone they take turns, seven bars each: " + juce::String (s1) + ", " + juce::String (s2) + ", " + juce::String (s3)).toRawUTF8());
        key (PresetDesigner::kOrderKey + 1); to (66.0); const int k1 = p->playScene.load(); to (120.0); const int k2 = p->playScene.load();
        key (PresetDesigner::kOrderKey + 1); to (126.0); to (150.0); const int k3 = p->playScene.load(); to (178.0); const int k4 = p->playScene.load();
        CHECK (k1 == 1 && k2 == 1 && k3 != k4, "the chaos key holds chaos from the next bar on; pressed again, they take turns once more");
        int world = -1; for (int l = 0; l < nb::kLevers; ++l) for (const auto& t : p->project.levers[(size_t) l].targets) if (t.dest == "scene") world = l;
        CHECK (world >= 0, "a lever moves between the worlds");
        if (world >= 0)
        {
            p->setParam ("lever" + juce::String (world + 1), 1.0f); to (190.0); int up = 0; for (double b = 192.0; b < 250.0; b += 4.0) { to (b); up += p->playScene.load() == 1 ? 1 : 0; }
            p->setParam ("lever" + juce::String (world + 1), -1.0f); to (258.0); int down = 0; for (double b = 260.0; b < 318.0; b += 4.0) { to (b); down += p->playScene.load() == 0 ? 1 : 0; }
            CHECK (up == 15 && down == 15, ("pushed up it holds chaos (" + juce::String (up) + " of 15 bars), pulled down order (" + juce::String (down) + " of 15)").toRawUTF8());
            p->setParam ("lever" + juce::String (world + 1), 0.0f);
        }
        // ---- Splinter: IDM Jack on a key
        d.choices.vibes = juce::StringArray ("Splinter"); d.seed = 5; d.design(); finish(); d.open (0, err); h.ppq = 0.0; to (6.0);
        const int idle = p->jackState();
        { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, PresetDesigner::kOrderKey + 2, (juce::uint8) 100), 0); playBlock (*p, b, m); h.ppq += h.bpm / 60.0 * 512 / h.sr; }
        to (10.0); const int heldJack = p->jackState();
        { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOff (1, PresetDesigner::kOrderKey + 2), 0); playBlock (*p, b, m); h.ppq += h.bpm / 60.0 * 512 / h.sr; }
        to (40.0); const int let = p->jackState();
        CHECK (idle == 0 && heldJack != 0 && let == 0 && ! p->jackHeldParam(), ("Splinter: its key holds IDM Jack while it is down (" + juce::String (idle) + ", " + juce::String (heldJack) + ", " + juce::String (let) + "), and Ableton's own switch stays as it is").toRawUTF8());
        h.playing = false; h.run (0.1, false);                                // (a block for NeoBeat to see that the host has stopped)

        // ---- the room itself, clicked through
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
        CHECK (shell != nullptr, "the window is there");
        if (shell != nullptr)
        {
            auto& ctx = shell->ctx; ctx.home = true; ctx.designing = true; ctx.refreshNow();
            auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
            std::function<juce::Component* (juce::Component*, const juce::String&)> named = [&] (juce::Component* c, const juce::String& part) -> juce::Component*
            {
                for (auto* ch : c->getChildren()) { if (ch->isVisible() && juce::String (typeid (*ch).name()).contains (part)) return ch; if (auto* f = named (ch, part)) return f; }
                return nullptr;
            };
            auto* room = named (shell, "DesignRoom"); auto* cards = room != nullptr ? named (room, "CardRow") : nullptr;
            CHECK (room != nullptr && cards != nullptr && ! named (shell, "StartScreen"), "the room stands over the start screen, with the row that was made before in it");
            if (room != nullptr && cards != nullptr)
            {
                auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto t0 = juce::Time::getCurrentTime();
                auto click = [&] (juce::Component* c, juce::Point<float> at, int times) { juce::MouseEvent e (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c, t0, at, t0, times, false); c->mouseDown (e); c->mouseUp (e); };
                d.choices.vibes.clear();
                click (room, { 720.0f, 330.0f }, 1); click (room, { 850.0f, 330.0f }, 1); const auto two = d.choices.vibes; click (room, { 450.0f, 180.0f }, 1);
                CHECK (two.joinIntoString ("+") == "Detroit+Latex" && d.choices.vibes.joinIntoString ("+") == "Latex+Jungle", ("two vibes at most: " + two.joinIntoString (" and ") + ", then " + d.choices.vibes.joinIntoString (" and ")).toRawUTF8());
                click (cards, { 60.0f, 60.0f }, 1); pump (60); const int a1 = d.playing; const bool runs = p->auditionRun.load();
                click (cards, { 60.0f, 60.0f }, 1); const bool stopped = ! p->auditionRun.load();
                room->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); room->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); const int a2 = d.playing;
                CHECK (a1 == 0 && runs && stopped && a2 == 2, "a click plays a card, another stops it, and the arrow keys step on and play");
                click (cards, { 178.0f * 2 + 14.0f + 3 * 20.0f + 8.0f, (float) cards->getHeight() - 22.0f }, 1);
                CHECK (d.row[2].c.stars == 4, "the fourth star rates it 4");
                for (int i = 0; i < 4; ++i) { h.run (0.05, false); pump (40); }
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f); juce::ignoreUnused (img);
                room->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)); pump (60);
                CHECK (! ctx.designing && ! ctx.home && ctx.room == 0 && ! d.trying() && equals (*p, d.row[2].c).isEmpty(), ("Return opens the third one in the Drums room " + equals (*p, d.row[2].c)).toRawUTF8());
                ctx.designing = true; ctx.refreshNow(); d.play (4); room->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); pump (60);
                CHECK (! ctx.designing && ! d.trying() && equals (*p, d.row[2].c).isEmpty(), "Escape leaves, and what was tried is gone again");
                ctx.designing = true; ctx.refreshNow(); d.play (5); ed.reset();
                CHECK (! d.trying(), "closing the window while one is being tried puts back what was there");
            }
        }
        ed.reset();
        CHECK (! h.bad, "finite all the way");
        p->removeListener (&told);
        d.choices.vibes = juce::StringArray ("Dark"); d.design();            // and it may be taken away while it is still working
        p.reset();
        PresetDesigner::tasteFile().deleteFile();
    }

    if (from <= 22) std::printf ("22. Bounce Delay and Friction Stretch, by hand\n");
    if (from <= 22)
    {
        auto p = std::make_unique<NeoBeatProcessor>(); Host h (*p); h.prepare (48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0)); auto& ctx = shell->ctx; ctx.home = false;
        auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        std::function<juce::Component* (juce::Component*, const char*)> find = [&find] (juce::Component* c, const char* name) -> juce::Component*
        { if (juce::String (typeid (*c).name()).contains (name)) return c; for (auto* k : c->getChildren()) if (auto* f = find (k, name)) return f; return nullptr; };
        auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto t0 = juce::Time::getCurrentTime();
        auto event = [&] (juce::Component* c, juce::Point<float> at, juce::Point<float> from, int clicks) { return juce::MouseEvent (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c, t0, from, t0, clicks, at != from); };
        auto drag = [&] (juce::Component* c, juce::Point<float> a, juce::Point<float> b)
        { c->mouseDown (event (c, a, a, 1)); for (int k = 1; k <= 6; ++k) { c->mouseDrag (event (c, a + (b - a) * (float) k / 6.0f, a, 1)); pump (25); h.run (0.02, false); } c->mouseUp (event (c, b, a, 1)); pump (25); };
        auto twice = [&] (juce::Component* c, juce::Point<float> a) { c->mouseDoubleClick (event (c, a, a, 2)); pump (30); };

        auto& bd = p->project.bd[0]; bd.on = true; bd.src = { nb::SourceKind::Pad, 0 }; bd.p = nb::BounceParams(); bd.p.panRandom = 0.8f; p->projectChanged(); ctx.commit();
        ctx.openWindow (false, 0); ctx.refreshNow(); pump (900); settled (*p);
        auto* room = find (ed.get(), "BouncePicture"); CHECK (room != nullptr && room->isShowing() == ed->isShowing(), "the Bounce window shows its room");
        if (room != nullptr)
        {   // a bounce is where the pointer turns into a hand
            auto look = [&] { for (float y = 30.0f; y < (float) room->getHeight() - 90.0f; y += 6.0f) for (float x = 200.0f; x < (float) room->getWidth() - 200.0f; x += 6.0f) { room->mouseMove (event (room, { x, y }, { x, y }, 0)); if (room->getMouseCursor() == juce::MouseCursor::PointingHandCursor) return juce::Point<float> (x, y); } return juce::Point<float> (-1.0f, -1.0f); };
            const auto at = look(); const auto before = bd.p; ctx.commit();
            if (at.x > 0.0f) drag (room, at, at + juce::Point<float> (90.0f, 40.0f));
            int which = -1; for (int k = 0; k < nb::BounceParams::kPlaced; ++k) if (bd.p.placed (k)) which = k;
            CHECK (at.x > 0.0f && bd.p.numPlaced() == 1 && bd.p.panCenter == before.panCenter, "a bounce that is dragged goes where it is put, alone");
            // (no real button is down here, so the drag may have been recorded in two parts: as many steps back)
            ctx.commit(); int steps = 0; while (bd.p.numPlaced() > 0 && steps < 4) { p->undo (ctx.room); ctx.refreshNow(); pump (30); ++steps; }
            const bool back = bd.p == before; while (steps-- > 0) { p->redo (ctx.room); ctx.refreshNow(); pump (30); }
            CHECK (back && bd.p.numPlaced() == 1, "Undo takes it back, Redo puts it there again");
            pump (400); const auto there = look(); juce::ignoreUnused (which); int tries = 0;
            for (auto q = there; bd.p.numPlaced() > 0 && tries < 4000; ++tries) { room->mouseMove (event (room, q, q, 0)); if (room->getMouseCursor() == juce::MouseCursor::PointingHandCursor) twice (room, q); q.x += 6.0f; if (q.x > (float) room->getWidth() - 40.0f) q = { 40.0f, q.y + 6.0f }; }
            CHECK (bd.p.numPlaced() == 0, "a double click gives it back to the ball");
            const float pan = bd.p.panCenter; const juce::Point<float> floor (120.0f, (float) room->getHeight() - 30.0f); drag (room, floor, floor + juce::Point<float> (140.0f, 0.0f));
            CHECK (bd.p.panCenter > pan + 0.05f && bd.p.numPlaced() == 0, "dragging the floor takes all of them along");
        }
        auto& fs = p->project.fs[0]; fs.on = true; fs.src = { nb::SourceKind::Pad, 1 }; fs.p = nb::StretchParams(); p->projectChanged(); ctx.commit();
        ctx.openWindow (true, 0); ctx.refreshNow(); pump (300); h.run (0.2, false);
        auto* pic = find (ed.get(), "FrictionPicture"); CHECK (pic != nullptr, "the Friction window shows its picture");
        if (pic != nullptr)
        {
            twice (pic, { 500.0f, 120.0f }); CHECK (fs.p.lines.size() == 1, "a double click draws a line");
            if (fs.p.lines.size() == 1)
            {
                const auto l = fs.p.lines[0]; const float x = 300.0f + 420.0f * l.offset; drag (pic, { x, 120.0f }, { x + 60.0f, 120.0f });
                CHECK (fs.p.lines.size() == 1 && fs.p.lines[0].offset > l.offset + 0.1f && std::fabs (fs.p.lines[0].fLo - l.fLo) < 0.1f * l.fLo, "dragged to the right, its band is pulled later");
                twice (pic, { 300.0f + 420.0f * fs.p.lines[0].offset, 120.0f }); CHECK (fs.p.lines.size() == 0, "a double click on it takes it away");
            }
        }
        // a key of the editor's lets go by itself, or when it is told to: in KEY mode the sequence runs just as long
        ctx.fsOpen = ctx.bdOpen = false; h.playing = false; p->setParam ("mode", 1.0f); p->projectChanged(); h.run (0.1, false);
        p->auditionNote (60, 0.9f, 0.3f); h.run (0.15, false); const bool ran = p->playStep.load() >= 0; h.run (0.5, false); const bool stopped = p->playStep.load() < 0;
        p->auditionNote (60, 0.9f); h.run (0.4, false); const bool held = p->playStep.load() >= 0; p->auditionNoteOff (60); h.run (0.1, false);
        CHECK (ran && stopped && held && p->playStep.load() < 0, "a key played in the editor is let go: a tap by itself, a held one when it is released");
        p->auditionNote (60, 0.9f); p->auditionNoteOff (60); h.run (0.1, false);
        CHECK (p->playStep.load() < 0, "even when both fall into one block");
        ed.reset(); CHECK (! h.bad, "finite all the way");
    }
    if (from <= 23) std::printf ("23. states that have been damaged\n");
    if (from <= 23)
    {
        auto p = std::make_unique<NeoBeatProcessor>(); Host h (*p); h.prepare (48000.0, 256); auto& r = h.rnd;
        for (int i = 0; i < 60; ++i) randomEdit (*p, r);
        juce::MemoryBlock whole; p->getStateInformation (whole); const auto good = juce::AudioProcessor::getXmlFromBinary (whole.getData(), (int) whole.getSize());
        std::function<void (juce::XmlElement&, int)> hurt = [&] (juce::XmlElement& x, int one)
        {
            static const char* odd[] = { "-1", "1000000000", "nan", "-inf", "1e30", "", "x", "-1000000", "0", "65536", "0.5", "2147483647", "-0.0001" };
            for (int i = 0; i < x.getNumAttributes(); ++i)
            {
                const auto bad = [&] { return juce::String (odd[r.nextInt ((int) std::size (odd))]); };
                if (r.nextInt (one) == 0) x.setAttribute (x.getAttributeName (i), bad());
                else if (auto list = juce::StringArray::fromTokens (x.getAttributeValue (i), " ", ""); list.size() > 1 && r.nextInt (one) == 0)
                {   // one of the numbers of a list
                    list.set (r.nextInt (list.size()), bad()); x.setAttribute (x.getAttributeName (i), list.joinIntoString (" "));
                }
            }
            for (auto* c : x.getChildIterator()) hurt (*c, one);
            if (r.nextInt (4 * one) == 0 && x.getNumChildElements() > 0) x.removeChildElement (x.getChildElement (r.nextInt (x.getNumChildElements())), true);
            if (r.nextInt (4 * one) == 0 && x.getNumChildElements() > 0) x.addChildElement (new juce::XmlElement (*x.getChildElement (r.nextInt (x.getNumChildElements()))));
        };
        const int rounds = (int) juce::jlimit (8.0, 80.0, 4.0 * seconds); int notes = 0;
        for (int k = 0; k < rounds; ++k)
        {
            auto x = std::make_unique<juce::XmlElement> (*good); hurt (*x, k % 3 == 0 ? 6 : k % 3 == 1 ? 40 : 200);
            juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*x, m); p->setStateInformation (m.getData(), (int) m.getSize());
            h.run (0.12);
            if (k % 4 == 0) { std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900); if (auto* s = dynamic_cast<ui::Shell*> (ed->getChildComponent (0))) { s->ctx.home = false; for (int room = 0; room < 5; ++room) { s->ctx.room = room; s->ctx.refreshNow(); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.4f); juce::ignoreUnused (img); } } }
            juce::MemoryBlock again; p->getStateInformation (again); notes += again.getSize() > 0 ? 1 : 0;
            if (h.bad) { std::printf ("     state %d\n", k); if (auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_damaged.bin"); f.replaceWithData (m.getData(), m.getSize())) std::printf ("     kept as %s\n", f.getFullPathName().toRawUTF8()); break; }
        }
        char line[160]; std::snprintf (line, sizeof line, "%d states with numbers, words and parts missing or wrong: each opens, plays, is shown and saved again", rounds);
        CHECK (! h.bad && notes == rounds, line);
        p->setStateInformation (whole.getData(), (int) whole.getSize()); h.run (0.2); CHECK (! h.bad, "and the sound one after them");

        // a number lost in the sound path itself, past every limit: nothing of it goes out, and the sound comes back by itself
        auto q = std::make_unique<NeoBeatProcessor>(); q->loadPreset (0); Host g (*q); g.prepare (48000.0, 256); g.run (1.0, false); const float before = g.maxAbs;
        const auto lose = [&] (float& x) { const float was = x; x = std::numeric_limits<float>::quiet_NaN(); q->projectChanged(); g.run (0.2, false); x = was; q->projectChanged(); };
        lose (q->project.layerMix[0].levelDb); lose (q->project.chain.transient); lose (q->project.chain.disperserFrequency);
        for (int k = 0; k < 30; ++k) { juce::MessageManager::getInstance()->runDispatchLoopUntil (50); g.run (0.05, false); }
        g.maxAbs = 0.0f; g.run (1.0, false);
        std::snprintf (line, sizeof line, "a number lost while it plays: silence, never noise, and then the sound again (peaks %.2f before, %.2f after)", before, g.maxAbs);
        CHECK (! g.bad && before > 0.1f && g.maxAbs > 0.5f * before, line);
    }

    if (from <= 24) std::printf ("24. sounds dropped on the window, the way the system hands them over\n");
    if (from <= 24)
    {
        const auto dir = tmp.getChildFile ("dropped"); dir.createDirectory(); juce::Array<juce::File> wav; for (int k = 0; k < 4; ++k) { wav.add (dir.getChildFile ("drop_" + juce::String (k) + ".wav")); writeWav (wav[k], k, 0.5f); }
        auto p = std::make_unique<NeoBeatProcessor>(); p->loadPreset (0); juce::String err; const auto preset = tmp.getChildFile ("dropped.NJQ"); NeoBeatProcessor::PresetInfo info; info.name = "Dropped"; const bool saved = p->savePreset (preset, info, err);
        Host h (*p); h.prepare (48000.0, 512); h.playing = false;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setSize (1440, 900); calmX(); ed->addToDesktop (0); ed->setVisible (true);
        auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0)); auto& ctx = shell->ctx; auto loop = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        auto show = [&] (int room, int layer) { ctx.home = false; ctx.overlay = 0; ctx.room = room; ctx.layer = layer; ctx.refreshNow(); loop (40); };
        settled (*p);
        // every part of the window on view that takes files, the window itself last
        auto targets = [&] { std::vector<juce::Component*> v; std::function<void (juce::Component*)> look = [&] (juce::Component* c) { if (! c->isShowing()) return; for (auto* ch : c->getChildren()) look (ch); if (dynamic_cast<juce::FileDragAndDropTarget*> (c) != nullptr) v.push_back (c); }; look (ed.get()); return v; };
        auto dropOn = [&] (juce::Component* c, juce::Point<int> at, const juce::Array<juce::File>& files)
        {
            auto* peer = ed->getPeer(); if (peer == nullptr) return false;
            juce::ComponentPeer::DragInfo i; for (const auto& f : files) i.files.add (f.getFullPathName()); i.position = peer->getComponent().getLocalPoint (c, at);
            peer->handleDragMove (i); const bool taken = peer->handleDragDrop (i); loop (80);
            // (what was dropped is handed over by a message; on a slow Mac 80 ms go by with drawing. Ours is behind it in the row)
            auto through = std::make_shared<bool> (false); juce::MessageManager::callAsync ([through] { *through = true; }); for (int k = 0; k < 200 && ! *through; ++k) loop (20);
            return taken;
        };
        show (0, 0); auto t0 = targets();
        CHECK (saved && t0.size() == 3 && t0.back() == shell, "in the Drums room the names, the steps and the window take files");
        if (t0.size() == 3)
        {
            const int row = t0[0]->getHeight() / 16;
            dropOn (t0[0], { 20, row * 2 + row / 2 }, { wav[0], wav[1] }); dropOn (t0[1], { 60, row * 6 + row / 2 }, { wav[2] });
            CHECK (p->padName (2) == "drop_0" && p->padName (3) == "drop_1" && p->padName (6) == "drop_2" && ! p->padUsesSample (4), "two on lane 3: lanes 3 and 4 have them; one on lane 7's steps: lane 7 has it");
            ctx.select ({ ui::Sel::Pad, 9 }); loop (40); dropOn (shell, { 1300, 420 }, { wav[3] });
            CHECK (p->padName (9) == "drop_3", "one beside the lanes goes to the lane that is chosen");
            p->undo (0); CHECK (! p->padUsesSample (9) && p->padUsesSample (6), "and an undo takes just that one off again");
            dropOn (t0[0], { 20, 20 }, { dir }); CHECK (ctx.overlay == 3 && ctx.overlayFile == dir.getFullPathName(), "a folder on the lanes: the import asks how"); ctx.overlay = 0;
        }
        p->project.inUse = 15; show (2, 2); auto t2 = targets();
        CHECK (t2.size() == 2 && t2.back() == shell, "Layermax takes them on its rows");
        if (t2.size() == 2)
        {
            auto* room = t2[0]; juce::Component* canvas = nullptr; for (auto* c : room->getChildren()) if (c->getWidth() > 400 && c->getHeight() > 400) canvas = c;
            const float cell = canvas != nullptr ? (float) canvas->getHeight() / 64.0f : 8.0f; const int top = canvas != nullptr ? canvas->getY() : 0;
            dropOn (room, { canvas != nullptr ? canvas->getX() + 30 : 200, top + (int) (20.5f * cell) }, { wav[0], wav[1] });
            auto& g = p->project.grid; bool rest = g.files.size() == 64; for (size_t k = 0; rest && k < 64; ++k) rest = (k == 20 || k == 21) == ! g.files[k].empty();
            h.run (0.1, false); for (int k = 0; k < 60; ++k) { loop (20); if (! p->renderer().busy()) { h.run (0.05, false); if (auto d = p->renderer().display(); d != nullptr && d->rows.size() == 64) break; } }
            loop (200); const auto d = p->renderer().display(); int silent = 0; if (d != nullptr) for (const auto& r : d->rows) silent += r == nullptr || r->left.empty();
            CHECK (rest && ! g.useKit && d != nullptr && d->rows.size() == 64 && silent == 0, "two on row 21: rows 21 and 22 have sounds of their own, the others go on playing the lanes");
            CHECK (d != nullptr && d->rows.size() == 64 && d->rows[20]->path == wav[0].getFullPathName().toStdString() && d->rows[0]->serial == d->rows[16]->serial, "and each row is heard with the right one");
            p->rowBackToLane (20); CHECK (g.files[20].empty() && ! g.files[21].empty(), "a row can have its lane's sound back");
            dropOn (room, { 40, top + 10 }, { dir }); CHECK (g.files.size() == 4 && g.folder == dir.getFullPathName().toStdString(), "a folder on it fills its rows");
        }
        show (3, 3); p->project.keymap.zones.clear(); p->projectChanged(); ctx.refreshNow(); auto t3 = targets();
        CHECK (t3.size() == 2 && t3.back() == shell, "the key map takes them on its keys");
        if (t3.size() == 2)
        {
            auto& zs = p->project.keymap.zones; const float w = (float) t3[0]->getWidth() / 96.0f;
            dropOn (t3[0], { (int) (w * 48.5f), 60 }, { wav[0], wav[1], wav[2] });       // C3
            CHECK (zs.size() == 3 && zs[0].root == 60 && zs[1].loKey == 61 && zs[2].hiKey == 62 && zs[2].file == wav[2].getFullPathName().toStdString(), "three on C3: C3, C#3 and D3 have one each");
            dropOn (t3[0], { (int) (w * 49.5f), 60 }, { wav[3] }); CHECK (zs.size() == 3 && zs[1].name == "drop_3", "one on a sample's zone takes its place");
            dropOn (t3[0], { 100, 100 }, { preset }); CHECK (p->presetName == "Dropped" && ctx.room == 0, "a preset opens wherever it is dropped");
        }
        ed.reset(); CHECK (! h.bad, "finite all the way");
    }

    if (from <= 25)
    {
        // As Apple's checker does it: several threads of the host's save, open and change the program of one NeoBeat at once, while the
        // window's thread waits for them all and can do nothing for them.
        std::printf ("25. a host that saves, opens and changes the program from several threads at once\n");
        auto p = std::make_unique<NeoBeatProcessor>(); Host h { *p }; h.prepare (48000.0, 512); h.run (0.1, true); settled (*p);
        juce::MemoryBlock one, two; p->loadPreset (nb::patternsHere()[1]); p->project.keymap.zones.resize (40); p->projectChanged(); p->getStateInformation (one);
        p->loadPreset (nb::patternsHere()[7]); p->project.keymap.zones.clear(); p->project.grid.files.assign (32, "a name that is too long to be kept in place"); p->projectChanged(); p->getStateInformation (two);
        std::atomic<int> done { 0 }, empty { 0 }, there[3] {}; std::vector<std::thread> hands;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int t = 0; t < 8; ++t)
            hands.emplace_back ([&, t]
            {
                for (int k = 0; k < 3; ++k, ++done)
                {
                    for (++there[k]; there[k] < 8;) std::this_thread::yield();       // all eight in the same moment
                    if (t % 4 == 2) { juce::MemoryBlock m; p->getStateInformation (m); if (m.getSize() < 1000) ++empty; }
                    else if (t % 4 == 3) p->setCurrentProgram ((t + k) % p->getNumPrograms());
                    else { const auto& m = (t + k) % 2 == 0 ? one : two; p->setStateInformation (m.getData(), (int) m.getSize()); }
                }
            });
        for (auto& x : hands) x.join();
        std::printf ("     eight threads, three times each: %.1f s\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
        CHECK (done == 24 && empty == 0, "all of them were served, and every set that was saved is whole");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300); h.run (0.3, true);
        p->setStateInformation (one.getData(), (int) one.getSize()); juce::MemoryBlock again; p->getStateInformation (again);
        CHECK (again == one, "after it a set opens as it was saved");
        h.run (0.5, true); CHECK (! h.bad, "finite all the way");
    }

    tmp.deleteRecursively();

    proc2.reset();
    proc.reset();
    std::printf ("\n%s: %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
