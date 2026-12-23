// NeoBeat 3.0 — the workstation: the real-time side of everything. Framework-free, so the plugin,
// the offline renderer and the tests run exactly the same code.
//
// Each block: the transport (host, standalone run, key mode), MIDI notes, auditions, the sequencer's
// scenes, Layermax and the Matrixxxer's marks become events; every note goes through the key map; a
// hit on a lane plays its voice, or, when a node or an insert has an effect on it, a live effect unit
// (FxUnits.h) fed by that hit. Sound is rendered in segments between events.
//
// Two states are read each block: the live state (LiveState.h: every effect as it is set now, built
// by the editor at once) and the render worker's (RenderService.h: the prepared sound: each lane's own
// hit for the units to work on, and the few effects that cannot run live).
#pragma once

#include "Engine.h"
#include "../neobeat/shared/JackCore.h"
#include "../neobeat/shared/rooms/Bands.h"
#include "FxUnits.h"
#include "LiveState.h"
#include "MarkSynth.h"
#include "Players.h"
#include "RenderService.h"
#include "TabFx.h"
#include "../neobeat/engine/Sequencer.h"

namespace nb
{
struct MidiIn { int offset = 0; int type = 0; int note = 60; float velocity = 0.8f; int channel = 0; };   // type 0 on, 1 off, 2 all off; channel 1..16 (0: none)
struct MidiOut { int offset = 0; bool on = true; int note = 36; int velocity = 100; int channel = 1; };

struct Transport { bool hostPlaying = false; double hostPpq = 0.0; double bpm = 120.0; bool hostHasPpq = false; };

struct BlockParams
{
    int mode = 0;          // 0 host, 1 key, 2 pads
    bool run = false;      // standalone: run the sequencer without a host transport
    float swing = 0.62f;
    // Lever 1-8, 0..1 (step 5), set by the processor every block; the middle, which moves nothing, until then
    std::array<float, kLevers> levers = [] { std::array<float, kLevers> a {}; a.fill (0.5f); return a; }();
    std::array<bool, kNumPads> mute {};
    int tapPad = 0;
    int scene = 0;         // the scene to play when the chain is off (a change waits for the bar)
};

// What a Drums layer after the first plays with (step 4), published by the editor: its 16 lanes as the engine
// takes them (samples included), each lane's own effects and mute, its chain of scenes, the scene it plays and
// how it plays. Its scenes come separately, as the first layer's do (Workstation::setCopyScene).
struct DrumsLive
{
    bool on = false;
    std::array<PadSettings, kNumPads> pads {};
    std::array<LaneTone, kNumPads> lanes {};
    std::array<bool, kNumPads> mute {};
    SongSettings song;
    int scene = 0, mode = 0;
    SeqKeys keys;
};
// the key map's Drums sequence zones (step 8), published with the layers so a new zone is heard at once
struct SeqZone { int drums = 0, lo = 0, hi = 127, root = 60; };
struct GridZone { int pattern = 0, lo = 0, hi = 127, loVel = 1, hiVel = 127; };       // and its Layermax pattern zones
struct DrumsLiveState
{
    std::array<DrumsLive, kMaxDrums - 1> copies {}; SeqKeys first, grid;
    std::array<SeqZone, 32> seqZones {}; int numSeqZones = 0;
    std::array<GridZone, 32> gridZones {}; int numGridZones = 0;
    // the keys that switch something instead of playing it (step 9): a scene (0-3), or IDM Jack (-1)
    struct SwitchZone { int scene = 0, lo = 0, hi = 0; };
    std::array<SwitchZone, 16> switchZones {}; int numSwitchZones = 0;
    uint64_t serial = 0;
};

class Workstation
{
public:
    static constexpr int kPadNoteBase = 36, kKeyRoot = 60, kFrame = LiveFx::kN, kSegment = 1024;

    Workstation() : engine (std::make_unique<Engine>()), players (std::make_unique<PlayerPool>()), marks (std::make_unique<MarkSynth>()),
                    renderer (std::make_unique<RenderService> (publisher)), units (std::make_unique<FxUnits>()),
                    tabs (std::make_unique<TabFxRack>()), scenes ((size_t) kNumScenes)
    {
        { bc::BandsState d; bandsDry = d.dsp.dry; d.dsp.dry = 0.0f; bandsFx.setState (d); }
        events.reserve (8192);
        seqEvents.reserve (4096);
    }
    ~Workstation() { renderer->stop(); }

    void prepare (float sampleRate, int maxBlock)
    {
        sr = sampleRate;
        engine->prepare (sr);
        players->prepare (sr);
        marks->prepare (sr);
        sequencer.prepare (sr);
        maxN = std::max (1, maxBlock);
        units->prepare (sr, kSegment, engine->lib().tables.rolls);
        scratchL.assign ((size_t) maxN, 0.0f); scratchR.assign ((size_t) maxN, 0.0f); tapBuf.assign ((size_t) maxN, 0.0f);
        markL.assign ((size_t) kSegment, 0.0f); markR.assign ((size_t) kSegment, 0.0f);
        bandsFx.prepare (sr, kSegment);
        for (auto* v : { &bandBusL, &bandBusR, &bandWetL, &bandWetR }) v->assign ((size_t) kSegment, 0.0f);
        bandsOn = false; bandsQuiet = 0;
        // the Stereoroom: a stage, a send to its room, and a bus for each layer placed as one node
        for (auto* v : { &stageL, &stageR, &stageSendL, &stageSendR }) v->assign ((size_t) kSegment, 0.0f);
        layerBus.assign ((size_t) (2 * kNumLayers * kSegment), 0.0f);
        layerBusL.fill (nullptr); layerBusR.fill (nullptr); layerBusUsed.fill (false);
        for (auto& s : stageStrips) s.prepare (sr);
        stageRoom.prepare (sr); stageRoom.set (stageSet.size, stageSeconds (stageSet), stageDampHz (stageSet));
        stageMono.prepare (sr);
        stageTail = 0; stageHold = 0.0;
        // the tabs' effects: a bus for a whole Drums layer, a stage for each Drums tab's own placed lanes, and what comes back
        for (auto* v : { &tabBusL, &tabBusR, &tabInL, &tabInR, &tabWetL, &tabWetR }) v->assign ((size_t) kSegment, 0.0f);
        tabStage.assign ((size_t) (2 * kMaxDrums * kSegment), 0.0f);
        tabs->prepare (sr);
        internalPpq = 0.0; keyRuns.fill (KeyRun()); gridRun = KeyRun(); keyHostWas = false;
        haveLayerState = false;
        for (auto& o : pendingOffs) o = {};
        for (auto& layer : begun) for (auto& lane : layer) lane.fill (Begun());
        hostEnd = -1.0e18; slip = 0.0;
        // the other Drums layers: an engine each, and a sequencer each. Only the ones a preset has asked for are
        // prepared (ensureCopy): most presets hold one Drums layer, and an engine's 48 voices take room.
        runPpq = 0.0;
        prepared = sr;
        for (int c = 0; c < kMaxDrums - 1; ++c) { copies[(size_t) c].wasOn = false; if (copies[(size_t) c].wanted) prepareCopy (c); }
    }

    // The editor's thread, before it publishes a preset that holds copy `c`: makes it ready to play. The audio
    // thread leaves a copy alone until it is ready and on, so this can run while NeoBeat plays.
    void ensureCopy (int c)
    {
        if (c < 0 || c >= kMaxDrums - 1) return;
        auto& cp = copies[(size_t) c];
        cp.wanted = true;
        if (! cp.ready.load (std::memory_order_acquire) && prepared > 0.0) prepareCopy (c);
    }

    // ---- the Drums layers after the first (step 4): the same lanes and sequencer, run as copies
    void setCopyScene (int copy, int scene, const Pattern& p) noexcept
    {
        if (copy < 0 || copy >= kMaxDrums - 1 || scene < 0 || scene >= kNumScenes) return;
        copies[(size_t) copy].sequencer.setScene (scene, p);
    }
    void publishDrums (std::unique_ptr<DrumsLiveState> s) { s->serial = ++drumsSerial; drumsPublisher.publish (std::move (s)); }
    RtPublisher<DrumsLiveState> drumsPublisher;
    void auditionCopy (int copy, int pad, float vel) noexcept
    {
        if (copy >= 0 && copy < kMaxDrums - 1 && pad >= 0 && pad < kNumPads) pendingCopyAudition[(size_t) copy][(size_t) pad].store (vel);
    }
    Engine* copyKit (int copy) const noexcept { return copy >= 0 && copy < kMaxDrums - 1 ? readyCopy (copy) : nullptr; }
    // for the editor: where each copy's sequencer is
    std::array<std::atomic<int>, kMaxDrums - 1> copyStep {}, copyScene {};
    int keySemitones (int layer) const noexcept { return layer >= 0 && layer < kMaxDrums ? keyRuns[(size_t) layer].semis : 0; }   // the tests: what a key moved

    void startRenderer() { renderer->start (sr); }

    // the audio thread hands over a scene when it changed
    void setScene (int scene, const Pattern& p) noexcept
    {
        if (scene < 0 || scene >= kNumScenes) return;
        scenes[(size_t) scene] = p; sequencer.setScene (scene, p);
    }
    // one pattern in every scene
    void setPattern (const Pattern& p) noexcept { for (int s = 0; s < kNumScenes; ++s) setScene (s, p); }

    // the editor: everything as it is set now (any thread but the audio thread)
    void publishLive (std::unique_ptr<LiveState> s) { if (s->anyEffect()) units->open(); livePublisher.publish (std::move (s)); }

    // the editor: each tab's effect chains, the whole mix's last (TabFx.h). Builds what is new, so not on the audio thread.
    void setTabFx (const std::array<TabChains, kNumTabs>& t) { tabs->update (t); }

    void audition (int pad, float vel) noexcept { if (pad >= 0 && pad < kNumPads) pendingAudition[(size_t) pad].store (vel); }
    // A key of the editor's: down until auditionNoteOff, or, given a time, let go by itself after that many seconds.
    void auditionNote (int note, float vel, float seconds = 0.0f) noexcept { editorNotes.push ({ note, std::max (0.01f, vel), seconds }); }
    void auditionNoteOff (int note) noexcept { editorNotes.push ({ note, 0.0f, 0.0f }); }
    void midiTest (int lane) noexcept { pendingMidiTest.store (lane); }

    Engine& kit() noexcept { return *engine; }
    RenderService& render() noexcept { return *renderer; }
    Sequencer& seq() noexcept { return sequencer; }
    RtPublisher<RtState> publisher;
    RtPublisher<LiveState> livePublisher;

    // ---------------------------------------------------------------- the block
    void process (float* L, float* R, int n, const Transport& tr, const BlockParams& bp,
                  const MidiIn* midi, int numMidi, std::vector<MidiOut>& midiOut, float* tap) noexcept
    {
        if (n <= 0) return;
        const RtState* rt = publisher.beginBlock();
        const LiveState* lv = livePublisher.beginBlock();
        const DrumsLiveState* dl = drumsPublisher.beginBlock();
        if (n > maxN) { drumsPublisher.endBlock(); livePublisher.endBlock(); publisher.endBlock(); return; }   // the host broke its promise: stay silent rather than allocate
        cur = rt; live = lv;
        tabs->beginBlock(); tabsNow = tabs->any();
        bpm = tr.bpm > 0.0 ? tr.bpm : 120.0;
        swing = bp.swing;
        mute = bp.mute;
        if (rt != nullptr)
        {
            static_cast<ModParams&> (liveMod) = static_cast<const ModParams&> (rt->mod);
            for (int p = 0; p < kNumPads; ++p)
                if (rt->padSample[(size_t) p])
                {
                    auto& ps = engine->pads[(size_t) p];
                    ps.useSample = true; ps.sample = rt->padSample[(size_t) p]; ps.sampleRms = rt->padSampleRms[(size_t) p];
                }
            engine->glue = rt->glue;
        }
        if (lv != nullptr)
        {   // the chain, unless a key or a lever holds one scene (step 9)
            SongSettings s = lv->song; if (oneScene) s.chainOn = false;
            sequencer.setSong (s); midiCfg = lv->midi;
        }
        applyLaneTone (lv);
        // the other Drums layers take their lanes when the editor has changed them
        for (int c = 0; c < kMaxDrums - 1; ++c)
            copyOn[(size_t) c] = dl != nullptr && dl->copies[(size_t) c].on && readyCopy (c) != nullptr;
        if (dl != nullptr && dl->serial != lastDrums)
        {
            for (int c = 0; c < kMaxDrums - 1; ++c)
            {
                if (! copyOn[(size_t) c]) continue;
                const auto& d = dl->copies[(size_t) c];
                auto& e = *copies[(size_t) c].engine;
                e.pads = d.pads; e.lanes = d.lanes;
                copies[(size_t) c].sequencer.setSong (d.song);
            }
            lastDrums = dl->serial;
        }

        // ---- transport
        events.clear();
        const double pps = bpm / 60.0 / sr;          // quarter notes per sample
        // A host's clock can be a hair off from one block to the next (its tempo moves inside a block, or it rounds its beats).
        // This block then begins where the last one ended, so a step right on that line is played, and played once.
        slip = tr.hostPlaying && std::fabs (hostEnd - tr.hostPpq) <= 2.0 * pps ? hostEnd - tr.hostPpq : 0.0;
        hostEnd = tr.hostPlaying ? tr.hostPpq + pps * n : -1.0e18;
        const SeqKeys firstKeys = dl != nullptr ? dl->first : SeqKeys();
        auto keysOf = [&] (int k) -> const SeqKeys& { return k == 0 ? firstKeys : dl->copies[(size_t) k - 1].keys; };
        auto modeOf = [&] (int k) { return k == 0 ? bp.mode : (copyOn[(size_t) k - 1] ? dl->copies[(size_t) k - 1].mode : 0); };
        auto armRun = [&] (KeyRun& r, int start, int at)
        {
            r.armed = true;
            const double here = tr.hostPpq + at * pps;
            if (! tr.hostPlaying) r.ppq = -at * pps;
            else r.startPpq = start == 0 ? std::ceil (here / 4.0 - 1.0e-9) * 4.0 : start == 1 ? std::ceil (here - 1.0e-9) : here;
        };
        // A key down on a layer in KEY mode. Held: the first key arms it. Latch: a press arms it, or stops it if it
        // is playing or waiting. It starts on the host's next bar or beat, or at once; with the host stopped there
        // is no bar to wait for, so at once, from the key's own sample.
        auto keyDown = [&] (int k, int note, int at, int root)
        {
            const auto& ks = keysOf (k);
            auto& r = keyRuns[(size_t) k];
            // latch: the same key again stops it; another key moves it there and it plays on (the user, 22 Dec)
            if (ks.hold == 1 && (r.armed || r.running))
            {
                if (note == r.note) { r = KeyRun(); return; }
                r.note = note; r.semis = ks.transpose ? note - root : 0; return;
            }
            ++r.held;
            r.note = note;
            r.semis = ks.transpose ? note - root : 0;
            if (r.armed || r.running) return;
            armRun (r, ks.start, at);
        };
        auto keyUp = [&] (int k)
        {
            if (keysOf (k).hold == 1) return;           // latch: lifting the key changes nothing
            auto& r = keyRuns[(size_t) k];
            r.held = std::max (0, r.held - 1);
            if (r.held == 0) r = KeyRun();
        };
        // Key mode: a key starts a Drums layer's sequence, where that layer listens (its key range and
        // channel). A key taken that way plays nothing else in that layer; bit 0 of `taken` is the first Drums
        // layer, bit c+1 the copy c.
        // The keys that start Drums layer k: its Sequence zones in the key map, each played as written on its root;
        // a layer with no such zone is mapped across every key it hears (the user, 19 Dec), C3 as written.
        // -1: this key does not start it.
        auto seqRoot = [&] (int k, int note) -> int
        {
            bool zoned = false;
            if (dl != nullptr)
                for (int i = 0; i < dl->numSeqZones; ++i)
                {
                    const auto& z = dl->seqZones[(size_t) i];
                    if (z.drums != k) continue;
                    zoned = true;
                    if (note >= z.lo && note <= z.hi) return z.root;
                }
            return zoned ? -1 : kKeyRoot;
        };
        auto onMidi = [&] (const MidiIn& m)
        {
            const int at = std::max (0, std::min (n - 1, m.offset));
            if (m.type == 2)
            {
                engine->allNotesOff(); players->allOff(); marks->allOff(); units->allOff(); gridRun = KeyRun();
                keyRuns.fill (KeyRun()); jackKeys = 0;
                for (int c = 0; c < kMaxDrums - 1; ++c) if (auto* e = readyCopy (c)) e->allNotesOff();
                return;
            }
            // a key that switches a scene, or holds IDM Jack, does only that (step 9)
            if (dl != nullptr && dl->numSwitchZones > 0 && (lv == nullptr || lv->layerMix[(size_t) kLayerDrums].hears (m.note, lv->layerMix[(size_t) kLayerDrums].velLo, m.channel)))
                for (int i = 0; i < dl->numSwitchZones; ++i)
                {
                    const auto& z = dl->switchZones[(size_t) i];
                    if (m.note < z.lo || m.note > z.hi) continue;
                    if (z.scene < 0) jackKeys = std::max (0, jackKeys + (m.type == 0 ? 1 : -1));
                    else if (m.type == 0) keyScene = keyScene == z.scene ? -1 : z.scene;
                    return;
                }
            // a Layermax pattern zone's key: its own run, on the same rules as a Drums layer's (held or latch, the start)
            if (dl != nullptr && (lv == nullptr || lv->layerMix[(size_t) kLayerGrid].hears (m.note, lv->layerMix[(size_t) kLayerGrid].velLo, m.channel)))
                for (int i = 0; i < dl->numGridZones; ++i)
                {
                    const auto& z = dl->gridZones[(size_t) i];
                    const int v = std::max (1, std::min (127, (int) std::lround (m.velocity * 127.0f)));
                    if (m.note < z.lo || m.note > z.hi || (m.type == 0 && (v < z.loVel || v > z.hiVel))) continue;
                    if (m.type != 0)
                    {
                        if (dl->grid.hold == 1) break;
                        gridRun.held = std::max (0, gridRun.held - 1);
                        if (gridRun.held == 0) gridRun = KeyRun();
                        break;
                    }
                    if (dl->grid.hold == 1 && (gridRun.armed || gridRun.running) && gridRun.note == m.note) { gridRun = KeyRun(); break; }
                    gridPattern = std::max (0, std::min (z.pattern, 15));       // another key: its pattern, in time
                    gridRun.note = m.note;
                    if (dl->grid.hold == 0) ++gridRun.held;
                    if (! gridRun.armed && ! gridRun.running) armRun (gridRun, dl->grid.start, at);
                    break;
                }
            int taken = 0;
            for (int k = 0; k < kMaxDrums; ++k)
            {
                if (modeOf (k) != 1) continue;
                const int root = seqRoot (k, m.note);
                if (root < 0) continue;
                const LayerMix* lm = lv != nullptr ? &lv->layerMix[(size_t) drumsLayer (k)] : nullptr;
                if (lm != nullptr && ! lm->hears (m.note, lm->velLo, m.channel)) continue;     // its keys and channel (velocity: not for holding)
                if (m.type == 0) keyDown (k, m.note, at, root); else keyUp (k);
                taken |= 1 << k;
            }
            if (taken == (1 << kMaxDrums) - 1) return;
            addEvent ({ at, m.type == 0 ? Ev::NoteOn : Ev::NoteOff, m.note, m.channel, m.velocity, 0.0f, 0, taken, 0.0, 0 });
        };
        for (int i = 0; i < numMidi; ++i) onMidi (midi[i]);
        // a key the editor's keyboard plays counts as a key from Ableton
        {
            for (EditorNote e; editorNotes.pop (e);)
            {
                if (e.vel <= 0.0f) { onMidi ({ n - 1, 1, e.note, 0.0f, 0 }); continue; }
                onMidi ({ 0, 0, e.note, e.vel, 0 });
                if (e.seconds <= 0.0f) continue;
                Tap* t = &taps[0]; for (auto& x : taps) if (x.note < 0) { t = &x; break; }
                if (t->note >= 0) onMidi ({ 0, 1, t->note, 0.0f, 0 });
                *t = { e.note, (int) (e.seconds * sr) };
            }
            for (auto& t : taps) if (t.note >= 0 && (t.left -= n) <= 0) { onMidi ({ n - 1, 1, t.note, 0.0f, 0 }); t.note = -1; }
        }
        // The host started or stopped under a layer that keys run. Stopped: a latched layer stops with it (fix N2),
        // a held one plays on from where it was, on its own clock. Started: it carries on from where it is.
        if (tr.hostPlaying != keyHostWas)
        {
            for (int k = 0; k < kMaxDrums; ++k)
            {
                auto& r = keyRuns[(size_t) k];
                if (! r.armed && ! r.running) continue;
                if (! tr.hostPlaying)
                {
                    if (keysOf (k).hold == 1 || modeOf (k) != 1) { r = KeyRun(); continue; }
                    r.ppq = r.running ? r.lastPos : 0.0;
                }
                else r.startPpq = r.running ? tr.hostPpq - r.ppq : tr.hostPpq;
            }
            if (gridRun.armed || gridRun.running)
            {
                if (tr.hostPlaying) gridRun.startPpq = gridRun.running ? tr.hostPpq - gridRun.ppq : tr.hostPpq;
                else if (dl != nullptr && dl->grid.hold == 1) gridRun = KeyRun();
                else gridRun.ppq = gridRun.running ? gridRun.lastPos : 0.0;
            }
            keyHostWas = tr.hostPlaying;
        }
        // where a KEY-mode layer is this block. Its first block can begin a little before its start (the bar line
        // falls inside the block): q0 is then just below 0, and the hits before 0 are left out where it is used.
        auto keyBlock = [&] (int k, double& q0) -> bool
        {
            auto& r = keyRuns[(size_t) k];
            if (modeOf (k) != 1) { r = KeyRun(); return false; }
            if (! r.armed && ! r.running) return false;
            if (tr.hostPlaying)
            {
                if (! r.running && tr.hostPpq + pps * n <= r.startPpq) return false;
                q0 = tr.hostPpq - r.startPpq;
                // the host jumped back past where it started (a loop, a locate): it carries on from that bar
                if (r.running && q0 < 0.0) { r.startPpq = std::floor (tr.hostPpq / 4.0) * 4.0; q0 = tr.hostPpq - r.startPpq; }
            }
            else q0 = r.ppq;
            if (! r.running)
            {
                r.running = true; r.armed = false;
                // a layer that starts stops the others in its group
                if (const int g = keysOf (k).group; g > 0)
                {
                    for (int o = 0; o < kMaxDrums; ++o)
                        if (o != k && modeOf (o) == 1 && keysOf (o).group == g) keyRuns[(size_t) o] = KeyRun();
                    if (dl != nullptr && dl->grid.group == g) gridRun = KeyRun();
                }
            }
            r.lastPos = q0;
            return true;
        };
        for (int p = 0; p < kNumPads; ++p)
        {
            const float a = pendingAudition[(size_t) p].exchange (0.0f);
            if (a > 0.0f) addEvent ({ 0, Ev::PadDirect, p, 0, a, 0.0f, 0, 0, 0.0, 0 });
        }
        for (int c = 0; c < kMaxDrums - 1; ++c)
            for (int p = 0; p < kNumPads; ++p)
            {
                const float a = pendingCopyAudition[(size_t) c][(size_t) p].exchange (0.0f);
                if (a > 0.0f) addEvent ({ 0, Ev::CopyHit, p, 0, a, 0.0f, 0, c, 0.0, 0 });
            }
        {
            const int lane = pendingMidiTest.exchange (-1);
            if (lane >= 0 && lane < kNumPads) sendNote (lane, 0.8f, 0, 0.0f, midiOut);
        }

        // the Layermax pattern a key plays, on its own clock: it runs whether or not the main sequence does
        double gridPos = 0.0;
        const bool gridOn = [&]
        {
            auto& r = gridRun;
            if (! r.armed && ! r.running) return false;
            if (tr.hostPlaying)
            {
                if (! r.running && tr.hostPpq + pps * n <= r.startPpq) return false;
                gridPos = tr.hostPpq - r.startPpq;
                if (r.running && gridPos < 0.0) { r.startPpq = std::floor (tr.hostPpq / 4.0) * 4.0; gridPos = tr.hostPpq - r.startPpq; }
            }
            else gridPos = r.ppq;
            if (! r.running)
            {
                r.running = true; r.armed = false;
                if (const int g = dl != nullptr ? dl->grid.group : 0; g > 0)      // it stops the Drums layers in its group
                    for (int o = 0; o < kMaxDrums; ++o) if (modeOf (o) == 1 && keysOf (o).group == g) keyRuns[(size_t) o] = KeyRun();
            }
            r.lastPos = gridPos;
            return true;
        }();
        bool seqOn = false; double ppq0 = 0.0; float semis = 0.0f;
        if (bp.mode != 1) keyRuns[0] = KeyRun();
        for (int c = 0; c < kMaxDrums - 1; ++c) if (modeOf (c + 1) != 1) keyRuns[(size_t) c + 1] = KeyRun();
        if (bp.mode == 0)
        {
            if (tr.hostPlaying) { seqOn = true; ppq0 = tr.hostPpq; }
            else if (bp.run) { seqOn = true; ppq0 = internalPpq; }
        }
        else if (bp.mode == 1) { double q = 0.0; if (keyBlock (0, q)) { seqOn = true; ppq0 = q; semis = (float) keyRuns[0].semis; } }
        const bool keyLead = bp.mode == 1 && seqOn && ppq0 < 0.0;     // a key's first block: nothing before its start
        const double ppqPerSample = bpm / 60.0 / sr;
        const double ppq1 = ppq0 + ppqPerSample * n;
        playing = seqOn; blockPpq = ppq0;
        beginStage (tr, bp, ppqPerSample, n);
        tabClock = { bpm, ppq0, ppqPerSample, swing, seqOn };
        liveMod.levers = bp.levers;                         // Ableton's Lever 1-8, this block
        computeFrame (frame, liveMod, ppq0, bpm);
        // the levers on the swing (step 5): a quarter of the swing's range at full depth
        if (rt != nullptr && ! rt->swingRoutes.empty())
        {
            float off = 0.0f;
            for (const auto& r : rt->swingRoutes) off += r.depth * frame.v[(size_t) r.src];
            swing = std::max (0.5f, std::min (0.75f, swing + 0.25f * off));
        }

        // ---- IDM Jack: settings, held or let go, and how hard its offsets apply this block
        {
            nsr::JackSettings js;
            if (jackSettings.read (js)) { jackBase = js; jackOffset = 1.0e9f; }
            // the levers on IDM Jack (step 5) move its density: how often a step bursts
            float off = 0.0f;
            if (rt != nullptr) for (const auto& r : rt->jackRoutes) off += r.depth * frame.v[(size_t) r.src];
            if (off != jackOffset)
            {
                auto j2 = jackBase;
                j2.density = std::max (0.0f, std::min (1.0f, jackBase.density + off));
                jack.setSettings (j2);
                jackOffset = off;
            }
            const bool want = jackHold.load (std::memory_order_relaxed) || jackKeys > 0;
            if (want && ! jack.isHeld())
            {
                jack.engage (ppq0);
                jackPendingCount = 0;
                jackBursts.store (0, std::memory_order_relaxed);
                jackSeized.store (0, std::memory_order_relaxed);
            }
            else if (! want && jack.isHeld())
            {
                jack.release (ppq0);
                if (! jack.isRecovering()) jackPendingCount = 0;     // a hard cut: nothing left over
            }
            if (jack.isRecovering() && ! seqOn) { jack.cut(); jackPendingCount = 0; }   // no transport, no recovery
            jackScaleNow = jack.scaleAt (ppq0);
            jackMaskNow = jackMask.load (std::memory_order_relaxed);
            jackReplacing = jack.isHeld() && jack.settings().replace;
            jackState.store (jack.isHeld() ? 1 : (jack.isRecovering() ? 2 : 0), std::memory_order_relaxed);
        }

        // ---- BANDS: the bank's settings, and each lane's send for this block
        {
            bc::BandsState bs;
            if (bandsSettings.read (bs))
            {
                // The lane's own direct level is the Dry (the duck below); the bank adds wet only,
                // so the dry is never counted twice.
                bandsDry = std::max (0.0f, std::min (1.0f, bs.dsp.dry));
                bs.dsp.dry = 0.0f;
                bandsFx.setState (bs);
            }
            const float all = std::max (0.0f, std::min (1.0f, bandsAll.load (std::memory_order_relaxed)));
            bandsAny = false;
            for (int p = 0; p < kNumPads; ++p)
            {
                const float s = std::max (0.0f, std::min (1.0f, std::max (engine->pads[(size_t) p].bands, all)));
                bandSendNow[(size_t) p] = s;
                bandDuckNow[(size_t) p] = 1.0f - s * (1.0f - bandsDry);
                bandsAny = bandsAny || s > 0.0f;
            }
            if (bandsAny) { bandsOn = true; bandsQuiet = 0; }
            bandsPpq0 = ppq0; bandsPps = ppqPerSample;
            bandsBeat.store (ppq0, std::memory_order_relaxed);
            bandsRunning.store (bandsOn, std::memory_order_relaxed);
        }

        // the scene: a change waits for the next bar while the sequencer runs
        {
            int want = std::max (0, std::min (bp.scene, kNumScenes - 1));
            // One scene held (step 9), whatever the chain says: by a key, or by a lever put on the scene - pushed up, the
            // scene beside the chosen one (B beside A); pulled down, the chosen one; in the middle, the chain goes on.
            if (dl == nullptr || dl->numSwitchZones == 0) { keyScene = -1; jackKeys = 0; }
            int held = keyScene;
            if (held < 0 && rt != nullptr && ! rt->sceneRoutes.empty())
            {
                float push = 0.0f;
                for (const auto& r : rt->sceneRoutes) push += r.depth * frame.v[(size_t) r.src];
                if (push > 0.34f) held = want ^ 1; else if (push < -0.34f) held = want;
            }
            const bool one = held >= 0;
            if (one != oneScene)
            {   // between the chain and one scene at the bar line, from the scene that is playing until then
                const double bar = std::ceil (ppq0 / 4.0 - 1.0e-9) * 4.0;
                const bool chained = lv != nullptr && lv->song.chainOn && lv->song.numLinks > 0;
                if (! seqOn || ! chained || bar < ppq1)
                {
                    if (chained)
                    {
                        const int now = sequencer.whereAt (ppq0).scene;
                        SongSettings s = lv->song; if (one) s.chainOn = false;
                        sequencer.setSong (s);
                        if (one) sequencer.setLiveSceneNow (now);
                    }
                    oneScene = one;
                }
            }
            if (oneScene && one) want = held;
            if (! seqOn) sequencer.setLiveSceneNow (want);
            else
            {
                sequencer.settle (ppq0);
                if (want != sequencer.currentLiveScene() && want != sequencer.queuedScene()) sequencer.setLiveScene (want, std::ceil (ppq0 / 4.0 - 1.0e-9) * 4.0);
                else if (want == sequencer.currentLiveScene() && sequencer.queuedScene() >= 0) sequencer.setLiveScene (want, ppq0);   // changed their mind
            }
        }

        // master modulation
        if (rt != nullptr && ! rt->masterRoutes.empty())
        {
            float m = 0.0f;
            for (const auto& r : rt->masterRoutes) m += r.depth * frame.v[(size_t) r.src];
            engine->master = masterBase * std::pow (10.0f, 18.0f * m / 20.0f);
        }
        else engine->master = masterBase;

        if (seqOn)
        {
            const Leads leads = leadsOf (*engine);
            hitsOf (sequencer, seqEvents, leads, ppq0, bpm, n, semis, [&] (const SeqEvent& e, Part part)
            {
                if (! keyLead || e.ppq >= -1.0e-9) addEvent ({ e.offset, Ev::SeqNote, e.pad, e.step, e.velocity, semis, e.sub, 0, e.ppq, e.scene, part });
            });
            // the hits a frame (or several) from now: their spectral effects start early, so they land on the step
            if (lv != nullptr && lv->anyLatency)
                for (int k = 1; k < kMaxChain; ++k)
                    hitsOf (sequencer, seqEvents, leads, ppq0 + k * kFrame * ppqPerSample, bpm, n, semis, [&] (const SeqEvent& e, Part part)
                    {
                        if (e.sub == 0 && (! keyLead || e.ppq >= -1.0e-9)) addEvent ({ e.offset, Ev::PreHit, e.pad, e.step, e.velocity, semis, e.sub, k * kFrame, e.ppq, e.scene, part });
                    });
            if (lv != nullptr) scheduleFollows (*lv, ppq0, ppq1, ppqPerSample, n);
            if (rt != nullptr) { if (! gridOn) scheduleGrid (*rt, rt->gridPlay, rt->gridCurrent, false, ppq0, ppq1, ppqPerSample, n); scheduleMarks (*rt, ppq0, ppq1, ppqPerSample, n, semis); }
            const auto w = sequencer.whereAt (std::max (keyLead ? 0.0 : ppq0, ppq0));
            playStep.store (w.step); playScene.store (w.scene); playLink.store (w.link);
        }
        else
        {
            playStep.store (-1); playLink.store (-1); playScene.store (sequencer.currentLiveScene());
            if (wasSeqOn) marks->allOff();
            if (! gridOn) gridCol.store (-1);
        }
        if (gridOn && rt != nullptr) scheduleGrid (*rt, true, gridPattern, true, gridPos, gridPos + ppqPerSample * n, ppqPerSample, n);
        queuedScene.store (sequencer.queuedScene());
        wasSeqOn = seqOn;

        // ---- the other Drums layers' sequencers: each in its own play mode, on the same clock
        for (int c = 0; c < kMaxDrums - 1; ++c)
        {
            auto& cp = copies[(size_t) c];
            if (! copyOn[(size_t) c]) { copyStep[(size_t) c].store (-1); cp.wasOn = false; continue; }
            const auto& d = dl->copies[(size_t) c];
            bool on = false; double q0 = 0.0; float sm = 0.0f;
            if (d.mode == 0)
            {
                if (tr.hostPlaying) { on = true; q0 = tr.hostPpq; }
                else if (bp.run) { on = true; q0 = runPpq; }
            }
            else if (d.mode == 1) { if (keyBlock (c + 1, q0)) { on = true; sm = (float) keyRuns[(size_t) c + 1].semis; } }
            const bool lead = d.mode == 1 && on && q0 < 0.0;
            const int want = std::max (0, std::min (d.scene, kNumScenes - 1));
            if (! on) cp.sequencer.setLiveSceneNow (want);
            else
            {
                cp.sequencer.settle (q0);
                if (want != cp.sequencer.currentLiveScene() && want != cp.sequencer.queuedScene()) cp.sequencer.setLiveScene (want, std::ceil (q0 / 4.0 - 1.0e-9) * 4.0);
                else if (want == cp.sequencer.currentLiveScene() && cp.sequencer.queuedScene() >= 0) cp.sequencer.setLiveScene (want, q0);
            }
            if (on)
            {
                hitsOf (cp.sequencer, cp.events, leadsOf (*cp.engine), q0, bpm, n, sm, [&] (const SeqEvent& e, Part part)
                {
                    if (! d.mute[(size_t) e.pad] && (! lead || e.ppq >= -1.0e-9)) addEvent ({ e.offset, Ev::CopyHit, e.pad, e.step, e.velocity, sm, e.sub, c, e.ppq, e.scene, part });
                });
                const auto w = cp.sequencer.whereAt (std::max (lead ? 0.0 : q0, q0));
                copyStep[(size_t) c].store (w.step); copyScene[(size_t) c].store (w.scene);
            }
            else { copyStep[(size_t) c].store (-1); copyScene[(size_t) c].store (cp.sequencer.currentLiveScene()); }
            cp.wasOn = on;
        }
        if (! tr.hostPlaying && bp.run) runPpq += ppqPerSample * n;
        else if (! bp.run) runPpq = 0.0;
        if (bp.mode == 0 && ! tr.hostPlaying && bp.run) internalPpq += ppqPerSample * n;
        else if (! bp.run) internalPpq = 0.0;
        // the layers keys run move on their own clock while the host is stopped
        if (! tr.hostPlaying) { for (auto& r : keyRuns) if (r.running) r.ppq += ppqPerSample * n; if (gridRun.running) gridRun.ppq += ppqPerSample * n; }
        transposeSemis = semis;

        // ---- IDM Jack's bursts. Only with a transport: the lattice is musical time.
        if (seqOn && jack.isHeld() && ppqPerSample > 0.0)
        {
            int64_t k = jack.pendingStep();
            // A transport jump - a loop, a locate - re-aims the lattice where the transport now is.
            // Playing on, k is the first step at or after this block's start. Jumped forwards, k is
            // well behind it; jumped back, the step before k is already ahead of it. (A step a hair
            // behind is rounding between hosts' block positions, and still plays.)
            if (jack.beatOfStep (k) < ppq0 - 0.25 || jack.beatOfStep (k - 1) >= ppq0 + 1.0e-6) k = jack.firstStepAtOrAfter (ppq0);
            while (jack.beatOfStep (k) < ppq1)
            {
                nsr::JackFigure f;
                if (jack.planStep (k, jackMaskNow, kNumPads, f))
                {
                    jackBursts.fetch_add (1, std::memory_order_relaxed);
                    const double b0 = jack.beatOfStep (k), len = jack.stepBeats (k);
                    for (int i = 0; i < f.count && jackPendingCount < (int) jackPending.size(); ++i)
                    {
                        const auto& h = f.hits[i];
                        auto& p = jackPending[(size_t) jackPendingCount++];
                        p.at = jackAbs + (int64_t) std::llround ((b0 + (double) h.at * len - ppq0) / ppqPerSample)
                             + (int64_t) ((double) h.timingMs * 0.001 * sr);
                        p.pad = h.pad; p.vel = h.velocity;
                        std::copy (h.off, h.off + nsr::JoCount, p.off);
                    }
                }
                ++k;
            }
            jack.setPendingStep (k);
        }
        jackDueCount = 0;
        for (int i = 0; i < jackPendingCount; )
        {
            const auto& p = jackPending[(size_t) i];
            if (p.at < jackAbs + n)
            {
                if (jackDueCount < (int) jackDue.size())
                {
                    const int off = (int) std::max<int64_t> (0, p.at - jackAbs);
                    std::copy (p.off, p.off + nsr::JoCount, jackDue[(size_t) jackDueCount].begin());
                    addEvent ({ off, Ev::JackHit, p.pad, 0, p.vel, semis, 0, jackDueCount, ppq0 + off * ppqPerSample, 0 });
                    ++jackDueCount;
                }
                jackPending[(size_t) i] = jackPending[(size_t) --jackPendingCount];
            }
            else ++i;
        }

        // in the order they fall, and those of one moment as they came. Nearly sorted already, and no library sort: those
        // that keep the order ask for memory.
        for (size_t i = 1; i < events.size(); ++i)
        {
            if (events[i].offset >= events[i - 1].offset) continue;
            const Ev e = events[i]; size_t j = i; for (; j > 0 && events[j - 1].offset > e.offset; --j) events[j] = events[j - 1];
            events[j] = e;
        }

        // controls that moved reach the effects that are sounding
        if (lv != nullptr && units->activeCount() > 0)
            units->refresh ([this, lv] (uint32_t id, const HitContext& hit, LiveSpec& out) { return specFor (*lv, id, hit, out); });

        // ---- render in segments between events
        std::fill (tapBuf.begin(), tapBuf.begin() + n, 0.0f);
        int done = 0;
        for (const auto& e : events)
        {
            if (e.offset > done) { renderSegment (L, R, done, e.offset - done, bp.tapPad); done = e.offset; }
            handle (e, midiOut);
        }
        if (n > done) renderSegment (L, R, done, n - done, bp.tapPad);
        if (tap != nullptr) std::copy (tapBuf.begin(), tapBuf.begin() + n, tap);

        // MIDI note-offs for the notes the sequencer sent
        for (auto& o : pendingOffs)
        {
            if (o.note < 0) continue;
            if (o.samplesLeft < n) { if (midiOut.size() < midiOut.capacity()) midiOut.push_back ({ std::max (0, o.samplesLeft), false, o.note, 0, o.channel }); o.note = -1; }
            else o.samplesLeft -= n;
        }
        // the limiter is in while Jack works and for a second after, so a release under a ringing
        // tail is not left to the knee
        if (jack.active()) jackTail = (int) sr;
        else jackTail = std::max (0, jackTail - n);
        engine->limiting = jack.active() || jackTail > 0;
        jackAbs += n;

        cur = nullptr; live = nullptr;
        tabs->endBlock();
        drumsPublisher.endBlock();
        livePublisher.endBlock();
        publisher.endBlock();
    }

    // ---- IDM Jack. Spec: docs/PROPOSED-FEATURES.md, "IDM Jack" - the user's.
    //
    // The message thread writes these; the audio thread reads them at the top of each block. Jack
    // never writes a stored parameter: its offsets go onto the copy of a hit's settings that hitPad
    // already makes, so releasing it is the return to the original by construction.
    nsr::TripleBuffer<nsr::JackSettings> jackSettings;
    std::atomic<bool> jackHold { false };
    std::atomic<uint32_t> jackMask { 0xffffu };        // which lanes it may grab: bit p is lane p
    std::atomic<int> jackState { 0 };                  // 0 idle, 1 held, 2 recovering - for the UI
    std::atomic<int> jackBursts { 0 };                 // bursts fired since it was engaged
    std::atomic<int> jackSeized { 0 };                 // hits that carried offsets since it was engaged

    // ---- BANDS, the spectral delay on a send. Decisions: docs/DECISIONS.md, "BANDS in NeoBeat"
    // and "Next in the same build". The window writes the bank's settings; each lane's send is its
    // PadSettings::bands, and `bandsAll` sends every lane at least that much.
    nsr::TripleBuffer<bc::BandsState> bandsSettings;
    std::atomic<float> bandsAll { 0.0f };
    std::atomic<bool> bandsRunning { false };          // for the window: is the bank processing
    std::atomic<double> bandsBeat { 0.0 };             // for the window: where the bands' travel is
    std::atomic<double> stageBeat { 0.0 };     // where the Stereoroom's travelling nodes are in the song, for the room to draw them

    // UI feedback
    std::atomic<int> playStep { -1 }, gridCol { -1 }, playScene { 0 }, queuedScene { -1 }, playLink { -1 };
    std::atomic<double> seqBeat { -1.0 };
    std::array<std::atomic<uint32_t>, kNumPads> cellHits {};
    int activeMarks() const noexcept { return marks->activeCount(); }
    int activeUnits() const noexcept { return units->activeCount(); }
    int latency() const noexcept { return engine->latency(); }      // the sound chain's look-ahead, in samples
    uint32_t lateHits() const noexcept { return units->lateHits.load (std::memory_order_relaxed); }           // played by hand
    uint32_t lateSeqHits() const noexcept { return units->lateSeqHits.load (std::memory_order_relaxed); }     // the sequencer's (only at a start or a jump)
    float masterBase = 1.0f;        // the master volume as a gain; the chain's reference level is separate (MasterChain)

    // Each lane's own effects, switches and amounts (the lane-effect rule): the engine lays them over the
    // stored kit as each voice starts, so the kit itself is never written. With no live state yet, every
    // lane effect stays off, as PadSettings starts. The sound chain takes its settings here too.
    void applyLaneTone (const LiveState* lv) noexcept
    {
        if (lv == nullptr) return;
        engine->chain.apply (lv->chain);
        engine->lanes = lv->lanes;
        engine->useLanes = true;
        // each layer's level, mute and solo: a soloed layer silences every layer that is not soloed
        bool anySolo = false;
        for (const auto& m : lv->layerMix) anySolo = anySolo || m.solo;
        for (int k = 0; k < kNumLayers; ++k)
        {
            const auto& m = lv->layerMix[(size_t) k];
            const bool heard = ! m.mute && (! anySolo || m.solo);
            engine->layerTarget[(size_t) k] = heard ? std::pow (10.0f, std::max (-60.0f, std::min (12.0f, m.levelDb)) / 20.0f) : 0.0f;
        }
        if (! haveLayerState) { engine->layersPrimed = false; haveLayerState = true; }
    }

private:
    // What of a step an event is. A lane whose sound has something before its hit (a snare's breath, a shutter's first click)
    // starts that much early, so that the hit lands on its step: the sound by itself then comes first, and the step brings
    // the rest (the note it sends, the rows that play along) - and the sound too, from its hit on, if nothing started it in
    // time: the first step after play is pressed, or after a jump.
    enum Part : uint8_t { Whole, Early, OnStep };
    struct Ev
    {
        enum Kind : uint8_t { NoteOn, NoteOff, SeqNote, PadDirect, GridCol, Mark, PreHit, Follow, JackHit, CopyHit };
        int offset; Kind kind; int a; int b; float vel; float semis; int sub; int c; double ppq; int scene; Part part = Whole;
    };
    struct Leads { uint32_t lanes = 0; std::array<float, kNumPads> seconds {}; };
    static Leads leadsOf (const Engine& e) noexcept
    {
        Leads l;
        for (int p = 0; p < kNumPads; ++p) if (const float s = e.leadSeconds (p); s > 0.0f) { l.lanes |= 1u << p; l.seconds[(size_t) p] = s; }
        return l;
    }
    // a sequencer's hits inside a block of n samples from `at`, the early parts too
    template <typename Add> void hitsOf (Sequencer& sq, std::vector<SeqEvent>& into, const Leads& leads, double at, double tempo, int n, float semis, Add&& add) noexcept
    {
        into.clear(); sq.collect (at, tempo, n, true, swing, semis, into, 0xffffu, 0.0, slip);
        for (const auto& e : into) add (e, ((leads.lanes >> e.pad) & 1u) != 0 ? OnStep : Whole);
        for (int p = 0; p < kNumPads; ++p)
        {
            if (((leads.lanes >> p) & 1u) == 0) continue;
            into.clear(); sq.collect (at, tempo, n, true, swing, semis, into, 1u << p, -(double) leads.seconds[(size_t) p] * tempo / 60.0, slip);
            for (const auto& e : into) add (e, Early);
        }
    }
    // the sounds started early whose hit has not come yet, by Drums layer and lane: which step's, and when it lands (samples)
    struct Begun { int64_t lands = -1; int step = 0, sub = 0; };
    std::array<std::array<std::array<Begun, 16>, kNumPads>, kMaxDrums> begun {};
    // false: it has begun already (while the tempo moves, two blocks can both hold the moment it is due)
    bool beginEarly (int layer, const Ev& e, float seconds) noexcept
    {
        auto& list = begun[(size_t) layer][(size_t) e.a]; const int64_t lands = jackAbs + e.offset + (int64_t) (seconds * sr), near = (int64_t) (0.02f * sr); auto* slot = &list[0];
        for (auto& b : list)
        {
            if (b.lands >= 0 && b.step == e.b && b.sub == e.sub && std::llabs (b.lands - lands) <= near) return false;
            if (b.lands < slot->lands) slot = &b;                                     // the one longest past
        }
        *slot = { lands, e.b, e.sub }; return true;
    }
    bool hasBegun (int layer, const Ev& e) noexcept
    {
        const int64_t now = jackAbs + e.offset, near = (int64_t) (0.02f * sr);       // (a tempo that moves shifts the step a little after the sound has begun)
        for (auto& b : begun[(size_t) layer][(size_t) e.a])
            if (b.lands >= 0 && b.step == e.b && b.sub == e.sub && std::llabs (b.lands - now) <= near) { b.lands = -1; return true; }
        return false;
    }
    void addEvent (const Ev& e) noexcept { if (events.size() < events.capacity()) events.push_back (e); }

    // The bank on this segment's bus, into the mix ahead of the master (or into the Drums tab, when it has effects:
    // BANDS is part of what that tab plays). With no send left it keeps running until its tail has died - half a
    // second of silence - then stops costing anything.
    void renderBands (int start, int m, float* toL, float* toR) noexcept
    {
        std::fill (bandWetL.begin(), bandWetL.begin() + m, 0.0f);
        std::fill (bandWetR.begin(), bandWetR.begin() + m, 0.0f);
        bandsFx.process (bandWetL.data(), bandWetR.data(), bandBusL.data(), bandBusR.data(), m, bandsPpq0 + start * bandsPps);
        float pk = 0.0f;
        for (int i = 0; i < m; ++i)
        {
            toL[i] += bandWetL[(size_t) i]; toR[i] += bandWetR[(size_t) i];
            pk = std::max (pk, std::max (std::fabs (bandWetL[(size_t) i]), std::fabs (bandWetR[(size_t) i])));
        }
        if (bandsAny || pk > 1.0e-6f) bandsQuiet = 0;
        else if ((bandsQuiet += m) > (int) (0.5f * sr)) { bandsOn = false; bandsFx.reset(); engine->band = {}; }
    }

    void renderSegment (float* L, float* R, int start, int len, int tapPad) noexcept
    {
        while (len > 0)
        {
            const int m = std::min (len, kSegment);
            std::fill (scratchL.begin(), scratchL.begin() + m, 0.0f);
            std::fill (scratchR.begin(), scratchR.begin() + m, 0.0f);
            aimStage (start, m);
            aimTabs (m);
            if (bandsOn)
            {
                std::fill (bandBusL.begin(), bandBusL.begin() + m, 0.0f);
                std::fill (bandBusR.begin(), bandBusR.begin() + m, 0.0f);
                engine->band = { bandSendNow.data(), bandDuckNow.data(), bandBusL.data(), bandBusR.data(), kNumPads };
            }
            else engine->band = {};
            engine->beginLayers (m);
            players->render (scratchL.data(), scratchR.data(), m, tapBuf.data() + start, tapPad, engine->band, engine->laneOut(), &engine->layerGains);
            std::fill (markL.begin(), markL.begin() + m, 0.0f);
            std::fill (markR.begin(), markR.begin() + m, 0.0f);
            marks->render (markL.data(), markR.data(), m);
            const bool matrixPlaced = (stageNow || tabsNow) && layerBusL[(size_t) kLayerMatrix] != nullptr;
            float* mL = matrixPlaced ? layerBusL[(size_t) kLayerMatrix] : scratchL.data();
            float* mR = matrixPlaced ? layerBusR[(size_t) kLayerMatrix] : scratchR.data();
            for (int i = 0; i < m; ++i)
            {
                const float g = engine->layerGains.at (kLayerMatrix, i);
                mL[(size_t) i] += markL[(size_t) i] * g; mR[(size_t) i] += markR[(size_t) i] * g;
            }
            if (matrixPlaced) layerBusUsed[(size_t) kLayerMatrix] = true;
            units->begin (*engine, m);
            engine->renderVoices (m, tapBuf.data() + start, tapPad);
            units->render (*engine, scratchL.data(), scratchR.data(), m, tapBuf.data() + start, tapPad);
            const bool drumsThrough = tabsNow && tabs->on (kLayerDrums);
            if (tabsNow) { tabClock.ppq = blockPpq + start * tabClock.ppqPerSample; runTabs (start, m); }
            if (stageNow) stageLayers (m);
            // the other Drums layers, at their layers' gains; a layer just removed lets its last hits ring out
            for (int c = 0; c < kMaxDrums - 1; ++c)
            {
                auto* ready = readyCopy (c);
                if (ready == nullptr) continue;
                auto& e = *ready;
                if (tabsNow && tabs->on (drumsLayer (c + 1))) { runCopyTab (e, c + 1, m); continue; }
                if (copyOn[(size_t) c] || e.activeVoices() > 0)
                    e.renderAdd (scratchL.data(), scratchR.data(), m, engine->layerGains, drumsLayer (c + 1));
            }
            if (bandsOn && ! drumsThrough) renderBands (start, m, scratchL.data(), scratchR.data());
            if (stageNow) finishStage (m);
            if (tabsNow && tabs->on (kTabWhole))                 // the whole mix, before the sound chain
            {
                engine->takeMix (scratchL.data(), scratchR.data(), m);
                tabThrough (kTabWhole, scratchL.data(), scratchR.data(), nullptr, nullptr, m);
                addWet (scratchL.data(), scratchR.data(), m);
            }
            engine->finishMix (L + start, R + start, m, scratchL.data(), scratchR.data());
            start += m; len -= m;
        }
    }

    // ---------------------------------------------------------------- the Stereoroom (step 6)
    // Per block: whether anything is on the stage (or the room still rings), where the song is, and the room's
    // settings. With nothing placed the stage is left out entirely, so a preset that never opens the room plays
    // exactly as before.
    void beginStage (const Transport& tr, const BlockParams& bp, double ppqPerSample, int n) noexcept
    {
        const StereoSettings* st = live != nullptr ? &live->stereo : nullptr;
        stageAny = st != nullptr && live->stereoAny;
        // a travelling node keeps time with the song: Ableton's, or NeoBeat's own while it runs; stopped, it holds still
        stagePps = tr.hostPlaying || bp.run ? ppqPerSample : 0.0;
        stageBeats0 = tr.hostPlaying ? tr.hostPpq : (bp.run ? runPpq : stageHold);
        stageHold = stageBeats0 + stagePps * n;
        stageBeat.store (stageBeats0, std::memory_order_relaxed);
        if (st != nullptr && ! (st->stage == stageSet))
        {
            stageSet = st->stage;
            stageRoom.set (stageSet.size, stageSeconds (stageSet), stageDampHz (stageSet));
        }
        if (stageAny) stageTail = (int) ((stageSeconds (stageSet) + 0.5f) * sr);     // after the last node leaves, until the room has died
        stageNow = stageAny || stageTail > 0;
        if (! stageNow) { engine->stage = {}; for (int c = 0; c < kMaxDrums - 1; ++c) if (auto* e = readyCopy (c)) e->stage = {}; }
    }

    // Per segment: where each placed node should be when the segment ends, and which buses exist.
    void aimStage (int start, int m) noexcept
    {
        if (! stageNow) return;
        for (auto* v : { &stageL, &stageR, &stageSendL, &stageSendR }) std::fill (v->begin(), v->begin() + m, 0.0f);
        layerBusL.fill (nullptr); layerBusR.fill (nullptr); layerPlaced.fill (false);
        for (auto& lanes : laneStrips) lanes.fill (nullptr);
        const double beats = stageBeats0 + (start + m) * stagePps;
        if (stageAny)
            for (int k = 0; k < kStageNodes; ++k)
            {
                const auto& pl = live->stereo.places[(size_t) k];
                auto& strip = stageStrips[(size_t) k];
                if (! pl.on) { strip.unprime(); continue; }
                float x = 0.0f, y = 0.0f;
                stagePlaceAt (pl, beats, x, y);
                strip.aim (nsr::placementFor (x, y, pl.width, pl.locked), m);
                if (k < kStageLanes) laneStrips[(size_t) (k / kNumPads)][(size_t) (k % kNumPads)] = &strip;
                else if (const int layer = layerOfStageNode (k); layer >= 0)
                {
                    layerBusL[(size_t) layer] = layerBus.data() + (size_t) (2 * layer) * kSegment;
                    layerBusR[(size_t) layer] = layerBus.data() + (size_t) (2 * layer + 1) * kSegment;
                    layerPlaced[(size_t) layer] = true;
                }
            }
        engine->stage = { stageL.data(), stageR.data(), stageSendL.data(), stageSendR.data(), laneStrips[0].data(),
                          layerBusL.data(), layerBusR.data(), layerBusUsed.data() };
        for (int c = 0; c < kMaxDrums - 1; ++c)
            if (auto* e = readyCopy (c))
                e->stage = { stageL.data(), stageR.data(), stageSendL.data(), stageSendR.data(), laneStrips[(size_t) (c + 1)].data(), nullptr, nullptr, nullptr };
    }

    // ---------------------------------------------------------------- the tabs' effects (TabFx.h)
    // Per segment, after the stage: a tab with effects gets a bus of its own, so that they hear all of it and nothing
    // else. Drums lanes placed on the stage go to a stage of the tab's own first, for the same reason. Drums 2 to 4
    // are rendered whole, so they need no bus here.
    void aimTabs (int m) noexcept
    {
        if (! tabsNow) return;
        if (! stageNow) { layerBusL.fill (nullptr); layerBusR.fill (nullptr); layerPlaced.fill (false); }
        for (int layer = 0; layer < kNumLayers; ++layer)
        {
            if (! tabs->on (layer) || drumsIndex (layer) > 0) continue;
            layerBusL[(size_t) layer] = layerBus.data() + (size_t) (2 * layer) * kSegment;
            layerBusR[(size_t) layer] = layerBus.data() + (size_t) (2 * layer + 1) * kSegment;
        }
        engine->stage.layerL = layerBusL.data(); engine->stage.layerR = layerBusR.data(); engine->stage.layerUsed = layerBusUsed.data();
        if (stageNow)
            for (int d = 0; d < kMaxDrums; ++d)
            {
                auto* e = d == 0 ? engine.get() : readyCopy (d - 1);
                if (e == nullptr || ! tabs->on (drumsLayer (d))) continue;
                float* l = tabStageL (d); float* r = l + kSegment;
                std::fill (l, l + m, 0.0f); std::fill (r, r + m, 0.0f);
                e->stage.L = l; e->stage.R = r;
            }
    }
    float* tabStageL (int drums) noexcept { return tabStage.data() + (size_t) (2 * drums) * kSegment; }

    // A tab through its chains: what comes back is in tabWet, and the tab's own sound stays where it was, at the level
    // it has beside them. sl/sr: its lanes on the stage, which keep their places.
    void tabThrough (int tab, float* l, float* r, float* sl, float* sr2, int m) noexcept
    {
        const float* inL = l; const float* inR = r;
        if (sl != nullptr)
        {
            for (int i = 0; i < m; ++i) { tabInL[(size_t) i] = l[i] + sl[i]; tabInR[(size_t) i] = r[i] + sr2[i]; }
            inL = tabInL.data(); inR = tabInR.data();
        }
        tabs->process (tab, inL, inR, tabWetL.data(), tabWetR.data(), m, tabClock);
        tabs->dry (tab, l, r, m);
        if (sl != nullptr) tabs->dry (tab, sl, sr2, m);
    }
    void addWet (float* l, float* r, int m) noexcept { for (int i = 0; i < m; ++i) { l[i] += tabWetL[(size_t) i]; r[i] += tabWetR[(size_t) i]; } }
    void addTo (std::vector<float>& L, std::vector<float>& R, const float* l, const float* r, int m) noexcept
    {
        for (int i = 0; i < m; ++i) { L[(size_t) i] += l[i]; R[(size_t) i] += r[i]; }
    }

    // The first Drums layer, Matrixxxer, Layermax and the Samplers. A layer that is one node on the stage takes its
    // effects with it: they come from where it stands.
    void runTabs (int start, int m) noexcept
    {
        for (int layer = 0; layer < kNumLayers; ++layer)
        {
            if (! tabs->on (layer) || drumsIndex (layer) > 0) continue;
            float* l = layerBusL[(size_t) layer]; float* r = layerBusR[(size_t) layer];
            float* sl = nullptr; float* sr2 = nullptr;
            if (layer == kLayerDrums)
            {
                if (bandsOn) renderBands (start, m, l, r);
                if (stageNow) { sl = tabStageL (0); sr2 = sl + kSegment; }
                engine->mixLanes (m);
            }
            tabThrough (layer, l, r, sl, sr2, m);
            addWet (l, r, m);
            if (layerPlaced[(size_t) layer]) { layerBusUsed[(size_t) layer] = true; continue; }      // onto the stage with the rest (stageLayers)
            addTo (scratchL, scratchR, l, r, m);
            if (sl != nullptr) addTo (stageL, stageR, sl, sr2, m);
            std::fill (l, l + m, 0.0f); std::fill (r, r + m, 0.0f);
            layerBusUsed[(size_t) layer] = false;
        }
    }
    void runCopyTab (Engine& e, int drums, int m) noexcept
    {
        float* l = tabBusL.data(); float* r = tabBusR.data();
        std::fill (l, l + m, 0.0f); std::fill (r, r + m, 0.0f);
        e.renderAdd (l, r, m, engine->layerGains, drumsLayer (drums));
        float* sl = stageNow ? tabStageL (drums) : nullptr; float* sr2 = stageNow ? sl + kSegment : nullptr;
        tabThrough (drumsLayer (drums), l, r, sl, sr2, m);
        addWet (l, r, m);
        addTo (scratchL, scratchR, l, r, m);
        if (sl != nullptr) addTo (stageL, stageR, sl, sr2, m);
    }

    // The layers placed as one node: what their players, units and voices wrote this segment, onto the stage.
    void stageLayers (int m) noexcept
    {
        for (int layer = 0; layer < kNumLayers; ++layer)
        {
            if (layerBusL[(size_t) layer] == nullptr || ! layerBusUsed[(size_t) layer]) continue;
            float* l = layerBusL[(size_t) layer]; float* r = layerBusR[(size_t) layer];
            stageStrips[(size_t) stageNodeOfLayer (layer)].process (l, r, stageL.data(), stageR.data(), stageSendL.data(), stageSendR.data(), m);
            std::fill (l, l + m, 0.0f); std::fill (r, r + m, 0.0f);
            layerBusUsed[(size_t) layer] = false;
        }
    }

    // The first Drums layer's placed lanes (the copies placed theirs as they rendered), Matrixxxer's marks, then
    // the room around the stage and, under the stage only, the low end in the middle: what was not placed keeps
    // the panning presets already depend on. The stage then joins the rest ahead of the sound chain.
    void finishStage (int m) noexcept
    {
        engine->mixLanes (m);
        if (stageSet.on)
        {
            const float lv = std::clamp (stageSet.level, 0.0f, 1.0f);
            for (int i = 0; i < m; ++i) { stageSendL[(size_t) i] *= lv; stageSendR[(size_t) i] *= lv; }
            stageRoom.process (stageSendL.data(), stageSendR.data(), stageL.data(), stageR.data(), m);
        }
        stageMono.process (stageL.data(), stageR.data(), m, stageSet.monoBelowHz);
        for (int i = 0; i < m; ++i) { scratchL[(size_t) i] += stageL[(size_t) i]; scratchR[(size_t) i] += stageR[(size_t) i]; }
        if (! stageAny) stageTail = std::max (0, stageTail - m);
        if (! stageAny && stageTail == 0) stageRoom.clear();
    }

    // ---------------------------------------------------------------- scheduling
    // A block holds what falls from its start up to its end, both a hair early (Sequencer::collect does the same): whatever is
    // right on the line between two blocks then belongs to one of them only.
    static constexpr double kHair = 1.0e-9;
    double gridStepPos (int k, double rb, float sw) const noexcept
    {
        if (rb > 0.2) return 2.0 * rb * (k >> 1) + ((k & 1) ? 2.0 * rb * sw : 0.0);   // 1/8 and 1/16 swing in pairs
        return rb * k;
    }

    // A Layermax pattern over this block: the main one with the sequence, or a key's (byKey) from its own step 1.
    void scheduleGrid (const RtState& rt, bool on, int pattern, bool byKey, double ppq0, double ppq1, double ppqPerSample, int n) noexcept
    {
        if (! rt.grid) return;
        if (! on) { gridCol.store (-1); return; }
        const int pi = std::max (0, std::min (pattern, 15));
        const auto& pat = (*rt.grid)[(size_t) pi];
        const double rb = gridRateBeats (pat.rate);
        const float sw = pat.swing >= 0.0f ? pat.swing : swing;
        const int len = std::max (1, std::min (pat.length, GridPattern::kSize));
        const double loop = rb * len;
        for (int k = 0; k < len; ++k)
        {
            const double p = gridStepPos (k, rb, sw);
            const double m = std::ceil ((ppq0 + slip - kHair - p) / loop - 1.0e-9);
            double at = p + m * loop; if (at < ppq0 + slip - kHair) at += loop;
            if (at >= ppq1 - kHair) continue;
            if (byKey && at < -1.0e-9) continue;          // a key's first block: nothing before its start
            const int off = std::max (0, std::min (n - 1, (int) std::floor ((at - ppq0) / ppqPerSample)));
            addEvent ({ off, Ev::GridCol, pi, k, 1.0f, 0.0f, 0, 0, at, 0 });
        }
        gridCol.store ((int) std::fmod (std::max (0.0, ppq0) / rb, (double) len));
    }

    // Layermax rows that follow a lane off the beat, or fill its gaps (those on the beat are played with the hit itself)
    void scheduleFollows (const LiveState& lv, double ppq0, double ppq1, double ppqPerSample, int n) noexcept
    {
        if (lv.anyFollowShift)
            for (int lane = 0; lane < kNumPads; ++lane)
                for (size_t fi = 0; fi < lv.follow[(size_t) lane].size(); ++fi)
                {
                    const auto& f = lv.follow[(size_t) lane][fi].f;
                    if (f.mode == 1 || std::fabs (f.offsetMs) <= 0.01f) continue;
                    seqEvents.clear();
                    sequencer.collect (ppq0, bpm, n, true, swing, 0.0f, seqEvents, 1u << lane, (double) f.offsetMs / 1000.0 * bpm / 60.0, slip);
                    for (const auto& e : seqEvents)
                        if (e.sub == 0) addEvent ({ e.offset, Ev::Follow, lane, e.step, e.velocity, 0.0f, 0, (int) fi, e.ppq, e.scene });
                }
        if (lv.anyFollowFill)
        {
            const int g0 = (int) std::floor (ppq0 * 4.0) - 2, g1 = (int) std::ceil (ppq1 * 4.0) + 2;
            for (int g = std::max (0, g0); g <= g1; ++g)
            {
                const double nominal = g * 0.25;
                const auto w = sequencer.whereAt (nominal + 1.0e-6);
                const double beat = nominal + ((w.step & 1) ? 0.5 * ((double) swing - 0.5) : 0.0);
                for (int lane = 0; lane < kNumPads; ++lane)
                    for (size_t fi = 0; fi < lv.follow[(size_t) lane].size(); ++fi)
                    {
                        const auto& f = lv.follow[(size_t) lane][fi].f;
                        if (f.mode != 1) continue;
                        if (scenes[(size_t) w.scene].steps[(size_t) lane][(size_t) w.step].vel != 0) continue;
                        const double at = beat + (double) f.offsetMs / 1000.0 * bpm / 60.0;
                        if (at < ppq0 + slip - kHair || at >= ppq1 - kHair) continue;
                        const int off = std::max (0, std::min (n - 1, (int) std::floor ((at - ppq0) / ppqPerSample)));
                        addEvent ({ off, Ev::Follow, lane, w.step, 0.8f, 0.0f, 0, (int) fi, at, w.scene });
                    }
            }
        }
    }

    double markPos (const SeqPreset& p, float start) const noexcept
    {
        const double gb = gridBeats (p.grid);
        if (p.grid != 0) return start * gb;
        const int k = (int) std::floor (start); const double f = start - k;
        const double a = gridStepPos (k, 0.25, swing), b = gridStepPos (k + 1, 0.25, swing);
        return a + f * (b - a);
    }

    void scheduleMarks (const RtState& rt, double ppq0, double ppq1, double ppqPerSample, int n, float semis) noexcept
    {
        (void) semis;
        if (! rt.seqOn || rt.seq.marks.empty()) { seqBeat.store (-1.0); return; }
        const auto& p = rt.seq;
        const double loop = std::max (1, std::min (p.bars, 32)) * 4.0;
        seqBeat.store (std::fmod (std::max (0.0, ppq0), loop));
        for (int i = 0; i < (int) p.marks.size(); ++i)
        {
            const auto& m = p.marks[(size_t) i];
            const double pos = markPos (p, m.start);
            const double k = std::ceil ((ppq0 + slip - kHair - pos) / loop - 1.0e-9);
            double at = pos + k * loop; if (at < ppq0 + slip - kHair) at += loop;
            if (at >= ppq1 - kHair) continue;
            if (p.mirror && (m.type == MarkType::Dot || m.type == MarkType::Tick || m.type == MarkType::Spray))
            {
                const auto w = sequencer.whereAt (at + 1.0e-6);
                bool any = false;
                for (int t = 0; t < Pattern::kTracks && ! any; ++t) any = scenes[(size_t) w.scene].steps[(size_t) t][(size_t) w.step].vel > 0;
                if (! any) continue;
            }
            const int off = std::max (0, std::min (n - 1, (int) std::floor ((at - ppq0) / ppqPerSample)));
            addEvent ({ off, Ev::Mark, i, 0, 1.0f, 0.0f, 0, 0, at, 0 });
        }
    }

    // ---------------------------------------------------------------- MIDI out
    void sendNote (int lane, float vel, int offset, float semis, std::vector<MidiOut>& midiOut) noexcept
    {
        if (midiOut.size() + 2 > midiOut.capacity()) return;
        const int note = std::max (0, std::min (127, (int) midiCfg.note[(size_t) lane] + (midiCfg.transpose ? (int) std::lround (semis) : 0)));
        const int channel = std::max (1, std::min (16, (int) midiCfg.channel[(size_t) lane]));
        const int length = std::max ((int) (0.005 * sr), (int) (std::max (0.05f, midiCfg.lengthSteps) * 15.0 / bpm * sr));
        PendingOff* slot = nullptr;
        for (auto& o : pendingOffs)
        {
            if (o.note == note && o.channel == channel) { midiOut.push_back ({ offset, false, note, 0, channel }); slot = &o; break; }   // still held: let go first
            if (o.note < 0 && slot == nullptr) slot = &o;
        }
        midiOut.push_back ({ offset, true, note, std::max (1, std::min (127, (int) std::lround (vel * 127.0f))), channel });
        if (slot != nullptr) { slot->note = note; slot->channel = channel; slot->samplesLeft = offset + length; }
    }

    // ---------------------------------------------------------------- events
    void handle (const Ev& e, std::vector<MidiOut>& midiOut) noexcept
    {
        // replace: while Jack holds, the written pattern does not play - the kit runs on Jack alone.
        // KEY MAP marks are left playing: they are held notes with their own endings, and cutting
        // them here could leave one sounding.
        if (jackReplacing && (e.kind == Ev::SeqNote || e.kind == Ev::PreHit || e.kind == Ev::GridCol || e.kind == Ev::Follow))
            return;
        switch (e.kind)
        {
            case Ev::JackHit:
                if (mute[(size_t) e.a]) break;
                jackHitOff = jackDue[(size_t) e.c].data(); part = OnStep; partLane = e.a;          // its hits land where it plans them
                hitPad (e.a, e.vel, e.semis, 0.0f, 0.0f, false, 0, 0, kPadNoteBase + e.a, -1, e.ppq, 0, -1);
                jackHitOff = nullptr; part = Whole;
                break;
            case Ev::NoteOn:
                if ((e.c & 1) == 0) noteOn (e.a, e.vel, 0.0f, false, 0, 0, blockPpq, 0, -1, e.b);
                copiesNoteOn (e.a, e.vel, e.b, e.c);
                break;
            case Ev::CopyHit:
                if (e.c < 0 || e.c >= kMaxDrums - 1 || ! copyOn[(size_t) e.c] || (e.part == OnStep && hasBegun (e.c + 1, e))) break;
                if (e.part == Early && ! beginEarly (e.c + 1, e, copies[(size_t) e.c].engine->leadSeconds (e.a))) break;
                copyTrigger (e.c, e.a, e.vel, e.semis, e.part == OnStep);
                break;
            case Ev::NoteOff: break;         // hits ring out; what a key holds is run from the MIDI itself (onMidi)
            case Ev::PadDirect: hitPad (e.a, e.vel, 0.0f, 0.0f, 0.0f, false, 0, 0, kPadNoteBase + e.a, -1, blockPpq, 0, -1); break;
            case Ev::SeqNote:
                // the Layermax rows that play with this lane (whether or not the lane itself is muted)
                if (live != nullptr && e.sub == 0 && e.part != Early)
                    for (const auto& lf : live->follow[(size_t) e.a])
                        if (lf.f.mode != 1 && std::fabs (lf.f.offsetMs) <= 0.01f) playFollow (lf, e.a, e.b, e.scene, e.vel);
                if (mute[(size_t) e.a]) break;
                if (e.part != Early && midiCfg.mode != 2 && (e.sub == 0 || midiCfg.rolls)) sendNote (e.a, e.vel, e.offset, e.semis, midiOut);
                if (midiCfg.mode == 1) { if (e.part != Early) engine->hitCounter[(size_t) e.a].fetch_add (1, std::memory_order_relaxed); break; }   // MIDI only: the lane is silent
                if (e.part == Early && ! beginEarly (0, e, engine->leadSeconds (e.a))) break;
                part = e.part; partLane = e.a; partBegun = e.part == OnStep && hasBegun (0, e);
                noteOn (kPadNoteBase + e.a, e.vel, e.semis, true, e.b, e.sub, e.ppq, e.scene, -1);
                part = Whole;
                break;
            case Ev::PreHit:
                if (mute[(size_t) e.a] || midiCfg.mode == 1) break;
                part = e.part; partLane = e.a; partBegun = true;       // (on the step: its sound has been warned already)
                noteOn (kPadNoteBase + e.a, e.vel, e.semis, true, e.b, e.sub, e.ppq, e.scene, e.c);
                part = Whole;
                break;
            case Ev::Follow:
                if (live != nullptr && (size_t) e.c < live->follow[(size_t) e.a].size()) playFollow (live->follow[(size_t) e.a][(size_t) e.c], e.a, e.b, e.scene, e.vel);
                break;
            case Ev::GridCol: gridColumn (e.a, e.b, e.ppq); break;
            case Ev::Mark: playMark (e.a, e.ppq); break;
        }
    }

    // A key into the Drums layers after the first, unless that layer took it to hold its sequence (bit c+1 of
    // taken): the 16 keys from the layer's lowest key play its lanes - from C1, like the first layer's, while
    // its range starts at the bottom - if the layer hears the key, the velocity and the channel.
    void copiesNoteOn (int note, float vel, int channel, int taken) noexcept
    {
        const int v127 = std::max (1, std::min (127, (int) std::lround (vel * 127.0f)));
        for (int c = 0; c < kMaxDrums - 1; ++c)
        {
            if (! copyOn[(size_t) c] || (taken & (1 << (c + 1))) != 0) continue;
            int base = kPadNoteBase;
            if (live != nullptr)
            {
                const auto& lm = live->layerMix[(size_t) drumsLayer (c + 1)];
                if (! lm.hears (note, v127, channel)) continue;
                if (lm.keyLo > 0) base = lm.keyLo;
            }
            const int lane = note - base;
            if (lane < 0 || lane >= kNumPads) continue;
            copyTrigger (c, lane, vel, 0.0f);
        }
    }

    // every note lands in the key map. lead >= 0: not the hit itself but its warning, `lead` samples ahead.
    // channel >= 0: a note from outside (MIDI 1..16, or 0 from NeoBeat's own keyboard), which reaches a zone only
    // if the zone's layer hears it (its key range, velocity range and channel: LayerMix::hears). -1: the
    // sequencer's own hit, never filtered.
    void noteOn (int note, float vel, float semis, bool fromSeq, int step, int sub, double ppq, int scene, int lead, int channel = -1) noexcept
    {
        const RtState* rt = cur;
        const int v127 = std::max (1, std::min (127, (int) std::lround (vel * 127.0f)));
        auto hears = [&] (int layer) { return channel < 0 || live == nullptr || live->layerMix[(size_t) layer].hears (note, v127, channel); };
        if (rt == nullptr || rt->zones.empty())
        {   // no key map yet: the drum map
            if (part == OnStep && partBegun) return;
            if (note >= kPadNoteBase && note < kPadNoteBase + kNumPads && hears (kLayerDrums))
                hitPad (note - kPadNoteBase, vel, semis, 0.0f, 0.0f, fromSeq, step, sub, note, -1, ppq, scene, lead);
            return;
        }
        const bool real = lead < 0;
        // round robin: zones of a group take turns among those that match
        std::array<int, 16> rrSeen {}; int rrCount = 0;
        for (size_t zi = 0; zi < rt->zones.size(); ++zi)
        {
            const auto& rz = rt->zones[zi];
            const auto& z = rz.z;
            if (note < z.loKey || note > z.hiKey || v127 < z.loVel || v127 > z.hiVel) continue;
            if (z.layer >= 0 && z.layer < (int) rt->layers.size() && ! rt->layers[(size_t) z.layer].on) continue;
            if (! hears (zoneLayer (z))) continue;
            if (z.rrGroup > 0)
            {
                bool seen = false; for (int i = 0; i < rrCount; ++i) seen |= rrSeen[(size_t) i] == z.rrGroup;
                if (seen) continue;
                // the members of this group that match, in order
                int members = 0, pick = -1;
                for (size_t zj = 0; zj < rt->zones.size(); ++zj)
                {
                    const auto& o = rt->zones[zj].z;
                    if (o.rrGroup == z.rrGroup && note >= o.loKey && note <= o.hiKey && v127 >= o.loVel && v127 <= o.hiVel) ++members;
                }
                uint32_t& counter = rrCounter[(size_t) (z.rrGroup & 15)];
                const int turn = (int) (counter % (uint32_t) std::max (1, members));
                if (real && part != Early) ++counter;
                int c = 0;
                for (size_t zj = 0; zj < rt->zones.size(); ++zj)
                {
                    const auto& o = rt->zones[zj].z;
                    if (o.rrGroup == z.rrGroup && note >= o.loKey && note <= o.hiKey && v127 >= o.loVel && v127 <= o.hiVel) { if (c == turn) { pick = (int) zj; break; } ++c; }
                }
                if (rrCount < 16) rrSeen[(size_t) rrCount++] = z.rrGroup;
                if (pick >= 0) playZone (rt->zones[(size_t) pick], pick, note, vel, semis, fromSeq, step, sub, ppq, scene, lead);
                continue;
            }
            playZone (rz, (int) zi, note, vel, semis, fromSeq, step, sub, ppq, scene, lead);
        }
    }

    void playZone (const RtZone& rz, int zi, int note, float vel, float semis, bool fromSeq, int step, int sub, double ppq, int scene, int lead) noexcept
    {
        const auto& z = rz.z;
        const bool real = lead < 0;
        // early comes the lane's own sound alone; the step brings whatever else the key map has on that note
        if (part != Whole) { const bool own = z.src == ZoneSource::Pad && z.index == partLane; if (part == Early ? ! own : own && partBegun) return; }
        const float key = z.keytrack ? (float) (note - z.root) : 0.0f;
        const LiveSpec* zfx = live != nullptr && (size_t) zi < live->zoneFx.size() && live->zoneFx[(size_t) zi].on() ? &live->zoneFx[(size_t) zi] : nullptr;
        switch (z.src)
        {
            case ZoneSource::Pad:
                if (z.index >= 0 && z.index < kNumPads)
                    hitPad (z.index, vel, semis + z.tune + key, z.gainDb, z.pan, fromSeq, step, sub, note, zi, ppq, scene, lead);
                break;
            case ZoneSource::Sample:
            {
                if (zfx != nullptr && rz.sample)
                {   // the zone's effect, live, on its sample
                    UnitRequest rq; rq.sample = rz.sample; rq.semis = semis + z.tune + key; rq.layer = zoneLayer (z);
                    addFx (rq, *zfx, zoneFxId (zi), false);
                    rq.gain = dbToGain (z.gainDb) * vel; rq.pan = z.pan; rq.choke = z.choke;
                    rq.bpm = bpm; rq.hitSeconds = ppq * 60.0 / bpm; rq.hit.beats = ppq; rq.hit.bpm = bpm; rq.hit.velocity = vel; rq.hit.key = note;
                    rq.signature = signatureOf (0x5000 + zi, scene, step, sub); rq.byHand = ! fromSeq;
                    if (spawn (rq, lead, nullptr, 0, 0.0f, 0.0f, nullptr)) { if (real && z.choke > 0) { engine->chokeGroup (z.choke); players->chokeGroup (z.choke); } break; }
                }
                if (! real) break;
                PlayRequest r;
                r.sample = rz.sample;
                r.gain = dbToGain (z.gainDb) * vel; r.pan = z.pan; r.semis = semis + z.tune + key; r.choke = z.choke;
                r.layer = zoneLayer (z);
                if (z.choke > 0) { engine->chokeGroup (z.choke); units->chokeGroup (z.choke); }
                players->play (r);
                break;
            }
            case ZoneSource::Kit:
            {
                if (! real || cur == nullptr || ! cur->kitPads || cur->kitPads->empty()) break;
                const int k = std::max (0, std::min (z.index, (int) cur->kitPads->size() - 1));
                const int pad = ((note - z.loKey) % kNumPads + kNumPads) % kNumPads;
                PadSettings ps = (*cur->kitPads)[(size_t) k][(size_t) pad];
                ps.levelDb += z.gainDb; ps.pan = std::max (-1.0f, std::min (1.0f, ps.pan + z.pan));
                if (ps.choke > 0) { players->chokeGroup (ps.choke); units->chokeGroup (ps.choke); }
                engine->nextLayer = zoneLayer (z);      // a kit spread across keys is its Sampler layer's
                engine->triggerWith (pad, ps, vel, semis + z.tune, nullptr, nullptr, 0.0f);
                engine->nextLayer = kLayerDrums;
                break;
            }
            case ZoneSource::OneShot:
            {
                if (! real || cur == nullptr || z.index < 0 || z.index >= (int) cur->cells.size()) break;
                const auto& c = cur->cells[(size_t) z.index];
                // a node, played from a key: its lane's hit with that node on it
                hitPad (c.pad, vel, semis + z.tune + key, z.gainDb, z.pan, true, c.step, 0, note, -1, ppq, c.scene, -1);
                break;
            }
            case ZoneSource::GridPattern:   // both are started before the key map is reached (the block's MIDI)
            case ZoneSource::Sequence:
            case ZoneSource::Scene:         // these switch instead of playing (step 9)
            case ZoneSource::Jack:
                break;
        }
    }

    static float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

    // per-hit macro modulation and the voice's lanes
    void padMods (int pad, const HitContext& hc, PadSettings& ps, VoiceMod& vm, float& tuneOffset) noexcept
    {
        tuneOffset = 0.0f;
        vm = VoiceMod(); vm.state = &liveMod; vm.frame = &frame;
        vm.velocity = hc.velocity; vm.key = std::max (-1.0f, std::min (1.0f, (hc.key - 60) / 24.0f)); vm.height = hc.height; vm.step = hc.step;
        vm.rnd = hashUnit (hc.seed * 2246822519u + 3u);
        if (cur == nullptr) return;
        applyPadRoutes (cur->padRoutes[(size_t) pad], hc, ps, vm, tuneOffset);
        if (vm.numLanes == 0) vm.state = nullptr;
    }
    void applyPadRoutes (const std::vector<ResolvedRoute>& routes, const HitContext& hc, PadSettings& ps, VoiceMod& vm, float& tuneOffset) noexcept
    {
        for (const auto& r : routes)
        {
            const float x = sourceAtHit (r.src, liveMod, hc) * r.depth;
            switch (r.dest)
            {
                case Dest::PadTune: tuneOffset += 24.0f * x; break;
                case Dest::PadDecay: ps.decay *= std::pow (4.0f, x); break;
                case Dest::PadHollow: ps.hollow = std::max (0.0f, std::min (1.0f, ps.hollow + x)); break;
                case Dest::PadEvolve: ps.evolve = std::max (0.0f, std::min (1.0f, ps.evolve + x)); break;
                case Dest::PadTone: if (vm.numLanes < 8) vm.lanes[(size_t) vm.numLanes++] = { r.src, VDest::Tone, r.depth }; break;
                case Dest::PadDrive: if (vm.numLanes < 8) vm.lanes[(size_t) vm.numLanes++] = { r.src, VDest::Drive, r.depth }; break;
                case Dest::PadPan: if (vm.numLanes < 8) vm.lanes[(size_t) vm.numLanes++] = { r.src, VDest::Pan, r.depth }; break;
                case Dest::PadLevel: if (vm.numLanes < 8) vm.lanes[(size_t) vm.numLanes++] = { r.src, VDest::Level, r.depth }; break;
                case Dest::PadSpace: ps.spaceOffset += x; break;
                default: break;
            }
        }
    }

    // A hit on another Drums layer, with what the levers put on its lanes (step 5: the levers are how those lanes
    // are moved and automated; the other sources stay on the first layer for now). A lane no lever reaches plays as
    // it did before.
    void copyTrigger (int c, int lane, float vel, float semis, bool fromHit = false) noexcept
    {
        auto& eng = *copies[(size_t) c].engine;
        const bool routed = cur != nullptr && lane >= 0 && lane < kNumPads && ! cur->copyRoutes[(size_t) c][(size_t) lane].empty();
        if (! routed && ! fromHit) { eng.trigger (lane, vel, semis); return; }
        PadSettings ps = eng.pads[(size_t) lane]; ps.fromHit = fromHit;
        if (! routed) { eng.triggerWith (lane, ps, vel, semis, nullptr, nullptr, 0.0f); return; }
        VoiceMod vm; vm.state = &liveMod; vm.frame = &frame; vm.velocity = vel;
        HitContext hc; hc.velocity = vel;
        float tune = 0.0f;
        applyPadRoutes (cur->copyRoutes[(size_t) c][(size_t) lane], hc, ps, vm, tune);
        eng.triggerWith (lane, ps, vel, semis + tune, vm.numLanes > 0 ? &vm : nullptr, nullptr, 0.0f);
    }

    // ---------------------------------------------------------------- live effects
    static void addFx (UnitRequest& rq, const LiveSpec& s, uint32_t id, bool moved) noexcept
    {
        if (! s.on() || rq.numFx >= kMaxChain) return;
        rq.fx[(size_t) rq.numFx] = s; rq.fxId[(size_t) rq.numFx] = id; rq.moved[(size_t) rq.numFx] = moved; ++rq.numFx;
    }
    static uint64_t signatureOf (int who, int scene, int step, int sub) noexcept
    {
        return ((uint64_t) (uint32_t) who << 32) | ((uint64_t) (uint32_t) scene << 24) | ((uint64_t) (uint32_t) step << 8) | (uint64_t) (uint32_t) (sub & 255);
    }
    // a node's effect for this hit: its height moved by its modulation
    LiveSpec nodeSpec (const LiveNode& n, const HitContext& hc, bool& moved) const noexcept
    {
        moved = false;
        if (n.routes.empty() && hc.push == 0.0f) return n.spec;
        float h = n.height;
        for (const auto& r : n.routes) h += r.depth * sourceAtHit (r.src, liveMod, hc);
        LiveSpec s = n.spec;
        n.main.apply (s, std::max (0.0f, std::min (1.0f, h)));
        n.main.push (s, hc.push);
        moved = true;
        return s;
    }
    // a window's effect for this hit, with what modulation does to it. Its level is part of it, so that knob is live too.
    LiveSpec windowSpec (const LiveWindow& w, const HitContext& hc, bool& moved) const noexcept
    {
        LiveSpec s = w.spec; moved = ! w.routes.empty() || hc.push != 0.0f;
        for (const auto& r : w.routes)
        {
            const float m = r.depth * sourceAtHit (r.src, liveMod, hc);
            if (s.kind == 3) applyStretchMod (s.stretch, r.param, m); else applyBounceMod (s.bounce, r.param, m);
        }
        w.main.push (s, hc.push);
        (s.kind == 3 ? s.stretch.wet : s.bounce.wet) *= w.level;
        return s;
    }
    static LiveSpec insertSpec (const LiveState& lv, int pad, int k, const HitContext& hc) noexcept
    {
        LiveSpec s = lv.inserts[(size_t) pad][(size_t) k]; lv.insertMain[(size_t) pad][(size_t) k].push (s, hc.push); return s;
    }
    // whoever's effect `id` is, as it is set now (for the units that are sounding)
    bool specFor (const LiveState& lv, uint32_t id, const HitContext& hit, LiveSpec& out) const noexcept
    {
        HitContext hc = hit; hc.beats = blockPpq; hc.bpm = bpm;      // song-wide sources keep moving through the hit
        bool moved = false;
        if (id >= 0x10000u)
        {
            const uint32_t key = id - 0x10000u;
            const LiveNode* n = lv.nodeAt ((int) (key >> 13), (int) ((key >> 9) & 15), (int) (key & 511));
            if (n == nullptr || ! n->spec.on()) return false;
            out = nodeSpec (*n, hc, moved); return true;
        }
        if (id >= 0x1000u)
        {
            const size_t zi = id - 0x1000u;
            if (zi >= lv.zoneFx.size() || ! lv.zoneFx[zi].on()) return false;
            out = lv.zoneFx[zi]; return true;
        }
        if (id >= 0x200u)
        {
            const size_t si = id - 0x200u;
            if (si >= lv.windows.size() || ! lv.windows[si].on) return false;
            out = windowSpec (lv.windows[si], hc, moved); return true;
        }
        if (id >= 0x100u)
        {
            const int pad = (int) (id - 0x100u) / 4, k = (int) (id - 0x100u) % 4;
            if (pad >= kNumPads || k >= kNumInserts || ! lv.inserts[(size_t) pad][(size_t) k].on()) return false;
            out = insertSpec (lv, pad, k, hc); return true;
        }
        return false;
    }

    // Start (or, for the hit itself, take over) a unit. No prepared copy of the hit: the lane's own voice feeds it.
    bool spawn (UnitRequest& rq, int lead, const PadSettings* ps, int pad, float vel, float semis, const VoiceMod* vm) noexcept
    {
        if (rq.numFx == 0) return false;
        const bool real = lead < 0;
        const bool voice = ! rq.rendered && ! rq.sample;
        if (voice && ps == nullptr) return false;
        const int lat = rq.latency();
        auto routeVoice = [&] (int ui)
        {
            PadSettings neutral = *ps; neutral.levelDb = 0.0f; neutral.pan = 0.0f;
            engine->triggerRouted (ui, pad, neutral, vel, semis, vm);
        };
        if (! real)
        {
            if (lat != lead || lat <= 0) return true;                 // another warning's business, or no need of one
            UnitRequest pre = rq; if (voice) pre.mod = VoiceMod();
            const int ui = units->start (pre, true);
            if (ui >= 0 && voice) routeVoice (ui);
            return true;
        }
        if (voice) rq.mod = VoiceMod();                               // the voice carries its own modulation
        if (lat > 0 && units->claim (rq) >= 0) return true;
        const int ui = units->start (rq, false);
        if (ui < 0) return false;
        if (voice) routeVoice (ui);
        return true;
    }

    void hitPad (int pad, float vel, float semis, float gainDb, float panAdd, bool fromSeq, int step, int sub, int key,
                 int zoneIndex, double ppq, int scene, int lead) noexcept
    {
        if (pad < 0 || pad >= kNumPads || vel <= 0.0f) return;
        const bool real = lead < 0;
        const RtState* rt = cur;
        const LiveState* lv = live;
        PadSettings ps = engine->pads[(size_t) pad]; ps.fromHit = part == OnStep && pad == partLane;
        ps.levelDb += gainDb; ps.pan = std::max (-1.0f, std::min (1.0f, ps.pan + panAdd));
        // IDM Jack: this hit's own offsets, on this copy only. A burst hit brings the offsets it was
        // planned with; any other hit of an included lane gets fresh ones. A pattern hit's are keyed
        // on where it falls, so the same pass plays the same way twice, and an effect that starts on
        // the hit's warning gets the same offsets as the hit. A hit played by hand has no position to
        // key on - every one arrives at the block's - so it is keyed on the hit count as well, or
        // each key press on a lane would get the same offsets.
        float fxPush = 0.0f;                                          // ... and how far it pushes this hit's effects
        if (jackScaleNow > 0.0f && ((jackMaskNow >> pad) & 1u))
        {
            float own[nsr::JoCount];
            const float* o = jackHitOff;
            float s = 1.0f;
            if (o == nullptr)
            {
                const uint64_t where = (uint64_t) std::llround (ppq * 960.0) * 31u + (uint64_t) pad;
                jack.hitOffsets (fromSeq ? where : where ^ ((uint64_t) (hitSeed + 1u) << 32), own);
                o = own; s = jackScaleNow;
            }
            applyJack (ps, semis, o, s); fxPush = o[nsr::JoEffect] * s;
            if (real) jackSeized.fetch_add (1, std::memory_order_relaxed);
        }
        // a node on this hit
        const LiveNode* node = lv != nullptr && fromSeq && sub == 0 && lv->oneShotOn ? lv->nodeAt (scene, pad, step) : nullptr;
        HitContext hc; hc.beats = ppq; hc.bpm = bpm; hc.velocity = vel; hc.key = key; hc.seed = real ? ++hitSeed : hitSeed + 1; hc.push = fxPush;
        hc.height = node != nullptr ? node->height : 0.5f;
        hc.step = (float) step / (float) std::max (1, sequencer.sceneLength (scene));
        VoiceMod vm; float tuneMod = 0.0f;
        padMods (pad, hc, ps, vm, tuneMod);
        const PadAlgo* algo = nullptr; float algoOffset = 0.0f;
        if (rt != nullptr && rt->mod.algos[(size_t) pad].type > 0)
        {
            algo = &rt->mod.algos[(size_t) pad];
            algoOffset = algo->srcDepth * sourceAtHit (algo->src, liveMod, hc);
        }
        if (real && ps.choke > 0) { players->chokeGroup (ps.choke); units->chokeGroup (ps.choke); }
        if (real) units->hitLands (pad);
        const float level = dbToGain (ps.levelDb);
        const float pitchHz = engine->lib().sounds.empty() ? 200.0f : engine->lib().sounds[(size_t) std::max (0, std::min (ps.sound, (int) engine->lib().sounds.size() - 1))].pitchHz;
        // the lane's own hit, prepared at three strengths (none yet: the voice itself feeds the effects)
        static constexpr float kLayers[3] = { 0.4f, 0.7f, 1.0f };
        const int layer = vel < 0.55f ? 0 : (vel < 0.85f ? 1 : 2);
        // A hit that sounds different from the lane (Jack or a modulation has turned its Decay, Hollow, Evolve ...) is played
        // by the lane's voice too, so the effects get what was turned; unless they need it a frame ahead and nobody saw it coming.
        const bool hasInserts = lv != nullptr && lv->hasInserts[(size_t) pad];
        const bool late = (hasInserts && lv->lateInserts[(size_t) pad]) || (node != nullptr && LiveFx::latencyOf (node->spec) > 0);
        const bool ownSound = ! soundsAlike (ps, engine->pads[(size_t) pad]) && (! late || (fromSeq && jackHitOff == nullptr));
        const RenderedPtr* dry = ! ownSound && rt != nullptr && rt->padDry[(size_t) pad][(size_t) layer] && rt->padDry[(size_t) pad][(size_t) layer]->size() > 1
                               ? &rt->padDry[(size_t) pad][(size_t) layer] : nullptr;
        // a request for a unit on this lane's hit: source, then the caller adds the chain
        auto unitFor = [&] (int who)
        {
            UnitRequest rq;
            if (dry != nullptr) { rq.rendered = *dry; rq.gain = level * vel / kLayers[layer]; rq.mod = vm; rq.from = ps.fromHit ? engine->leadSeconds (pad) : 0.0f; }
            else rq.gain = level;
            rq.semis = dry != nullptr ? semis + tuneMod : 0.0f;
            rq.pan = ps.pan; rq.pad = pad; rq.choke = ps.choke; rq.algo = algo; rq.algoOffset = algoOffset; rq.pitchHz = pitchHz;
            rq.layer = engine->nextLayer;   // a lane's hit is Drums, unless a kit zone of the Sampler started it
            rq.hit = hc; rq.bpm = bpm; rq.hitSeconds = ppq * 60.0 / bpm;
            rq.signature = signatureOf (who * 16 + pad, scene, step, sub);
            rq.byHand = ! fromSeq;
            return rq;
        };
        auto addInserts = [&] (UnitRequest& rq)
        {
            if (hasInserts) for (int k = 0; k < kNumInserts; ++k) addFx (rq, insertSpec (*lv, pad, k, hc), insertFxId (pad, k), hc.push != 0.0f);
        };
        const int stepSamples = (int) (15.0 / bpm * sr);
        auto addNode = [&] (UnitRequest& rq)
        {
            bool moved = false;
            const LiveSpec s = nodeSpec (*node, hc, moved);
            addFx (rq, s, nodeFxId (node->key), moved);
            addInserts (rq);
            rq.gateAfter = rq.numFx - 1;
            const int own = dry != nullptr ? (*dry)->size() : (int) (0.25f * sr);
            rq.gateSamples = std::max (node->span * stepSamples, std::min (own, (int) (0.25f * sr)));
        };
        const float tune = semis + tuneMod;
        const VoiceMod* vmp = vm.state != nullptr ? &vm : nullptr;

        bool replaced = false;
        // the windows that listen to this lane (or to this node)
        if (lv != nullptr)
        {
            auto hearWindow = [&] (int wi, bool onNode)
            {
                const LiveWindow& w = lv->windows[(size_t) wi];
                bool moved = false;
                const LiveSpec s = windowSpec (w, hc, moved);
                UnitRequest rq = unitFor (2 + wi);
                if (onNode) addNode (rq); else addInserts (rq);
                addFx (rq, s, windowFxId (wi), moved);
                rq.choke = 0; rq.algo = nullptr;
                if (spawn (rq, lead, &ps, pad, vel, tune, vmp) && w.replace) replaced = true;
            };
            for (int wi : lv->padWindows[(size_t) pad]) hearWindow (wi, false);
            if (node != nullptr)
                for (int wi = 0; wi < kNumWindows; ++wi)
                { const LiveWindow& w = lv->windows[(size_t) wi]; if (w.on && w.kind == SourceKind::Cell && w.cellKey == node->key) hearWindow (wi, true); }
        }
        auto counted = [&] (bool cell)
        {
            if (! real) return;
            engine->chokeGroup (ps.choke);
            engine->hitCounter[(size_t) pad].fetch_add (1, std::memory_order_relaxed);
            if (cell) cellHits[(size_t) pad].fetch_add (1, std::memory_order_relaxed);
        };
        if (replaced) { if (real) engine->hitCounter[(size_t) pad].fetch_add (1, std::memory_order_relaxed); return; }

        // the node on this hit
        if (node != nullptr)
        {
            UnitRequest rq = unitFor (0);
            addNode (rq);
            const bool voice = ! rq.rendered;
            if (spawn (rq, lead, &ps, pad, vel, tune, vmp)) { if (real && ! voice) counted (true); else if (real) cellHits[(size_t) pad].fetch_add (1, std::memory_order_relaxed); return; }
        }
        // a zone's effect
        if (zoneIndex >= 0 && lv != nullptr && (size_t) zoneIndex < lv->zoneFx.size() && lv->zoneFx[(size_t) zoneIndex].on())
        {
            UnitRequest rq = unitFor (1);
            addFx (rq, lv->zoneFx[(size_t) zoneIndex], zoneFxId (zoneIndex), false);
            const bool voice = ! rq.rendered;
            if (spawn (rq, lead, &ps, pad, vel, tune, vmp)) { if (real && ! voice) counted (false); return; }
        }
        // the lane's inserts
        if (hasInserts)
        {
            UnitRequest rq = unitFor (0);
            addInserts (rq);
            const bool voice = ! rq.rendered;
            if (spawn (rq, lead, &ps, pad, vel, tune, vmp)) { if (real && ! voice) counted (false); return; }
        }
        if (real) engine->triggerWith (pad, ps, vel, tune, vmp, algo, algoOffset);
    }

    // a Layermax row playing along with a lane
    void playFollow (const LiveFollow& lf, int lane, int step, int scene, float vel) noexcept
    {
        const RtState* rt = cur;
        if (rt == nullptr || rt->gridSamples.empty()) return;
        const auto& f = lf.f;
        if (f.mode == 2)
        {   // every Nth hit of the lane, counted from the scene's start
            int ordinal = 0;
            const auto& row = scenes[(size_t) std::max (0, std::min (scene, kNumScenes - 1))].steps[(size_t) lane];
            for (int s = 0; s < step && s < Pattern::kMaxSteps; ++s) ordinal += row[(size_t) s].vel > 0 ? 1 : 0;
            if (ordinal % std::max (1, f.nth) != 0) return;
        }
        const auto& smp = rt->gridSamples[(size_t) (lf.row % (int) rt->gridSamples.size())];
        if (! smp) return;
        PlayRequest q; q.sample = smp; q.gain = f.level * (f.velocity ? vel / 0.8f : 1.0f) * rt->gridLevel; q.pan = f.pan; q.semis = f.semis + transposeSemis; q.bus = 1;
        players->play (q);
    }

    void gridColumn (int pi, int col, double ppq) noexcept
    {
        const RtState* rt = cur;
        if (rt == nullptr || ! rt->grid || rt->gridSamples.empty() || (size_t) pi >= rt->grid->size()) return;
        const auto& pat = (*rt->grid)[(size_t) pi];
        const int ns = (int) rt->gridSamples.size();
        HitContext hc; hc.beats = ppq; hc.bpm = bpm;
        float lvMod = 0.0f, panMod = 0.0f, pitchMod = 0.0f;
        for (const auto& r : rt->gridRoutes)
        {
            const float x = sourceAtHit (r.src, liveMod, hc) * r.depth;
            if (r.dest == Dest::GridLevel) lvMod += x; else if (r.dest == Dest::GridPan) panMod += x; else pitchMod += 24.0f * x;
        }
        const float lv = rt->gridLevel * std::pow (10.0f, 24.0f * lvMod / 20.0f);
        for (int row = 0; row < GridPattern::kSize; ++row)
        {
            const uint32_t c = pat.cells[(size_t) (row * GridPattern::kSize + col)];
            if ((c & GridPattern::kOn) == 0) continue;
            const auto& smp = rt->gridSamples[(size_t) (row % ns)];
            const float vol = std::pow (GridPattern::red (c) / 255.0f, 1.5f);
            const float pan = std::max (-1.0f, std::min (1.0f, (GridPattern::green (c) - 128) / 127.0f + panMod));
            const float semis = (GridPattern::blue (c) - 128) / 128.0f * 12.0f + pitchMod + transposeSemis;
            bool replaced = false;
            const bool tagged[2] = { (GridPattern::flags (c) & GridPattern::kFs) != 0, (GridPattern::flags (c) & GridPattern::kBd) != 0 };
            if ((tagged[0] || tagged[1]) && live != nullptr && smp)
                for (int wi : live->rowWindows[(size_t) row])
                {   // the windows that listen to the row, for the boxes that carry their tag
                    if (! tagged[wi / kNumSlots]) continue;
                    const LiveWindow& w = live->windows[(size_t) wi];
                    bool moved = false;
                    UnitRequest rq; rq.sample = smp; rq.semis = semis; rq.layer = kLayerGrid;
                    addFx (rq, windowSpec (w, hc, moved), windowFxId (wi), moved);
                    rq.gain = vol * lv; rq.pan = pan;
                    rq.hit = hc; rq.bpm = bpm; rq.hitSeconds = ppq * 60.0 / bpm;
                    rq.signature = signatureOf (0x6000 + row, pi, col, wi);
                    if (spawn (rq, -1, nullptr, 0, 0.0f, 0.0f, nullptr) && w.replace) replaced = true;
                }
            if (replaced || ! smp) continue;
            PlayRequest q; q.sample = smp; q.gain = vol * lv; q.pan = pan; q.semis = semis; q.bus = 1;
            players->play (q);
        }
    }

    void playMark (int i, double ppq) noexcept
    {
        const RtState* rt = cur;
        if (rt == nullptr || i < 0 || i >= (int) rt->seq.marks.size()) return;
        const auto& p = rt->seq;
        const auto& m = p.marks[(size_t) i];
        HitContext hc; hc.beats = ppq; hc.bpm = bpm; hc.velocity = m.level; hc.key = rowNote (p, m.row); hc.seed = (uint32_t) i * 977u + (uint32_t) (ppq * 7.0);
        float lv = 0.0f, pan = 0.0f, pitch = 0.0f;
        for (const auto& r : rt->seqRoutes)
        {
            const float x = sourceAtHit (r.src, liveMod, hc) * r.depth;
            if (r.dest == Dest::SeqLevel) lv += x; else if (r.dest == Dest::SeqPan) pan += x; else pitch += 24.0f * x;
        }
        const double dur = std::max (0.01, (markPos (p, m.start + m.length) - markPos (p, m.start)) * 60.0 / bpm);
        marks->trigger (m, p, dur, rt->grains, hc.seed, p.level * std::pow (10.0f, 24.0f * lv / 20.0f), pan, pitch + transposeSemis);
    }

    std::unique_ptr<Engine> engine;
    // the Drums layers after the first (step 4): an engine and a sequencer each, made in prepare
    struct DrumsCopyRt
    {
        std::unique_ptr<Engine> engine;
        Sequencer sequencer;
        std::vector<SeqEvent> events;
        bool wasOn = false;
        bool wanted = false;                       // a preset has held it: prepared, and prepared again on a new rate
        std::atomic<bool> ready { false };         // prepared: the audio thread may play it
    };
    double prepared = 0.0;                         // the rate the workstation was last prepared at
    void prepareCopy (int c)
    {
        auto& cp = copies[(size_t) c];
        cp.ready.store (false, std::memory_order_release);
        if (cp.engine == nullptr) cp.engine = std::make_unique<Engine>();        // most presets hold one Drums layer: the others are not there until they are asked for
        cp.engine->prepare ((float) prepared);
        cp.engine->useLanes = true;
        cp.sequencer.prepare (prepared);
        cp.events.reserve (4096);
        cp.ready.store (true, std::memory_order_release);        // (its keys, and whether it was on, are the audio thread's: it keeps them empty for a layer that is not there)
    }
    std::array<DrumsCopyRt, kMaxDrums - 1> copies;
    Engine* readyCopy (int c) const noexcept { const auto& cp = copies[(size_t) c]; return cp.ready.load (std::memory_order_acquire) ? cp.engine.get() : nullptr; }
    std::array<bool, kMaxDrums - 1> copyOn {};
    uint64_t lastDrums = 0, drumsSerial = 0;
    double runPpq = 0.0;            // the clock of a copy in Host mode while NeoBeat plays on its own
    bool haveLayerState = false;    // the first live state's layer levels are taken as they are, not glided to
    std::unique_ptr<PlayerPool> players;
    std::unique_ptr<MarkSynth> marks;
    std::unique_ptr<RenderService> renderer;
    std::unique_ptr<FxUnits> units;
    std::unique_ptr<TabFxRack> tabs;
    Sequencer sequencer;
    Part part = Whole; int partLane = -1; bool partBegun = false;      // what of a step is being played (Ev::part), for which lane, and whether its sound has begun
    double hostEnd = -1.0e18, slip = 0.0;        // where the host's last block ended, and how far this one's start is from it (beats)
    int keyScene = -1, jackKeys = 0;             // step 9: the scene a key holds (-1: none), and the keys that hold IDM Jack
    bool oneScene = false;                       // one scene goes round instead of the chain
    std::vector<Pattern> scenes;
    std::vector<Ev> events;
    std::vector<SeqEvent> seqEvents;
    std::vector<float> scratchL, scratchR, tapBuf;
    std::vector<float> markL, markR;              // the Draw view's marks, before their layer's gain
    const RtState* cur = nullptr;
    const LiveState* live = nullptr;
    MidiSettings midiCfg;
    ModState liveMod;      // only the ModParams part is used on the audio thread
    nsr::JackSettings jackBase;      // IDM Jack as its panel sets it, before the levers move its density
    float jackOffset = 1.0e9f;       // the levers' push last applied (a value no lever gives: apply at the start)
    ModFrame frame;
    float sr = 48000.0f, swing = 0.62f, transposeSemis = 0.0f;
    double bpm = 120.0, internalPpq = 0.0, blockPpq = 0.0;
    int maxN = 512, gridPattern = 0;
    // Sequence keys (step 8): each Drums layer in KEY mode, run from its keys. Index 0 the first, c + 1 the copy c.
    struct KeyRun
    {
        int held = 0, semis = 0, note = -1;
        bool armed = false;         // a key asked for it; it waits for its bar or beat
        bool running = false;
        double startPpq = 0.0;      // the host's beat it starts on, while the host plays
        double ppq = 0.0;           // where it is on its own clock, while the host is stopped
        double lastPos = 0.0;       // where it was at the last block's start (the host stopping mid-way)
    };
    std::array<KeyRun, kMaxDrums> keyRuns {};
    KeyRun gridRun;                 // the Layermax pattern a key map zone plays
    bool keyHostWas = false;
    bool playing = false, wasSeqOn = false;
    uint32_t hitSeed = 1;
    std::array<uint32_t, 16> rrCounter {};
    std::array<bool, kNumPads> mute {};
    std::array<std::atomic<float>, kNumPads> pendingAudition {};
    std::array<std::array<std::atomic<float>, kNumPads>, kMaxDrums - 1> pendingCopyAudition {};
    std::atomic<int> pendingMidiTest { -1 };
    struct EditorNote { int note = -1; float vel = 0.0f, seconds = 0.0f; };      // vel 0: let go
    struct Tap { int note = -1; int left = 0; };                                 // a note that lets go by itself
    ShortQueue<EditorNote, 64> editorNotes;
    std::array<Tap, 8> taps {};
    struct PendingOff { int note = -1; int channel = 1; int samplesLeft = 0; };
    std::array<PendingOff, 128> pendingOffs {};

    // ---- BANDS, audio thread only
    bc::BandsEngine bandsFx;
    std::array<float, kNumPads> bandSendNow {}, bandDuckNow {};
    std::vector<float> bandBusL, bandBusR, bandWetL, bandWetR;
    float bandsDry = 0.4f;
    bool bandsOn = false, bandsAny = false;      // on: processing (a send, or a tail still ringing)
    int bandsQuiet = 0;                          // samples with no send and nothing coming out
    double bandsPpq0 = 0.0, bandsPps = 0.0;      // the block's start and pace, for the bands' travel

    // ---- the Stereoroom (step 6), audio thread only
    std::array<StageStrip, kStageNodes> stageStrips;
    std::array<std::array<StageStrip*, kNumPads>, kMaxDrums> laneStrips {};     // per Drums layer: its placed lanes' strips
    std::vector<float> stageL, stageR, stageSendL, stageSendR;               // kSegment each
    std::vector<float> layerBus;                                             // [2 * layer + channel][kSegment]
    std::array<float*, kNumLayers> layerBusL {}, layerBusR {};               // null unless the layer is placed as a node
    std::array<bool, kNumLayers> layerBusUsed {}, layerPlaced {};            // placed: a node of its own on the stage
    nsr::RoomVerb stageRoom;
    nsr::BassMono stageMono;
    nsr::Stage stageSet;                       // the room's settings last applied
    bool stageAny = false, stageNow = false;   // any node on; the stage running (a node on, or the room's tail)
    int stageTail = 0;                         // samples the room still rings for after the last node left
    double stageBeats0 = 0.0, stagePps = 0.0, stageHold = 0.0;

    // ---- the tabs' effects, audio thread only (all but setTabFx)
    std::vector<float> tabBusL, tabBusR, tabInL, tabInR, tabWetL, tabWetR;    // kSegment each
    std::vector<float> tabStage;                                              // [2 * drums layer + channel][kSegment]
    TabClock tabClock;
    bool tabsNow = false;

    // ---- IDM Jack, audio thread only
    nsr::JackCore jack;
    // A burst subdivides a lattice step, and a step is far longer than a block, so its hits are
    // planned when the step is reached and held here until their sample comes round.
    struct JackPending { int64_t at = 0; int pad = 0; float vel = 0.0f; float off[nsr::JoCount] {}; };
    std::array<JackPending, 256> jackPending {};
    int jackPendingCount = 0;
    std::array<std::array<float, nsr::JoCount>, 64> jackDue {};    // this block's burst hits, by event
    int jackDueCount = 0;
    int64_t jackAbs = 0;                 // samples since the start: the clock the pending hits wait on
    int jackTail = 0;                    // the limiter stays on this long after Jack stops
    float jackScaleNow = 0.0f;
    uint32_t jackMaskNow = 0;
    bool jackReplacing = false;
    const float* jackHitOff = nullptr;   // set while a burst hit is being played

    // the same sound, but for level, pan and pitch (which an effect's hit is given on its own)
    static bool soundsAlike (const PadSettings& a, const PadSettings& b) noexcept
    {
        return a.decay == b.decay && a.tone == b.tone && a.drive == b.drive && a.hollow == b.hollow && a.evolve == b.evolve && a.width == b.width && a.spaceOffset == b.spaceOffset;
    }
    // This hit's offsets, onto this copy of its settings: pitch into the hit's transpose, the rest into the copy.
    static void applyJack (PadSettings& ps, float& semis, const float* o, float s) noexcept
    {
        auto cl = [] (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); };
        semis     += o[nsr::JoTune] * 12.0f * s;
        ps.decay   = cl (ps.decay * std::pow (2.0f, o[nsr::JoDecay] * 1.5f * s), 0.1f, 8.0f);
        ps.tone    = cl (ps.tone + o[nsr::JoTone] * s, -1.0f, 1.0f);
        ps.drive   = cl (ps.drive + o[nsr::JoDrive] * s, 0.0f, 1.0f);
        ps.hollow  = cl (ps.hollow + o[nsr::JoHollow] * s, 0.0f, 1.0f);
        ps.evolve  = cl (ps.evolve + o[nsr::JoEvolve] * s, 0.0f, 1.0f);
        ps.pan     = cl (ps.pan + o[nsr::JoPan] * s, -1.0f, 1.0f);
        ps.width   = cl (ps.width + o[nsr::JoWidth] * s, 0.0f, 2.0f);
        ps.levelDb += o[nsr::JoLevel] * 6.0f * s;
    }
};
} // namespace nb
