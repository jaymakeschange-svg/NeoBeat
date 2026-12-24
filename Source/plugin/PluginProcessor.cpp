#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetDesigner.h"
#include "ProjectIO.h"
#include "../neobeat/shared/LearnerStore.h"
#include "../neobeat/shared/Loudness.h"
#include <algorithm>
#include <set>

namespace
{
// Decay: x0.25 .. x4 with x1 at the centre of the knob.
juce::NormalisableRange<float> decayRange()
{
    return { 0.25f, 4.0f,
             [] (float lo, float hi, float v) { return lo * std::pow (hi / lo, v); },
             [] (float lo, float hi, float x) { return std::log (x / lo) / std::log (hi / lo); },
             [] (float lo, float hi, float x) { return juce::jlimit (lo, hi, x); } };
}
} // namespace


juce::AudioProcessorValueTreeState::ParameterLayout NeoBeatProcessor::createLayout (const nb::Library& lib)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master", NormalisableRange<float> (-30.0f, 6.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing", NormalisableRange<float> (0.5f, 0.75f, 0.001f), 0.64f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + "%"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "Tempo (standalone)", NormalisableRange<float> (60.0f, 200.0f, 0.1f), 120.0f,
                                                       AudioParameterFloatAttributes().withLabel ("BPM")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Play Mode", StringArray { "Host", "Key", "Pads" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "run", 1 }, "Run (standalone)", false));
    // IDM Jack, held: on while it is on. A host parameter so it can be mapped and automated.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "jack", 1 }, "IDM Jack", false));
    // BANDS: every lane through the spectral delay at least this much, whatever its own send says
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "bands_all", 1 }, "Bands All", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scene", 1 }, "Scene", StringArray { "A", "B", "C", "D" }, 0));
    // The eight levers (step 5): Ableton sees Lever 1-8 whatever layers a preset holds, so they can be
    // automated. The middle moves nothing; the names are the preset's (shown in NeoBeat, not to Ableton).
    for (int l = 0; l < nb::kLevers; ++l)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "lever" + String (l + 1), 1 }, "Lever " + String (l + 1),
                                                           NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                           { const int d = roundToInt ((v - 0.5f) * 200.0f); return d == 0 ? String ("middle") : (d > 0 ? "+" : "") + String (d) + "%"; })));

    StringArray soundNames;
    for (const auto& s : lib.sounds) soundNames.add (s.name);
    const auto& kit = nb::kits()[(size_t) nb::kStartKit];
    for (int p = 0; p < kPads; ++p)
    {
        const auto& kp = kit.pads[(size_t) p];
        const int si = std::max (0, lib.find (kp.sound));
        const float hollow = kp.hollow >= 0.0f ? kp.hollow : lib.sounds[(size_t) si].defaultHollow;
        const String pre = "p" + String (p + 1) + "_", nm = "Lane " + String (p + 1) + " ";
        auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "sound", 1 }, nm + "Sound", soundNames, si));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "tune", 1 }, nm + "Tune", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), kp.tune,
                                                           AudioParameterFloatAttributes().withLabel ("st")));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "decay", 1 }, nm + "Decay", decayRange(), kp.decay,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "x" + String (v, 2); })));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "tone", 1 }, nm + "Tone", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), kp.tone, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "drive", 1 }, nm + "Drive", NormalisableRange<float> (0.0f, 1.0f, 0.001f), kp.drive, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "hollow", 1 }, nm + "Hollow", NormalisableRange<float> (0.0f, 1.0f, 0.001f), hollow, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "evolve", 1 }, nm + "Evolve", NormalisableRange<float> (0.0f, 1.0f, 0.001f), kp.evolve, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "pan", 1 }, nm + "Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), kp.pan, pct));
        // up to +24 dB: a quiet recording can be brought up to the stock sounds
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "level", 1 }, nm + "Level", NormalisableRange<float> (-30.0f, 24.0f, 0.1f), kp.levelDb,
                                                           AudioParameterFloatAttributes().withLabel ("dB")));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { pre + "choke", 1 }, nm + "Choke Group", 0, 4, kp.choke));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { pre + "mute", 1 }, nm + "Mute", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "width", 1 }, nm + "Width", NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.0f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.005f ? String ("mono") : String (roundToInt (v * 100.0f)) + "%"; })));
        // BANDS send: how much of this lane goes through the spectral delay. 0: untouched.
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "bands", 1 }, nm + "Bands", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, pct));
    }
    return layout;
}

NeoBeatProcessor::NeoBeatProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      ws (std::make_unique<nb::Workstation>()),
      apvts (*this, nullptr, "NEOBEAT", createLayout (ws->kit().lib()))
{
    formats.registerBasicFormats();
    masterParam = apvts.getRawParameterValue ("master");
    swingParam = apvts.getRawParameterValue ("swing");
    for (int l = 0; l < nb::kLevers; ++l) leverParams[(size_t) l] = apvts.getRawParameterValue ("lever" + juce::String (l + 1));
    tempoParam = apvts.getRawParameterValue ("tempo");
    modeParam = apvts.getRawParameterValue ("mode");
    runParam = apvts.getRawParameterValue ("run");
    jackParam = apvts.getRawParameterValue ("jack");
    bandsAllParam = apvts.getRawParameterValue ("bands_all");
    sceneParam = apvts.getRawParameterValue ("scene");
    for (int p = 0; p < kPads; ++p)
    {
        auto get = [&] (const char* n) { return apvts.getRawParameterValue (paramId (p, n)); };
        padParams[(size_t) p] = { get ("sound"), get ("tune"), get ("decay"), get ("tone"), get ("drive"), get ("hollow"),
                                  get ("evolve"), get ("pan"), get ("level"), get ("choke"), get ("mute"), get ("width"), get ("bands") };
        useSample[(size_t) p].store (false);
        sampleRms[(size_t) p].store (0.05f);
    }
    // What NeoBeat reads of a parameter it was just given is not quite its first value: worked out and back, the second sound of a
    // long list comes out as 0.9999999. (Cut to a whole number that was the sound before it: until 23 December 2026 a new
    // NeoBeat's first kit played eight of its sixteen lanes wrong, the clank where the kick should be.)
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto* raw = apvts.getRawParameterValue (rp->getParameterID())) raw->store (rp->convertFrom0to1 (rp->getValue()));
    pattern.loadScene (0, nb::presets()[0].pattern);
    for (int s = 1; s < nb::kNumScenes; ++s) { nb::Pattern empty; empty.length = nb::presets()[0].pattern.length; pattern.loadScene (s, empty); }
    hollowSwitchesFromKnobs();          // the default kit keeps the Hollow it was saved with, and its sounds their rooms
    for (int p = 0; p < kPads; ++p) spaceWithSound (project.lanes[(size_t) p], whole (getParam (paramId (p, "sound"))), -1);
    currentKit.store (nb::kStartKit);
    setLatencySamples (1);              // the peak control's look-ahead at 44.1 and 48 kHz, for hosts that ask before prepareToPlay
    midiIn.reserve (1024);
    midiOut.reserve (2048);
    registerPadTargets();
    jackNextPass();
    bandsApply();
    // A new NeoBeat starts empty (the user, 22 Dec): no layer and no sequence from its first block, so nothing plays
    // before a function or a preset is chosen. A set reopening, or a default preset, fills it.
    if (startEmpty)
    {
        project.inUse = 0;
        for (int s = 0; s < nb::kNumScenes; ++s) { nb::Pattern empty; empty.length = 32; pattern.loadScene (s, empty); }
        presetName = "New"; currentPreset.store (-1);            // no pattern of NeoBeat's own either: it said "Swingbeat Classic" over an empty scene
        freshDone = true;
    }
    publishLive();
    startTimer (30);
}

bool NeoBeatProcessor::startEmpty = true;

// ------------------------------------------------------------------------- the global randomiser
//
// What each pad's roll reaches, and how far. Ranges are read from the host parameters themselves
// rather than written out again here, so the randomiser can never disagree with the parameter it is
// moving. Reach is how much of that range one press may cover, as a window around where the
// parameter already sits.
//
// Left out on purpose: sound (which sound is on the lane is a different decision from how it is
// set), choke and mute (structure, not character).
namespace
{
// reach: how far one press moves a parameter from where it is. lo < hi instead: a fixed window,
// picked fresh each press wherever the parameter was - for a value that must not wander.
struct PadRoll { const char* name; float reach; float lo = 0.0f, hi = 0.0f; };
constexpr PadRoll kPadRoll[] = {
    { "tune",   0.50f },     // a window of +-12 st: two octaves of travel stays musical enough to audition
    { "decay",  0.80f },
    { "tone",   1.00f },
    { "drive",  0.80f },
    { "hollow", 0.80f },
    { "evolve", 1.00f },
    { "pan",    0.60f },
    { "width",  0.70f },
    // Level is a window, not a walk. As a walk (first build: reach 0.2, about +-6 dB from wherever
    // it was) a dozen presses drift some lanes towards silence and pin others at +6 dB - the test
    // snapshot landed one on +6.0 at the first press. A roll that silences a lane or blows it up
    // is not an audition.
    { "level",  1.00f, -9.0f, 1.0f },
};
} // namespace

void NeoBeatProcessor::registerPadTargets()
{
    chaos.clearTargets();
    for (int p = 0; p < kPads; ++p)
    {
        nsr::ChaosTarget t;
        t.room = "LANE " + std::to_string (p + 1);
        t.name = padName (p).toStdString();
        t.reach = 1.0f;
        t.on = true;
        t.apply = [this, p] (float, gen::Rng& rng) { rollPad (p, rng); };
        chaos.addTarget (std::move (t));
    }
}

void NeoBeatProcessor::refreshPadTargetNames()
{
    auto& list = chaos.allTargets();
    for (int p = 0; p < kPads && p < (int) list.size(); ++p)
        list[(size_t) p].name = padName (p).toStdString();
}

void NeoBeatProcessor::includeAll (bool on)
{
    for (auto& t : chaos.allTargets()) if (! t.never) t.on = on;
    jackApply();
}

uint32_t NeoBeatProcessor::jackMask() const noexcept
{
    uint32_t m = 0;
    for (int p = 0; p < kPads; ++p) if (padIncluded (p)) m |= 1u << p;
    return m;
}

void NeoBeatProcessor::jackApply()
{
    jackPlaying = jack;
    if (jack.selfRandomise > 0.001f)
    {
        // seeded by the pass, so the same seed rolls the same settings: a locked pass replays whole
        gen::Rng rng (gen::Rng::mix (jack.seed, 0x5e1f5e1full));
        nsr::jackSelfRandomise (jackPlaying, rng);
    }
    ws->jackSettings.write (jackPlaying);
    ws->jackMask.store (jackMask(), std::memory_order_relaxed);
}

void NeoBeatProcessor::jackNextPass()
{
    if (! jackLockSeed)
        jack.seed = gen::Rng::mix ((uint64_t) juce::Time::currentTimeMillis(), ++jackPasses) | 1u;
    jackApply();
}

void NeoBeatProcessor::jackSetHeld (bool on)
{
    if (auto* p = apvts.getParameter ("jack"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (on ? 1.0f : 0.0f);
        p->endChangeGesture();
    }
}

bool NeoBeatProcessor::padIncluded (int pad) const noexcept
{
    const auto& list = chaos.allTargets();
    return pad >= 0 && pad < (int) list.size() && list[(size_t) pad].on && ! list[(size_t) pad].never;
}

void NeoBeatProcessor::rollPad (int pad, gen::Rng& rng)
{
    // the lane's own parameters, through the host parameters so the host sees the change
    for (const auto& r : kPadRoll)
    {
        const auto id = paramId (pad, r.name);
        if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
        {
            const auto& range = prm->getNormalisableRange();
            const float v = r.lo < r.hi ? rng.unif (std::max (range.start, r.lo), std::min (range.end, r.hi))
                                        : nsr::chaosVisit (rng, getParam (id), range.start, range.end, r.reach);
            setParam (id, v);
        }
    }

    // and the parameters of the effects already on its lane. Which effects are there is left
    // alone: changing the chain is rebuilding the lane, not auditioning it.
    for (auto& c : project.padFx[(size_t) pad].inserts)
    {
        if (c.kind == nb::CellFx::Library)
        {
            const auto& info = nb::matrixFxInfo()[(size_t) c.fx].params;
            for (size_t i = 0; i < info.size() && i < c.settings.p.size(); ++i)
                c.settings.p[i] = nsr::chaosVisit (rng, c.settings.p[i], info[i].lo, info[i].hi, 0.8f);
        }
        else if (c.kind == nb::CellFx::BounceDelayFx)
        {
            auto& b = c.bounce;
            b.bounciness = nsr::chaosVisit (rng, b.bounciness, 0.3f, 0.95f, 0.6f);
            b.distStart  = nsr::chaosVisit (rng, b.distStart, 0.5f, 10.0f, 0.6f);
            b.distEnd    = nsr::chaosVisit (rng, b.distEnd, 1.0f, 30.0f, 0.6f);
            b.speed      = nsr::chaosVisit (rng, b.speed, 0.0f, 1.0f, 0.6f);
            b.panRandom  = nsr::chaosVisit (rng, b.panRandom, 0.0f, 1.0f, 0.8f);
            b.climb      = std::round (nsr::chaosVisit (rng, b.climb, -7.0f, 7.0f, 0.8f));
            if (b.surface > 0) { b.surface = 1 + (int) rng.below ((uint32_t) nb::BounceSurface::kKinds - 1); b.size = nsr::chaosVisit (rng, b.size, 0.6f, 2.0f, 0.8f); }
        }
        else if (c.kind == nb::CellFx::FrictionStretchFx)
        {
            auto& s = c.stretch;
            s.stretch  = nsr::chaosVisit (rng, s.stretch, 1.0f, 12.0f, 0.6f);
            s.creep    = nsr::chaosVisit (rng, s.creep, 0.0f, 1.0f, 0.8f);
            s.holdFade = nsr::chaosVisit (rng, s.holdFade, 0.0f, 1.0f, 0.8f);
            s.snap     = nsr::chaosVisit (rng, s.snap, 0.0f, 1.0f, 0.8f);
            s.tear     = nsr::chaosVisit (rng, s.tear, 0.0f, 1.0f, 0.8f);
            s.panRandom = nsr::chaosVisit (rng, s.panRandom, 0.0f, 1.0f, 0.8f);
            s.adhesive = nsr::chaosVisit (rng, s.adhesive, 0.0f, 1.0f, 0.6f);
            s.rasp     = nsr::chaosVisit (rng, s.rasp, 0.0f, 1.0f, 0.6f);
            s.strip    = nsr::chaosVisit (rng, s.strip, 0.0f, 1.0f, 0.6f);
            s.rush     = nsr::chaosVisit (rng, s.rush, -1.0f, 1.0f, 0.6f);
            s.rollBody = (int) rng.below (7); s.rollSize = nsr::chaosVisit (rng, s.rollSize, 0.6f, 2.0f, 0.8f);
        }
    }
}

void NeoBeatProcessor::roll()
{
    refreshPadTargetNames();
    chaos.rollOnce();
    projectChanged();               // the lane effects
    undoCommit (kJackRoom);         // one press, one step back
}

NeoBeatProcessor::~NeoBeatProcessor()
{
    stopTimer();
    presetDesigner.reset();
    exportThread.reset();
    ws->render().stop();
}
PresetDesigner& NeoBeatProcessor::designer()
{
    if (presetDesigner == nullptr) presetDesigner = std::make_unique<PresetDesigner> (*this);
    return *presetDesigner;
}

const juce::String NeoBeatProcessor::getProgramName (int index)
{
    const auto& here = nb::patternsHere();
    return index < 0 || index >= (int) here.size() ? juce::String() : juce::String (nb::patternPreset (here[(size_t) index]).name);
}

void NeoBeatProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;
    maxBlock = std::max (samplesPerBlock, 32);
    ws->prepare ((float) sampleRate, std::max (maxBlock, 4096));
    setLatencySamples (ws->latency());      // the peak control's look-ahead: one 44.1 kHz sample
    ws->startRenderer();
    seenScene.fill (0);
    tapScratch.assign ((size_t) std::max (maxBlock, 4096), 0.0f);
    submittedHash = 0;   // render again for this sample rate
    prepared = true; soundsAwaited = false;
}

bool NeoBeatProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NeoBeatProcessor::readParameters() noexcept
{
    auto& eng = ws->kit();
    ws->masterBase = juce::Decibels::decibelsToGain (masterParam->load());   // the chain sets its own reference level
    const int numSounds = (int) eng.lib().sounds.size();
    const auto* dropped = liveSamples.beginBlock();
    for (int p = 0; p < kPads; ++p)
    {
        auto& pp = padParams[(size_t) p];
        auto& ps = eng.pads[(size_t) p];
        ps.sound = juce::jlimit (0, numSounds - 1, whole (pp.sound->load()));
        ps.tune = pp.tune->load(); ps.decay = pp.decay->load(); ps.tone = pp.tone->load(); ps.drive = pp.drive->load();
        ps.hollow = pp.hollow->load(); ps.evolve = pp.evolve->load(); ps.pan = pp.pan->load(); ps.levelDb = pp.level->load();
        ps.choke = whole (pp.choke->load()); ps.width = pp.width->load(); ps.bands = pp.bands->load();
        ps.useSample = useSample[(size_t) p].load();
        const std::shared_ptr<const nb::SampleData>* file = ps.useSample && dropped != nullptr ? &dropped->lane[(size_t) p] : nullptr;
        if (file == nullptr) ps.sample = nullptr; else if (ps.sample != *file) ps.sample = *file;
        ps.sampleRms = sampleRms[(size_t) p].load();
    }
    liveSamples.endBlock();
}

std::array<nb::PadSettings, NeoBeatProcessor::kPads> NeoBeatProcessor::padSettingsNow() const
{
    std::array<nb::PadSettings, kPads> a {};
    for (int p = 0; p < kPads; ++p) a[(size_t) p] = padSettingsOf (p);
    return a;
}
nb::PadSettings NeoBeatProcessor::padSettingsOf (int p) const
{
    const int numSounds = (int) ws->kit().lib().sounds.size();
    nb::PadSettings ps;
    {
        const auto& pp = padParams[(size_t) p];
        ps.sound = juce::jlimit (0, numSounds - 1, whole (pp.sound->load()));
        ps.tune = pp.tune->load(); ps.decay = pp.decay->load(); ps.tone = pp.tone->load(); ps.drive = pp.drive->load();
        ps.hollow = pp.hollow->load(); ps.evolve = pp.evolve->load(); ps.pan = pp.pan->load(); ps.levelDb = pp.level->load();
        ps.choke = whole (pp.choke->load()); ps.width = pp.width->load(); ps.bands = pp.bands->load();
        ps.useSample = useSample[(size_t) p].load() && samples[(size_t) p] != nullptr;
        ps.sample = ps.useSample ? samples[(size_t) p] : nullptr;
        ps.sampleRms = sampleRms[(size_t) p].load();
        // the lanes' own effects are laid over these by the engine and by the render worker (nb::applyLaneTone)
    }
    return ps;
}
// a lane of any Drums layer as it sounds now, its own effects laid over it: what the pictures of its hits are drawn from
nb::PadSettings NeoBeatProcessor::laneSettings (int drums, int pad)
{
    const bool first = drums <= 0 || drums > (int) project.drums.size();
    auto ps = first ? padSettingsOf (pad) : copySettings (project.drums[(size_t) drums - 1], pad);
    nb::applyLaneTone (ps, laneTone (first ? 0 : drums, pad));
    return ps;
}
// a lane of a later Drums layer: the kit's own settings for what the lane keeps no knob of (place, gestures, bounces),
// and the lane's knobs over them
nb::PadSettings NeoBeatProcessor::copySettings (const nb::DrumsCopy& c, int p)
{
    const auto& lib = ws->kit().lib();
    const auto& l = c.pads[(size_t) p];
    auto ps = nb::kitPadSettings (lib, c.kit, p);
    ps.sound = juce::jlimit (0, (int) lib.sounds.size() - 1, l.sound);
    ps.tune = l.tune; ps.decay = l.decay; ps.tone = l.tone; ps.drive = l.drive; ps.hollow = l.hollow; ps.evolve = l.evolve;
    ps.pan = l.pan; ps.levelDb = l.levelDb; ps.choke = l.choke; ps.width = l.width; ps.bands = 0.0f;
    if (! l.file.empty())
        if (auto it = files.find (l.file); it != files.end() && it->second)
        {
            ps.useSample = true; ps.sample = it->second;
            auto r = copySampleRms.find (l.file);
            if (r == copySampleRms.end()) r = copySampleRms.emplace (l.file, rmsOf (*it->second)).first;
            ps.sampleRms = r->second;
        }
    return ps;
}

// A lane's own effects off, as for a new lane: a sample dropped on it plays raw, through the chain only.
// The last eight presets opened or saved, newest first, for the start screen (NeoBeat's own list, next to its user presets)
juce::Array<juce::File> NeoBeatProcessor::recent() const
{
    juce::Array<juce::File> out;
    for (const auto& line : juce::StringArray::fromLines (userRoot().getChildFile ("recent.txt").loadFileAsString()))
        if (line.isNotEmpty() && juce::File (line).existsAsFile() && out.size() < 8) out.add (juce::File (line));
    return out;
}
void NeoBeatProcessor::addRecent (const juce::File& f)
{
    juce::StringArray lines { f.getFullPathName() };
    for (const auto& r : recent()) if (r != f && lines.size() < 8) lines.add (r.getFullPathName());
    const auto file = userRoot().getChildFile ("recent.txt");
    file.getParentDirectory().createDirectory();
    file.replaceWithText (lines.joinIntoString ("\n"));
}

void NeoBeatProcessor::laneEffectsOff (int pad)
{
    if (pad < 0 || pad >= kPads) return;
    project.lanes[(size_t) pad] = nb::LaneTone();
}

void NeoBeatProcessor::spaceWithSound (nb::LaneTone& t, int sound, int was) const
{
    const auto& all = library().sounds;
    auto roomy = [&all] (int i) { return i >= 0 && i < (int) all.size() && all[(size_t) i].hasRoom; };
    if (roomy (sound)) { if (! t.spaceOn) { t.spaceOn = true; t.space = -1.0f; } }
    else if (roomy (was) && t.space < 0.0f) t.spaceOn = false;
}

// A sample put on a lane plays as it is (fix N1, 18 Dec 2026): every lane effect off, and the knobs that colour a
// sound - Tone, Drive and Decay - back where they leave it untouched. Tune, Evolve, Pan, Level and Width stay as the
// lane had them; Hollow keeps its amount for when its switch is turned on.
void NeoBeatProcessor::sampleLaneNeutral (int pad)
{
    if (pad < 0 || pad >= kPads) return;
    laneEffectsOff (pad);
    setParam (paramId (pad, "tone"), 0.0f);
    setParam (paramId (pad, "drive"), 0.0f);
    setParam (paramId (pad, "decay"), 1.0f);
}

// Hollow switched on wherever the lane's HOLLOW knob is above zero: what a factory kit, an .NJQ or a project
// saved before the switches existed meant by its Hollow.
void NeoBeatProcessor::hollowSwitchesFromKnobs()
{
    for (int p = 0; p < kPads; ++p) project.lanes[(size_t) p].hollowOn = getParam (paramId (p, "hollow")) > 0.0f;
}

void NeoBeatProcessor::pushTap (const float* data, int n) noexcept
{
    const auto scope = tapFifo.write (n);
    if (scope.blockSize1 > 0) std::copy (data, data + scope.blockSize1, tapBuffer.data() + scope.startIndex1);
    if (scope.blockSize2 > 0) std::copy (data + scope.blockSize1, data + scope.blockSize1 + scope.blockSize2, tapBuffer.data() + scope.startIndex2);
}

// An export has nobody listening, so it starts when every prepared sound is there. (Played live they come in one after the
// other while the set already runs, and an export runs through its first bars before the first of them is made.)
void NeoBeatProcessor::waitForSounds()
{
    soundsAwaited = true;               // once for every time the host gets ready
    const auto* mm = juce::MessageManager::getInstanceWithoutCreating(); const bool own = mm != nullptr && mm->isThisTheMessageThread();
    for (int i = 0; i < 100 && submittedHash.load() == 0; ++i) { if (own) timerCallback(); juce::Thread::sleep (5); }      // (the window's thread is the one that asks for them)
    ws->render().wait (20000);
}

void NeoBeatProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0 || buffer.getNumChannels() < 2) { midi.clear(); return; }
    if (! prepared) { midi.clear(); return; }
    if (isNonRealtime() && ! soundsAwaited) waitForSounds();
    readParameters();

    for (int s = 0; s < nb::kNumScenes; ++s)
    {
        const uint32_t v = pattern.sceneVersion[(size_t) s].load (std::memory_order_acquire);
        if (v != seenScene[(size_t) s]) { pattern.snapshotScene (s, sceneCopy[(size_t) s]); ws->setScene (s, sceneCopy[(size_t) s]); seenScene[(size_t) s] = v; }
    }
    // the other Drums layers' scenes, the same way
    for (int c = 0; c < nb::kMaxDrums - 1; ++c)
        for (int s = 0; s < nb::kNumScenes; ++s)
        {
            const uint32_t v = copyPatterns[(size_t) c].sceneVersion[(size_t) s].load (std::memory_order_acquire);
            if (v != seenCopyScene[(size_t) c][(size_t) s])
            {
                copyPatterns[(size_t) c].snapshotScene (s, *copySceneTmp);
                ws->setCopyScene (c, s, *copySceneTmp);
                seenCopyScene[(size_t) c][(size_t) s] = v;
            }
        }

    nb::Transport tr;
    tr.bpm = tempoParam->load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) tr.bpm = *b;
            if (auto q = pos->getPpqPosition(); q && std::fabs (*q) < 1.0e9) { tr.hostPpq = *q; tr.hostPlaying = pos->getIsPlaying(); tr.hostHasPpq = true; }      // (nan is not below anything)
        }
    if (! (tr.bpm > 1.0 && tr.bpm < 1000.0)) tr.bpm = 120.0;
    hostSynced.store (tr.hostPlaying);
    displayBpm.store (tr.bpm);

    nb::BlockParams bp;
    bp.mode = whole (modeParam->load());
    bp.run = (runParam->load() > 0.5f || auditionRun.load (std::memory_order_relaxed)) && ! fromTheTop.exchange (false);     // one block without it: from bar 1
    ws->jackHold.store (jackParam->load() > 0.5f, std::memory_order_relaxed);
    ws->bandsAll.store (bandsAllParam->load(), std::memory_order_relaxed);
    bp.swing = swingParam->load();
    for (int l = 0; l < nb::kLevers; ++l) bp.levers[(size_t) l] = leverParams[(size_t) l]->load();
    bp.tapPad = selectedPad.load();
    bp.scene = juce::jlimit (0, nb::kNumScenes - 1, (int) std::lround (sceneParam->load()));
    for (int p = 0; p < kPads; ++p) bp.mute[(size_t) p] = padParams[(size_t) p].mute->load() > 0.5f;

    midiIn.clear();
    for (const auto meta : midi)
    {
        if (midiIn.size() >= midiIn.capacity()) break;
        if (meta.numBytes > 3) continue;                     // a long message would ask for memory, and none of them is for NeoBeat
        const auto m = meta.getMessage();
        if (m.isNoteOn()) midiIn.push_back ({ meta.samplePosition, 0, m.getNoteNumber(), m.getFloatVelocity(), m.getChannel() });
        else if (m.isNoteOff()) midiIn.push_back ({ meta.samplePosition, 1, m.getNoteNumber(), 0.0f, m.getChannel() });
        else if (m.isAllNotesOff() || m.isAllSoundOff()) midiIn.push_back ({ meta.samplePosition, 2, 0, 0.0f });
    }
    midi.clear();
    midiOut.clear();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    if ((int) tapScratch.size() < n) return;
    ws->process (L, R, n, tr, bp, midiIn.data(), (int) midiIn.size(), midiOut, tapScratch.data());
    // A number that got lost on the way (nan) stays in every filter and echo behind it, and a track with one in it is silent
    // until it is loaded again. Nothing keeps NeoBeat from a next one, so there is a way back: this block says nothing, and
    // the window's thread starts the sound path afresh.
    float sum = 0.0f; for (int i = 0; i < n; ++i) sum += L[i] + R[i];
    if (! std::isfinite (sum)) { buffer.clear(); std::fill (tapScratch.begin(), tapScratch.begin() + n, 0.0f); soundLost.store (true); }
    if (! midiOut.empty()) midi.ensureSize (9 * midiOut.capacity());        // room for the most there can be, once, instead of growing with every busier block
    for (const auto& o : midiOut)
        midi.addEvent (o.on ? juce::MidiMessage::noteOn (juce::jlimit (1, 16, o.channel), o.note, (juce::uint8) o.velocity)
                            : juce::MidiMessage::noteOff (juce::jlimit (1, 16, o.channel), o.note), juce::jlimit (0, n - 1, o.offset));
    playStep.store (ws->playStep.load());
    playScene.store (ws->playScene.load()); queuedScene.store (ws->queuedScene.load()); playLink.store (ws->playLink.load());
    pushTap (tapScratch.data(), n);
    // how loud it is now, for the window's lights: the block's peak, falling away over a sixth of a second
    const float peak = juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n));
    const float was = outLevel.load (std::memory_order_relaxed) * std::exp (-(float) n / (float) (juce::jmax (8000.0, getSampleRate()) * 0.16));
    outLevel.store (std::isfinite (peak) ? juce::jmax (peak, was) : 0.0f, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ keeping the sound in step with the editor

void NeoBeatProcessor::publishLive()
{
    ws->publishLive (nb::buildLiveState (project));
    ws->setTabFx (project.tabFx);
    publishDrums();
    publishedVersion = projectVersion.load();
}

void NeoBeatProcessor::projectChanged()
{
    ++projectVersion;
    // the effects hear it at once (the editor's thread only: a host restoring state from another thread waits for the timer)
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating()) if (mm->isThisTheMessageThread()) publishLive();
}

std::unique_ptr<nb::RenderInputs> NeoBeatProcessor::renderInputs() const
{
    auto in = std::make_unique<nb::RenderInputs>();
    in->project = project;
    in->pads = padSettingsNow();
    for (int s = 0; s < nb::kNumScenes; ++s) pattern.snapshotScene (s, in->scenes[(size_t) s]);
    in->bpm = displayBpm.load();
    in->swing = swingParam->load();
    in->files = files;
    in->bands = bandsState;
    in->bandsAll = bandsAllParam->load();
    for (int p = 0; p < kPads; ++p) in->mute[(size_t) p] = padParams[(size_t) p].mute->load() > 0.5f;
    for (int l = 0; l < nb::kLevers; ++l) in->levers[(size_t) l] = leverParams[(size_t) l]->load();
    return in;
}

// Sounds nothing in the project names any more: what was only tried in the browser, or belonged to a preset that is gone.
// (Every sound ever heard stayed in memory until NeoBeat was closed.) An undo that needs one reads its file again; one
// that has no file here, because it came inside a preset, stays.
bool NeoBeatProcessor::canReadAgain (const std::string& name) const
{
    const juce::String s (name);
    if (s.startsWith ("njq:")) return juce::File (s.substring (4).upToLastOccurrenceOf ("#", false, false)).existsAsFile();
    if (s.startsWith ("cut:")) return juce::File (s.substring (4).fromFirstOccurrenceOf (":", false, false)).existsAsFile();
    return s.isEmpty() || juce::File (s).existsAsFile();
}
void NeoBeatProcessor::dropUnusedSounds()
{
    std::set<std::string> named (project.grid.files.begin(), project.grid.files.end());
    for (const auto& z : project.keymap.zones) named.insert (z.file);
    named.insert (project.matrix.sample.file);
    for (const auto& d : project.drums) for (const auto& l : d.pads) named.insert (l.file);
    for (const auto& s : samples) if (s != nullptr) named.insert (s->path);
    for (auto it = files.begin(); it != files.end();) if (named.count (it->first) == 0 && canReadAgain (it->first)) it = files.erase (it); else ++it;
    // One that still sounds, or that the worker still has, stays until a later round: the audio thread must never be the
    // last to let go of anything.
    std::sort (keepAlive.begin(), keepAlive.end()); keepAlive.erase (std::unique (keepAlive.begin(), keepAlive.end()), keepAlive.end());
    keepAlive.erase (std::remove_if (keepAlive.begin(), keepAlive.end(), [] (const auto& s) { return s.use_count() == 1; }), keepAlive.end());
}

void NeoBeatProcessor::timerCallback()
{
    const std::unique_lock<std::recursive_mutex> mine (turn, std::try_to_lock);
    if (! mine.owns_lock()) return;           // one of a host's threads is changing everything (onWindowThread): next time
    if (publishedVersion != projectVersion.load()) publishLive();
    if (sinceLost > 0) --sinceLost;
    if (soundLost.load() && prepared && sinceLost == 0)
    {   // see processBlock. Once a second at the most, should the cause still be there.
        sinceLost = 33;
        suspendProcessing (true); prepareToPlay (sampleRate, maxBlock); soundLost.store (false); suspendProcessing (false);
    }
    if (++sinceTidy >= 200) { sinceTidy = 0; if (! browsing) dropUnusedSounds(); }        // every six seconds
    // IDM Jack: a pass has ended (released, and any recovery run out) - get the next one ready
    {
        const int st = jackState();
        if (jackSeenState != 0 && st == 0 && ! jackHeldParam()) jackNextPass();
        jackSeenState = st;
    }
    // a new instance (no saved state came from the host) opens with the default sequence, if one was chosen
    if (! startupDone && ++ticks > 12)
    {
        startupDone = true;
        if (! stateRestored.load())
        {
            const auto st = shared::Settings::load();
            const juce::File f (st.startupNjq);
            juce::String err;
            if (st.startupNjq.isNotEmpty() && f.existsAsFile()) loadNjq (f, err);      // the default preset: no start screen
        }
        undoCommit (0);
        for (auto& h : history) { h.undo.clear(); h.redo.clear(); }
    }
    if (! prepared) return;
    // what the prepared sound depends on: lanes, scenes, tempo, swing, the project, the files
    nb::Hasher h;
    for (int p = 0; p < kPads; ++p)
    {
        const auto& pp = padParams[(size_t) p];
        for (auto* a : { pp.sound, pp.tune, pp.decay, pp.tone, pp.drive, pp.hollow, pp.evolve, pp.choke, pp.width }) h.f (a->load());
        h.i (useSample[(size_t) p].load()).u (nb::SampleData::of (samples[(size_t) p]));
    }
    h.u (pattern.version.load()).d (std::round (displayBpm.load() * 10.0)).f (swingParam->load()).u (projectVersion.load()).i ((int64_t) files.size());
    if (h.h == submittedHash) return;
    const juce::uint32 now = juce::Time::getMillisecondCounter();
    if (now - lastSubmit < 60) return;        // no waiting for the hand to stop: at most this often
    ws->render().submit (renderInputs());
    submittedHash = h.h; lastSubmit = now;
}

// ------------------------------------------------------------------ editor actions

void NeoBeatProcessor::setParam (const juce::String& id, float value)
{
    if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}
float NeoBeatProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void NeoBeatProcessor::setScene (int s)
{
    s = juce::jlimit (0, nb::kNumScenes - 1, s);
    pattern.edit.store (s);
    setParam ("scene", (float) s);
}
void NeoBeatProcessor::copyScene (int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= nb::kNumScenes || to >= nb::kNumScenes) return;
    auto p = std::make_unique<nb::Pattern>(); pattern.snapshotScene (from, *p); pattern.loadScene (to, *p);
    // its nodes come along
    auto& cells = project.matrix.oneShot.cells;
    cells.erase (std::remove_if (cells.begin(), cells.end(), [to] (const nb::OneShotCell& c) { return c.scene == to; }), cells.end());
    const size_t n = cells.size();
    for (size_t i = 0; i < n; ++i) if (cells[i].scene == from) { auto c = cells[i]; c.scene = to; cells.push_back (c); }
    projectChanged();
}
void NeoBeatProcessor::clearScene (int s)
{
    if (s < 0 || s >= nb::kNumScenes) return;
    auto p = std::make_unique<nb::Pattern>(); p->length = pattern.lengthOf (s); pattern.loadScene (s, *p);
    auto& cells = project.matrix.oneShot.cells;
    cells.erase (std::remove_if (cells.begin(), cells.end(), [s] (const nb::OneShotCell& c) { return c.scene == s; }), cells.end());
    projectChanged();
}

void NeoBeatProcessor::loadPreset (int index, bool quiet)
{
    if (index < 0 || index >= nb::numPatterns()) return;
    if ((project.inUse & 1) == 0) { project.inUse |= 1; projectChanged(); }      // a pattern brings the Drums layer
    const auto p = nb::patternPreset (index);
    pattern.load (p.pattern);
    setQuietly ("swing", p.swing, quiet ? Apply::Audition : Apply::Preset);
    setQuietly ("tempo", p.tempo, quiet ? Apply::Audition : Apply::Preset);
    currentPreset.store (index);
    presetName.clear();          // the console shows the stock pattern
}

void NeoBeatProcessor::loadKit (int index, bool quiet)
{
    if (index < 0 || index >= (int) nb::kits().size()) return;
    if ((project.inUse & 1) == 0) { project.inUse |= 1; projectChanged(); }
    const auto& lib = ws->kit().lib();
    const auto how = quiet ? Apply::Audition : Apply::Preset;
    auto set = [this, how] (const juce::String& id, float v) { setQuietly (id, v, how); };
    for (int p = 0; p < kPads; ++p)
    {
        const auto ps = nb::kitPadSettings (lib, index, p);
        set (paramId (p, "sound"), (float) ps.sound);
        set (paramId (p, "tune"), ps.tune); set (paramId (p, "decay"), ps.decay); set (paramId (p, "tone"), ps.tone);
        set (paramId (p, "drive"), ps.drive); set (paramId (p, "hollow"), ps.hollow); set (paramId (p, "evolve"), ps.evolve);
        set (paramId (p, "pan"), ps.pan); set (paramId (p, "level"), ps.levelDb); set (paramId (p, "choke"), (float) ps.choke);
        set (paramId (p, "width"), 1.0f);
        clearSample (p);
        laneEffectsOff (p);
        project.lanes[(size_t) p].hollowOn = ps.hollow > 0.0f;     // the kit keeps the Hollow it was saved with
        spaceWithSound (project.lanes[(size_t) p], ps.sound, -1);
    }
    currentKit.store (index);
    projectChanged();
}

std::shared_ptr<const nb::SampleData> NeoBeatProcessor::loadFile (const juce::File& file)
{
    const std::string key = file.getFullPathName().toStdString();
    const auto written = file.getLastModificationTime().toMilliseconds();
    // the one already here, unless its file has been written again since (a new bounce under the same name)
    if (auto it = files.find (key); it != files.end() && it->second != nullptr && (it->second->written == 0 || written == 0 || it->second->written == written)) return it->second;
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0) return nullptr;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    juce::AudioBuffer<float> b ((int) std::max (1u, reader->numChannels), len);
    reader->read (&b, 0, len, 0, true, true);
    auto data = std::make_shared<nb::SampleData>();
    data->sampleRate = (float) reader->sampleRate;
    data->path = key; data->written = written;
    data->left.assign (b.getReadPointer (0), b.getReadPointer (0) + len);
    const float* right = b.getNumChannels() > 1 ? b.getReadPointer (1) : b.getReadPointer (0);
    data->right.assign (right, right + len);
    for (auto* ch : { &data->left, &data->right }) for (auto& x : *ch) if (! std::isfinite (x)) x = 0.0f;
    std::shared_ptr<const nb::SampleData> ptr = data;
    files[key] = ptr;
    keepAlive.push_back (ptr);
    return ptr;
}

int NeoBeatProcessor::loadGridFolder (const juce::File& folder)
{
    if (! folder.isDirectory()) return 0;
    auto found = folder.findChildFiles (juce::File::findFiles, false, kSoundFiles);
    found.sort();
    std::vector<std::string> paths;
    for (const auto& f : found)
    {
        if ((int) paths.size() >= nb::GridPattern::kSize) break;
        if (loadFile (f)) paths.push_back (f.getFullPathName().toStdString());
    }
    if (paths.empty()) return 0;
    project.grid.folder = folder.getFullPathName().toStdString();
    project.grid.files = paths;
    project.grid.useKit = false;
    projectChanged();
    return (int) paths.size();
}

// Sounds of its own for some of Layermax's rows. The others go on playing what they played: an empty name in the list is
// the lane's sound, and a short list goes round, so it is written out before a row beyond it changes.
static std::vector<std::string> everyRow (const nb::GridState& g)
{
    std::vector<std::string> rows; if (! g.useKit) rows = g.files;
    if (rows.empty()) rows.assign ((size_t) nb::kNumPads, {});
    for (const size_t n = rows.size(); rows.size() < (size_t) nb::GridPattern::kSize;) rows.push_back (std::string (rows[rows.size() - n]));
    return rows;
}
void NeoBeatProcessor::rowBackToLane (int row)
{
    if (row < 0 || row >= nb::GridPattern::kSize) return;
    auto rows = everyRow (project.grid); rows[(size_t) row].clear();
    project.grid.files = std::move (rows); project.grid.folder.clear(); projectChanged();
}
int NeoBeatProcessor::addGridSounds (const juce::Array<juce::File>& sounds, int row)
{
    auto& g = project.grid; auto rows = everyRow (g); int taken = 0;
    for (const auto& f : sounds)
    {
        const int at = std::max (0, row) + taken; if (at >= nb::GridPattern::kSize) break;
        if (loadFile (f) != nullptr) { rows[(size_t) at] = f.getFullPathName().toStdString(); ++taken; }
    }
    if (taken == 0) return 0;
    g.files = rows; g.useKit = false; g.folder.clear();
    projectChanged();
    return taken;
}
juce::Array<juce::File> NeoBeatProcessor::soundsIn (const juce::StringArray& dropped)
{
    juce::Array<juce::File> all;
    for (const auto& d : dropped)
    {
        const juce::File f (d);
        if (! f.isDirectory()) { all.add (f); continue; }
        auto in = f.findChildFiles (juce::File::findFiles, false, kSoundFiles); in.sort(); all.addArray (in);
    }
    return all;
}

void NeoBeatProcessor::publishSamples() { auto s = std::make_unique<LaneSamples>(); s->lane = samples; liveSamples.publish (std::move (s)); }

void NeoBeatProcessor::setPadSample (int pad, std::shared_ptr<const nb::SampleData> ptr)
{
    if (pad < 0 || pad >= kPads) return;
    if (! ptr) { clearSample (pad); return; }
    double sum = 0.0; int last = 1;
    const int len = (int) ptr->left.size();
    for (int i = 0; i < len; ++i)
    {
        sum += 0.5 * ((double) ptr->left[(size_t) i] * ptr->left[(size_t) i] + (double) ptr->right[(size_t) i] * ptr->right[(size_t) i]);
        if (std::fabs (ptr->left[(size_t) i]) > 1.0e-4f) last = i + 1;
    }
    sampleRms[(size_t) pad].store ((float) std::sqrt (sum / std::max (last, 1)));
    samples[(size_t) pad] = ptr; notFound[(size_t) pad].clear();
    publishSamples();
    useSample[(size_t) pad].store (true);
    projectChanged();
}

juce::String NeoBeatProcessor::laneSound (int pad) const
{
    if (pad < 0 || pad >= kPads) return {};
    return useSample[(size_t) pad].load() && samples[(size_t) pad] != nullptr ? juce::String (samples[(size_t) pad]->path) : notFound[(size_t) pad];
}
// A drive that is not plugged in, or a folder that has moved, must not cost a set its sounds: the lane plays its stock
// sound meanwhile, and the name stays, to be saved again and found again.
void NeoBeatProcessor::setLaneSound (int pad, juce::String name)
{
    if (auto ptr = resolveSample (name)) { setPadSample (pad, ptr); return; }
    clearSample (pad); notFound[(size_t) pad] = std::move (name);
}
void NeoBeatProcessor::lookForMissing()
{
    const auto had = files.size(); reloadProjectFiles();
    for (int p = 0; p < kPads; ++p) if (notFound[(size_t) p].isNotEmpty() && canReadAgain (notFound[(size_t) p].toStdString())) setLaneSound (p, notFound[(size_t) p]);
    if (files.size() != had) projectChanged();
}

bool NeoBeatProcessor::loadSample (int pad, const juce::File& file)
{
    auto ptr = loadFile (file);
    if (! ptr) return false;
    sampleLaneNeutral (pad);               // a dropped sample plays as it is (fix N1)
    setPadSample (pad, ptr);
    return true;
}

void NeoBeatProcessor::clearSample (int pad)
{
    if (useSample[(size_t) pad].exchange (false)) spaceWithSound (project.lanes[(size_t) pad], whole (getParam (paramId (pad, "sound"))), -1);     // back to the library sound, with its room
    samples[(size_t) pad].reset(); notFound[(size_t) pad].clear();
    publishSamples();
    projectChanged();
}

// a sample by what the state calls it: a file's path, or "njq:<file>#<lane>" for a sound inside a .NJQ
std::shared_ptr<const nb::SampleData> NeoBeatProcessor::resolveSample (const juce::String& key)
{
    if (key.isEmpty()) return nullptr;
    if (auto it = files.find (key.toStdString()); it != files.end()) return it->second;
    if (key.startsWith ("njq:"))
    {
        const auto path = key.substring (4).upToLastOccurrenceOf ("#", false, false);
        const int lane = key.fromLastOccurrenceOf ("#", false, false).getIntValue();
        njq::Kit kit; juce::String err;
        if (lane < 0 || lane >= kPads || ! njq::load (juce::File (path), kit, err)) return nullptr;
        // every lane of that file, while it is open
        for (int i = 0; i < kPads; ++i)
        {
            auto& ln = kit.lanes[(size_t) i];
            if (! ln.hasSample || ln.l.empty()) continue;
            auto d = std::make_shared<nb::SampleData>();
            d->sampleRate = (float) ln.sampleRate; d->left = std::move (ln.l); d->right = std::move (ln.r);
            d->path = ("njq:" + path + "#" + juce::String (i)).toStdString();
            std::shared_ptr<const nb::SampleData> p = d;
            files[d->path] = p; keepAlive.push_back (p);
        }
        if (auto it = files.find (key.toStdString()); it != files.end()) return it->second;
        return nullptr;
    }
    if (key.startsWith ("cut:"))
    {   // "cut:<from>-<to>:<file>", in samples: a hit Preset Design cut out of a long recording
        const auto rest = key.substring (4), range = rest.upToFirstOccurrenceOf (":", false, false);
        auto whole = cutFrom (loadFile (juce::File (rest.fromFirstOccurrenceOf (":", false, false))), range.upToFirstOccurrenceOf ("-", false, false).getLargeIntValue(),
                              range.fromFirstOccurrenceOf ("-", false, false).getLargeIntValue(), key.toStdString());
        if (whole != nullptr) { files[key.toStdString()] = whole; keepAlive.push_back (whole); }
        return whole;
    }
    if (const juce::File f (key); f.existsAsFile()) return loadFile (f);
    // Not where it was. The preset this came from carries every sound it plays, so look in there, once.
    if (searchedPreset != currentNjq) { searchedPreset = currentNjq; takeSoundsOf (juce::File (currentNjq)); if (auto it = files.find (key.toStdString()); it != files.end()) return it->second; }
    return nullptr;
}

// A stretch of a sound as a sound of its own, faded over its last 12 ms where it was cut off.
std::shared_ptr<const nb::SampleData> NeoBeatProcessor::cutFrom (std::shared_ptr<const nb::SampleData> whole, juce::int64 from, juce::int64 to, const std::string& key)
{
    if (whole == nullptr) return nullptr;
    const auto n = (juce::int64) whole->left.size();
    from = juce::jlimit ((juce::int64) 0, n, from); to = juce::jlimit (from, n, to);
    if (to - from < 32) return nullptr;
    auto d = std::make_shared<nb::SampleData>();
    d->sampleRate = whole->sampleRate; d->path = key;
    d->left.assign (whole->left.begin() + from, whole->left.begin() + to);
    d->right.assign (whole->right.begin() + from, whole->right.begin() + to);
    const size_t len = d->left.size(), fade = std::min (len / 2, (size_t) (0.012f * d->sampleRate));
    if (to < n) for (size_t i = 0; i < fade; ++i) { const float g = (float) (i + 1) / (float) fade; d->left[len - 1 - i] *= g; d->right[len - 1 - i] *= g; }
    return d;
}

juce::String NeoBeatProcessor::padName (int pad) const
{
    if (const auto s = laneSound (pad); s.isNotEmpty()) return juce::File (s).getFileNameWithoutExtension() + (samples[(size_t) pad] == nullptr ? " (not found)" : "");
    const int si = juce::jlimit (0, (int) ws->kit().lib().sounds.size() - 1, whole (padParams[(size_t) pad].sound->load()));
    return ws->kit().lib().sounds[(size_t) si].name;
}

juce::String NeoBeatProcessor::padGroup (int pad) const
{
    if (useSample[(size_t) pad].load()) return "Sample";
    const int si = juce::jlimit (0, (int) ws->kit().lib().sounds.size() - 1, whole (padParams[(size_t) pad].sound->load()));
    return ws->kit().lib().sounds[(size_t) si].group;
}

// the level a sample is played against (the voice's loudness match), as setPadSample measures it
float NeoBeatProcessor::rmsOf (const nb::SampleData& d)
{
    double sum = 0.0; int last = 1;
    for (size_t i = 0; i < d.left.size(); ++i)
    {
        sum += 0.5 * ((double) d.left[i] * d.left[i] + (double) d.right[i] * d.right[i]);
        if (std::fabs (d.left[i]) > 1.0e-4f) last = (int) i + 1;
    }
    return (float) std::sqrt (sum / std::max (last, 1));
}

// ------------------------------------------------------------------ the Drums layers after the first (step 4)

namespace
{
nb::DrumsLane laneFromKit (const nb::PadSettings& ps)
{
    nb::DrumsLane l;
    l.sound = ps.sound; l.tune = ps.tune; l.decay = ps.decay; l.tone = ps.tone; l.drive = ps.drive; l.hollow = ps.hollow;
    l.evolve = ps.evolve; l.pan = ps.pan; l.levelDb = ps.levelDb; l.choke = ps.choke; l.width = 1.0f;
    return l;
}
// a copy's lane knob by the name the first layer's Ableton parameter has (paramId)
float* laneField (nb::DrumsLane& l, const juce::String& n)
{
    if (n == "tune") return &l.tune;     if (n == "decay") return &l.decay;   if (n == "tone") return &l.tone;
    if (n == "drive") return &l.drive;   if (n == "hollow") return &l.hollow; if (n == "evolve") return &l.evolve;
    if (n == "pan") return &l.pan;       if (n == "level") return &l.levelDb; if (n == "width") return &l.width;
    return nullptr;
}
}

float NeoBeatProcessor::laneValue (int drums, int pad, const char* name) const
{
    if (drums <= 0 || drums > (int) project.drums.size() || pad < 0 || pad >= kPads) return getParam (paramId (juce::jlimit (0, kPads - 1, pad), name));
    auto l = project.drums[(size_t) drums - 1].pads[(size_t) pad];
    const juce::String n (name);
    if (n == "sound") return (float) l.sound;
    if (n == "choke") return (float) l.choke;
    if (n == "mute") return l.mute ? 1.0f : 0.0f;
    if (auto* f = laneField (l, n)) return *f;
    return 0.0f;                                   // BANDS and the rest stay with the first Drums layer
}

void NeoBeatProcessor::setLaneValue (int drums, int pad, const char* name, float value)
{
    if (drums <= 0 || drums > (int) project.drums.size())
    {
        const bool sound = juce::String (name) == "sound" && pad >= 0 && pad < kPads; const int was = sound ? whole (getParam (paramId (pad, name))) : -1;
        setParam (paramId (pad, name), value);
        if (sound) { spaceWithSound (project.lanes[(size_t) pad], (int) std::lround (value), was); projectChanged(); }
        return;
    }
    if (pad < 0 || pad >= kPads) return;
    auto& l = project.drums[(size_t) drums - 1].pads[(size_t) pad];
    const juce::String n (name);
    if (n == "sound") { const int was = l.sound; l.sound = juce::jlimit (0, (int) ws->kit().lib().sounds.size() - 1, (int) std::lround (value)); l.file.clear(); spaceWithSound (project.drums[(size_t) drums - 1].lanes[(size_t) pad], l.sound, was); }
    else if (n == "choke") l.choke = juce::jlimit (0, 4, (int) std::lround (value));
    else if (n == "mute") l.mute = value > 0.5f;
    else if (auto* f = laneField (l, n)) *f = value;
    else return;
    projectChanged();
}

int NeoBeatProcessor::addDrumsLayer()
{
    if ((int) project.drums.size() >= nb::kMaxDrums - 1) return -1;
    const int d = (int) project.drums.size() + 1;
    nb::DrumsCopy c;
    c.name = "Drums " + std::to_string (d + 1);                // its card's name: "Drums 2" for the second
    project.drums.push_back (c);
    project.layerMix[(size_t) nb::drumsLayer (d)] = nb::LayerMix();
    project.tabFx[(size_t) nb::drumsLayer (d)] = {};
    // a blank start: the stock kit, four empty scenes of two bars
    nb::Pattern empty; empty.length = 32;
    for (int s = 0; s < nb::kNumScenes; ++s) copyPatterns[(size_t) d - 1].loadScene (s, empty);
    copyPatterns[(size_t) d - 1].edit.store (0);
    loadKitInto (d, nb::kStartKit);
    return d;
}

void NeoBeatProcessor::shiftLayerMix (int from, int to, int count)
{
    for (int i = 0; i < count; ++i) project.layerMix[(size_t) (to + i)] = project.layerMix[(size_t) (from + i)];
}

void NeoBeatProcessor::removeDrumsLayer (int drums)
{
    if (drums <= 0 || drums > (int) project.drums.size()) return;
    const int n = (int) project.drums.size(); const auto one = std::make_unique<nb::Pattern>();
    // the layers after it move up one: their settings, their level and ranges, their scenes
    for (int d = drums; d < n; ++d)
    {
        project.layerMix[(size_t) nb::drumsLayer (d)] = project.layerMix[(size_t) nb::drumsLayer (d + 1)];
        project.tabFx[(size_t) nb::drumsLayer (d)] = project.tabFx[(size_t) nb::drumsLayer (d + 1)];
        for (int s = 0; s < nb::kNumScenes; ++s) { copyPatterns[(size_t) d].snapshotScene (s, *one); copyPatterns[(size_t) d - 1].loadScene (s, *one); }
        copyPatterns[(size_t) d - 1].edit.store (copyPatterns[(size_t) d].edit.load());
    }
    project.layerMix[(size_t) nb::drumsLayer (n)] = nb::LayerMix();
    project.tabFx[(size_t) nb::drumsLayer (n)] = {};
    project.drums.erase (project.drums.begin() + (drums - 1));
    for (size_t i = 0; i < project.drums.size(); ++i) project.drums[i].name = "Drums " + std::to_string (i + 2);
    // the later layers' lanes keep their places on the stage; the removed layer's last place is as new
    {
        auto& pl = project.stereo.places;
        const auto fresh = nb::StereoSettings::defaultPlaces();
        for (int d = drums; d < nb::kMaxDrums; ++d)
            for (int p = 0; p < kPads; ++p)
                pl[(size_t) nb::stageNodeOfLane (d, p)] = d + 1 < nb::kMaxDrums ? pl[(size_t) nb::stageNodeOfLane (d + 1, p)]
                                                                               : fresh[(size_t) nb::stageNodeOfLane (d, p)];
    }
    // its zones in the key map go with it; those that play a later layer's sequence follow it up
    {
        auto& zs = project.keymap.zones;
        zs.erase (std::remove_if (zs.begin(), zs.end(), [drums] (const nb::Zone& z) { return z.src == nb::ZoneSource::Sequence && z.index == drums; }), zs.end());
        const auto called = [] (int n) { return "Drums " + std::to_string (n) + " sequence"; };          // the name such a zone is given
        for (auto& z : zs) if (z.src == nb::ZoneSource::Sequence && z.index > drums) { if (z.name == called (z.index + 1)) z.name = called (z.index); --z.index; }
    }
    // a lever put on a lane of the removed layer comes off; one on a later layer follows it up
    const int removed = drums + 1;      // its number as shown: Drums 2 to 4
    for (auto& lv : project.levers)
    {
        auto& ts = lv.targets;
        for (size_t i = 0; i < ts.size(); )
        {
            const int c = nb::copyOfDest (ts[i].dest);
            if (c < 0) { ++i; continue; }
            const int num = c + 2;
            if (num == removed) { ts.erase (ts.begin() + (long) i); continue; }
            if (num > removed) ts[i].dest = "drums" + std::to_string (num - 1) + ts[i].dest.substr (ts[i].dest.find ('/'));
            ++i;
        }
    }
    projectChanged();
}

void NeoBeatProcessor::loadKitInto (int drums, int kit)
{
    if (drums <= 0 || drums > (int) project.drums.size()) { loadKit (kit); return; }
    if (kit < 0 || kit >= (int) nb::kits().size()) return;
    auto& c = project.drums[(size_t) drums - 1];
    const auto& lib = ws->kit().lib();
    for (int p = 0; p < kPads; ++p)
    {
        const bool mute = c.pads[(size_t) p].mute;
        c.pads[(size_t) p] = laneFromKit (nb::kitPadSettings (lib, kit, p));
        c.pads[(size_t) p].mute = mute;
        c.lanes[(size_t) p] = nb::LaneTone();
        c.lanes[(size_t) p].hollowOn = c.pads[(size_t) p].hollow > 0.0f;     // the kit keeps the Hollow it was saved with
        spaceWithSound (c.lanes[(size_t) p], c.pads[(size_t) p].sound, -1);
    }
    c.kit = kit;
    projectChanged();
}

void NeoBeatProcessor::loadPresetInto (int drums, int index)
{
    if (drums <= 0 || drums > (int) project.drums.size()) { loadPreset (index); return; }
    if (index < 0 || index >= nb::numPatterns()) return;
    patternOf (drums).load (nb::patternPreset (index).pattern);      // the tempo and swing stay the first layer's
    project.drums[(size_t) drums - 1].preset = index;
}

bool NeoBeatProcessor::loadSampleInto (int drums, int pad, const juce::File& file)
{
    if (drums <= 0 || drums > (int) project.drums.size()) return loadSample (pad, file);
    if (pad < 0 || pad >= kPads || ! loadFile (file)) return false;
    auto& c = project.drums[(size_t) drums - 1];
    auto& l = c.pads[(size_t) pad];
    l.file = file.getFullPathName().toStdString();
    l.tone = 0.0f; l.drive = 0.0f; l.decay = 1.0f;                 // a dropped sample plays as it is (fix N1)
    c.lanes[(size_t) pad] = nb::LaneTone();
    projectChanged();
    return true;
}

void NeoBeatProcessor::auditionLane (int drums, int pad, float velocity) noexcept
{
    if (drums <= 0 || drums > (int) project.drums.size()) { audition (pad, velocity); return; }
    ws->auditionCopy (drums - 1, pad, velocity);
}

juce::String NeoBeatProcessor::laneName (int drums, int pad) const
{
    if (drums <= 0 || drums > (int) project.drums.size() || pad < 0 || pad >= kPads) return padName (juce::jlimit (0, kPads - 1, pad));
    const auto& l = project.drums[(size_t) drums - 1].pads[(size_t) pad];
    if (! l.file.empty()) return juce::File (l.file).getFileNameWithoutExtension() + (files.count (l.file) == 0 ? " (not found)" : "");
    const auto& lib = ws->kit().lib();
    return lib.sounds[(size_t) juce::jlimit (0, (int) lib.sounds.size() - 1, l.sound)].name;
}

uint32_t NeoBeatProcessor::hitCountOf (int drums, int pad) const noexcept
{
    if (pad < 0 || pad >= kPads) return 0;
    if (drums <= 0) return hitCount (pad);
    if (auto* e = ws->copyKit (drums - 1)) return e->hitCounter[(size_t) pad].load (std::memory_order_relaxed);
    return 0;
}

int NeoBeatProcessor::addSamplerLayer()
{
    if (project.samplers >= nb::kMaxSamplers) return -1;
    const int s = std::max (1, project.samplers);
    project.samplers = s + 1;
    project.layerMix[(size_t) nb::samplerLayer (s)] = nb::LayerMix();
    project.tabFx[(size_t) nb::samplerLayer (s)] = {};
    projectChanged();
    return s;
}

void NeoBeatProcessor::removeSamplerLayer (int sampler)
{
    if (sampler <= 0 || sampler >= project.samplers) return;
    auto& zones = project.keymap.zones;
    zones.erase (std::remove_if (zones.begin(), zones.end(), [&] (const nb::Zone& z)
        { return (z.src == nb::ZoneSource::Sample || z.src == nb::ZoneSource::Kit) && z.sampler == sampler; }), zones.end());
    for (auto& z : zones) if (z.sampler > sampler) --z.sampler;
    for (int k = sampler; k < project.samplers - 1; ++k)
    {
        project.layerMix[(size_t) nb::samplerLayer (k)] = project.layerMix[(size_t) nb::samplerLayer (k + 1)];
        project.tabFx[(size_t) nb::samplerLayer (k)] = project.tabFx[(size_t) nb::samplerLayer (k + 1)];
    }
    project.layerMix[(size_t) nb::samplerLayer (project.samplers - 1)] = nb::LayerMix();
    project.tabFx[(size_t) nb::samplerLayer (project.samplers - 1)] = {};
    // and their places on the stage
    for (int k = sampler; k < project.samplers - 1; ++k)
        project.stereo.places[(size_t) (nb::kStageSampler + k)] = project.stereo.places[(size_t) (nb::kStageSampler + k + 1)];
    project.stereo.places[(size_t) (nb::kStageSampler + project.samplers - 1)] = nb::StagePlace();
    --project.samplers;
    projectChanged();
}

// The copies' scenes, beside the project: under DRUMSSCENES, a COPY per Drums layer after the first
void NeoBeatProcessor::writeCopyScenes (juce::XmlElement& root)
{
    auto* ds = root.createNewChildElement ("DRUMSSCENES"); const auto one = std::make_unique<nb::Pattern>();
    for (int c = 0; c < (int) project.drums.size() && c < nb::kMaxDrums - 1; ++c)
    {
        auto& store = copyPatterns[(size_t) c];
        auto* ce = ds->createNewChildElement ("COPY");
        ce->setAttribute ("index", c); ce->setAttribute ("edit", store.scene());
        for (int s = 0; s < nb::kNumScenes; ++s)
        {
            store.snapshotScene (s, *one);
            auto* se = ce->createNewChildElement ("SCENE"); se->setAttribute ("index", s);
            io::writePattern (*se, *one);
        }
    }
}
void NeoBeatProcessor::readCopyScenes (const juce::XmlElement& root)
{
    const auto one = std::make_unique<nb::Pattern>(); one->length = 32;
    for (int c = 0; c < nb::kMaxDrums - 1; ++c)
        for (int s = 0; s < nb::kNumScenes; ++s) copyPatterns[(size_t) c].loadScene (s, *one);
    if (auto* ds = root.getChildByName ("DRUMSSCENES"))
        for (auto* ce : ds->getChildWithTagNameIterator ("COPY"))
        {
            const int c = ce->getIntAttribute ("index", -1);
            if (c < 0 || c >= nb::kMaxDrums - 1) continue;
            for (auto* se : ce->getChildWithTagNameIterator ("SCENE"))
            {
                const int s = se->getIntAttribute ("index", -1);
                if (s < 0 || s >= nb::kNumScenes) continue;
                *one = nb::Pattern(); io::readPattern (*se, *one);
                copyPatterns[(size_t) c].loadScene (s, *one);
            }
            copyPatterns[(size_t) c].edit.store (juce::jlimit (0, nb::kNumScenes - 1, ce->getIntAttribute ("edit", 0)));
        }
}

// What the copies play with, for the audio thread: their lanes as the engine takes them, samples included
void NeoBeatProcessor::publishDrums()
{
    for (size_t i = 0; i < project.drums.size() && i < (size_t) nb::kMaxDrums - 1; ++i) ws->ensureCopy ((int) i);      // ready before it is published as on
    ws->publishDrums (drumsNow());
}

std::unique_ptr<nb::DrumsLiveState> NeoBeatProcessor::drumsNow()
{
    auto d = std::make_unique<nb::DrumsLiveState>();
    for (size_t i = 0; i < project.drums.size() && i < d->copies.size(); ++i)
    {
        const auto& c = project.drums[i];
        auto& o = d->copies[i];
        o.on = true; o.lanes = c.lanes; o.song = c.song; o.scene = c.scene; o.mode = c.mode; o.keys = c.keys;
        for (int p = 0; p < kPads; ++p)
        {
            o.pads[(size_t) p] = copySettings (c, p);
            o.mute[(size_t) p] = c.pads[(size_t) p].mute;
        }
    }
    d->first = project.keys;
    d->grid = project.gridKeys;
    for (const auto& z : project.keymap.zones)
        if (z.src == nb::ZoneSource::Sequence && d->numSeqZones < (int) d->seqZones.size())
            d->seqZones[(size_t) d->numSeqZones++] = { z.index, z.loKey, z.hiKey, z.root };
        else if (z.src == nb::ZoneSource::GridPattern && d->numGridZones < (int) d->gridZones.size())
            d->gridZones[(size_t) d->numGridZones++] = { z.index, z.loKey, z.hiKey, z.loVel, z.hiVel };
        else if ((z.src == nb::ZoneSource::Scene || z.src == nb::ZoneSource::Jack) && d->numSwitchZones < (int) d->switchZones.size())
            d->switchZones[(size_t) d->numSwitchZones++] = { z.src == nb::ZoneSource::Jack ? -1 : juce::jlimit (0, nb::kNumScenes - 1, z.index), z.loKey, z.hiKey };
    return d;
}

void NeoBeatProcessor::reloadProjectFiles()
{
    for (const auto& f : project.grid.files) resolveSample (f);
    for (const auto& z : project.keymap.zones) resolveSample (z.file);
    resolveSample (project.matrix.sample.file);
    for (const auto& d : project.drums) for (const auto& l : d.pads) resolveSample (l.file);
}

// ------------------------------------------------------------------ undo

namespace
{
juce::MemoryBlock blockOf (const juce::String& s) { return juce::MemoryBlock (s.toRawUTF8(), s.getNumBytesAsUTF8()); }
juce::String textOf (const juce::MemoryBlock& b) { return juce::String::fromUTF8 ((const char*) b.getData(), (int) b.getSize()); }
juce::String sectionLabel (const juce::String& name)
{
    if (name.startsWith ("scene")) return "steps";
    if (name == "pads" || name == "samples") return "sound";
    if (name == "global") return "tempo and swing";
    if (name == "padfx") return "inserts";
    if (name == "windows") return "windows";
    if (name == "keymap") return "key map";
    if (name == "matrix") return "Matrixxxer";
    if (name == "mod") return "modulation";
    if (name == "midi") return "MIDI";
    if (name == "song") return "chain";
    if (name == "tone") return "tone";
    if (name == "layers") return "layers";
    if (name == "drums") return "Drums layers";
    if (name == "levers") return "levers";
    if (name == "stereo") return "Stereoroom";
    if (name == "tabfx") return "effect chains";
    return "Layermax";
}
}

NeoBeatProcessor::Sections NeoBeatProcessor::captureSections()
{
    Sections s;
    for (int sc = 0; sc < nb::kNumScenes; ++sc)
    {
        juce::MemoryOutputStream o;
        o.writeInt (pattern.lengthOf (sc));
        for (int t = 0; t < nb::Pattern::kTracks; ++t)
            for (int st = 0; st < nb::Pattern::kMaxSteps; ++st)
            {
                const uint32_t v = pattern.cells[PatternStore::at (sc, t, st)].load (std::memory_order_relaxed);
                if ((v & 0xff) != 0) { o.writeShort ((short) t); o.writeShort ((short) st); o.writeInt ((int) v); }
            }
        s["scene" + juce::String (sc)] = o.getMemoryBlock();
    }
    {
        juce::String t;
        for (int p = 0; p < kPads; ++p)
            for (const char* n : { "sound", "tune", "decay", "tone", "drive", "hollow", "evolve", "pan", "level", "choke", "mute", "width" })
                t << paramId (p, n) << "=" << juce::String (getParam (paramId (p, n)), 4) << "\n";
        s["pads"] = blockOf (t);
        juce::String sm;
        for (int p = 0; p < kPads; ++p) sm << laneSound (p) << "\n";
        s["samples"] = blockOf (sm);
        s["global"] = blockOf ("swing=" + juce::String (swingParam->load(), 4) + "\ntempo=" + juce::String (tempoParam->load(), 2) + "\nmaster=" + juce::String (masterParam->load(), 2) + "\n");
    }
    auto child = [&] (const char* name, const std::function<void (juce::XmlElement&)>& write)
    {
        juce::XmlElement root ("PROJECT");
        write (root);
        s[name] = blockOf (root.toString (juce::XmlElement::TextFormat().singleLine()));
    };
    child ("padfx", [&] (juce::XmlElement& r) { io::writePadFx (r, project); });
    child ("windows", [&] (juce::XmlElement& r) { io::writeWindows (r, project); });
    child ("keymap", [&] (juce::XmlElement& r) { io::writeKeyMap (*r.createNewChildElement ("KEYMAP"), project.keymap); });
    child ("matrix", [&] (juce::XmlElement& r) { io::writeMatrix (r, project); });
    child ("mod", [&] (juce::XmlElement& r) { r.setAttribute ("glue", (double) project.glue); io::writeMod (*r.createNewChildElement ("MOD"), project.mod); });
    child ("midi", [&] (juce::XmlElement& r) { io::writeMidi (*r.createNewChildElement ("MIDI"), project.midi); });
    child ("tone", [&] (juce::XmlElement& r) { io::writeChain (r, project); io::writeLanes (r, project); });
    child ("layers", [&] (juce::XmlElement& r) { io::writeLayerMix (r, project); });
    child ("drums", [&] (juce::XmlElement& r) { io::writeDrumsLayers (r, project); writeCopyScenes (r); });
    child ("levers", [&] (juce::XmlElement& r) { io::writeLevers (r, project); });
    child ("stereo", [&] (juce::XmlElement& r) { io::writeStereo (r, project); });
    child ("tabfx", [&] (juce::XmlElement& r) { io::writeTabFx (r, project); });
    child ("song", [&] (juce::XmlElement& r) { io::writeSong (*r.createNewChildElement ("SONG"), project.song); });
    child ("layermax", [&] (juce::XmlElement& r) { io::writeGrid (*r.createNewChildElement ("GRID"), project.grid, false); });
    for (int i = 0; i < (int) project.grid.patterns.size(); ++i)
    {
        const auto& g = project.grid.patterns[(size_t) i];
        juce::MemoryOutputStream o;
        o.writeInt (g.length); o.writeInt (g.rate); o.writeFloat (g.swing);
        // mostly empty: runs of equal cells
        for (size_t k = 0; k < g.cells.size();)
        {
            size_t run = 1; while (k + run < g.cells.size() && g.cells[k + run] == g.cells[k] && run < 60000) ++run;
            o.writeInt ((int) g.cells[k]); o.writeShort ((short) (unsigned short) run); k += run;
        }
        s["layermax" + juce::String (i)] = o.getMemoryBlock();
    }
    return s;
}

void NeoBeatProcessor::applySections (const Sections& secs)
{
    for (const auto& kv : secs)
    {
        const auto& name = kv.first; const auto& mb = kv.second;
        if (name.startsWith ("scene"))
        {
            const int sc = name.substring (5).getIntValue();
            if (sc < 0 || sc >= nb::kNumScenes) continue;
            auto p = std::make_unique<nb::Pattern>();
            juce::MemoryInputStream in (mb, false);
            p->length = juce::jlimit (1, nb::Pattern::kMaxSteps, in.readInt());
            while (in.getNumBytesRemaining() >= 8)
            {
                const int t = in.readShort(), st = in.readShort(); const uint32_t v = (uint32_t) in.readInt();
                if (t >= 0 && t < nb::Pattern::kTracks && st >= 0 && st < nb::Pattern::kMaxSteps) p->steps[(size_t) t][(size_t) st] = PatternStore::unpack (v);
            }
            pattern.loadScene (sc, *p);
        }
        else if (name == "pads" || name == "global")
        {
            for (const auto& line : juce::StringArray::fromLines (textOf (mb)))
            {
                const auto id = line.upToFirstOccurrenceOf ("=", false, false);
                if (id.isEmpty()) continue;
                const float v = line.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
                if (std::fabs (getParam (id) - v) > 1.0e-4f) setParam (id, v);
            }
        }
        else if (name == "samples")
        {
            const auto lines = juce::StringArray::fromLines (textOf (mb));
            for (int p = 0; p < kPads; ++p)
            {
                const auto key = p < lines.size() ? lines[p] : juce::String();
                const auto have = laneSound (p);
                if (key == have) continue;
                setLaneSound (p, key);
            }
        }
        else if (name == "layermax")
        {
            if (auto xml = juce::XmlDocument::parse (textOf (mb)))
                if (auto* g = xml->getChildByName ("GRID"))
                {
                    nb::GridState tmp; io::readGrid (*g, tmp);
                    tmp.patterns = std::move (project.grid.patterns);
                    project.grid = std::move (tmp);
                }
        }
        else if (name.startsWith ("layermax"))
        {
            const int i = name.substring (8).getIntValue();
            if (i < 0 || i >= (int) project.grid.patterns.size()) continue;
            auto& g = project.grid.patterns[(size_t) i];
            juce::MemoryInputStream in (mb, false);
            g.length = juce::jlimit (1, nb::GridPattern::kSize, in.readInt()); g.rate = juce::jlimit (0, 3, in.readInt()); g.swing = in.readFloat();
            size_t k = 0;
            while (in.getNumBytesRemaining() >= 6 && k < g.cells.size())
            {
                const uint32_t v = (uint32_t) in.readInt(); size_t run = (size_t) (unsigned short) in.readShort();
                while (run-- > 0 && k < g.cells.size()) g.cells[k++] = v;
            }
        }
        else if (auto xml = juce::XmlDocument::parse (textOf (mb)))
        {
            io::readInto (*xml, project);
            if (name == "drums") readCopyScenes (*xml);
        }
    }
    reloadProjectFiles();
    projectChanged();
}

uint64_t NeoBeatProcessor::editStamp() const
{
    nb::Hasher h; h.u (projectVersion.load()).u (pattern.version.load());
    for (const auto& c : copyPatterns) h.u (c.version.load());
    for (auto* p : getParameters()) h.f (p->getValue());
    return h.h;
}

void NeoBeatProcessor::undoCommit (int room)
{
    if (browsing) return;          // what is being tried in the browser is not an edit; the load that ends it is
    Sections cur = captureSections();
    if (! baselineValid) { baseline = std::move (cur); baselineValid = true; return; }
    Entry e; juce::StringArray what;
    for (const auto& kv : cur)
    {
        const auto it = baseline.find (kv.first);
        if (it != baseline.end() && it->second == kv.second) continue;
        e.after[kv.first] = kv.second;
        e.before[kv.first] = it != baseline.end() ? it->second : juce::MemoryBlock();
        what.addIfNotAlreadyThere (sectionLabel (kv.first));
    }
    if (e.after.empty()) return;
    e.label = what.joinIntoString (", ");
    room = juce::jlimit (0, kRooms - 1, room);
    auto& h = history[(size_t) room];
    h.undo.push_back (std::move (e));
    if (h.undo.size() > 100) h.undo.erase (h.undo.begin());
    h.redo.clear();
    baseline = std::move (cur);
}

void NeoBeatProcessor::undo (int room)
{
    if (room < 0 || room >= kRooms) return;
    undoCommit (room);                      // anything not yet recorded becomes a step first
    auto& h = history[(size_t) room];
    if (h.undo.empty()) return;
    Entry e = std::move (h.undo.back()); h.undo.pop_back();
    applySections (e.before);
    h.redo.push_back (std::move (e));
    baseline = captureSections(); baselineValid = true;
}

void NeoBeatProcessor::redo (int room)
{
    if (room < 0 || room >= kRooms) return;
    auto& h = history[(size_t) room];
    if (h.redo.empty()) return;
    Entry e = std::move (h.redo.back()); h.redo.pop_back();
    applySections (e.after);
    h.undo.push_back (std::move (e));
    baseline = captureSections(); baselineValid = true;
}

// ------------------------------------------------------------------ .NJQ

juce::Array<juce::File> NeoBeatProcessor::njqFiles() const
{
    auto found = shared::Settings::load().presets().findChildFiles (juce::File::findFiles, true, "*.njq;*.NJQ");
    found.sort();
    return found;
}

bool NeoBeatProcessor::saveNjq (const juce::File& file, const juce::String& name, juce::String& error)
{
    // the kit alone, in the shared format: for Batchcut, MidiJaQ and an older NeoBeat (Save's menu)
    auto kit = std::make_unique<njq::Kit>();
    fillKit (*kit, name.isNotEmpty() ? name : file.getFileNameWithoutExtension());
    if (! njq::save (file, *kit, error)) return false;
    currentNjq = file.getFullPathName();
    addRecent (file);
    return true;
}

bool NeoBeatProcessor::loadNjq (const juce::File& file, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    if (! njq::load (file, *kit, error)) return false;
    if ((project.inUse & 1) == 0) { project.inUse |= 1; projectChanged(); }
    const auto& lib = ws->kit().lib();
    for (int p = 0; p < kPads; ++p)
    {
        auto& ln = kit->lanes[(size_t) p];
        if (! ln.set) continue;
        setParam (paramId (p, "level"), ln.levelDb); setParam (paramId (p, "tune"), ln.tune); setParam (paramId (p, "decay"), ln.decay);
        setParam (paramId (p, "pan"), ln.pan); setParam (paramId (p, "width"), ln.width); setParam (paramId (p, "tone"), ln.tone);
        setParam (paramId (p, "drive"), ln.drive); setParam (paramId (p, "hollow"), ln.hollow); setParam (paramId (p, "evolve"), ln.evolve);
        setParam (paramId (p, "choke"), (float) ln.choke);
        if (ln.hasSample && ! ln.l.empty())
        {
            auto d = std::make_shared<nb::SampleData>();
            d->sampleRate = (float) ln.sampleRate; d->left = std::move (ln.l); d->right = std::move (ln.r);
            d->path = ("njq:" + file.getFullPathName() + "#" + juce::String (p)).toStdString();
            std::shared_ptr<const nb::SampleData> ptr = d;
            files[d->path] = ptr; keepAlive.push_back (ptr);
            setPadSample (p, ptr);
        }
        else
        {
            clearSample (p);
            const int si = ln.stock.isNotEmpty() ? lib.find (ln.stock.toStdString()) : -1;
            if (si >= 0) setParam (paramId (p, "sound"), (float) si);
        }
    }
    for (int p = 0; p < kPads; ++p) if (kit->lanes[(size_t) p].set) { laneEffectsOff (p); project.lanes[(size_t) p].hollowOn = kit->lanes[(size_t) p].hollow > 0.0f; if (! useSample[(size_t) p].load()) spaceWithSound (project.lanes[(size_t) p], whole (getParam (paramId (p, "sound"))), -1); }
    for (int s = 0; s < nb::kNumScenes; ++s) pattern.loadScene (s, kit->scenes[(size_t) s]);
    project.song = kit->song;
    setParam ("swing", kit->swing);
    setParam ("tempo", (float) juce::jlimit (60.0, 200.0, kit->bpm));       // the standalone's tempo; a host keeps its own
    suggestedBpm.store (kit->bpm);
    if (kit->patternIndex >= 0 && kit->patternIndex < nb::numPatterns()) currentPreset.store (kit->patternIndex);
    currentNjq = file.getFullPathName();
    projectChanged();
    addRecent (file);
    showStart.store (false);
    return true;
}

// ------------------------------------------------------------------ whole presets (step 7)
// A preset is an .NJQ (the shared format, version 2) whose manifest carries one part more: NEOBEAT, format 3, with
// NeoBeat's whole state (every layer, the levers, the Stereoroom, the mix) and the sounds it plays, so the file
// is complete on its own. Batchcut and MidiJaQ read the first Drums layer's kit and sequence as before and keep
// the part as it is. An .NJQ without the part (an older NeoBeat preset, a Batchcut kit) loads as it always did.
namespace
{
constexpr int kPresetFormat = 3;

juce::String familyOf (int pattern)
{
    if (pattern < 0 || pattern >= nb::numPatterns()) return {};
    return juce::String (nb::patternPreset (pattern).family);
}
} // namespace

// The tags a preset gets from itself: its layer kinds, and what else it uses that is worth finding it by.
juce::StringArray NeoBeatProcessor::autoTags() const
{
    juce::StringArray t;
    t.add ("drums");
    if (! project.drums.empty()) t.add ("layers");
    bool grid = false; for (const auto& g : project.grid.patterns) for (auto c : g.cells) if (c != 0) { grid = true; break; }
    if (grid) t.add ("layermax");
    if (! project.matrix.oneShot.cells.empty()) t.add ("matrixxxer");
    for (const auto& z : project.keymap.zones) if (z.src == nb::ZoneSource::Sample || z.src == nb::ZoneSource::Kit) { t.add ("sampler"); break; }
    if (project.stereo.anyOn()) t.add ("stereoroom");
    for (int p = 0; p < kPads; ++p) if (useSample[(size_t) p].load()) { t.add ("samples"); break; }
    return t;
}

// what a name already taken becomes: the next free number, so nothing is overwritten (standard 1)
juce::File NeoBeatProcessor::freePresetFile (const juce::String& name) const { return freeFile (shared::Settings::load().presets(), name, ".NJQ"); }
juce::File NeoBeatProcessor::freeFile (const juce::File& folder, const juce::String& name, const juce::String& ending)
{
    folder.createDirectory();
    juce::String base = juce::File::createLegalFileName (name.trim().isEmpty() ? juce::String ("Untitled") : name.trim());
    if (! folder.getChildFile (base + ending).exists()) return folder.getChildFile (base + ending);
    // a name that already ends in a number counts on from it
    juce::String stem = base; int n = 0;
    const auto last = base.fromLastOccurrenceOf (" ", false, false);
    if (last.length() == 2 && last.containsOnly ("0123456789")) { stem = base.upToLastOccurrenceOf (" ", false, false); n = last.getIntValue(); }
    for (int k = n + 1; k < 1000; ++k)
    {
        const auto f = folder.getChildFile (stem + " " + juce::String (k).paddedLeft ('0', 2) + ending);
        if (! f.exists()) return f;
    }
    return folder.getNonexistentChildFile (stem, ending, false);
}

// A whole preset into its file: the kit other programs read, NeoBeat's state, and every sound that state names, taken
// from `sounds`. It touches nothing of the processor's, so Preset Design can save from a thread of its own.
bool NeoBeatProcessor::writePresetFile (const juce::File& file, const PresetInfo& info, njq::Kit& kit, std::unique_ptr<juce::XmlElement> state,
                                        const std::map<std::string, std::shared_ptr<const nb::SampleData>>& sounds, juce::String& error)
{
    // the sounds it plays, inside the file: every sound NeoBeat holds that the state names. (Its values are looked at, not its
    // text: there an "&" or an accent in a folder's name is written another way, and such a sound was left out.)
    std::set<std::string> named;
    const std::function<void (const juce::XmlElement&)> look = [&] (const juce::XmlElement& e)
    {
        for (int i = 0; i < e.getNumAttributes(); ++i) named.insert (e.getAttributeValue (i).toStdString());
        for (const auto* c : e.getChildIterator()) look (*c);
    };
    look (*state);
    auto part = std::make_shared<juce::XmlElement> ("NEOBEAT");
    part->setAttribute ("format", kPresetFormat);
    part->setAttribute ("type", info.type.isNotEmpty() ? info.type : juce::String ("preset"));
    part->setAttribute ("tags", info.tags.joinIntoString (" "));
    part->setAttribute ("notes", info.notes);
    part->setAttribute ("genre", info.genre);
    part->setAttribute ("tempo", kit.bpm);
    part->setAttribute ("swing", (double) kit.swing);
    part->setAttribute ("layers", info.layers.joinIntoString (" "));
    auto* fe = part->createNewChildElement ("FILES");
    juce::FlacAudioFormat flac;
    int n = 0;
    for (const auto& [key, data] : sounds)
    {
        if (data == nullptr || data->left.empty() || named.count (key) == 0) continue;
        auto mb = std::make_shared<juce::MemoryBlock>();
        {
            auto* os = new juce::MemoryOutputStream (*mb, false);
            std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (os, data->sampleRate, 2, 24, {}, 5));
            if (w == nullptr) { delete os; error = "Could not write a sound into the preset"; return false; }
            const int len = (int) data->left.size();
            juce::AudioBuffer<float> buf (2, len);
            buf.copyFrom (0, 0, data->left.data(), len);
            buf.copyFrom (1, 0, data->right.size() == data->left.size() ? data->right.data() : data->left.data(), len);
            const float pk = buf.getMagnitude (0, len);
            float gain = 1.0f;
            if (pk > 0.999f) { gain = pk / 0.999f; buf.applyGain (1.0f / gain); }       // FLAC holds -1..1: turned down, and back up on loading
            w->writeFromAudioSampleBuffer (buf, 0, len);
            auto* f = fe->createNewChildElement ("FILE");
            f->setAttribute ("path", juce::String (key));
            f->setAttribute ("entry", "neobeat/sound" + juce::String (++n).paddedLeft ('0', 3) + ".flac");
            if (gain != 1.0f) f->setAttribute ("gain", (double) gain);
        }
        kit.files.push_back ({ fe->getChildElement (fe->getNumChildElements() - 1)->getStringAttribute ("entry"), mb });
    }
    part->addChildElement (state.release());
    kit.extras.push_back (part);
    if (! njq::save (file, kit, error)) return false;
    return true;
}

bool NeoBeatProcessor::savePreset (const juce::File& file, const PresetInfo& info, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    fillKit (*kit, info.name.isNotEmpty() ? info.name : file.getFileNameWithoutExtension());
    kit->category = info.genre;
    auto state = stateXml();
    if (auto* meta = state->getChildByName ("META")) { meta->removeAttribute ("editorScale"); meta->removeAttribute ("njq"); }
    if (! writePresetFile (file, info, *kit, std::move (state), files, error)) return false;
    currentNjq = file.getFullPathName();
    presetName = kit->name;
    addRecent (file);
    return true;
}

// The first Drums layer as the shared format's kit: what Batchcut, MidiJaQ and an older NeoBeat read.
void NeoBeatProcessor::fillKit (njq::Kit& kit, const juce::String& name)
{
    kit.name = name;
    kit.madeWith = "NeoBeat 3.1";
    kit.bpm = hostSynced.load() ? displayBpm.load() : (double) tempoParam->load();
    kit.swing = swingParam->load();
    kit.patternIndex = currentPreset.load();
    kit.song = project.song;
    for (int s = 0; s < nb::kNumScenes; ++s) pattern.snapshotScene (s, kit.scenes[(size_t) s]);
    const auto& lib = ws->kit().lib();
    for (int p = 0; p < kPads; ++p)
    {
        auto& ln = kit.lanes[(size_t) p];
        ln.set = true; ln.role = p; ln.name = padName (p);
        ln.levelDb = getParam (paramId (p, "level")); ln.tune = getParam (paramId (p, "tune")); ln.decay = getParam (paramId (p, "decay"));
        ln.pan = getParam (paramId (p, "pan")); ln.width = getParam (paramId (p, "width")); ln.tone = getParam (paramId (p, "tone"));
        ln.drive = getParam (paramId (p, "drive")); ln.hollow = getParam (paramId (p, "hollow")); ln.evolve = getParam (paramId (p, "evolve"));
        ln.choke = whole (getParam (paramId (p, "choke")));
        if (useSample[(size_t) p].load() && samples[(size_t) p])
        {
            ln.hasSample = true; ln.l = samples[(size_t) p]->left; ln.r = samples[(size_t) p]->right; ln.sampleRate = samples[(size_t) p]->sampleRate;
        }
        else ln.stock = lib.sounds[(size_t) juce::jlimit (0, (int) lib.sounds.size() - 1, whole (getParam (paramId (p, "sound"))))].id;
    }
}

// The same kit read out of a state, for a preset that is saved without being played (Preset Design).
void NeoBeatProcessor::kitFromState (njq::Kit& kit, const juce::XmlElement& state, const juce::String& name, const nb::Library& lib,
                                     const std::map<std::string, std::shared_ptr<const nb::SampleData>>& sounds)
{
    std::map<juce::String, float> v;
    for (auto* pe : state.getChildWithTagNameIterator ("PARAM")) v[pe->getStringAttribute ("id")] = (float) io::numberIn (*pe, "value");
    kit.name = name; kit.madeWith = "NeoBeat 3.1";
    kit.bpm = v["tempo"]; kit.swing = v["swing"]; kit.patternIndex = -1;
    if (auto* p = state.getChildByName ("PROJECT")) if (auto* s = p->getChildByName ("SONG")) io::readSong (*s, kit.song);
    if (auto* scenes = state.getChildByName ("SCENES"))
        for (auto* se : scenes->getChildWithTagNameIterator ("SCENE"))
            if (const int s = se->getIntAttribute ("index", -1); s >= 0 && s < nb::kNumScenes) io::readPattern (*se, kit.scenes[(size_t) s]);
    const auto* smp = state.getChildByName ("SAMPLES");
    for (int p = 0; p < kPads; ++p)
    {
        auto& ln = kit.lanes[(size_t) p];
        const juce::String pre = "p" + juce::String (p + 1) + "_";
        ln.set = true; ln.role = p;
        ln.levelDb = v[pre + "level"]; ln.tune = v[pre + "tune"]; ln.decay = v[pre + "decay"]; ln.pan = v[pre + "pan"]; ln.width = v[pre + "width"];
        ln.tone = v[pre + "tone"]; ln.drive = v[pre + "drive"]; ln.hollow = v[pre + "hollow"]; ln.evolve = v[pre + "evolve"]; ln.choke = (int) v[pre + "choke"];
        const auto key = smp != nullptr ? smp->getStringAttribute ("p" + juce::String (p)) : juce::String();
        const auto s = key.isEmpty() ? sounds.end() : sounds.find (key.toStdString());
        if (s != sounds.end() && s->second != nullptr)
        {
            ln.name = juce::File (key).getFileNameWithoutExtension();
            ln.hasSample = true; ln.l = s->second->left; ln.r = s->second->right; ln.sampleRate = s->second->sampleRate;
        }
        else
        {
            const auto& sd = lib.sounds[(size_t) juce::jlimit (0, (int) lib.sounds.size() - 1, (int) v[pre + "sound"])];
            ln.name = sd.name; ln.stock = sd.id;
        }
    }
}

// One Drums layer saved on its own (the Save menu's "Save this layer"): its kit and its four scenes, the shared
// format's kit with a NEOBEAT part that says "layer" and carries the tags. It holds no plugin state, so Batchcut and
// MidiJaQ read it as any kit, and NeoBeat loads it into a Drums layer (the browser: as a new layer, or in place).
bool NeoBeatProcessor::saveLayer (const juce::File& file, int drums, const PresetInfo& info, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    const auto name = info.name.isNotEmpty() ? info.name : file.getFileNameWithoutExtension();
    fillKit (*kit, name);
    if (drums > 0 && drums <= (int) project.drums.size())
    {
        const auto& c = project.drums[(size_t) drums - 1];
        const auto& lib = ws->kit().lib();
        kit->patternIndex = c.preset;
        kit->song = c.song;
        for (int s = 0; s < nb::kNumScenes; ++s) copyPatterns[(size_t) drums - 1].snapshotScene (s, kit->scenes[(size_t) s]);
        for (int p = 0; p < kPads; ++p)
        {
            const auto& l = c.pads[(size_t) p];
            auto& ln = kit->lanes[(size_t) p];
            ln = njq::Lane();
            ln.set = true; ln.role = p; ln.name = laneName (drums, p);
            ln.levelDb = l.levelDb; ln.tune = l.tune; ln.decay = l.decay; ln.pan = l.pan; ln.width = l.width; ln.tone = l.tone;
            ln.drive = l.drive; ln.hollow = l.hollow; ln.evolve = l.evolve; ln.choke = l.choke;
            const auto f = l.file.empty() ? files.end() : files.find (l.file);
            if (f != files.end() && f->second != nullptr && ! f->second->left.empty())
            {
                ln.hasSample = true; ln.l = f->second->left; ln.r = f->second->right.empty() ? f->second->left : f->second->right; ln.sampleRate = f->second->sampleRate;
            }
            else ln.stock = lib.sounds[(size_t) juce::jlimit (0, (int) lib.sounds.size() - 1, l.sound)].id;
        }
    }
    kit->category = info.genre;
    auto part = std::make_shared<juce::XmlElement> ("NEOBEAT");
    part->setAttribute ("format", kPresetFormat);
    part->setAttribute ("type", "layer");
    part->setAttribute ("tags", info.tags.joinIntoString (" "));
    part->setAttribute ("notes", info.notes);
    part->setAttribute ("genre", info.genre);
    part->setAttribute ("tempo", kit->bpm);
    part->setAttribute ("swing", (double) kit->swing);
    part->setAttribute ("layers", "drums");
    kit->extras.push_back (part);
    if (! njq::save (file, *kit, error)) return false;
    addRecent (file);
    return true;
}

// What the browser shows of a file, from its manifest alone (no sounds decoded).
bool NeoBeatProcessor::readPresetInfo (const juce::File& file, PresetInfo& info)
{
    njq::Kit kit; juce::String err;
    if (! njq::load (file, kit, err, false)) return false;
    info = PresetInfo();
    info.name = kit.name.isNotEmpty() ? kit.name : file.getFileNameWithoutExtension();
    info.tempo = kit.bpm; info.swing = kit.swing;
    info.genre = kit.category.isNotEmpty() ? kit.category : familyOf (kit.patternIndex);
    info.type = kit.kind == "kit" ? "kit" : kit.kind;
    if (const auto* part = kit.extra ("NEOBEAT"))
    {
        info.type = part->getStringAttribute ("type", "preset");
        info.tags = juce::StringArray::fromTokens (part->getStringAttribute ("tags"), " ", "");
        info.notes = part->getStringAttribute ("notes");
        if (part->getStringAttribute ("genre").isNotEmpty()) info.genre = part->getStringAttribute ("genre");
        info.layers = juce::StringArray::fromTokens (part->getStringAttribute ("layers"), " ", "");
        info.format = part->getIntAttribute ("format", kPresetFormat);
    }
    info.tags.removeEmptyStrings();
    return true;
}

// Opens a preset or a kit. how: Preset (a load by hand) or Audition (the browser trying it; nothing reaches the
// host). lock: the browser's Lock, parts of what plays now that stay as they are.
bool NeoBeatProcessor::openPreset (const juce::File& file, Apply how, uint32_t lock, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    if (! njq::load (file, *kit, error)) return false;
    const auto* part = kit->extra ("NEOBEAT");
    const auto* state = part != nullptr ? part->getChildByName (apvts.state.getType().toString()) : nullptr;
    if (part == nullptr || state == nullptr)
    {   // a kit (Batchcut's, or a NeoBeat preset from before format 3): the first Drums layer's kit and sequence
        if (lock == 0 && how == Apply::Preset) return loadNjq (file, error);
        return loadKitFile (*kit, file, how, lock, error);
    }
    if (part->getIntAttribute ("format", kPresetFormat) > kPresetFormat)
    {
        error = "This preset was saved by a newer NeoBeat than this one.";
        return false;
    }
    takeSoundsOf (*kit);            // its sounds first, under the names its state knows them by
    juce::XmlElement copy (*state);
    applyState (copy, how, lock);
    if (how == Apply::Preset)
    {
        currentNjq = file.getFullPathName();
        presetName = kit->name;
        addRecent (file);
        showStart.store (false);
    }
    return true;
}

void NeoBeatProcessor::takeSoundsOf (const juce::File& preset)
{
    auto kit = std::make_unique<njq::Kit>(); juce::String error;
    if (preset.existsAsFile() && njq::load (preset, *kit, error)) takeSoundsOf (*kit);
}
void NeoBeatProcessor::takeSoundsOf (const njq::Kit& kit)
{
    const auto* part = kit.extra ("NEOBEAT");
    if (const auto* fe = part != nullptr ? part->getChildByName ("FILES") : nullptr)
        for (auto* f : fe->getChildWithTagNameIterator ("FILE"))
        {
            const auto entry = f->getStringAttribute ("entry");
            for (const auto& [name, mb] : kit.files)
            {
                if (name != entry || mb == nullptr) continue;
                juce::FlacAudioFormat flac;
                std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (*mb, false), true));
                if (r == nullptr || r->lengthInSamples <= 0) break;
                const int len = (int) r->lengthInSamples;
                juce::AudioBuffer<float> buf ((int) std::max (1u, r->numChannels), len);
                r->read (&buf, 0, len, 0, true, true);
                const float gain = (float) juce::jlimit (0.0, 1000.0, io::numberIn (*f, "gain", 1.0));
                auto d = std::make_shared<nb::SampleData>();
                d->sampleRate = (float) r->sampleRate;
                d->path = f->getStringAttribute ("path").toStdString();
                d->left.assign (buf.getReadPointer (0), buf.getReadPointer (0) + len);
                const float* rp = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : buf.getReadPointer (0);
                d->right.assign (rp, rp + len);
                if (gain != 1.0f) { for (auto& x : d->left) x *= gain; for (auto& x : d->right) x *= gain; }
                take (d);
                break;
            }
        }
}

// An older preset or a Batchcut kit, auditioned or loaded with a Lock: the same kit and sequence loadNjq takes,
// set quietly, the locked parts left alone.
bool NeoBeatProcessor::loadKitFile (njq::Kit& kit, const juce::File& file, Apply how, uint32_t lock, juce::String& error)
{
    juce::ignoreUnused (error);
    if ((project.inUse & 1) == 0) { project.inUse |= 1; projectChanged(); }
    auto set = [this, how] (const juce::String& id, float v) { setQuietly (id, v, how); };
    const auto& lib = ws->kit().lib();
    if ((lock & kLockKit) == 0)
        for (int p = 0; p < kPads; ++p)
        {
            auto& ln = kit.lanes[(size_t) p];
            if (! ln.set) continue;
            set (paramId (p, "level"), ln.levelDb); set (paramId (p, "tune"), ln.tune); set (paramId (p, "decay"), ln.decay);
            set (paramId (p, "pan"), ln.pan); set (paramId (p, "width"), ln.width); set (paramId (p, "tone"), ln.tone);
            set (paramId (p, "drive"), ln.drive); set (paramId (p, "hollow"), ln.hollow); set (paramId (p, "evolve"), ln.evolve);
            set (paramId (p, "choke"), (float) ln.choke);
            if (ln.hasSample && ! ln.l.empty())
            {
                auto d = std::make_shared<nb::SampleData>();
                d->sampleRate = (float) ln.sampleRate; d->left = std::move (ln.l); d->right = std::move (ln.r);
                d->path = ("njq:" + file.getFullPathName() + "#" + juce::String (p)).toStdString();
                std::shared_ptr<const nb::SampleData> ptr = d;
                files[d->path] = ptr; keepAlive.push_back (ptr);
                setPadSample (p, ptr);
            }
            else
            {
                clearSample (p);
                const int si = ln.stock.isNotEmpty() ? lib.find (ln.stock.toStdString()) : -1;
                if (si >= 0) set (paramId (p, "sound"), (float) si);
            }
            laneEffectsOff (p); project.lanes[(size_t) p].hollowOn = ln.hollow > 0.0f;
            if (! ln.hasSample) spaceWithSound (project.lanes[(size_t) p], ln.stock.isNotEmpty() ? lib.find (ln.stock.toStdString()) : whole (getParam (paramId (p, "sound"))), -1);
        }
    if ((lock & kLockPattern) == 0)
    {
        for (int s = 0; s < nb::kNumScenes; ++s) pattern.loadScene (s, kit.scenes[(size_t) s]);
        project.song = kit.song;
        if (kit.patternIndex >= 0 && kit.patternIndex < nb::numPatterns()) currentPreset.store (kit.patternIndex);
    }
    set ("swing", kit.swing);
    set ("tempo", (float) juce::jlimit (60.0, 200.0, kit.bpm));
    suggestedBpm.store (kit.bpm);
    if (how == Apply::Preset) { currentNjq = file.getFullPathName(); presetName = kit.name; addRecent (file); showStart.store (false); }
    projectChanged();
    return true;
}

// The browser's Lock: what stays as it is when another preset is loaded over it. Kit: the first Drums layer's
// sounds and their settings (its lanes' parameters, samples and effects). Pattern: its scenes and its chain.
void NeoBeatProcessor::mergeLocked (juce::XmlElement& incoming, const juce::XmlElement& now, uint32_t lock)
{
    auto replaceChild = [] (juce::XmlElement& into, const juce::XmlElement& from, const char* tag)
    {
        while (auto* c = into.getChildByName (tag)) into.removeChildElement (c, true);
        if (auto* f = from.getChildByName (tag)) into.addChildElement (new juce::XmlElement (*f));
    };
    if (lock & kLockKit)
    {
        // the lanes' own parameters (p1_tune ...), as they are now
        for (auto* pe : incoming.getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = pe->getStringAttribute ("id");
            if (! (id.startsWith ("p") && id.containsChar ('_'))) continue;
            for (auto* ne : now.getChildWithTagNameIterator ("PARAM"))
                if (ne->getStringAttribute ("id") == id) { pe->setAttribute ("value", io::numberIn (*ne, "value")); break; }
        }
        replaceChild (incoming, now, "SAMPLES");
        if (auto* ip = incoming.getChildByName ("PROJECT")) if (auto* np = now.getChildByName ("PROJECT")) replaceChild (*ip, *np, "LANES");
    }
    if (lock & kLockPattern)
    {
        replaceChild (incoming, now, "SCENES");
        if (auto* ip = incoming.getChildByName ("PROJECT")) if (auto* np = now.getChildByName ("PROJECT")) replaceChild (*ip, *np, "SONG");
        if (auto* im = incoming.getChildByName ("META")) if (auto* nm = now.getChildByName ("META")) im->setAttribute ("preset", nm->getIntAttribute ("preset"));
    }
}

// A preset's or kit's first Drums layer (its kit and its four scenes) into Drums layer `drums`: 0 the first,
// 1-3 another, -1 a new one (the browser's "as a new layer" and "in place of this layer").
bool NeoBeatProcessor::kitIntoLayer (const juce::File& file, int drums, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    if (! njq::load (file, *kit, error)) return false;
    if (drums < 0) { drums = addDrumsLayer(); if (drums < 0) { error = "There are four Drums layers already."; return false; } }
    if (drums == 0) return loadKitFile (*kit, file, Apply::Preset, 0, error);
    if (drums > (int) project.drums.size()) { error = "That Drums layer is not there."; return false; }
    auto& c = project.drums[(size_t) drums - 1];
    const auto& lib = ws->kit().lib();
    for (int p = 0; p < kPads; ++p)
    {
        auto& ln = kit->lanes[(size_t) p];
        if (! ln.set) continue;
        auto& l = c.pads[(size_t) p];
        l.tune = ln.tune; l.decay = ln.decay; l.tone = ln.tone; l.drive = ln.drive; l.hollow = ln.hollow; l.evolve = ln.evolve;
        l.pan = ln.pan; l.levelDb = ln.levelDb; l.width = ln.width; l.choke = ln.choke; l.file.clear();
        if (ln.hasSample && ! ln.l.empty())
        {
            auto d = std::make_shared<nb::SampleData>();
            d->sampleRate = (float) ln.sampleRate; d->left = std::move (ln.l); d->right = std::move (ln.r);
            d->path = ("njq:" + file.getFullPathName() + "#" + juce::String (p)).toStdString();
            std::shared_ptr<const nb::SampleData> ptr = d;
            files[d->path] = ptr; keepAlive.push_back (ptr);
            l.file = d->path;
        }
        else if (const int si = ln.stock.isNotEmpty() ? lib.find (ln.stock.toStdString()) : -1; si >= 0) l.sound = si;
        c.lanes[(size_t) p] = nb::LaneTone();
        c.lanes[(size_t) p].hollowOn = ln.hollow > 0.0f;
    }
    for (int s = 0; s < nb::kNumScenes; ++s) copyPatterns[(size_t) drums - 1].loadScene (s, kit->scenes[(size_t) s]);
    c.song = kit->song;
    c.preset = kit->patternIndex;
    c.name = "Drums " + std::to_string (drums + 1);
    projectChanged();
    return true;
}

// A preset's name, tags and notes changed from the browser: the file is written again with them (its sounds
// and its state as they were) and renamed to the new name, numbered if that is taken.
bool NeoBeatProcessor::editPresetInfo (juce::File& file, const PresetInfo& info, juce::String& error)
{
    auto kit = std::make_unique<njq::Kit>();
    if (! njq::load (file, *kit, error)) return false;
    std::shared_ptr<juce::XmlElement> part;
    for (auto& e : kit->extras) if (e != nullptr && e->hasTagName ("NEOBEAT")) part = e;
    if (part == nullptr)
    {   // a kit gets a part of its own just for its tags (no state: it still loads as a kit)
        part = std::make_shared<juce::XmlElement> ("NEOBEAT");
        part->setAttribute ("format", kPresetFormat); part->setAttribute ("type", "kit");
        kit->extras.push_back (part);
    }
    part->setAttribute ("tags", info.tags.joinIntoString (" "));
    part->setAttribute ("notes", info.notes);
    if (info.genre.isNotEmpty()) part->setAttribute ("genre", info.genre);
    const auto newName = info.name.trim().isNotEmpty() ? info.name.trim() : kit->name;
    juce::File target = file;
    if (newName != file.getFileNameWithoutExtension())
    {
        target = file.getSiblingFile (juce::File::createLegalFileName (newName) + ".NJQ");
        if (target.exists()) target = freePresetFile (newName);         // taken: the next free number, nothing overwritten
    }
    kit->name = target.getFileNameWithoutExtension();
    if (! njq::save (target, *kit, error)) return false;
    if (target != file)
    {   // whatever knew it by its old name learns the new one: the last eight opened, the sequence a new NeoBeat starts with, its stars
        const auto list = userRoot().getChildFile ("recent.txt");
        if (auto lines = juce::StringArray::fromLines (list.loadFileAsString()); lines.indexOf (file.getFullPathName()) >= 0) { lines.set (lines.indexOf (file.getFullPathName()), target.getFullPathName()); list.replaceWithText (lines.joinIntoString ("\n")); }
        if (auto st = shared::Settings::load(); st.startupNjq == file.getFullPathName()) { st.startupNjq = target.getFullPathName(); st.save(); }
        file.deleteFile(); moveRating (file.getFileName(), target.getFileName());
    }
    if (currentNjq == file.getFullPathName()) { currentNjq = target.getFullPathName(); presetName = kit->name; }
    file = target;
    return true;
}

// ratings and favourites: one small file beside the presets, by file name (stock patterns as "stock:<n>")
juce::File NeoBeatProcessor::ratingsFile() { return shared::Settings::load().presets().getChildFile ("NeoBeat ratings.xml"); }
NeoBeatProcessor::Ratings NeoBeatProcessor::loadRatings()
{
    Ratings r;
    if (auto xml = juce::XmlDocument::parse (ratingsFile()))
        for (auto* e : xml->getChildWithTagNameIterator ("R"))
            r[e->getStringAttribute ("key")] = { juce::jlimit (0, 5, e->getIntAttribute ("stars")), e->getBoolAttribute ("fav") };
    return r;
}
// A preset with a new name keeps its stars; one that is deleted (no new name) takes them with it.
void NeoBeatProcessor::moveRating (const juce::String& from, const juce::String& to)
{
    auto all = loadRatings(); const auto it = all.find (from); if (it == all.end() || from == to) return;
    if (to.isNotEmpty()) all[to] = it->second;
    all.erase (from); saveRatings (all);
}
void NeoBeatProcessor::saveRatings (const Ratings& r)
{
    juce::XmlElement xml ("RATINGS");
    for (const auto& [k, v] : r)
        if (v.stars > 0 || v.favourite)
        {
            auto* e = xml.createNewChildElement ("R");
            e->setAttribute ("key", k); e->setAttribute ("stars", v.stars); e->setAttribute ("fav", v.favourite);
        }
    ratingsFile().getParentDirectory().createDirectory();
    xml.writeTo (ratingsFile());
}

bool NeoBeatProcessor::makeDefault (const juce::File& njqFile, bool startWithIt, juce::String& error)
{
    if (! njqFile.existsAsFile()) { error = "The file is not there any more."; return false; }
    auto st = shared::Settings::load();
    const auto folder = st.presets();
    juce::File target = njqFile;
    if (! njqFile.isAChildOf (folder))
    {
        target = folder.getChildFile (njqFile.getFileName());
        if (target.existsAsFile() && ! target.hasIdenticalContentTo (njqFile)) target = folder.getNonexistentChildFile (njqFile.getFileNameWithoutExtension(), njqFile.getFileExtension(), false);
        if (! target.existsAsFile() && ! njqFile.copyFileTo (target)) { error = "Could not copy it into " + folder.getFullPathName(); return false; }
    }
    if (startWithIt) st.startupNjq = target.getFullPathName();
    st.save();
    currentNjq = target.getFullPathName();
    return true;
}

// ------------------------------------------------------------------ the learner (one for the process, one file for both apps)

nbk::Learner& NeoBeatProcessor::learner() { return nbkstore::learner(); }
void NeoBeatProcessor::saveLearner() { nbkstore::save(); }

namespace
{
nbk::Features featuresOf (const nb::SampleData& s)
{
    const int n = (int) std::min<size_t> (s.left.size(), (size_t) (s.sampleRate * 10.0f));
    return nbk::analyse (s.left.data(), s.right.size() == s.left.size() ? s.right.data() : s.left.data(), n, s.sampleRate);
}
}

void NeoBeatProcessor::rateLane (int pad, float stars)
{
    if (pad < 0 || pad >= kPads || ! samples[(size_t) pad]) return;
    const auto f = featuresOf (*samples[(size_t) pad]);
    if (! f.valid) return;
    learner().rate (nbk::vectorOf (f), pad, stars, padName (pad).toStdString());
    saveLearner();
}
void NeoBeatProcessor::teachLane (int pad)
{
    if (pad < 0 || pad >= kPads || ! samples[(size_t) pad]) return;
    const auto f = featuresOf (*samples[(size_t) pad]);
    if (! f.valid) return;
    learner().teachRole (nbk::vectorOf (f), pad, padName (pad).toStdString());
    saveLearner();
}
float NeoBeatProcessor::laneRating (int pad)
{
    if (pad < 0 || pad >= kPads || ! samples[(size_t) pad]) return 0.0f;
    const auto f = featuresOf (*samples[(size_t) pad]);
    return f.valid ? learner().ratingOf (nbk::vectorOf (f)) : 0.0f;
}

void NeoBeatProcessor::matchLevel (int pad)
{
    if (pad < 0 || pad >= kPads || ! samples[(size_t) pad]) return;
    const auto& s = *samples[(size_t) pad];
    const auto lv = nbk::measureLevel (s.left, s.right, s.sampleRate);
    setParam (paramId (pad, "level"), nbk::matchGainDb (lv));
}

// ------------------------------------------------------------------ a folder of samples into the lanes

NeoBeatProcessor::ImportReport NeoBeatProcessor::importFolder (const juce::File& folder, bool pickMostMusical)
{
    ImportReport rep;
    if (! folder.isDirectory()) return rep;
    auto found = folder.findChildFiles (juce::File::findFiles, true, kSoundFiles);
    found.sort();
    rep.found = found.size();
    struct Item { juce::File file; std::shared_ptr<const nb::SampleData> data; };
    std::vector<Item> items; std::vector<nbk::Candidate> pool;
    auto& L = learner();
    for (const auto& f : found)
    {
        if (items.size() >= 256) break;                       // plenty to choose from
        auto d = loadFile (f);
        if (! d) continue;
        nbk::Candidate c; c.f = featuresOf (*d);
        if (! c.f.valid) continue;
        c.x = nbk::vectorOf (c.f); c.roles = L.roles (c.f); c.quality = nbk::musicalScore (c.f);
        if (pickMostMusical && c.quality < 0.2f) continue;    // clipped, drowned in noise, or not a one-shot
        items.push_back ({ f, d }); pool.push_back (c);
    }
    if (pool.empty()) return rep;
    const auto pick = nbk::chooseKit (L, pool, true);
    for (int lane = 0; lane < kPads; ++lane)
    {
        const int i = pick[(size_t) lane];
        if (i < 0) continue;
        sampleLaneNeutral (lane);              // each sample plays as it is (fix N1)
        setPadSample (lane, items[(size_t) i].data);
        const auto lv = nbk::measureLevel (items[(size_t) i].data->left, items[(size_t) i].data->right, items[(size_t) i].data->sampleRate);
        const float gain = nbk::matchGainDb (lv);
        setParam (paramId (lane, "level"), gain);
        setParam (paramId (lane, "tune"), 0.0f); setParam (paramId (lane, "decay"), 1.0f); setParam (paramId (lane, "tone"), 0.0f);
        setParam (paramId (lane, "drive"), 0.0f); setParam (paramId (lane, "hollow"), 0.0f); setParam (paramId (lane, "width"), 1.0f);
        setParam (paramId (lane, "pan"), 0.0f);
        ++rep.lanes;
        rep.lines.add (juce::String (nbk::roleName (lane)).paddedRight (' ', 11) + items[(size_t) i].file.getFileName()
                       + "   (fit " + juce::String (juce::roundToInt (juce::jmin (1.0f, pool[(size_t) i].roles[(size_t) lane] * 3.0f) * 100.0f)) + " %, "
                       + (gain >= 0 ? "+" : "") + juce::String (gain, 1) + " dB)");
    }
    if (! pickMostMusical)
    {   // all of it: everything (up to 64) also becomes Layermax's rows
        std::vector<std::string> paths;
        for (const auto& it : items) { if ((int) paths.size() >= nb::GridPattern::kSize) break; paths.push_back (it.file.getFullPathName().toStdString()); }
        project.grid.folder = folder.getFullPathName().toStdString();
        project.grid.files = paths; project.grid.useKit = false;
        rep.rows = (int) paths.size();
    }
    auto st = shared::Settings::load(); st.importFolder = folder.getFullPathName(); st.save();
    projectChanged();
    return rep;
}

// ------------------------------------------------------------------ export

struct NeoBeatProcessor::ExportThread final : juce::Thread
{
    ExportThread (NeoBeatProcessor& p, ExportOptions o, std::unique_ptr<nb::RenderInputs> in, float rate, float masterDb, juce::StringArray names)
        : juce::Thread ("NeoBeat export"), proc (p), opt (std::move (o)), inputs (std::move (in)), sr (rate), master (masterDb), laneNames (std::move (names))
    {
        // the Drums layers after the first, as they are now: the file is what you hear, so they are in it
        drums = p.drumsNow();
        copyScenes.resize (std::min (p.project.drums.size(), (size_t) nb::kMaxDrums - 1));
        for (size_t c = 0; c < copyScenes.size(); ++c)
        {
            copyScenes[c].resize ((size_t) nb::kNumScenes);
            for (int s = 0; s < nb::kNumScenes; ++s) p.copyPatterns[c].snapshotScene (s, copyScenes[c][(size_t) s]);
        }
    }
    // one: this lane of this later layer alone
    void giveDrums (nb::Workstation& w, int layer = -1, int lane = -1) const
    {
        for (size_t c = 0; c < copyScenes.size(); ++c)
        {
            w.ensureCopy ((int) c);
            for (int s = 0; s < nb::kNumScenes; ++s) w.setCopyScene ((int) c, s, copyScenes[c][(size_t) s]);
        }
        auto d = std::make_unique<nb::DrumsLiveState> (*drums);
        if (layer >= 0)
            for (size_t c = 0; c < d->copies.size(); ++c) { d->copies[c].on = d->copies[c].on && (int) c == layer; for (int p = 0; p < kPads; ++p) d->copies[c].mute[(size_t) p] = p != lane; }
        w.publishDrums (std::move (d));
    }
    ~ExportThread() override { stopThread (20000); }

    bool writeWav (const juce::File& f, const nb::Rendered& r)
    {
        if (r.size() <= 0) return false;
        const juce::File tmp = f.getSiblingFile (f.getFileName() + ".part");
        tmp.deleteFile();
        {
            auto* os = new juce::FileOutputStream (tmp);
            if (! os->openedOk()) { delete os; return false; }
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 2, 24, {}, 0));
            if (w == nullptr) { delete os; return false; }
            const float* ch[2] = { r.l.data(), r.r.data() };
            if (! w->writeFromFloatArrays (ch, 2, r.size())) return false;
        }
        f.deleteFile();
        return tmp.moveFileTo (f);
    }

    void run() override
    {
        const nb::NoTinyNumbers noTiny;
        juce::StringArray written; juce::String message;
        opt.folder.createDirectory();
        // Never over an earlier export: Ableton may be playing that very file. The whole of this one gets the next free number.
        const auto wanted = juce::File::createLegalFileName (opt.name.isEmpty() ? "NeoBeat" : opt.name); auto base = wanted;
        const auto taken = [&] { return opt.folder.getChildFile (base + ".wav").exists() || opt.folder.getChildFile (base + ".mid").exists() || opt.folder.getNumberOfChildFiles (juce::File::findFiles, base + " - *.wav") > 0; };
        for (int k = 2; k < 1000 && taken(); ++k) base = wanted + " " + juce::String (k).paddedLeft ('0', 2);
        int jobs = (opt.wav ? 1 : 0), doneJobs = 0;
        std::vector<int> stemLanes;
        if (opt.stems)
        {
            double start = 0.0; nb::exportBeats (*inputs, opt.range, start);
            for (int lane = 0; lane < kPads; ++lane)
            {
                bool any = false; if (inputs->mute[(size_t) lane]) continue;
                for (const auto& sc : inputs->scenes) for (int s = 0; s < sc.length && ! any; ++s) any = sc.steps[(size_t) lane][(size_t) s].vel > 0;
                if (any) stemLanes.push_back (lane);
            }
            for (size_t c = 0; c < copyScenes.size(); ++c)                    // and those of the later Drums layers, unless they wait for a key
                for (int lane = 0; lane < kPads; ++lane)
                {
                    const auto& d = inputs->project.drums[c]; bool any = false; if (d.pads[(size_t) lane].mute || d.mode != 0) continue;
                    for (const auto& sc : copyScenes[c]) for (int s = 0; s < sc.length && ! any; ++s) any = sc.steps[(size_t) lane][(size_t) s].vel > 0;
                    if (any) stemLanes.push_back ((int) (c + 1) * kPads + lane);
                }
            jobs += (int) stemLanes.size();
        }
        auto progress = [&] (float f) { proc.exportDone.store ((doneJobs + juce::jlimit (0.0f, 1.0f, f)) / (float) std::max (1, jobs)); return ! threadShouldExit(); };
        if (opt.wav && ! threadShouldExit())
        {
            const auto f = opt.folder.getChildFile (base + ".wav");
            if (writeWav (f, nb::renderSong (*inputs, sr, opt.range, master, -1, progress, [this] (nb::Workstation& w) { giveDrums (w); }))) written.add (f.getFullPathName());
            else if (! threadShouldExit()) message = "Could not write " + f.getFullPathName();
            ++doneJobs;
        }
        for (int lane : stemLanes)
        {
            if (threadShouldExit()) break;
            const int layer = lane / kPads - 1, pad = lane % kPads;                 // (layer -1: the first)
            const auto f = opt.folder.getChildFile (base + " - " + (layer >= 0 ? "Drums " + juce::String (layer + 2) + " " : juce::String()) + juce::String (pad + 1).paddedLeft ('0', 2) + " " + juce::File::createLegalFileName (laneNames[lane]) + ".wav");
            const auto alone = [&] (nb::Workstation& w) { if (layer >= 0) giveDrums (w, layer, pad); };
            if (writeWav (f, nb::renderSong (*inputs, sr, opt.range, master, lane, progress, alone))) written.add (f.getFullPathName());
            ++doneJobs;
        }
        if (opt.midi && ! threadShouldExit())
        {
            double start = 0.0; const double beats = nb::exportBeats (*inputs, opt.range, start);
            const float sw = opt.straightMidi ? -1.0f : nb::heardSwing (*inputs); auto notes = nb::songNotes (*inputs, opt.range, sw);
            for (size_t c = 0; c < copyScenes.size(); ++c) nb::addLayerNotes (notes, *inputs, opt.range, sw, (int) c + 1, copyScenes[c]);
            std::vector<std::string> names; for (int l = 0; l < laneNames.size(); ++l) names.push_back (((l >= kPads ? "Drums " + juce::String (l / kPads + 1) + " " : juce::String()) + laneNames[l]).toStdString());
            const auto bytes = nb::writeMidiFile (notes, inputs->bpm, beats, names);
            const auto f = opt.folder.getChildFile (base + ".mid");
            if (f.replaceWithData (bytes.data(), bytes.size())) written.add (f.getFullPathName());
            else message = "Could not write " + f.getFullPathName();
        }
        if (message.isEmpty()) message = threadShouldExit() ? "Stopped." : (written.isEmpty() ? "Nothing was written." : juce::String (written.size()) + (written.size() == 1 ? " file" : " files") + " in " + opt.folder.getFullPathName());
        { const juce::ScopedLock l (proc.exportLock); proc.exportMessage = message; proc.exportFiles = written; }
        proc.exportDone.store (1.0f);
        proc.exportBusy.store (false);
    }

    NeoBeatProcessor& proc; ExportOptions opt; std::unique_ptr<nb::RenderInputs> inputs; float sr, master; juce::StringArray laneNames;
    std::unique_ptr<nb::DrumsLiveState> drums;
    std::vector<std::vector<nb::Pattern>> copyScenes;       // [layer after the first][scene]
};

bool NeoBeatProcessor::startExport (const ExportOptions& o)
{
    if (exportBusy.load()) return false;
    exportThread.reset();
    juce::StringArray names; for (int d = 0; d <= (int) project.drums.size(); ++d) for (int p = 0; p < kPads; ++p) names.add (laneName (d, p));
    auto in = renderInputs();
    if (! hostSynced.load()) in->bpm = tempoParam->load();
    { const juce::ScopedLock l (exportLock); exportMessage.clear(); exportFiles.clear(); }
    exportDone.store (0.0f); exportBusy.store (true);
    auto st = shared::Settings::load(); st.exportFolder = o.folder.getFullPathName(); st.save();
    exportThread = std::make_unique<ExportThread> (*this, o, std::move (in), (float) (prepared ? sampleRate : 48000.0), masterParam->load(), names);
    exportThread->startThread();
    return true;
}

// ------------------------------------------------------------------ user presets

juce::File NeoBeatProcessor::userRoot()
{
    return shared::programData().getChildFile ("Marbelite").getChildFile ("NeoBeat").getChildFile ("Presets");
}

juce::StringArray NeoBeatProcessor::userPresets (const juce::String& section) const
{
    juce::StringArray names;
    for (const auto& f : userRoot().getChildFile (section).findChildFiles (juce::File::findFiles, false, "*.nbp"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

std::unique_ptr<juce::XmlElement> NeoBeatProcessor::sectionXml (const juce::String& section)
{
    auto e = std::make_unique<juce::XmlElement> ("NEOBEAT_PRESET");
    e->setAttribute ("section", section);
    if (section == "OneShot") io::writeOneShot (*e->createNewChildElement ("ONESHOT"), project.matrix.oneShot);
    else if (section == "Sample") io::writeSample (*e->createNewChildElement ("SAMPLE"), project.matrix.sample);
    else if (section == "Sequencer") io::writeSeq (*e->createNewChildElement ("SEQ"), project.matrix.seq);
    else if (section == "Grid") io::writeGrid (*e->createNewChildElement ("GRID"), project.grid);
    else if (section == "KeyMap") io::writeKeyMap (*e->createNewChildElement ("KEYMAP"), project.keymap);
    else if (section == "Mod") io::writeMod (*e->createNewChildElement ("MOD"), project.mod);
    else if (section == "Pattern")
    {
        auto p = std::make_unique<nb::Pattern>(); pattern.snapshot (*p);
        auto* pe = e->createNewChildElement ("PATTERN"); io::writePattern (*pe, *p);
        pe->setAttribute ("swing", (double) swingParam->load()); pe->setAttribute ("tempo", (double) tempoParam->load());
    }
    else if (section == "Kit")
    {
        auto* ke = e->createNewChildElement ("KIT");
        auto state = apvts.copyState();
        for (int i = 0; i < state.getNumChildren(); ++i)
        {
            auto c = state.getChild (i);
            const auto id = c.getProperty ("id").toString();
            if (id.startsWith ("p")) ke->setAttribute (id, (double) c.getProperty ("value"));
        }
        for (int p = 0; p < kPads; ++p) if (const auto s = laneSound (p); s.isNotEmpty()) ke->setAttribute ("sample" + juce::String (p), s);
        io::writeLanes (*e, project);
    }
    return e;
}

void NeoBeatProcessor::applySectionXml (const juce::String& section, const juce::XmlElement& e)
{
    if (section == "OneShot") { if (auto* c = e.getChildByName ("ONESHOT")) io::readOneShot (*c, project.matrix.oneShot); }
    else if (section == "Sample") { if (auto* c = e.getChildByName ("SAMPLE")) io::readSample (*c, project.matrix.sample); }
    else if (section == "Sequencer") { if (auto* c = e.getChildByName ("SEQ")) io::readSeq (*c, project.matrix.seq); }
    else if (section == "Grid") { if (auto* c = e.getChildByName ("GRID")) io::readGrid (*c, project.grid); }
    else if (section == "KeyMap") { if (auto* c = e.getChildByName ("KEYMAP")) io::readKeyMap (*c, project.keymap); }
    else if (section == "Mod") { if (auto* c = e.getChildByName ("MOD")) io::readMod (*c, project.mod); }
    else if (section == "Pattern")
    {
        if (auto* c = e.getChildByName ("PATTERN"))
        {
            auto p = std::make_unique<nb::Pattern>(); io::readPattern (*c, *p); pattern.load (*p);
            setParam ("swing", (float) io::numberIn (*c, "swing", 0.62)); setParam ("tempo", (float) io::numberIn (*c, "tempo", 120.0));
        }
    }
    else if (section == "Kit")
    {
        if (auto* c = e.getChildByName ("KIT"))
        {
            for (int i = 0; i < c->getNumAttributes(); ++i)
            {
                const auto name = c->getAttributeName (i);
                if (name.startsWith ("sample")) continue;
                setParam (name, (float) io::numberIn (*c, name));
            }
            for (int p = 0; p < kPads; ++p)
            {
                setLaneSound (p, c->getStringAttribute ("sample" + juce::String (p)));
            }
            for (int p = 0; p < kPads; ++p) laneEffectsOff (p);
            if (auto* ls = e.getChildByName ("LANES")) io::readLanes (*ls, project);
            else hollowSwitchesFromKnobs();                  // a kit saved before the switches existed
        }
    }
    reloadProjectFiles();
    projectChanged();
}

bool NeoBeatProcessor::saveUserPreset (const juce::String& section, const juce::String& name)
{
    const auto dir = userRoot().getChildFile (section);
    if (! dir.createDirectory()) return false;
    // keep the samples: copy every referenced file next to the presets
    const auto smpDir = userRoot().getChildFile ("Samples");
    smpDir.createDirectory();
    auto keepFile = [&] (std::string& path)
    {
        if (path.empty()) return;
        const juce::File f (path);
        if (! f.existsAsFile() || f.isAChildOf (smpDir)) return;
        // (another file with the same name is another sound: it gets a number)
        auto dst = smpDir.getChildFile (f.getFileName());
        if (dst.existsAsFile() && ! dst.hasIdenticalContentTo (f)) dst = freeFile (smpDir, f.getFileNameWithoutExtension(), f.getFileExtension());
        if (! dst.existsAsFile()) f.copyFileTo (dst);
        if (dst.existsAsFile()) { path = dst.getFullPathName().toStdString(); loadFile (dst); }
    };
    if (section == "Sample") keepFile (project.matrix.sample.file);
    if (section == "Grid") for (auto& f : project.grid.files) keepFile (f);
    if (section == "KeyMap") for (auto& z : project.keymap.zones) keepFile (z.file);
    auto e = sectionXml (section);
    if (section == "Kit")
        if (auto* k = e->getChildByName ("KIT"))
            for (int p = 0; p < kPads; ++p)
            {
                const auto attr = "sample" + juce::String (p);
                if (! k->hasAttribute (attr)) continue;
                std::string path = k->getStringAttribute (attr).toStdString();
                keepFile (path);
                k->setAttribute (attr, juce::String (path));
            }
    return e->writeTo (freeFile (dir, name, ".nbp"));              // always a new file, numbered when the name is taken (the user, 22 December)
}

bool NeoBeatProcessor::loadUserPreset (const juce::String& section, const juce::String& name)
{
    const auto f = userRoot().getChildFile (section).getChildFile (name + ".nbp");
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("NEOBEAT_PRESET")) return false;
    applySectionXml (section, *xml);
    return true;
}

// ------------------------------------------------------------------ state

void NeoBeatProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    {
        const juce::ScopedLock sl (keptLock);
        if (kept.getSize() > 0) { destData = kept; return; }
    }
    onWindowThread ([&] { copyXmlToBinary (*stateXml(), destData); });
}
// A host may save, restore or change the program from threads of its own, and from several at once. Everything that reads or changes
// the project runs on the window's thread, so this goes there too, and waits for it. Should that thread be waiting for this one, it is
// done here, one thread at a time: two that had waited in vain used to do it together, and took each other's memory apart (Apple's
// checker, 23 December 2026).
void NeoBeatProcessor::onWindowThread (std::function<void()> what)
{
    const auto alone = [this, what = std::move (what)] { const std::lock_guard<std::recursive_mutex> mine (turn); what(); };
    const auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread()) { alone(); return; }
    struct Job { std::function<void()> what; std::atomic<bool> taken { false }; juce::WaitableEvent done; };
    auto job = std::make_shared<Job>(); job->what = alone;
    juce::MessageManager::callAsync ([job] { if (! job->taken.exchange (true)) { job->what(); job->done.signal(); } });
    if (job->done.wait (2000)) return;
    if (job->taken.exchange (true)) job->done.wait (-1); else job->what();
}
void NeoBeatProcessor::keepForHost (const juce::XmlElement* before)
{
    juce::MemoryBlock m;
    if (before != nullptr) copyXmlToBinary (*before, m);
    const juce::ScopedLock sl (keptLock);
    kept.swapWith (m);
}

// Everything NeoBeat is, as one element: what the host keeps with a set, and what a whole preset carries (step 7)
std::unique_ptr<juce::XmlElement> NeoBeatProcessor::stateXml()
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    auto* scenes = xml->createNewChildElement ("SCENES");
    scenes->setAttribute ("edit", pattern.scene());
    auto p = std::make_unique<nb::Pattern>();
    for (int s = 0; s < nb::kNumScenes; ++s)
    {
        pattern.snapshotScene (s, *p);
        auto* se = scenes->createNewChildElement ("SCENE"); se->setAttribute ("index", s);
        io::writePattern (*se, *p);
    }
    auto* meta = xml->createNewChildElement ("META");
    meta->setAttribute ("preset", currentPreset.load());
    meta->setAttribute ("kit", currentKit.load());
    meta->setAttribute ("version", nb::kVersion);
    meta->setAttribute ("njq", currentNjq);
    meta->setAttribute ("editorScale", (double) editorScale.load());
    auto* smp = xml->createNewChildElement ("SAMPLES");
    for (int pad = 0; pad < kPads; ++pad) if (const auto s = laneSound (pad); s.isNotEmpty()) smp->setAttribute ("p" + juce::String (pad), s);
    xml->addChildElement (io::toXml (project).release());
    writeCopyScenes (*xml);
    writeJack (*xml, jack, jackLockSeed, jackMask());
    writeBands (*xml, bandsState);
    return xml;
}

// IDM Jack's panel and the include list it shares with ROLL. Whether it is held is the host parameter "jack", saved with
// the others - and let go again on load (setStateInformation).
void NeoBeatProcessor::writeJack (juce::XmlElement& xml, const nsr::JackSettings& jack, bool lockSeed, uint32_t lanes)
{
    auto* j = xml.createNewChildElement ("JACK");
    j->setAttribute ("density", jack.density);     j->setAttribute ("extremity", jack.extremity);
    j->setAttribute ("swing", jack.swing);         j->setAttribute ("repeat", jack.repeatProb);
    j->setAttribute ("window", jack.windowSteps);  j->setAttribute ("recall", jack.recallProb);
    j->setAttribute ("memory", jack.memory);       j->setAttribute ("division", jack.division);
    j->setAttribute ("retrig", jack.maxRetriggers); j->setAttribute ("timingMax", jack.timingMaxMs);
    j->setAttribute ("replace", jack.replace);     j->setAttribute ("recovery", jack.recoveryBars);
    j->setAttribute ("self", jack.selfRandomise);  j->setAttribute ("seed", juce::String ((juce::int64) jack.seed));
    j->setAttribute ("lock", lockSeed);
    int axes = 0; for (int i = 0; i < (int) nsr::ChaosAxis::Count; ++i) axes |= jack.axis[i] ? (1 << i) : 0;
    j->setAttribute ("axes", axes); j->setAttribute ("effects", true);
    j->setAttribute ("lanes", (int) lanes);
}

// BANDS: the bank and where each band stands. The sends are host parameters, saved with them.
void NeoBeatProcessor::writeBands (juce::XmlElement& xml, const bc::BandsState& bands)
{
    const auto& d = bands.dsp;
    auto* b = xml.createNewChildElement ("BANDS");
    b->setAttribute ("startHz", d.startHz); b->setAttribute ("finishHz", d.finishHz); b->setAttribute ("q", d.q);
    b->setAttribute ("length", d.length);
    b->setAttribute ("startTime", d.startTimeMs); b->setAttribute ("finishTime", d.finishTimeMs);
    b->setAttribute ("startFb", d.startFeedback); b->setAttribute ("finishFb", d.finishFeedback);
    b->setAttribute ("startLevel", d.startLevel); b->setAttribute ("finishLevel", d.finishLevel);
    b->setAttribute ("startLfoHz", d.startLfoHz); b->setAttribute ("finishLfoHz", d.finishLfoHz);
    b->setAttribute ("startLfoMs", d.startLfoMs); b->setAttribute ("finishLfoMs", d.finishLfoMs);
    b->setAttribute ("sideOffset", d.sideOffset); b->setAttribute ("sideFb", d.sideFeedback);
    b->setAttribute ("startInter", d.startInterMs); b->setAttribute ("finishInter", d.finishInterMs);
    b->setAttribute ("interLfoHz", d.interLfoHz); b->setAttribute ("interLfoAmt", d.interLfoAmt);
    b->setAttribute ("dry", d.dry); b->setAttribute ("wet", d.wet);
    b->setAttribute ("placed", bands.placed);
    for (int i = 0; i < bc::BandsState::kBands; ++i)
    {
        const auto& pl = bands.place[(size_t) i];
        auto* e = b->createNewChildElement ("BAND");
        e->setAttribute ("i", i); e->setAttribute ("on", pl.on); e->setAttribute ("x", pl.x); e->setAttribute ("y", pl.y);
        e->setAttribute ("width", pl.width); e->setAttribute ("locked", pl.locked); e->setAttribute ("travel", (int) pl.travel);
        e->setAttribute ("bars", pl.bars); e->setAttribute ("depth", pl.depth); e->setAttribute ("phase", pl.phase);
        e->setAttribute ("seed", (int) pl.seed);
    }
}

void NeoBeatProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    stateRestored.store (true);
    onWindowThread ([&]
    {
        applyState (*xml, Apply::Host);
        showStart.store (project.inUse == 0);  // a project reopens where it was left; one still empty, on the start screen
    });
}

// how: Host - a set reopening (editor size and all); Preset - a preset loaded by hand (the host hears the new
// values once, as one change); Audition - a preset tried from the browser (nothing reaches the host: tempo and
// swing included, fix 8). Lock keeps parts of what is playing (the browser's Lock).
// A new NeoBeat whose window opens on the start screen starts fresh (the user, 19 Dec): no layer until one is
// chosen there, and no sequence. Not for a project reopened, nor when a default preset is set.
void NeoBeatProcessor::startFresh()
{
    if (freshDone || stateRestored.load() || shared::Settings::load().startupNjq.isNotEmpty()) return;
    freshDone = true;
    project.inUse = 0;
    nb::Pattern empty; empty.length = 32;
    for (int s = 0; s < nb::kNumScenes; ++s) pattern.loadScene (s, empty);
    projectChanged();
    undoCommit (0);
}

// was a set saved by version a.b.c or a later one? (a set without a number is older than the numbers)
static bool savedSince (const juce::String& version, int a, int b, int c)
{
    const auto n = juce::StringArray::fromTokens (version, ".", ""); const int want[] = { a, b, c };
    for (int k = 0; k < 3; ++k) if (const int have = n[k].getIntValue(); have != want[k]) return have > want[k];
    return true;
}

void NeoBeatProcessor::applyState (juce::XmlElement& xmlIn, Apply how, uint32_t lock)
{
    if (how != Apply::Audition) freshDone = true;
    project.inUse = 15;            // a state from before step 8 has all four first layers (one that says otherwise sets it below)
    // the parts the browser's Lock keeps, taken before anything changes
    std::unique_ptr<juce::XmlElement> keep;
    if (lock != 0) keep = stateXml();
    auto owned = std::make_unique<juce::XmlElement> (xmlIn);
    auto* xml = owned.get();
    if (keep != nullptr) mergeLocked (*xml, *keep, lock);
    // Saved by 3.1.0 or before: a lane of the first kit may say 0.9999999 where it names sound 1. It played sound 0 (see the
    // constructor), and opens with the sound that was heard.
    if (const auto* meta = xml->getChildByName ("META"); meta == nullptr || ! savedSince (meta->getStringAttribute ("version"), 3, 1, 1))
        for (auto* pe : xml->getChildWithTagNameIterator ("PARAM"))
            if (const auto id = pe->getStringAttribute ("id"); id.startsWith ("p") && id.endsWith ("_sound")) pe->setAttribute ("value", std::floor (io::numberIn (*pe, "value", 0.0)));
    auto p = std::make_unique<nb::Pattern>();
    if (auto* scenes = xml->getChildByName ("SCENES"))
    {
        for (int s = 0; s < nb::kNumScenes; ++s) { *p = nb::Pattern(); pattern.loadScene (s, *p); }
        for (auto* se : scenes->getChildWithTagNameIterator ("SCENE"))
        {
            const int s = se->getIntAttribute ("index", -1);
            if (s >= 0 && s < nb::kNumScenes) { io::readPattern (*se, *p); pattern.loadScene (s, *p); }
        }
        pattern.edit.store (juce::jlimit (0, nb::kNumScenes - 1, scenes->getIntAttribute ("edit", 0)));
    }
    else if (auto* pat = xml->getChildByName ("PATTERN"))
    {   // a 2.0 project: its one pattern is scene A
        io::readPattern (*pat, *p); pattern.loadScene (0, *p);
        nb::Pattern empty; empty.length = p->length;
        for (int s = 1; s < nb::kNumScenes; ++s) pattern.loadScene (s, empty);
        pattern.edit.store (0);
    }
    if (auto* meta = xml->getChildByName ("META"))
    {
        currentPreset.store (juce::jlimit (-1, nb::numPatterns() - 1, meta->getIntAttribute ("preset", 0)));
        currentKit.store (juce::jlimit (0, (int) nb::kits().size() - 1, meta->getIntAttribute ("kit", 0)));
        if (how == Apply::Host)
        {
            currentNjq = meta->getStringAttribute ("njq");
            editorScale.store ((float) io::numberIn (*meta, "editorScale", 0.0));     // a preset keeps the window as it is
        }
    }
    const auto* projectXml = xml->getChildByName ("PROJECT");
    const bool hasLaneSwitches = projectXml != nullptr && projectXml->getChildByName ("LANES") != nullptr;
    if (projectXml != nullptr) io::fromXml (*projectXml, project);
    else project = nb::Project();
    readCopyScenes (*xml);
    reloadProjectFiles();
    std::unique_ptr<juce::XmlElement> smpCopy;
    if (auto* smp = xml->getChildByName ("SAMPLES")) smpCopy = std::make_unique<juce::XmlElement> (*smp);
    if (auto* j = xml->getChildByName ("JACK"))
    {
        nsr::JackSettings d;
        jack.density = (float) io::numberIn (*j, "density", d.density);
        jack.extremity = (float) io::numberIn (*j, "extremity", d.extremity);
        jack.swing = (float) io::numberIn (*j, "swing", d.swing);
        jack.repeatProb = (float) io::numberIn (*j, "repeat", d.repeatProb);
        jack.windowSteps = j->getIntAttribute ("window", d.windowSteps);
        jack.recallProb = (float) io::numberIn (*j, "recall", d.recallProb);
        jack.memory = j->getIntAttribute ("memory", d.memory);
        jack.division = j->getIntAttribute ("division", d.division);
        jack.maxRetriggers = j->getIntAttribute ("retrig", d.maxRetriggers);
        jack.timingMaxMs = (float) io::numberIn (*j, "timingMax", d.timingMaxMs);
        jack.replace = j->getBoolAttribute ("replace", d.replace);
        jack.recoveryBars = (float) io::numberIn (*j, "recovery", d.recoveryBars);
        jack.selfRandomise = (float) io::numberIn (*j, "self", d.selfRandomise);
        jack.seed = (uint64_t) j->getStringAttribute ("seed", "1").getLargeIntValue();
        jack.tidy();
        jackLockSeed = j->getBoolAttribute ("lock", false);
        const int axes = j->getIntAttribute ("axes", 0x1f);
        for (int i = 0; i < (int) nsr::ChaosAxis::Count; ++i) jack.axis[i] = (axes >> i) & 1;
        if (! j->getBoolAttribute ("effects", false)) jack.axis[(int) nsr::ChaosAxis::Effect] = false;      // saved before Jack could reach the effects: as it sounded
        const uint32_t lanes = (uint32_t) j->getIntAttribute ("lanes", 0xffff);
        auto& list = chaos.allTargets();
        for (int p = 0; p < kPads && p < (int) list.size(); ++p) list[(size_t) p].on = (lanes >> p) & 1u;
        jackApply();
    }
    if (auto* b = xml->getChildByName ("BANDS"))
    {
        bc::BandsState def;
        auto& d = bandsState.dsp; const auto& dd = def.dsp;
        auto f = [&] (const char* k, float v) { return (float) io::numberIn (*b, k, v); };
        d.startHz = f ("startHz", dd.startHz); d.finishHz = f ("finishHz", dd.finishHz); d.q = f ("q", dd.q);
        d.length = f ("length", dd.length);
        d.startTimeMs = f ("startTime", dd.startTimeMs); d.finishTimeMs = f ("finishTime", dd.finishTimeMs);
        d.startFeedback = f ("startFb", dd.startFeedback); d.finishFeedback = f ("finishFb", dd.finishFeedback);
        d.startLevel = f ("startLevel", dd.startLevel); d.finishLevel = f ("finishLevel", dd.finishLevel);
        d.startLfoHz = f ("startLfoHz", dd.startLfoHz); d.finishLfoHz = f ("finishLfoHz", dd.finishLfoHz);
        d.startLfoMs = f ("startLfoMs", dd.startLfoMs); d.finishLfoMs = f ("finishLfoMs", dd.finishLfoMs);
        d.sideOffset = b->getIntAttribute ("sideOffset", dd.sideOffset); d.sideFeedback = f ("sideFb", dd.sideFeedback);
        d.startInterMs = f ("startInter", dd.startInterMs); d.finishInterMs = f ("finishInter", dd.finishInterMs);
        d.interLfoHz = f ("interLfoHz", dd.interLfoHz); d.interLfoAmt = f ("interLfoAmt", dd.interLfoAmt);
        d.dry = f ("dry", dd.dry); d.wet = f ("wet", dd.wet);
        bandsState.placed = b->getBoolAttribute ("placed", def.placed);
        for (auto* e : b->getChildWithTagNameIterator ("BAND"))
        {
            const int i = e->getIntAttribute ("i", -1);
            if (i < 0 || i >= bc::BandsState::kBands) continue;
            auto& pl = bandsState.place[(size_t) i]; const auto& dp = def.place[(size_t) i];
            pl.on = e->getBoolAttribute ("on", dp.on); pl.x = (float) io::numberIn (*e, "x", dp.x); pl.y = (float) io::numberIn (*e, "y", dp.y);
            pl.width = (float) io::numberIn (*e, "width", dp.width); pl.locked = e->getBoolAttribute ("locked", dp.locked);
            pl.travel = (nsr::Travel) juce::jlimit (0, (int) nsr::Travel::Count - 1, e->getIntAttribute ("travel", (int) dp.travel));
            pl.bars = (float) io::numberIn (*e, "bars", dp.bars); pl.depth = (float) io::numberIn (*e, "depth", dp.depth);
            pl.phase = (float) io::numberIn (*e, "phase", dp.phase); pl.seed = (uint32_t) e->getIntAttribute ("seed", (int) dp.seed);
        }
        bandsState.tidy();
        bandsApply();
    }
    else { bandsState = bc::BandsState(); bandsApply(); }
    for (auto* name : { "PATTERN", "SCENES", "META", "SAMPLES", "PROJECT", "JACK", "BANDS", "DRUMSSCENES" })
        while (auto* c = xml->getChildByName (name)) xml->removeChildElement (c, true);
    nsr::dropLostNumbers (*xml);
    if (how == Apply::Host) apvts.replaceState (juce::ValueTree::fromXml (*xml));
    else
        for (auto* pe : xml->getChildWithTagNameIterator ("PARAM"))
            if (const auto id = pe->getStringAttribute ("id"); id != "jack" && id != "run")      // (a preset saved while it played doesn't start by itself, and none stops what is playing)
                if (auto* prm = apvts.getParameter (id)) setQuietly (id, (float) io::numberIn (*pe, "value", prm->convertFrom0to1 (prm->getDefaultValue())), how);
    if (! hasLaneSwitches) hollowSwitchesFromKnobs();     // saved before the switches: its Hollow plays as it did
    // IDM Jack is held through a host parameter, and host parameters are saved with the session, so
    // a session saved mid-seizure would open seizing. It opens let go; automation, if there is any,
    // takes it from there. The same for NeoBeat's own play: a set, or the program, opens silent.
    if (how == Apply::Host) for (auto* held : { "jack", "run" }) if (auto* prm = apvts.getParameter (held)) prm->setValueNotifyingHost (0.0f);
    for (int pad = 0; pad < kPads; ++pad) setLaneSound (pad, smpCopy != nullptr ? smpCopy->getStringAttribute ("p" + juce::String (pad)) : juce::String());
    projectChanged();
    if (how == Apply::Host)
    {   // a restored project starts with a clean history
        baselineValid = false;
        for (auto& h : history) { h.undo.clear(); h.redo.clear(); }
    }
}

// A preset's parameter. Loaded by hand, the host hears it as any change. Auditioned, only the sound hears it:
// the value NeoBeat plays from is set and the parameter itself is left alone, so the host, its undo and its
// automation see nothing (fix 8: tempo and swing included), and closing the browser puts back what was there.
void NeoBeatProcessor::setQuietly (const juce::String& id, float plain, Apply how)
{
    auto* prm = apvts.getParameter (id);
    if (prm == nullptr) return;
    const float norm = prm->convertTo0to1 (plain);
    if (how != Apply::Audition) { prm->setValueNotifyingHost (norm); return; }
    if (auto* raw = apvts.getRawParameterValue (id)) raw->store (prm->convertFrom0to1 (norm));
}

// After auditioning: every value back to what its parameter holds (the parameters were never changed).
void NeoBeatProcessor::endAudition()
{
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto* raw = apvts.getRawParameterValue (rp->getParameterID())) raw->store (rp->convertFrom0to1 (rp->getValue()));
}

juce::AudioProcessorEditor* NeoBeatProcessor::createEditor() { lookForMissing(); return new NeoBeatEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NeoBeatProcessor(); }
