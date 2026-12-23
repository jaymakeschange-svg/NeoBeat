// Renders every factory preset through the whole plugin (processor, workstation, render worker), the
// way a host plays it, so that two builds can be compared preset by preset with
// tools/compare_renders.py. Linux, headless. Built with -DNEOBEAT_SNAPSHOT=ON.
//
//   NeoBeatRender --kits <outdir> [apart|older]  every newer stock kit on a pattern that shows it: two bars of its
//                                            kicks and snares alone, then two bars of all of it. apart: a file
//                                            for each lane instead. older: the four kits before them, the same way
//   NeoBeatRender --tour <file.wav> <kit> [bars] [pattern ...]  one kit: its sixteen sounds one by one, then two bars (or `bars`)
//                                            of each pattern, one after the other. Without patterns: one of every genre
//   NeoBeatRender <outdir> [bars] [only]     only: categories (pattern, kit, oneshot, draw, sample,
//                                            modalgo) separated by commas, or category:index for one
//
// A One Shot preset, a Sample preset and a modulation algorithm act only on the hits of particular
// lanes, so each plays on the first factory pattern that gives it hits to act on: on a pattern that
// never plays those lanes, the render would be the plain pattern and its effect would go unchecked.
//
// Writes <outdir>/<category>/<nnn>_<name>.wav (48 kHz, 24-bit) and <outdir>/index.tsv.
//
// Each preset gets a fresh NeoBeat, so nothing left over from the last render (a ringing tail, a
// modulator's phase, the worker's cache) can colour the next one. What NeoBeat's render worker would
// prepare (each lane's hit for the effects, the few effects that cannot run live) is prepared on this
// thread instead, with the worker stopped and the message loop never run, as NeoBeat's own WAV export
// does (Source/engine/Export.h): nothing can change while a preset plays, however busy the machine is.
// (Waiting for the worker to go quiet was tried first; with the machine compiling at the same time, 4
// presets of 251 came out differently.)
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/plugin/PluginProcessor.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 512;
constexpr double kTailSeconds = 2.0;

struct PlayHead final : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing);
        i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return i;
    }
};

struct Job
{
    std::string category, name;
    int index = 0, pattern = 0, kit = 0;
    std::function<void (NeoBeatProcessor&)> setup;   // after the kit and the pattern are loaded
};

std::string slug (const std::string& s)
{
    std::string o;
    for (unsigned char c : s)
        o += std::isalnum (c) ? (char) std::tolower (c) : '_';
    while (o.find ("__") != std::string::npos) o.replace (o.find ("__"), 2, "_");
    while (! o.empty() && o.back() == '_') o.pop_back();
    return o.empty() ? "preset" : o;
}

bool hits (const nb::Pattern& pat, int pad)
{
    if (pad < 0 || pad >= nb::Pattern::kTracks) return false;
    for (int st = 0; st < pat.length && st < nb::Pattern::kMaxSteps; ++st)
        if (pat.steps[(size_t) pad][(size_t) st].vel > 0) return true;
    return false;
}

// The first factory pattern that plays every one of these lanes (the first pattern when none does).
int patternPlaying (const std::vector<int>& pads)
{
    for (int i = 0; i < nb::numPatterns(); ++i)
    {
        const auto pat = nb::patternPreset (i).pattern;
        bool all = true;
        for (int pad : pads) all = all && hits (pat, pad);
        if (all) return i;
    }
    return 0;
}

// The first factory pattern that plays every lane a One Shot preset acts on. Preset 0 is INIT and
// preset i is recipe i - 1 (nb::makeOneShot). A preset always places at least one cell, waiting on its
// lane even when the pattern never plays that lane, so its cells alone do not show that it is heard.
int patternForOneShot (int index)
{
    if (index <= 0 || index > (int) nb::oneShotRecipes().size()) return 0;
    std::vector<int> pads;
    for (const auto& r : nb::oneShotRecipes()[(size_t) index - 1].rules) pads.push_back (r.pad);
    return patternPlaying (pads);
}

std::vector<Job> allJobs()
{
    std::vector<Job> jobs;
    // every pattern on the first kit
    for (int i = 0; i < nb::numPatterns(); ++i)
        jobs.push_back ({ "pattern", nb::patternPreset (i).name, i, i, 0, {} });
    // every kit on the first pattern
    for (int k = 0; k < (int) nb::kits().size(); ++k)
        jobs.push_back ({ "kit", nb::kits()[(size_t) k].name, k, 0, k, {} });
    // the Matrixxxer's three views, every preset, on the first pattern and kit
    const auto oneShots = nb::oneShotNames();
    for (int i = 0; i < (int) oneShots.size(); ++i)
        jobs.push_back ({ "oneshot", oneShots[(size_t) i], i, patternForOneShot (i), 0, [i] (NeoBeatProcessor& p)
        {
            nb::Pattern pat; p.snapshotPattern (pat);
            p.project.matrix.oneShot = nb::makeOneShot (i, pat); p.project.matrix.oneShotIndex = i;
            p.projectChanged();
        } });
    const auto draws = nb::seqNames();
    for (int i = 0; i < (int) draws.size(); ++i)
        jobs.push_back ({ "draw", draws[(size_t) i], i, 0, 0, [i] (NeoBeatProcessor& p)
        {
            p.project.matrix.seq = nb::makeSeq (i); p.project.matrix.seqIndex = i;
            p.projectChanged();
        } });
    const auto samples = nb::sampleNames();
    for (int i = 0; i < (int) samples.size(); ++i)
        jobs.push_back ({ "sample", samples[(size_t) i], i, patternPlaying ({ nb::makeSample (i).pad }), 0, [i] (NeoBeatProcessor& p)
        {
            p.project.matrix.sample = nb::makeSample (i); p.project.matrix.sampleIndex = i;
            p.projectChanged();
        } });
    // the modulation algorithms, each on the lane it was written for
    const auto& algos = nb::algoPresets();
    for (int i = 0; i < (int) algos.size(); ++i)
        jobs.push_back ({ "modalgo", algos[(size_t) i].name, i, patternPlaying ({ algos[(size_t) i].pad }), 0, [i] (NeoBeatProcessor& p)
        {
            const auto& a = nb::algoPresets()[(size_t) i];
            p.project.mod.algos[(size_t) a.pad] = a.algo;
            p.projectChanged();
        } });
    return jobs;
}

// The processor takes the preset's tempo, lanes and scenes from one stopped block, then everything the
// render worker would prepare for it is prepared here and handed to the audio side.
void prepare (NeoBeatProcessor& p)
{
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    p.processBlock (buf, midi);
    p.renderer().renderNow (*p.renderInputs(), (float) kRate);
}

// ---- NeoBeatRender --bench: what each layer type costs to play (step 4 of the 3.0 build sets the layer limit
// from these numbers). Each case plays 8 bars at 48 kHz in 512-sample blocks, as Ableton would, and is timed on
// this thread; the cost is the time taken as a share of the time the audio lasts, net of an idle NeoBeat
// (transport running, nothing to play: the sound chain and the bookkeeping).
bool writeWav24 (const juce::File& f, const juce::AudioBuffer<float>& b);

struct BenchCase
{
    std::function<void (NeoBeatProcessor&)> setup;            // after the kit and pattern are loaded
    std::function<void (juce::MidiBuffer&, double ppq0, double ppq1, int n)> midi;   // notes for a block, if any
    int pattern = 0;
};

int benchKit = nb::kFirstKit;      // the kit that the patterns play on: --bench <kit>

double benchRun (const BenchCase& c, double bars = 8.0)
{
    auto proc = std::make_unique<NeoBeatProcessor>();
    PlayHead ph;
    proc->setPlayHead (&ph);
    proc->setPlayConfigDetails (0, 2, kRate, kBlock);
    proc->prepareToPlay (kRate, kBlock);
    proc->renderer().stop();
    proc->loadKit (benchKit);
    proc->loadPreset (c.pattern);
    if (c.setup) c.setup (*proc);
    ph.bpm = nb::patternPreset (c.pattern).tempo;
    prepare (*proc);
    const double ppqLen = 4.0 * bars;
    const int total = (int) (ppqLen * 60.0 / ph.bpm * kRate);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    double busy = 0.0;
    for (int pos = 0; pos < total; pos += kBlock)
    {
        ph.ppq = (double) pos / kRate * ph.bpm / 60.0;
        ph.playing = true;
        midi.clear();
        if (c.midi) c.midi (midi, ph.ppq, ph.ppq + kBlock / kRate * ph.bpm / 60.0, kBlock);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        proc->processBlock (buf, midi);
        busy += juce::Time::getMillisecondCounterHiRes() - t0;
    }
    proc->setPlayHead (nullptr);
    return 100.0 * busy / 1000.0 / (total / kRate);
}

int bench()
{
    auto silenceDrums = [] (NeoBeatProcessor& p) { for (int s = 0; s < nb::kNumScenes; ++s) p.clearScene (s); p.setScene (0); };
    // the idle cost, taken as the least of three runs (the machine's own noise only adds)
    double idle = 1.0e9;
    for (int i = 0; i < 3; ++i) idle = std::min (idle, benchRun ({ silenceDrums, {}, 0 }));
    std::printf ("Idle NeoBeat (transport running, nothing playing): %.2f%% of one core. The costs below are on top of it.\n", idle);
    auto stats = [] (std::vector<double> v, const char* what)
    {
        std::sort (v.begin(), v.end());
        const double med = v[v.size() / 2], p90 = v[(size_t) std::min (v.size() - 1, (size_t) (0.9 * (double) v.size()))], mx = v.back();
        std::printf ("%-46s typical %5.2f%%, 9 in 10 under %5.2f%%, the busiest %5.2f%%  (%zu cases)\n", what, med, p90, mx, v.size());
        return mx;
    };
    // Drums: every factory pattern on the stock kit
    std::vector<double> drums;
    for (int i = 0; i < nb::numPatterns(); ++i) drums.push_back (std::max (0.0, benchRun ({ {}, {}, i }, 4.0) - idle));
    stats (drums, "Drums layer, each factory pattern:");
    // the three busiest, timed again three times each (the least of the three: this machine's noise only adds)
    std::vector<int> order ((size_t) nb::numPatterns());
    for (int i = 0; i < (int) order.size(); ++i) order[(size_t) i] = i;
    std::sort (order.begin(), order.end(), [&] (int a, int b) { return drums[(size_t) a] > drums[(size_t) b]; });
    double drumsMax = 0.0;
    for (int r = 0; r < 3; ++r)
    {
        const int i = order[(size_t) r];
        double best = 1.0e9;
        for (int t = 0; t < 3; ++t) best = std::min (best, std::max (0.0, benchRun ({ {}, {}, i }, 4.0) - idle));
        drumsMax = std::max (drumsMax, best);
        std::printf ("   busiest %d: %-28s %5.2f%% (first pass %5.2f%%)\n", r + 1, nb::patternPreset (i).name.c_str(), best, drums[(size_t) i]);
    }
    // every stock kit on one pattern
    {
        const int was = benchKit; std::printf ("Each kit on %s:", nb::patternPreset (0).name.c_str());
        for (int k = 0; k < (int) nb::kits().size(); ++k) { benchKit = k; double best = 1.0e9; for (int t = 0; t < 2; ++t) best = std::min (best, std::max (0.0, benchRun ({ {}, {}, 0 }, 4.0) - idle)); std::printf ("%s %s %.1f%%", k == 0 ? "" : ",", nb::kits()[(size_t) k].name.c_str(), best); }
        benchKit = was; std::printf ("\n");
    }
    // Layermax: the kit's 16 rows, every 16th step of a 16-step pattern lit on half the rows (128 hits a bar)
    auto grid = [&] (NeoBeatProcessor& p)
    {
        silenceDrums (p);
        auto& g = p.project.grid; g.play = true; g.useKit = true;
        auto& pat = g.patterns[0]; pat.length = 16; pat.rate = 1;
        for (int row = 0; row < 16; ++row)
            for (int col = 0; col < 16; ++col)
                if ((row + col) % 2 == 0) pat.cells[(size_t) (row * 64 + col)] = nb::GridPattern::pack (200, 128, 128 + (row % 5) * 6, nb::GridPattern::kOn);
        p.projectChanged();
    };
    std::vector<double> gridCost { std::max (0.0, benchRun ({ grid, {}, 0 }) - idle) };
    stats (gridCost, "Layermax layer, half its 16x16 cells lit:");
    // Matrixxxer: every factory Draw preset
    std::vector<double> draw;
    for (int i = 1; i < (int) nb::seqNames().size(); ++i)
        draw.push_back (std::max (0.0, benchRun ({ [&, i] (NeoBeatProcessor& p) { silenceDrums (p); p.project.matrix.seq = nb::makeSeq (i); p.project.matrix.seqIndex = i; p.projectChanged(); }, {}, 0 }, 4.0) - idle));
    stats (draw, "Matrixxxer layer, each factory Draw preset:");
    // Sampler: a 2-second sample across the keys, a four-note chord on every 8th note, each note held a 16th
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_bench_tone.wav");
    {
        juce::AudioBuffer<float> t (2, (int) (2.0 * kRate));
        for (int i = 0; i < t.getNumSamples(); ++i)
        {
            const float env = std::exp (-1.5f * (float) i / (float) kRate);
            const float x = 0.3f * env * (std::sin (2.0f * 3.14159265f * 220.0f * (float) i / (float) kRate) + 0.4f * std::sin (2.0f * 3.14159265f * 660.0f * (float) i / (float) kRate));
            t.setSample (0, i, x); t.setSample (1, i, x);
        }
        writeWav24 (tmp, t);
    }
    auto sampler = [&] (NeoBeatProcessor& p)
    {
        silenceDrums (p);
        p.loadFile (tmp);
        nb::Zone z; z.name = "bench"; z.src = nb::ZoneSource::Sample; z.file = tmp.getFullPathName().toStdString();
        z.loKey = 36; z.hiKey = 96; z.root = 60; z.keytrack = true;
        p.project.keymap.zones.push_back (z);
        p.projectChanged();
    };
    auto chords = [] (juce::MidiBuffer& m, double a, double b, int n)
    {
        static const int notes[] = { 60, 64, 67, 71 };
        for (double t = std::ceil (a * 2.0) / 2.0; t < b; t += 0.5)
        {
            const int at = juce::jlimit (0, n - 1, (int) ((t - a) / (b - a) * n));
            for (int k : notes) m.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), at);
        }
        for (double t = std::ceil ((a - 0.25) * 2.0) / 2.0 + 0.25; t < b; t += 0.5)
        {
            if (t < a) continue;
            const int at = juce::jlimit (0, n - 1, (int) ((t - a) / (b - a) * n));
            for (int k : notes) m.addEvent (juce::MidiMessage::noteOff (1, k), at);
        }
    };
    std::vector<double> samp { std::max (0.0, benchRun ({ sampler, chords, 0 }) - idle) };
    stats (samp, "Sampler layer, a 4-note chord every 8th note:");
    // four Drums layers at once (step 4): the first on its pattern, three more each with another kit and pattern
    auto fourDrums = [&] (int base)
    {
        return [base] (NeoBeatProcessor& p)
        {
            for (int k = 1; k <= 3; ++k)
            {
                const int d = p.addDrumsLayer();
                p.loadKitInto (d, k % (int) nb::kits().size());
                p.loadPresetInto (d, (base + 37 * k) % nb::numPatterns());
            }
        };
    };
    std::vector<double> four;
    for (int base : { 0, 40, 80, 120 }) four.push_back (std::max (0.0, benchRun ({ fourDrums (base), {}, base }, 4.0) - idle));
    stats (four, "Four Drums layers together (four mixes):");
    // the Stereoroom (step 6): the same four, every lane of every layer on the stage and travelling, the room on
    auto staged = [&] (int base)
    {
        return [base, &fourDrums] (NeoBeatProcessor& p)
        {
            fourDrums (base) (p);
            for (int k = 0; k < nb::kStageLanes; ++k)
            {
                auto& q = p.project.stereo.places[(size_t) k];
                q.on = true; q.locked = false; q.x = -0.8f + 1.6f * (float) (k % 16) / 15.0f; q.y = (float) (k % 4) / 3.0f;
                q.travel = (nsr::Travel) (1 + k % 4); q.depth = 0.5f; q.bars = 1.0f + (float) (k % 3);
            }
            p.project.stereo.stage.on = true;
            p.projectChanged();
        };
    };
    std::vector<double> stagedCost;
    for (int base : { 0, 40, 80, 120 }) stagedCost.push_back (std::max (0.0, benchRun ({ staged (base), {}, base }, 4.0) - idle));
    stats (stagedCost, "The same four, all 64 lanes on the Stereoroom's stage and travelling, the room on:");
    tmp.deleteFile();
    std::printf ("\nAt the busiest Drums layer (%.2f%%), one core holds %d of them on top of idle; half a core, %d.\n",
                 drumsMax, (int) ((100.0 - idle) / std::max (0.01, drumsMax)), (int) ((50.0 - idle) / std::max (0.01, drumsMax)));
    return 0;
}

bool writeWav24 (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.getParentDirectory().createDirectory();
    FILE* out = std::fopen (f.getFullPathName().toRawUTF8(), "wb");
    if (out == nullptr) return false;
    const uint32_t frames = (uint32_t) b.getNumSamples(), bytes = frames * 6, rate = (uint32_t) kRate;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, out); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, out); };
    std::fwrite ("RIFF", 1, 4, out); u32 (36 + bytes); std::fwrite ("WAVE", 1, 4, out);
    std::fwrite ("fmt ", 1, 4, out); u32 (16); u16 (1); u16 (2); u32 (rate); u32 (rate * 6); u16 (6); u16 (24);
    std::fwrite ("data", 1, 4, out); u32 (bytes);
    for (uint32_t i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c)
        {
            const float s = juce::jlimit (-1.0f, 1.0f, b.getSample (c, (int) i));
            const int32_t v = (int32_t) std::lround (s * 8388607.0f);
            const unsigned char x[3] = { (unsigned char) (v & 0xff), (unsigned char) ((v >> 8) & 0xff), (unsigned char) ((v >> 16) & 0xff) };
            std::fwrite (x, 1, 3, out);
        }
    std::fclose (out);
    return true;
}

// apart: one file for each lane that plays, all of the pattern, to see how loud each sound sits in its kit
int kitDemos (const juce::File& outDir, bool apart, bool older)
{
    // which pattern shows which kit (nb::patternPreset): one whose percussion is what that kit is about, and not too busy
    static constexpr int pattern[] = { 31, 33, 29, 36, 41, 8, 40, 39, 18, 26, 47, 22 };
    outDir.createDirectory();
    for (int k = older ? 0 : nb::kFirstKit; k < (older ? nb::kFirstKit : (int) nb::kits().size()); ++k)
    {
        const int pt = pattern[(size_t) (older ? k : k - nb::kFirstKit) % std::size (pattern)]; const auto preset = nb::patternPreset (pt);
        auto proc = std::make_unique<NeoBeatProcessor>(); PlayHead ph; proc->setPlayHead (&ph);
        proc->setPlayConfigDetails (0, 2, kRate, kBlock); proc->prepareToPlay (kRate, kBlock); proc->renderer().stop();
        proc->loadKit (k); proc->loadPreset (pt); ph.bpm = preset.tempo;
        auto rest = [&proc] (bool on) { for (int p = 4; p < 16; ++p) proc->setParam (proc->paramId (p, "mute"), on ? 0.0f : 1.0f); };
        rest (false); prepare (*proc);
        if (apart)
        {
            const juce::String kit (nb::kits()[(size_t) k].name); rest (true); prepare (*proc);
            for (int lane = 0; lane < nb::kNumPads; ++lane)
            {
                for (int p = 0; p < nb::kNumPads; ++p) proc->setParam (proc->paramId (p, "mute"), p == lane ? 0.0f : 1.0f);
                const int len = (int) ((8.0 * 60.0 / ph.bpm + kTailSeconds) * kRate); juce::AudioBuffer<float> one (2, len), part (2, kBlock); juce::MidiBuffer none; one.clear();
                for (int pos = 0; pos < len; pos += kBlock)
                {
                    const int n = std::min (kBlock, len - pos); ph.ppq = (double) pos / kRate * ph.bpm / 60.0; ph.playing = ph.ppq < 8.0;
                    part.setSize (2, n, false, false, true); proc->processBlock (part, none); none.clear();
                    for (int c = 0; c < 2; ++c) one.copyFrom (c, pos, part, c, 0, n);
                }
                if (one.getMagnitude (0, len) < 1.0e-4f) continue;
                const auto id = proc->library().sounds[(size_t) (int) proc->apvts.getRawParameterValue (proc->paramId (lane, "sound"))->load()].id;
                if (! writeWav24 (outDir.getChildFile (juce::String (k - nb::kFirstKit + 1).paddedLeft ('0', 2) + " " + juce::String (lane + 1).paddedLeft ('0', 2) + " " + juce::String (id).fromLastOccurrenceOf ("/", false, false) + ".wav"), one)) return 1;
            }
            proc->setPlayHead (nullptr); std::printf ("%2d  %s\n", k - nb::kFirstKit + 1, kit.toRawUTF8()); std::fflush (stdout); continue;
        }
        const double beats = 16.0; const int total = (int) ((beats * 60.0 / ph.bpm + kTailSeconds) * kRate);
        juce::AudioBuffer<float> out (2, total), buf (2, kBlock); out.clear(); juce::MidiBuffer midi; bool all = false;
        for (int pos = 0; pos < total; pos += kBlock)
        {
            const int n = std::min (kBlock, total - pos); ph.ppq = (double) pos / kRate * ph.bpm / 60.0; ph.playing = ph.ppq < beats;
            if (! all && ph.ppq + 0.2 > 8.0) { all = true; rest (true); prepare (*proc); }
            buf.setSize (2, n, false, false, true); proc->processBlock (buf, midi); midi.clear();
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
        }
        proc->setPlayHead (nullptr);
        const juce::String name (nb::kits()[(size_t) k].name); const float peak = std::max (out.getMagnitude (0, 0, total), out.getMagnitude (1, 0, total));
        if (! writeWav24 (outDir.getChildFile (juce::String (k - nb::kFirstKit + 1).paddedLeft ('0', 2) + " " + name + ".wav"), out)) return 1;
        std::printf ("%2d  %-18s on %-22s %.0f bpm, peak %6.2f dBFS\n", k - nb::kFirstKit + 1, name.toRawUTF8(), preset.name.c_str(), ph.bpm, juce::Decibels::gainToDecibels (peak, -200.0f)); std::fflush (stdout);
    }
    return 0;
}

// what a kit is: every sound alone, half a second or as long as it needs, and then a pattern of every genre
int kitTour (const juce::File& file, int k, int bars, std::vector<int> patterns)
{
    if (patterns.empty())
    {
        std::vector<std::string> seen;
        for (int i : nb::patternsHere()) if (const auto f = nb::patternPreset (i).family; std::find (seen.begin(), seen.end(), f) == seen.end()) { seen.push_back (f); patterns.push_back (i); }
    }
    juce::AudioBuffer<float> out (2, 1); double at = 0.0; juce::MidiBuffer none;
    auto lay = [&out] (const juce::AudioBuffer<float>& part, double seconds)
    {
        const int from = (int) std::lround (seconds * kRate); out.setSize (2, std::max (out.getNumSamples(), from + part.getNumSamples()), true, true, false);
        for (int c = 0; c < 2; ++c) out.addFrom (c, from, part, c, 0, part.getNumSamples());
    };
    auto play = [&none] (NeoBeatProcessor& p, PlayHead& ph, double seconds, double beats)
    {
        const int len = (int) (seconds * kRate); juce::AudioBuffer<float> all (2, len), part (2, kBlock); all.clear();
        for (int pos = 0; pos < len; pos += kBlock)
        {
            const int n = std::min (kBlock, len - pos); ph.ppq = (double) pos / kRate * ph.bpm / 60.0; ph.playing = ph.ppq < beats - 1.0e-6;
            part.setSize (2, n, false, false, true); p.processBlock (part, none); none.clear(); for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, part, c, 0, n);
        }
        return all;
    };
    auto fresh = [k] (PlayHead& ph)
    {
        auto p = std::make_unique<NeoBeatProcessor>(); p->setPlayHead (&ph); p->setPlayConfigDetails (0, 2, kRate, kBlock); p->prepareToPlay (kRate, kBlock); p->renderer().stop(); p->loadKit (k); return p;
    };
    for (int lane = 0; lane < nb::kNumPads; ++lane)
    {
        PlayHead ph; auto p = fresh (ph); p->audition (lane, 0.95f); const auto one = play (*p, ph, 3.0, 0.0); int last = one.getNumSamples() - 1; const float pk = one.getMagnitude (0, one.getNumSamples());
        while (last > 0 && std::max (std::fabs (one.getSample (0, last)), std::fabs (one.getSample (1, last))) < 0.02f * pk) --last;
        lay (one, at); std::printf ("%6.2f s  %-14s peak %6.2f dBFS\n", at, p->padName (lane).toRawUTF8(), juce::Decibels::gainToDecibels (pk, -200.0f)); at += std::max (0.55, (double) last / kRate + 0.12); p->setPlayHead (nullptr);
    }
    at += 0.4;
    for (int pt : patterns)
    {
        const auto preset = nb::patternPreset (pt); PlayHead ph; auto p = fresh (ph); p->loadPreset (pt); ph.bpm = preset.tempo; prepare (*p);
        const double beats = 4.0 * bars, long_ = beats * 60.0 / ph.bpm; const auto part = play (*p, ph, long_ + kTailSeconds, beats);
        lay (part, at); std::printf ("%6.2f s  %-14s %-26s %.0f bpm, peak %6.2f dBFS\n", at, preset.family.c_str(), preset.name.c_str(), ph.bpm, juce::Decibels::gainToDecibels (part.getMagnitude (0, part.getNumSamples()), -200.0f)); at += long_ + 0.35; p->setPlayHead (nullptr);
    }
    file.getParentDirectory().createDirectory(); return writeWav24 (file, out) ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    NeoBeatProcessor::startEmpty = false;     // the tools build their own states from the old defaults
    // Settings, user presets and what the learner knows go to a folder of their own, empty at the
    // start: a default sequence chosen in someone's settings would otherwise change every render.
    const auto sharedDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_render_shared");
    sharedDir.deleteRecursively(); sharedDir.createDirectory();
    setenv ("MARBELITE_SHARED_DIR", sharedDir.getFullPathName().toRawUTF8(), 1);

    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::fprintf (stderr, "usage: NeoBeatRender <outdir> [bars] [category | category:index]\n       NeoBeatRender --bench [kit]\n"); return 1; }
    if (std::string (argv[1]) == "--bench") { if (argc > 2) benchKit = std::max (0, std::min ((int) nb::kits().size() - 1, std::atoi (argv[2]))); const int r = bench(); sharedDir.deleteRecursively(); return r; }
    if (std::string (argv[1]) == "--kits" && argc > 2) { const int r = kitDemos (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 && std::string (argv[3]) == "apart", argc > 3 && std::string (argv[3]) == "older"); sharedDir.deleteRecursively(); return r; }
    if (std::string (argv[1]) == "--tour" && argc > 3)
    {
        std::vector<int> pats; for (int i = 5; i < argc; ++i) pats.push_back (juce::jlimit (0, nb::numPatterns() - 1, std::atoi (argv[i])));
        const int r = kitTour (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::jlimit (0, (int) nb::kits().size() - 1, std::atoi (argv[3])), argc > 4 ? std::max (1, std::atoi (argv[4])) : 2, pats); sharedDir.deleteRecursively(); return r;
    }
    const juce::File outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    const int bars = argc > 2 ? std::max (1, std::atoi (argv[2])) : 4;
    const std::string only = argc > 3 ? argv[3] : "";
    outDir.createDirectory();

    std::string index = "category\tindex\tname\tfile\tpattern\tseconds\tpeak_dbfs\trms_dbfs\n";
    int rendered = 0;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (const auto& job : allJobs())
    {
        if (! only.empty())
        {
            const auto wanted = juce::StringArray::fromTokens (juce::String (only), ",", "");
            if (! wanted.contains (job.category) && ! wanted.contains (job.category + ":" + std::to_string (job.index))) continue;
        }

        auto proc = std::make_unique<NeoBeatProcessor>();
        PlayHead ph;
        proc->setPlayHead (&ph);
        proc->setPlayConfigDetails (0, 2, kRate, kBlock);
        proc->prepareToPlay (kRate, kBlock);
        proc->renderer().stop();              // prepared on this thread instead (prepare)
        proc->loadKit (job.kit);
        proc->loadPreset (job.pattern);
        if (job.setup) job.setup (*proc);
        ph.bpm = nb::patternPreset (job.pattern).tempo;
        prepare (*proc);

        const double ppqLen = 4.0 * bars;
        const int total = (int) ((ppqLen * 60.0 / ph.bpm + kTailSeconds) * kRate);
        juce::AudioBuffer<float> out (2, total);
        out.clear();
        juce::AudioBuffer<float> buf (2, kBlock);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += kBlock)
        {
            const int n = std::min (kBlock, total - pos);
            ph.ppq = (double) pos / kRate * ph.bpm / 60.0;
            ph.playing = ph.ppq < ppqLen;
            buf.setSize (2, n, false, false, true);
            proc->processBlock (buf, midi);
            midi.clear();
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
        }
        proc->setPlayHead (nullptr);
        proc.reset();

        char num[8]; std::snprintf (num, sizeof num, "%03d", job.index + 1);
        const juce::String rel = juce::String (job.category) + "/" + juce::String (num) + "_" + slug (job.name) + ".wav";
        if (! writeWav24 (outDir.getChildFile (rel), out)) { std::fprintf (stderr, "cannot write %s\n", rel.toRawUTF8()); return 1; }
        const float peak = std::max (out.getMagnitude (0, 0, total), out.getMagnitude (1, 0, total));
        const float rms = std::sqrt (0.5f * (out.getRMSLevel (0, 0, total) * out.getRMSLevel (0, 0, total)
                                             + out.getRMSLevel (1, 0, total) * out.getRMSLevel (1, 0, total)));
        char line[512];
        std::snprintf (line, sizeof line, "%s\t%d\t%s\t%s\t%d\t%.3f\t%.2f\t%.2f\n", job.category.c_str(), job.index, job.name.c_str(),
                       rel.toRawUTF8(), job.pattern + 1, total / kRate, juce::Decibels::gainToDecibels (peak, -200.0f),
                       juce::Decibels::gainToDecibels (rms, -200.0f));
        index += line;
        ++rendered;
        std::printf ("%-8s %3d  %-34s on pattern %3d, peak %7.2f dBFS\n", job.category.c_str(), job.index + 1, job.name.c_str(),
                     job.pattern + 1, juce::Decibels::gainToDecibels (peak, -200.0f));
        std::fflush (stdout);
    }
    outDir.getChildFile ("index.tsv").replaceWithText (index, false, false, "\n");
    sharedDir.deleteRecursively();
    std::printf ("Rendered %d presets in %.0f seconds.\n", rendered, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
    return 0;
}
