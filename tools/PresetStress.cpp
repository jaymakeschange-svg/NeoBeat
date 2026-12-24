// Presets loaded as fast as a mouse sweeps the preset list, while NeoBeat plays on an audio thread of
// its own and the editor is open: the situation in which auditioning presets once crashed Ableton
// (docs/PROPOSED-FEATURES.md, fix 8; the cause was never found).
//
//   NeoBeatStress [seconds] [seed] [play]     play: the same playback without browsing (the control)
//   NeoBeatStress host [seed]                 a host that saves, opens and changes the program from eight threads at once, while
//                                             the window's thread waits for them, as Apple's checker does ("auval -stress 20")
//
// The message thread does what the preset window does on hover, through the window itself (every stock kit and pattern, the
// user's own, and whole presets with their layers, effects and sounds): a snapshot when it opens, each row crossed tried at
// once, and on leaving what was there put back, or a row loaded, as a whole or as another layer. Between the sweeps it works on
// the project as a hand would: layers added and taken out, effects put on slots and tabs, sounds loaded and let go, undo and
// redo. The audio thread meanwhile plays the transport in real time, with random MIDI notes and tempo changes, as a host does.
//
// Built normally it checks that the sound stays finite and that every hover lands. Built with
// ThreadSanitizer (-DNEOBEAT_TSAN=ON, in a build folder of its own) it also reports every access
// that the two threads make to the same memory without synchronising.
#include "../Source/ui/UI.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <time.h>

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

struct PlayHead final : juce::AudioPlayHead
{
    std::atomic<double> bpm { 120.0 }, ppq { 0.0 };
    std::atomic<bool> playing { true };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm.load()); i.setPpqPosition (ppq.load()); i.setIsPlaying (playing.load());
        i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return i;
    }
};

// The host's audio thread: one block after another, in real time when the machine keeps up.
struct AudioThread
{
    NeoBeatProcessor& p;
    PlayHead& ph;
    std::atomic<bool> run { true };
    std::atomic<long> blocks { 0 }, badSamples { 0 }, notes { 0 };
    std::atomic<double> worstBlockMs { 0.0 }, worstBlockCpuMs { 0.0 };
    std::atomic<long> lateBlocks { 0 }, heavyBlocks { 0 };   // late: by the clock; heavy: by its own CPU time
    std::thread t;

    AudioThread (NeoBeatProcessor& proc, PlayHead& head, juce::int64 seed) : p (proc), ph (head)
    {
        t = std::thread ([this, seed]
        {
            juce::Random rnd (seed + 1);
            juce::AudioBuffer<float> buf (2, kBlock);
            juce::MidiBuffer midi;
            auto next = std::chrono::steady_clock::now();
            const auto period = std::chrono::duration<double> (kBlock / kRate);
            while (run.load())
            {
                if (rnd.nextFloat() < 0.05f) midi.addEvent (juce::MidiMessage::noteOn (1, 36 + rnd.nextInt (16), (juce::uint8) (1 + rnd.nextInt (127))), rnd.nextInt (kBlock));
                if (rnd.nextFloat() < 0.002f) ph.bpm.store (80.0 + rnd.nextFloat() * 90.0);   // the host's tempo moves
                // Two clocks: the wall clock says whether the block was late, the thread's own CPU clock
                // says how much work it was. Late but light means the thread waited for a turn on the CPU.
                const auto t0 = std::chrono::steady_clock::now();
                timespec c0 {}, c1 {};
                clock_gettime (CLOCK_THREAD_CPUTIME_ID, &c0);
                p.processBlock (buf, midi);
                clock_gettime (CLOCK_THREAD_CPUTIME_ID, &c1);
                const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
                const double cpuMs = (double) (c1.tv_sec - c0.tv_sec) * 1000.0 + (double) (c1.tv_nsec - c0.tv_nsec) / 1.0e6;
                const double blockMs = 1000.0 * kBlock / kRate;
                if (ms > worstBlockMs.load()) worstBlockMs.store (ms);
                if (cpuMs > worstBlockCpuMs.load()) worstBlockCpuMs.store (cpuMs);
                if (ms > blockMs) ++lateBlocks;
                if (cpuMs > blockMs) ++heavyBlocks;
                notes += midi.getNumEvents(); midi.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < kBlock; ++i)
                        if (! std::isfinite (buf.getSample (c, i))) ++badSamples;
                if (ph.playing.load()) ph.ppq.store (ph.ppq.load() + ph.bpm.load() / 60.0 * kBlock / kRate);
                ++blocks;
                next += std::chrono::duration_cast<std::chrono::steady_clock::duration> (period);
                const auto now = std::chrono::steady_clock::now();
                if (next > now) std::this_thread::sleep_until (next); else next = now;   // behind: carry on at once
            }
        });
    }
    void stop() { run.store (false); if (t.joinable()) t.join(); }
    ~AudioThread() { stop(); }
};

void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
} // namespace

int main (int argc, char** argv)
{
    NeoBeatProcessor::startEmpty = false;     // the tools build their own states from the old defaults
    // settings, presets and what the learner knows go to a folder of their own, as in the host test
    const auto sharedDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_stress_shared");
    sharedDir.deleteRecursively(); sharedDir.createDirectory();
    setenv ("MARBELITE_SHARED_DIR", sharedDir.getFullPathName().toRawUTF8(), 1);

    juce::ScopedJuceInitialiser_GUI init;
    const double seconds = argc > 1 ? std::max (1.0, std::atof (argv[1])) : 30.0;
    const juce::int64 seed = argc > 2 ? std::atoll (argv[2]) : 1;
    const bool browse = ! (argc > 3 && juce::String (argv[3]) == "play");
    juce::Random rnd (seed);

    auto proc = std::make_unique<NeoBeatProcessor>();
    PlayHead ph;
    proc->setPlayHead (&ph);
    proc->setPlayConfigDetails (0, 2, kRate, kBlock);
    proc->prepareToPlay (kRate, kBlock);

    if (argc > 1 && juce::String (argv[1]) == "host")
    {
        for (int k = 0; k < 100 && ! proc->historyBegun(); ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        juce::MemoryBlock one, two; proc->loadPreset (1); proc->project.keymap.zones.resize (40); proc->projectChanged(); proc->getStateInformation (one);
        proc->loadPreset (7); proc->project.grid.files.assign (32, "a name that is too long to be kept in place"); proc->projectChanged(); proc->getStateInformation (two);
        std::atomic<int> there[3] {}, sets { 0 };
        {
            AudioThread audio (*proc, ph, seed); std::vector<std::thread> hands;
            for (int t = 0; t < 8; ++t)
                hands.emplace_back ([&, t]
                {
                    for (int k = 0; k < 3; ++k, ++sets)
                    {
                        for (++there[k]; there[k] < 8;) std::this_thread::yield();       // all eight in the same moment
                        if (t % 4 == 2) { juce::MemoryBlock m; proc->getStateInformation (m); }
                        else if (t % 4 == 3) proc->setCurrentProgram ((t + k) % proc->getNumPrograms());
                        else { const auto& m = (t + k) % 2 == 0 ? one : two; proc->setStateInformation (m.getData(), (int) m.getSize()); }
                    }
                });
            for (auto& x : hands) x.join();
            audio.run.store (false); if (audio.t.joinable()) audio.t.join();
        }
        proc.reset(); std::printf ("a host's eight threads: %d calls answered\n", sets.load());
        return 0;
    }

    // sounds to load, a few patterns of the user's own, and whole presets with layers, effects and those sounds, for the window to show
    const auto work = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_stress_sounds"); work.deleteRecursively(); work.createDirectory();
    juce::Array<juce::File> sounds;
    for (int k = 0; k < 6; ++k)
    {
        juce::AudioBuffer<float> b (2, 9600); for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, 0.4f * (float) (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / (600.0f * (float) (k + 1))));
        sounds.add (work.getChildFile ("sound " + juce::String (k) + ".wav")); juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (new juce::FileOutputStream (sounds.getLast()), 44100.0, 2, 24, {}, 0) }; w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    auto edit = [&]
    {
        auto& P = proc->project; const int what = rnd.nextInt (13), slot = rnd.nextInt (nb::kNumSlots), pad = rnd.nextInt (16);
        switch (what)
        {
            case 0: proc->addDrumsLayer(); break;
            case 1: if (! P.drums.empty()) proc->removeDrumsLayer (1 + rnd.nextInt ((int) P.drums.size())); break;
            case 2: P.bd[(size_t) slot].on = rnd.nextBool(); P.bd[(size_t) slot].src = { nb::SourceKind::Pad, pad }; P.bd[(size_t) slot].p.surface = rnd.nextInt (10); P.bd[(size_t) slot].p.speed = rnd.nextFloat(); break;
            case 3: P.fs[(size_t) slot].on = rnd.nextBool(); P.fs[(size_t) slot].src = { nb::SourceKind::Pad, pad }; P.fs[(size_t) slot].p.stretch = 1.0f + 12.0f * rnd.nextFloat(); P.fs[(size_t) slot].p.rollBody = rnd.nextInt (7); break;
            case 4: P.padFx[(size_t) pad].inserts[(size_t) rnd.nextInt (nb::kNumInserts)] = rnd.nextBool() ? nb::CellFx() : nb::CellFx::library ((nb::MatrixFx) rnd.nextInt ((int) nb::MatrixFx::Count)); break;
            case 5: { auto& C = P.tabFx[(size_t) rnd.nextInt (nb::kNumTabs)].chains[(size_t) rnd.nextInt (nb::kTabChains)]; C.slots[0] = rnd.nextInt (3) == 0 ? nb::TabEffect() : nb::newTabEffect (1 + rnd.nextInt (nb::kNumTabKinds - 1), 0); break; }
            case 6: proc->loadSampleInto (rnd.nextInt ((int) P.drums.size() + 1), pad, sounds[rnd.nextInt (sounds.size())]); break;
            case 7: proc->clearSample (pad); break;
            case 8: proc->dropUnusedSounds(); break;
            case 9: proc->undo (rnd.nextInt (3)); break;
            case 10: proc->redo (rnd.nextInt (3)); break;
            case 11: proc->addGridSounds (sounds, rnd.nextInt (64)); P.grid.play = true; for (int k = 0; k < 40; ++k) P.grid.patterns[0].cells[(size_t) rnd.nextInt (4096)] = nb::GridPattern::pack (200, 128, 128, nb::GridPattern::kOn); break;
            default: proc->setParam ("lever" + juce::String (1 + rnd.nextInt (nb::kLevers)), rnd.nextFloat()); break;
        }
        proc->projectChanged(); proc->undoCommit (0);
    };
    const auto mine = NeoBeatProcessor::userRoot().getChildFile ("Pattern");
    for (int i = 0; i < 4; ++i) { proc->loadPreset (rnd.nextInt (nb::numPatterns())); proc->saveUserPreset ("Pattern", "Stress " + juce::String (i)); }
    for (int i = 0; i < 5; ++i)
    {
        for (int k = 0; k < 12; ++k) edit();
        juce::String error; NeoBeatProcessor::PresetInfo info; info.name = "Stress preset " + juce::String (i); proc->savePreset (proc->freePresetFile (info.name), info, error);
    }

    auto ed = std::unique_ptr<juce::AudioProcessorEditor> (proc->createEditor());
    ed->setSize (1440, 900);
    auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
    juce::Component* bar = nullptr;                                         // the preset window
    std::function<void (juce::Component*)> find = [&] (juce::Component* c)
    { for (auto* ch : c->getChildren()) { if (ui::test::rows (ch) >= 0 && ch->getWidth() >= 1000) bar = ch; else find (ch); } };
    auto open = [&] { shell->ctx.home = false; shell->ctx.browsing = true; shell->ctx.refreshNow(); };
    if (shell != nullptr) { open(); find (shell); }
    if (bar == nullptr || ui::test::rows (bar) < 150)
    {
        std::printf ("FAIL: the preset window was not found, so nothing was tested.\n");
        return 1;
    }

    const int rows = ui::test::rows (bar);

    if (browse) std::printf ("Sweeping the preset list (%d rows) for %.0f s while NeoBeat plays on its own audio thread (seed %lld).\n",
                             rows, seconds, (long long) seed);
    else std::printf ("Playing for %.0f s on NeoBeat's own audio thread with no browsing, the control (seed %lld).\n", seconds, (long long) seed);
    std::fflush (stdout);
    AudioThread audio (*proc, ph, seed);
    long hovers = 0, sweeps = 0, refused = 0, loads = 0, layers = 0, kits = 0, edits = 0;
    const auto end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes() < end)
    {
        const float pick = browse ? rnd.nextFloat() : 2.0f;
        if (pick > 1.0f) {}
        else if (pick < 0.75f)
        {
            // one visit to the window: a sweep across 5 to 80 rows, then off it, or a click on the last one
            ++sweeps; open(); const int there = ui::test::rows (bar);
            int row = rnd.nextInt (there);
            const int dir = rnd.nextBool() ? 1 : -1, crossed = 5 + rnd.nextInt (76);
            for (int k = 0; k < crossed; ++k)
            {
                row = (row + dir + there) % there;
                ui::test::tryRow (bar, row);
                if (ui::test::auditioned (bar) == row) ++hovers; else ++refused;
                if (rnd.nextInt (3) == 0) pump (1);      // mouse moves arrive faster than the timer ticks
            }
            pump (rnd.nextInt (40));
            const float then = rnd.nextFloat();
            if (then < 0.7f) { ui::browserRestore (bar); shell->ctx.browsing = false; shell->ctx.refreshNow(); }
            else if (then < 0.9f) { ui::test::pick (bar, row, 0); ++loads; }
            else { if (proc->project.drums.size() < 3) { ui::test::pick (bar, row, 1); ++layers; } else ui::browserRestore (bar); }
        }
        else if (pick < 0.80f) { proc->loadKit (rnd.nextInt ((int) nb::kits().size())); proc->projectChanged(); ++kits; }
        else { for (int k = 0; k < 4; ++k) { edit(); ++edits; if (rnd.nextBool()) pump (rnd.nextInt (30)); } }
        if (rnd.nextFloat() < 0.01f) { ph.playing.store (! ph.playing.load()); }   // the host stops and starts
        if (rnd.nextFloat() < 0.01f) ph.ppq.store (rnd.nextFloat() * 64.0);       // and jumps
        pump (rnd.nextInt (8));
    }
    audio.stop();

    const double audioSeconds = (double) audio.blocks.load() * kBlock / kRate;
    std::printf ("%ld rows auditioned in %ld sweeps (%.0f a second), %ld loaded and %ld added as a layer, %ld kit changes, %ld edits; %ld rows refused.\n",
                 hovers, sweeps, (double) hovers / seconds, loads, layers, kits, edits, refused);
    std::printf ("The audio thread played %.1f s of audio in %.1f s, with %ld MIDI notes. A block lasts %.1f ms; the slowest took %.1f ms by the clock\n"
                 "and %.2f ms of its own CPU time. %ld of %ld blocks were late, %ld of them because the block itself was heavy.\n",
                 audioSeconds, seconds, audio.notes.load(), 1000.0 * kBlock / kRate, audio.worstBlockMs.load(), audio.worstBlockCpuMs.load(),
                 audio.lateBlocks.load(), audio.blocks.load(), audio.heavyBlocks.load());
    int failures = 0;
    if (audio.badSamples.load() > 0) { std::printf ("FAIL: %ld samples were not finite.\n", audio.badSamples.load()); ++failures; }
    else std::printf ("ok:   every sample was finite.\n");
    if (browse && hovers == 0) { std::printf ("FAIL: no row was auditioned.\n"); ++failures; }
    if (refused > 0) { std::printf ("FAIL: %ld rows refused to load.\n", refused); ++failures; }
    else if (browse) std::printf ("ok:   every row crossed was loaded.\n");

    ed.reset();
    proc->setPlayHead (nullptr);
    proc.reset();
    sharedDir.deleteRecursively(); work.deleteRecursively();
    for (const auto& f : mine.findChildFiles (juce::File::findFiles, false, "Stress *.nbp")) f.deleteFile();
    return failures == 0 ? 0 : 1;
}
