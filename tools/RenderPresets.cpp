// Renders every factory preset through the whole plugin (processor, workstation, render worker), the
// way a host plays it, so that two builds can be compared preset by preset with
// tools/compare_renders.py. Linux, headless. Built with -DNEOBEAT_SNAPSHOT=ON.
//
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
} // namespace

int main (int argc, char** argv)
{
    // Settings, user presets and what the learner knows go to a folder of their own, empty at the
    // start: a default sequence chosen in someone's settings would otherwise change every render.
    const auto sharedDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("neobeat_render_shared");
    sharedDir.deleteRecursively(); sharedDir.createDirectory();
    setenv ("MARBELITE_SHARED_DIR", sharedDir.getFullPathName().toRawUTF8(), 1);

    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::fprintf (stderr, "usage: NeoBeatRender <outdir> [bars] [category | category:index]\n"); return 1; }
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
        const juce::String rel = juce::String (job.category) + "/" + num + "_" + slug (job.name) + ".wav";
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
