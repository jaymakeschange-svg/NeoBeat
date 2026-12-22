// Presets loaded as fast as a mouse sweeps the preset list, while NeoBeat plays on an audio thread of
// its own and the editor is open: the situation in which auditioning presets once crashed Ableton
// (docs/PROPOSED-FEATURES.md, fix 8; the cause was never found).
//
//   NeoBeatStress [seconds] [seed] [play]     play: the same playback without browsing (the control)
//
// The message thread does what the SEQUENCER room's preset bar does on hover, through the bar's own
// callbacks and in the same order (snapshot when the list opens; for each row crossed, load it, stop
// the last audition, start this one; on leaving, put back what was there, or keep the last row as a
// click does), plus the arrows, the kit menu and the user presets. The audio thread meanwhile plays
// the transport in real time, with random MIDI notes and tempo changes, as a host does.
//
// Built normally it checks that the sound stays finite and that every hover lands. Built with
// ThreadSanitizer (-DNEOBEAT_TSAN=ON, in a build folder of its own) it also reports every access
// that the two threads make to the same memory without synchronising.
#include "../Source/neobeat/shared/rooms/PresetBar.h"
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

    // a few presets of the user's own, saved before the editor opens so the list shows them (its MINE rows)
    for (int i = 0; i < 4; ++i) { proc->loadPreset (rnd.nextInt (nb::numPatterns())); proc->saveUserPreset ("Pattern", "Stress " + juce::String (i)); }

    auto ed = std::unique_ptr<juce::AudioProcessorEditor> (proc->createEditor());
    ed->setSize (1440, 900);
    auto* shell = dynamic_cast<ui::Shell*> (ed->getChildComponent (0));
    bc::PresetBar* bar = nullptr;
    std::function<void (juce::Component*)> find = [&] (juce::Component* c)
    { for (auto* ch : c->getChildren()) { if (auto* b = dynamic_cast<bc::PresetBar*> (ch)) bar = b; else find (ch); } };
    if (shell != nullptr) { shell->ctx.room = 0; shell->ctx.refreshNow(); find (shell); }
    if (bar == nullptr || ! bar->onLoadItem || ! bar->onSnapshot || ! bar->onRestore || ! bar->onAudition || ! bar->onAuditionStop)
    {
        std::printf ("FAIL: the SEQUENCER room's preset bar was not found, so nothing was tested.\n");
        return 1;
    }

    const int rows = bar->count();

    if (browse) std::printf ("Sweeping the preset list (%d rows) for %.0f s while NeoBeat plays on its own audio thread (seed %lld).\n",
                             rows, seconds, (long long) seed);
    else std::printf ("Playing for %.0f s on NeoBeat's own audio thread with no browsing, the control (seed %lld).\n", seconds, (long long) seed);
    std::fflush (stdout);
    AudioThread audio (*proc, ph, seed);
    long hovers = 0, sweeps = 0, refused = 0, steps = 0, kits = 0, userLoads = 0;
    const auto end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes() < end)
    {
        const float pick = browse ? rnd.nextFloat() : 2.0f;
        if (pick > 1.0f) {}
        else if (pick < 0.75f)
        {
            // one visit to the list: the snapshot, a sweep across 5 to 80 rows, then off the list or a click
            ++sweeps;
            auto before = bar->onSnapshot();
            int row = rnd.nextInt (rows);
            const int dir = rnd.nextBool() ? 1 : -1, crossed = 5 + rnd.nextInt (76);
            for (int k = 0; k < crossed; ++k)
            {
                row = (row + dir + rows) % rows;
                if (bar->onLoadItem (row)) { bar->onAuditionStop(); bar->onAudition(); ++hovers; }
                else ++refused;
                if (rnd.nextInt (3) == 0) pump (1);      // mouse moves arrive faster than the timer ticks
            }
            pump (rnd.nextInt (40));
            bar->onAuditionStop();
            if (before != nullptr && rnd.nextFloat() < 0.8f) bar->onRestore (*before);
        }
        else if (pick < 0.85f) { bar->step (rnd.nextBool() ? 1 : -1); ++steps; }
        else if (pick < 0.93f) { proc->loadKit (rnd.nextInt ((int) nb::kits().size())); proc->projectChanged(); ++kits; }
        else if (proc->loadUserPreset ("Pattern", "Stress " + juce::String (rnd.nextInt (4)))) { proc->projectChanged(); ++userLoads; }
        if (rnd.nextFloat() < 0.01f) { ph.playing.store (! ph.playing.load()); }   // the host stops and starts
        if (rnd.nextFloat() < 0.01f) ph.ppq.store (rnd.nextFloat() * 64.0);       // and jumps
        pump (rnd.nextInt (8));
    }
    audio.stop();

    const double audioSeconds = (double) audio.blocks.load() * kBlock / kRate;
    std::printf ("%ld rows auditioned in %ld sweeps (%.0f a second), %ld arrow steps, %ld kit changes, %ld user presets loaded; %ld rows refused.\n",
                 hovers, sweeps, hovers / seconds, steps, kits, userLoads, refused);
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
    sharedDir.deleteRecursively();
    return failures == 0 ? 0 : 1;
}
