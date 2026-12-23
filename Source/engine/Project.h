// NeoBeat 2.0 — the project: everything the editor edits apart from the pad macros and the main
// pattern (those stay host parameters / the PatternStore). Plain data, no framework code: the
// plugin serialises it, the render worker copies it, the tests build it by hand.
//
//   Pad FX       3 inserts per pad
//   Windows      Friction Stretch and Bounce Delay, 8 slots each; a slot listens to a pad, a grid row
//                or a One Shot cell and adds its effect to the hit (or takes the hit's place)
//   Key map      zones on a key x velocity grid, in layers: every note lands here
//   Matrixxxer   Sequencer (drawn marks), One Shot (an effect on a hit), Sample (effect boxes on a sample)
//   Grid         the Blip-style panel: a folder of samples, 64 x 64 painted cells, 16 patterns
//   Mod          the dock's sources, the routes from them to knobs, and per-pad algorithms
#pragma once

#include "MatrixxxerFx.h"
#include "Rt.h"
#include "../neobeat/engine/Sequencer.h"
#include "../dsp/ChainSettings.h"
#include "../neobeat/shared/StereoRoom.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nb
{
constexpr int kNumPads = 16;
constexpr int kNumSlots = 8;
constexpr int kNumInserts = 3;

// ------------------------------------------------------------------ windows
enum class SourceKind : uint8_t { None, Pad, GridRow, Cell };
struct SlotSource { SourceKind kind = SourceKind::None; int index = 0; };

struct FsSlot
{
    bool on = false;
    SlotSource src;
    StretchParams p = StretchParams::fresh();
    float level = 1.0f;
    bool replace = true;     // true: the stretch replaces the dry hit (an accent); false: added on top
};

struct BdSlot
{
    bool on = false;
    SlotSource src;
    BounceParams p = BounceParams::fresh();
    float level = 0.7f;
    bool replace = false;    // a delay: the dry hit stays
};

struct PadFx { std::array<CellFx, kNumInserts> inserts {}; };

// ------------------------------------------------------------------ layers (NeoBeat 3.0, step 3)
// A layer's place in the mix, set on its card in the layer panel. Which sounds belong to which layer: Rt.h, Layer.
struct LayerMix
{
    float levelDb = 0.0f;       // -60 .. +12
    bool mute = false, solo = false;
    // What the layer hears from outside (MIDI, and NeoBeat's own keyboard): a key range, a velocity range and a
    // MIDI channel (0: every channel). The sequencer's own hits are not filtered: they are the layer playing.
    int keyLo = 0, keyHi = 127, velLo = 1, velHi = 127, channel = 0;
    // channel 0 here: a note from NeoBeat's own keyboard, which has no channel
    bool hears (int note, int velocity, int fromChannel) const noexcept
    {
        return note >= keyLo && note <= keyHi && velocity >= velLo && velocity <= velHi
            && (channel == 0 || fromChannel == 0 || fromChannel == channel);
    }
    bool operator== (const LayerMix& o) const
    {
        return levelDb == o.levelDb && mute == o.mute && solo == o.solo && keyLo == o.keyLo && keyHi == o.keyHi
            && velLo == o.velLo && velHi == o.velHi && channel == o.channel;
    }
};
inline const char* layerName (int layer)
{
    static const char* n[] = { "Drums", "Matrixxxer", "Layermax", "Sampler", "Drums 2", "Drums 3", "Drums 4", "Sampler 2", "Sampler 3", "Sampler 4" };
    return n[layer < 0 || layer >= kNumLayers ? 0 : layer];
}

// ------------------------------------------------------------------ key map
// Sequence (step 8): keys in the zone start a Drums layer's sequence (index 0-3) in KEY mode, from any keys (the user,
// 19 Dec); the zone's root plays it as written. A Drums layer with no such zone is mapped across every key, C3 as written.
// Scene (step 9): a key switches the first Drums layer to a scene (index 0-3) at the next bar, and the same key again
// gives the chain back. Jack: IDM Jack is held while the key is down.
enum class ZoneSource : uint8_t { Pad, Sample, Kit, OneShot, GridPattern, Sequence, Scene, Jack };
struct Zone
{
    std::string name;
    int layer = 0;
    int loKey = 36, hiKey = 36, loVel = 1, hiVel = 127, root = 36;
    ZoneSource src = ZoneSource::Pad;
    int index = 0;            // pad, kit, One Shot preset or grid pattern
    std::string file;         // Sample zones
    float tune = 0.0f, gainDb = 0.0f, pan = 0.0f;
    bool keytrack = false;    // pitch follows the key (from the root)
    int rrGroup = 0;          // > 0: zones of a group take turns
    int choke = 0;
    CellFx fx;                // an effect on this zone's hits
    int sampler = 0;          // a Sample or Kit zone: which Sampler layer it belongs to (0..3, step 4)
};

// The layer a key-map zone belongs to: a sample, or a kit spread across the keys, is the Sampler's; a Layermax
// pattern is Layermax's; a lane or a One Shot preset is Drums'.
inline int zoneLayer (const Zone& z) noexcept
{
    return z.src == ZoneSource::Sample || z.src == ZoneSource::Kit ? samplerLayer (std::max (0, std::min (z.sampler, kMaxSamplers - 1)))
         : z.src == ZoneSource::GridPattern ? kLayerGrid
         : z.src == ZoneSource::Sequence ? drumsLayer (std::max (0, std::min (z.index, kMaxDrums - 1))) : kLayerDrums;
}
struct ZoneLayer { std::string name; uint32_t colour = 0xff7fe0d0; bool on = true; };

struct KeyMapState
{
    std::vector<ZoneLayer> layers;
    std::vector<Zone> zones;
    static KeyMapState drumMap()
    {
        KeyMapState k;
        k.layers.push_back ({ "Drums", 0xff7fe0d0, true });
        for (int p = 0; p < kNumPads; ++p)
        {
            Zone z; z.name = "Pad " + std::to_string (p + 1); z.loKey = z.hiKey = z.root = 36 + p; z.index = p;
            k.zones.push_back (z);
        }
        return k;
    }
};

// ------------------------------------------------------------------ Matrixxxer: One Shot
struct OneShotCell
{
    int pad = 0, step = 0, span = 2;   // sits on the hit at (pad, step); reaches `span` steps
    float height = 0.5f;               // sets the effect's main control
    CellFx fx;
    int scene = 0;                     // which scene's hit (A..D)
};
struct OneShotPreset { std::string name = "INIT"; std::vector<OneShotCell> cells; };

// ------------------------------------------------------------------ Matrixxxer: Sample
struct SampleOp
{
    int c0 = 0, c1 = 4;                    // cells (of 32) it spans in time
    float fLo = 200.0f, fHi = 4000.0f;     // the band it acts on; the rest passes untouched
    CellFx fx;
    float mix = 1.0f;
};
struct SamplePreset
{
    std::string name = "INIT";
    int pad = 15;                 // the pad that plays the result
    std::string file;             // empty: the pad's own hit is the sample
    float seconds = 2.0f;         // length when the pad's hit is the sample
    std::vector<SampleOp> ops;
};

// ------------------------------------------------------------------ Matrixxxer: Sequencer (draw with sound)
enum class MarkType : uint8_t { Dot, Dash, Warble, Tick, Spray };
enum class MarkEngine : uint8_t { Add, FM, FFT, Smp };
struct Mark
{
    MarkType type = MarkType::Dot;
    float start = 0.0f, length = 1.0f;   // grid steps
    int row = 12;                        // 0 .. kRows-1 from the bottom: degrees of the song scale
    float intensity = 0.6f;              // brightness / FM index / grain density
    float inertia = 0.08f;               // seconds of glide and swell
    float level = 0.8f;
    float depth = 35.0f, rate = 6.0f;    // warble: cents and Hz
    float pan = 0.0f;
};
struct SeqPreset
{
    static constexpr int kRows = 36;     // three octaves of the scale... capped at 36 rows
    std::string name = "INIT";
    MarkEngine engine = MarkEngine::Add;
    int root = 0;                        // 0 = C
    int scale = 2;                       // index into scaleNames()
    int grid = 1;                        // 0 1/16, 1 1/16T, 2 1/8T, 3 1/32
    int bars = 4;
    bool mirror = false;                 // marks speak only where the main pattern hits
    int baseOctave = 3;                  // row 0 = root in this octave (MIDI octave, C3 = 48)
    float grainMs = 40.0f, spray = 0.35f;
    int samplePad = -1;                  // Smp engine: grains of this pad's hit (-1: the selected kit's pad 1)
    float level = 0.7f;
    std::vector<Mark> marks;
};

inline const std::vector<std::string>& scaleNames()
{
    static const std::vector<std::string> n { "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Minor Pent", "Major Pent", "Blues", "Chromatic" };
    return n;
}
// MIDI note of a row of the canvas (the audio thread asks for every mark: a table that is simply there)
inline int rowNote (const SeqPreset& p, int row) noexcept
{
    struct Scale { int n; std::array<int8_t, 12> step; };
    static constexpr Scale scales[] {
        { 7, { 0, 2, 4, 5, 7, 9, 11 } }, { 7, { 0, 2, 3, 5, 7, 8, 10 } }, { 7, { 0, 2, 3, 5, 7, 9, 10 } }, { 7, { 0, 1, 3, 5, 7, 8, 10 } }, { 7, { 0, 2, 4, 6, 7, 9, 11 } },
        { 7, { 0, 2, 4, 5, 7, 9, 10 } }, { 5, { 0, 3, 5, 7, 10 } }, { 5, { 0, 2, 4, 7, 9 } }, { 6, { 0, 3, 5, 6, 7, 10 } }, { 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } } };
    const Scale& s = scales[std::max (0, std::min (p.scale, (int) std::size (scales) - 1))]; row = std::max (0, row);
    return 12 * (p.baseOctave + 1) + p.root + 12 * (row / s.n) + s.step[(size_t) (row % s.n)];
}
inline double gridBeats (int grid)
{
    switch (grid) { case 0: return 0.25; case 1: return 1.0 / 6.0; case 2: return 1.0 / 3.0; default: return 0.125; }
}

struct MatrixState
{
    int view = 1;   // 0 Sequencer, 1 One Shot, 2 Sample
    bool seqOn = true, oneShotOn = true, sampleOn = true;
    int seqIndex = 0, oneShotIndex = 0, sampleIndex = 0;   // which factory/user preset they came from (display)
    SeqPreset seq;
    OneShotPreset oneShot;
    SamplePreset sample;
};

// ------------------------------------------------------------------ the Blip-style grid
struct GridPattern
{
    static constexpr int kSize = 64;
    int length = 64;
    int rate = 1;        // 0 1/8, 1 1/16, 2 1/16T, 3 1/32
    float swing = -1.0f; // < 0: follow the main swing
    std::array<uint32_t, kSize * kSize> cells {};   // [row * 64 + col]: R vol, G pan, B pitch, A flags
    static constexpr uint32_t kOn = 1u, kFs = 2u, kBd = 4u;
    static uint32_t pack (int r, int g, int b, uint32_t flags) { return ((uint32_t) (r & 255) << 24) | ((uint32_t) (g & 255) << 16) | ((uint32_t) (b & 255) << 8) | (flags & 255u); }
    static int red (uint32_t c) { return (int) (c >> 24) & 255; }
    static int green (uint32_t c) { return (int) (c >> 16) & 255; }
    static int blue (uint32_t c) { return (int) (c >> 8) & 255; }
    static uint32_t flags (uint32_t c) { return c & 255u; }
    bool empty() const { for (auto c : cells) if (c & kOn) return false; return true; }
};
inline double gridRateBeats (int rate)
{
    switch (rate) { case 0: return 0.5; case 1: return 0.25; case 2: return 1.0 / 6.0; default: return 0.125; }
}

// A Layermax row that follows a lane of the sequencer: its sound plays with (or between) that lane's hits.
struct GridFollow
{
    bool on = false;
    int lane = 0;
    int mode = 0;            // 0 layer: with every hit; 1 fill: on the 16ths the lane leaves empty; 2 every Nth hit
    int nth = 2;
    float offsetMs = 0.0f;   // before (-) or after (+) the hit
    bool velocity = true;    // as hard as the lane's hit
    float level = 0.8f, pan = 0.0f, semis = 0.0f;
};

struct GridState
{
    std::vector<GridFollow> follow = std::vector<GridFollow> (GridPattern::kSize);   // one per row
    std::string folder;
    std::vector<std::string> files;   // one per row (row % count)
    bool useKit = true;               // rows play the kit's 16 pads (until a folder is loaded)
    // 16 patterns of 64 x 64 cells (256 KB) live on the heap, so a Project stays small enough for any
    // thread's stack (Windows gives threads 1 MB). Always 16; copies are deep.
    std::vector<GridPattern> patterns = std::vector<GridPattern> (16);
    int current = 0;
    bool play = false;
    float level = 0.8f;
};

// ------------------------------------------------------------------ modulation
// Step 5 adds the eight levers as sources: each is a host parameter (Ableton sees Lever 1-8) whose value moves
// whatever is put on it. They sit after the dock's sources, so routes saved before keep their numbers.
constexpr int kLevers = 8;
enum class ModSrc : uint8_t { Lfo1, Lfo2, Env1, Random, Velocity, Key, Height, Step, XyX, XyY,
                              Lever1, Lever2, Lever3, Lever4, Lever5, Lever6, Lever7, Lever8, Count };
constexpr int kDockSources = (int) ModSrc::Lever1;     // the dock's tiles: the sources before the levers
inline bool isLever (ModSrc s) noexcept { return (int) s >= (int) ModSrc::Lever1 && (int) s < (int) ModSrc::Count; }
inline int leverOf (ModSrc s) noexcept { return isLever (s) ? (int) s - (int) ModSrc::Lever1 : -1; }
enum class Scope : uint8_t { Kit, Pad, Cell };
inline const char* modSrcName (ModSrc s)
{
    static const char* n[] = { "LFO 1", "LFO 2", "ENV 1", "RANDOM", "VELOCITY", "KEY POSITION", "NODE HEIGHT", "STEP", "XY X", "XY Y",
                               "LEVER 1", "LEVER 2", "LEVER 3", "LEVER 4", "LEVER 5", "LEVER 6", "LEVER 7", "LEVER 8" };
    return n[(size_t) std::min ((int) s, (int) ModSrc::Count - 1)];
}

struct LfoSpec
{
    int shape = 0;          // 0 sine, 1 triangle, 2 saw, 3 square, 4 drawn (LFO 2's table)
    bool sync = true;
    float beats = 1.0f;     // one cycle (sync)
    float hz = 2.0f;        // one cycle (free)
    Scope scope = Scope::Kit;
};

struct ModRoute
{
    ModSrc src = ModSrc::Lfo1;
    std::string dest;       // "pad/<n|*>/<macro>", "cell/<i>/main", "fs/<slot>/<param>", "bd/<slot>/<param>",
                            // "seq/<level|pan|pitch>", "grid/<level|pan|pitch>", "master"
    float depth = 0.3f;     // -1..1 of the destination's range
};

// A real-time algorithm on a pad's voices, its depth driven by a source (the old global matrix's ideas:
// ring mod turning a kick into a metallic ding, a comb, a crusher, a sweeping filter, a wavefolder).
struct PadAlgo
{
    int type = 0;           // 0 none, 1 ring, 2 comb, 3 crush, 4 filter, 5 fold
    float amount = 0.5f;    // ratio / tuning / bits / cutoff / fold
    float mix = 0.5f;
    ModSrc src = ModSrc::Env1;
    float srcDepth = 0.0f;  // how far the source moves `amount`
};
inline const char* padAlgoName (int t)
{
    static const char* n[] = { "OFF", "RING MOD", "COMB", "CRUSH", "FILTER", "FOLD" };
    return n[std::max (0, std::min (t, 5))];
}

// The part of the mod state the voices read while they play (no containers: the audio thread copies it).
struct ModParams
{
    LfoSpec lfo1 { 0, true, 1.0f, 2.0f, Scope::Kit };
    LfoSpec lfo2 { 4, true, 0.5f, 2.0f, Scope::Pad };
    std::array<float, 64> table {};     // LFO 2's drawn shape, -1..1
    float envA = 0.004f, envD = 0.35f;  // ENV 1 (restarts on every hit)
    float randBeats = 0.25f; Scope randScope = Scope::Kit;
    float xyX = 0.5f, xyY = 0.5f;
    // the levers' positions, 0..1; the middle moves nothing. On the audio thread they come from Ableton's
    // Lever 1-8 every block.
    std::array<float, kLevers> levers {};
    ModParams()
    {
        levers.fill (0.5f);
        for (int i = 0; i < 64; ++i)
        {
            const float t = (float) i / 64.0f;
            table[(size_t) i] = 0.6f * std::sin (6.2831853f * 3.0f * t) + 0.4f * std::sin (6.2831853f * 9.0f * t + 1.0f) * (1.0f - t);
        }
    }
};

struct ModState : ModParams
{
    std::vector<ModRoute> routes;
    std::array<PadAlgo, kNumPads> algos {};
};

// ------------------------------------------------------------------ MIDI out: NeoBeat as a sequencer for other instruments
struct MidiSettings
{
    int mode = 0;                                  // 0 sound and MIDI, 1 MIDI only (the lanes stay silent), 2 sound only
    std::array<uint8_t, kNumPads> note {};         // one note per lane (36.. by default: a Drum Rack from C1)
    std::array<uint8_t, kNumPads> channel {};      // 1..16
    float lengthSteps = 0.5f;                      // how long each note is held, in 16ths
    bool rolls = true;                             // a roll sends each of its hits (off: one note for the step)
    bool transpose = false;                        // key mode: the held key moves the notes too
    MidiSettings() { for (int i = 0; i < kNumPads; ++i) { note[(size_t) i] = (uint8_t) (36 + i); channel[(size_t) i] = 1; } }
};

// ------------------------------------------------------------------ the whole project
// A lane's own effects, each with its switch and its amount, so no sound carries an effect no control shows
// (the lane-effect rule, 18 Dec 2026). All off for a new lane and for a dropped sample; a factory kit switches
// on the Hollow it was saved with. Hollow's amount is the lane's HOLLOW knob (a host parameter).
struct LaneTone
{
    bool hollowOn = false;
    bool bodyOn = false;  float body = -1.0f;      // amount; < 0: the sound's own
    bool fatOn = false;   float fat = -1.0f;
    bool spaceOn = false; float space = -1.0f;     // NeoBeat's short room, and a voice patch's own room
    bool transientOn = false; float transient = 0.5f;   // -1 softens attacks, +1 lifts them (as the mix's)
    int place = -1;                                // -1 none, 0..7 a MaterialLab place (with its room)
    bool operator== (const LaneTone& o) const noexcept
    {
        return hollowOn == o.hollowOn && bodyOn == o.bodyOn && body == o.body && fatOn == o.fatOn && fat == o.fat && spaceOn == o.spaceOn
            && space == o.space && transientOn == o.transientOn && transient == o.transient && place == o.place;
    }
};

// ------------------------------------------------------------------ the levers (step 5)
// A lever moves each of its targets by its position: down from the middle takes away, up adds, the middle leaves
// every setting as it is. A target is a modulation destination ("pad/*/tone": the tone of every lane) and how far
// the lever takes it at the top (depth: a share of that setting's range, as a route's depth is).
struct LeverTarget
{
    std::string dest;
    float depth = 0.5f;
    bool operator== (const LeverTarget& o) const { return dest == o.dest && depth == o.depth; }
};
struct Lever
{
    std::string name;
    std::vector<LeverTarget> targets;
    bool operator== (const Lever& o) const { return name == o.name && targets == o.targets; }
};
// What a new preset starts with (the plan): each moves that setting on every lane at once.
inline std::array<Lever, kLevers> defaultLevers()
{
    return { Lever { "Tone",   { { "pad/*/tone",   0.5f } } },
             Lever { "Decay",  { { "pad/*/decay",  0.5f } } },
             Lever { "Drive",  { { "pad/*/drive",  0.5f } } },
             Lever { "Hollow", { { "pad/*/hollow", 0.5f } } },
             Lever { "Tune",   { { "pad/*/tune",   0.25f } } },
             Lever { "Space",  { { "pad/*/space",  1.0f } } },     // the top: full Space on every lane
             Lever { "Swing",  { { "swing",        0.5f } } },
             Lever { "Jack",   { { "jack",         0.5f } } } };
}

// One lane of a Drums layer after the first (step 4). The first Drums layer keeps its lanes as Ableton's
// parameters; the others keep them here, the same knobs, saved with the project.
struct DrumsLane
{
    int sound = 0;
    float tune = 0.0f, decay = 1.0f, tone = 0.0f, drive = 0.0f, hollow = 0.0f, evolve = 0.5f, pan = 0.0f, levelDb = 0.0f, width = 1.0f;
    int choke = 0;
    bool mute = false;
    std::string file;         // a dropped sample; empty: the built-in sound
    bool operator== (const DrumsLane& o) const
    {
        return sound == o.sound && tune == o.tune && decay == o.decay && tone == o.tone && drive == o.drive && hollow == o.hollow
            && evolve == o.evolve && pan == o.pan && levelDb == o.levelDb && width == o.width && choke == o.choke && mute == o.mute && file == o.file;
    }
};
// A second, third or fourth Drums layer: the same 16 lanes and sequencer as the first, run as a copy of their
// own. Its four scenes live beside the project in the processor, as the first layer's do, because the grid
// changes them on every click.
// Sequence keys (step 8, fix N2): how a key starts a Drums layer's sequence when the layer is in KEY mode.
// The defaults are the user's answers of 18 December: held, on Ableton's next bar, transposed by the key.
struct SeqKeys
{
    int hold = 0;              // 0 held: it plays while a key is down; 1 latch: a key starts it, the next press stops it
    int start = 2;             // 0 on the next bar, 1 on the next beat, 2 at once (the default since 19 Dec: no wait
                               // when a key is pressed); with the host stopped: always at once
    bool transpose = true;     // the key moves every lane's pitch, C3 as written
    int group = 0;             // 1-4: a layer that starts stops the others in its group; 0 in none
    bool operator== (const SeqKeys& o) const { return hold == o.hold && start == o.start && transpose == o.transpose && group == o.group; }
};

struct DrumsCopy
{
    std::string name;
    int kit = 0;                                   // the factory kit it started from (its card says so)
    int preset = -1;                               // the factory pattern last loaded into it (the preset bar shows it)
    std::array<DrumsLane, kNumPads> pads {};
    std::array<LaneTone, kNumPads> lanes {};
    SongSettings song;
    int scene = 0;                                 // the scene it plays (A..D)
    int mode = 0;                                  // 0 Host (with the transport), 1 Key (any key starts the sequence, C3 as written), 2 Pads
    SeqKeys keys;                                  // how its keys start it in Key mode (step 8)
};

// ------------------------------------------------------------------ the Stereoroom (step 6)
// One stage for the whole preset: every lane of every Drums layer stands somewhere on it, and each other layer
// (Matrixxxer, Layermax, each Sampler) as one. A node that is off goes out untouched, so a preset that never
// opens the room sounds exactly as before. The law (equal power, mid/side width, distance as room and dullness,
// the lock) is the shared engine's (Source/neobeat/shared/StereoRoom.h); NeoBeat adds a path you draw.
constexpr int kStageLanes = kMaxDrums * kNumPads;                    // 64: the lanes of up to four Drums layers
constexpr int kStageMatrix = kStageLanes, kStageGrid = kStageLanes + 1, kStageSampler = kStageLanes + 2;
constexpr int kStageNodes = kStageSampler + kMaxSamplers;            // 70
constexpr int kPathPoints = 32;                                      // a drawn path, spread evenly along its length
inline int stageNodeOfLane (int drums, int lane) noexcept { return drums * kNumPads + lane; }
// the node a layer is placed as; -1 for a Drums layer, whose lanes are its nodes
inline int stageNodeOfLayer (int layer) noexcept
{
    if (layer == kLayerMatrix) return kStageMatrix;
    if (layer == kLayerGrid) return kStageGrid;
    if (const int s = samplerIndex (layer); s >= 0) return kStageSampler + s;
    return -1;
}
inline int layerOfStageNode (int node) noexcept
{
    if (node >= 0 && node < kStageLanes) return drumsLayer (node / kNumPads);
    if (node == kStageMatrix) return kLayerMatrix;
    if (node == kStageGrid) return kLayerGrid;
    if (node >= kStageSampler && node < kStageNodes) return samplerLayer (node - kStageSampler);
    return -1;
}
struct StagePlace : nsr::Place
{
    // A path drawn on the stage, gone round once a lap (`bars`), starting `phase` of the way in: x,y pairs.
    // Used instead of `travel` while it has points; a lock still wins.
    std::vector<float> path;
    // as wide as it was recorded until told otherwise, so a node put on the stage and left where it lands is untouched
    StagePlace() noexcept { width = 0.5f; }
    bool drawn() const noexcept { return path.size() >= 4; }
    bool travels() const noexcept { return on && ! locked && (drawn() || moves()); }
    bool operator== (const StagePlace& o) const noexcept { return static_cast<const nsr::Place&> (*this) == o && path == o.path; }
};
struct StereoSettings
{
    // The shared room around the placed nodes, and Mono below. Its room starts on: with nothing placed nothing
    // reaches it, so this changes no preset, and a node moved back is then heard further away at once.
    nsr::Stage stage = [] { nsr::Stage s; s.on = true; return s; }();
    std::array<StagePlace, kStageNodes> places = defaultPlaces();
    // The kick of every Drums layer starts locked (centred, mono, still) for when it is put on the stage:
    // a wandering low end costs a mix its weight.
    static std::array<StagePlace, kStageNodes> defaultPlaces()
    {
        std::array<StagePlace, kStageNodes> a {};
        for (int d = 0; d < kMaxDrums; ++d) a[(size_t) stageNodeOfLane (d, 0)].locked = true;
        return a;
    }
    bool anyOn() const noexcept { for (const auto& p : places) if (p.on) return true; return false; }
    bool operator== (const StereoSettings& o) const noexcept { return stage == o.stage && places == o.places; }
};

// Where a node stands at `beats` (the song position): its drawn path, its travel, or where it was put.
inline void stagePlaceAt (const StagePlace& p, double beats, float& x, float& y) noexcept
{
    if (p.locked || ! p.drawn()) { nsr::placeAt (p, beats, x, y); return; }
    const double lap = std::max (0.25, (double) p.bars) * 4.0;
    double t = beats / lap + (double) p.phase;
    t -= std::floor (t);
    const int n = (int) p.path.size() / 2;
    const double f = t * n;
    const int a = std::min (n - 1, (int) f), b = (a + 1) % n;            // a closed loop: the last point leads back to the first
    const float w = (float) (f - a);
    x = p.path[(size_t) (2 * a)] + w * (p.path[(size_t) (2 * b)] - p.path[(size_t) (2 * a)]);
    y = p.path[(size_t) (2 * a + 1)] + w * (p.path[(size_t) (2 * b + 1)] - p.path[(size_t) (2 * a + 1)]);
}

// ------------------------------------------------------------------ a tab's effects (the user, 22 December)
// Right-click a layer's tab, choose a reverb or a delay, and it goes over everything that tab plays; or over the
// whole mix. Each tab has up to four chains side by side: a chain is up to three effects in a row, each fed by the
// one before it, and has a level of its own. What the effects are and what their knobs mean: TabFx.h.
constexpr int kTabChains = 4, kTabSlots = 3, kTabKnobs = 6;
constexpr int kTabWhole = kNumLayers, kNumTabs = kNumLayers + 1;       // the layers by number, then the whole mix
struct TabEffect
{
    int kind = 0;                                // TabKind (0: an empty place)
    bool on = true, free = false;                // free: a delay's time in milliseconds instead of a note value
    std::array<float, kTabKnobs> p {};           // 0..1 each; the last is how much of the effect against what went in
    bool operator== (const TabEffect& o) const noexcept { return kind == o.kind && on == o.on && free == o.free && p == o.p; }
};
struct TabChain
{
    bool on = true;
    float levelDb = 0.0f;                        // -60 .. +12
    std::array<TabEffect, kTabSlots> slots {};
    bool used() const noexcept { for (const auto& s : slots) if (s.kind != 0) return true; return false; }
    bool operator== (const TabChain& o) const noexcept { return on == o.on && levelDb == o.levelDb && slots == o.slots; }
};
struct TabChains
{
    float dryDb = 0.0f;                          // the tab's own sound beside its chains; -60: only the effects
    std::array<TabChain, kTabChains> chains {};
    bool used() const noexcept { for (const auto& c : chains) if (c.used()) return true; return false; }
    bool operator== (const TabChains& o) const noexcept { return dryDb == o.dryDb && chains == o.chains; }
};

struct Project
{
    SongSettings song;        // the chain of scenes
    MidiSettings midi;
    std::array<PadFx, kNumPads> padFx {};
    std::array<FsSlot, kNumSlots> fs {};
    std::array<BdSlot, kNumSlots> bd {};
    KeyMapState keymap = KeyMapState::drumMap();
    MatrixState matrix;
    GridState grid;
    ModState mod;
    float glue = 0.4f;        // the old kit-bus glue: read from old projects, no longer heard
    ChainSettings chain;      // the sound chain everything passes through (Source/dsp/MasterChain.h)
    std::array<LaneTone, kNumPads> lanes {};
    std::array<LayerMix, kNumLayers> layerMix {};       // each layer's level, mute and solo (the layer panel)
    std::vector<DrumsCopy> drums;                       // the Drums layers after the first: 0 to 3 (step 4)
    SeqKeys keys;                                       // the first Drums layer's sequence keys (step 8)
    // Which of the four first layers the preset has (the user, 19 Dec: a new NeoBeat starts with only the one chosen
    // on the start screen): bit 1 Drums, 2 Layermax, 4 Matrixxxer, 8 Sampler. A layer not in it is not shown and
    // not heard. Projects from before have all four.
    int inUse = 15;
    SeqKeys gridKeys;                                   // how a key map zone starts a Layermax pattern (transpose unused)
    std::array<Lever, kLevers> levers = defaultLevers(); // what each lever moves, and its name (step 5)
    StereoSettings stereo;                              // the Stereoroom (step 6)
    int samplers = 1;                                   // how many Sampler layers: 1 to 4 (step 4)
    std::array<TabChains, kNumTabs> tabFx {};           // each tab's effect chains, and the whole mix's last
};
// Whether a preset holds this layer: the first of each kind always; Drums 2-4 and Sampler 2-4 once added.
inline int useBit (int layer) noexcept
{
    return layer == kLayerDrums ? 1 : layer == kLayerGrid ? 2 : layer == kLayerMatrix ? 4 : layer == kLayerSampler ? 8 : 0;
}
inline bool layerExists (const Project& P, int layer) noexcept
{
    if (const int b = useBit (layer); b != 0 && (P.inUse & b) == 0) return false;
    if (const int d = drumsIndex (layer); d >= 0) return d <= (int) P.drums.size();
    if (const int s = samplerIndex (layer); s >= 0) return s < std::max (1, P.samplers);
    return layer >= 0 && layer < kNumLayers;
}
} // namespace nb
