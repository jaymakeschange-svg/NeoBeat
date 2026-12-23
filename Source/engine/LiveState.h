// NeoBeat 3.0 — the live state: everything the audio thread needs to run the effects as they are set
// right now. It holds no rendered sound, so building it costs nothing: the editor builds and publishes
// one the moment anything changes (a control, a node, the tempo), and the next block hears it.
//
//   nodes        each node's effect on its hit (scene, lane, step), with its reach and its modulation
//   inserts      each lane's three inserts
//   windows      the Friction Stretch and Bounce Delay windows, and who they listen to
//   zone effects the key map's
//   MIDI out     the notes NeoBeat sends
//   follow       the Layermax rows that follow a lane
#pragma once

#include "../neobeat/dsp/LiveFx.h"
#include "ModSystem.h"
#include "Rt.h"

namespace nb
{
// who an effect belongs to: remembered levels and live control are keyed by this
inline uint32_t nodeKey (int scene, int pad, int step) noexcept { return ((uint32_t) scene << 13) | ((uint32_t) pad << 9) | (uint32_t) step; }
inline uint32_t nodeFxId (uint32_t key) noexcept { return 0x10000u + key; }
inline uint32_t insertFxId (int pad, int k) noexcept { return 0x100u + (uint32_t) (pad * 4 + k); }
inline uint32_t windowFxId (int window) noexcept { return 0x200u + (uint32_t) window; }
inline uint32_t zoneFxId (int zone) noexcept { return 0x1000u + (uint32_t) (zone & 0xfff); }

// A cell's effect as a live one.
inline LiveSpec liveSpecOf (const CellFx& c)
{
    LiveSpec s;
    if (c.kind == CellFx::Library)
    {
        s.kind = 1; s.fx = c.fx; s.seed = c.settings.seed;
        const auto def = FxSettings::defaults (c.fx);
        for (size_t i = 0; i < s.p.size(); ++i) s.p[i] = i < c.settings.p.size() ? c.settings.p[i] : (i < def.p.size() ? def.p[i] : 0.0f);
    }
    else if (c.kind == CellFx::BounceDelayFx) { s.kind = 2; s.bounce = c.bounce; }
    else if (c.kind == CellFx::FrictionStretchFx) { s.kind = 3; s.stretch = c.stretch; }
    Hasher h; h.i (s.kind).i ((int) s.fx).u (s.seed);
    for (float v : s.p) h.f (v);
    if (s.kind == 2) hashBounce (h, s.bounce); else if (s.kind == 3) hashStretch (h, s.stretch);
    s.version = h.h | 1u;
    return s;
}

// The main control of a live effect (what a node's height, and modulation of it, moves).
struct LiveMain
{
    int index = -1; float lo = 0, hi = 1, qlo = 0, qhi = 1; bool log = false, invert = false, keepSign = false, round = false, on = false;
    void apply (LiveSpec& s, float height) const noexcept
    {
        if (! on) return;
        float h = std::min (1.0f, std::max (0.0f, height));
        if (invert) h = 1.0f - h;
        float v = (log && lo > 0 && hi > 0) ? lo * std::pow (hi / lo, h) : lo + (hi - lo) * h;
        if (s.kind == 2) { s.bounce.bounciness = v; return; }
        if (s.kind == 3) { s.stretch.stretch = v; return; }
        if (index < 0 || index >= (int) s.p.size()) return;
        if (round) v = std::round (v);
        if (keepSign && s.p[(size_t) index] < 0) v = -v;
        s.p[(size_t) index] = std::min (qhi, std::max (qlo, v));
    }
    // the height it stands at now
    float heightOf (const LiveSpec& s) const noexcept
    {
        const float v = std::fabs (s.kind == 2 ? s.bounce.bounciness : s.kind == 3 ? s.stretch.stretch : index >= 0 && index < (int) s.p.size() ? s.p[(size_t) index] : 0.0f);
        const float h = std::min (1.0f, std::max (0.0f, log && lo > 0.0f && hi > 0.0f ? std::log (std::max (1.0e-9f, v) / lo) / std::log (hi / lo) : (v - lo) / (hi - lo)));
        return invert ? 1.0f - h : h;
    }
    // IDM Jack on an effect, for one hit: its main control, up or down by as much as two thirds of its way, and what makes
    // the two big ones a different thing altogether: how fast the ball flies, how high the tape screeches
    void push (LiveSpec& s, float by) const noexcept
    {
        if (by == 0.0f || ! on) return;
        apply (s, heightOf (s) + 0.66f * by);
        if (s.kind == 2) { s.bounce.speed = std::min (1.0f, s.bounce.speed + 0.5f * std::fabs (by)); s.bounce.panRandom = std::min (1.0f, s.bounce.panRandom + std::fabs (by)); s.bounce.climb = std::max (-12.0f, std::min (12.0f, s.bounce.climb + std::round (5.0f * by))); s.bounce.seed += (uint32_t) (1000.0f + 999.0f * by); }
        if (s.kind == 3) { s.stretch.screechHz = std::min (4000.0f, std::max (100.0f, s.stretch.screechHz * std::exp2 (1.6f * by))); s.stretch.tear = std::min (1.0f, s.stretch.tear + 0.5f * std::fabs (by)); }
    }
};
inline LiveMain liveMainOf (const CellFx& c)
{
    LiveMain m;
    if (c.kind == CellFx::None) return m;
    const MainControl mc = mainControl (c);
    m.on = true; m.index = mc.index; m.lo = mc.lo; m.hi = mc.hi; m.log = mc.log; m.invert = mc.invert; m.keepSign = mc.keepSign;
    if (c.kind == CellFx::Library && mc.index >= 0 && mc.index < (int) matrixFxInfo()[(size_t) c.fx].params.size())
    {
        const auto& q = matrixFxInfo()[(size_t) c.fx].params[(size_t) mc.index];
        m.qlo = q.lo; m.qhi = q.hi;
        m.round = q.unit[0] == '\0' && mc.hi > 2 && std::string (mc.name) != "amount";
    }
    return m;
}

struct LiveNode
{
    uint32_t key = 0;
    int scene = 0, pad = 0, step = 0, span = 2, cellIndex = 0;
    float height = 0.5f;
    LiveSpec spec;                 // height already applied
    LiveMain main;
    std::vector<ResolvedRoute> routes;   // modulation of the main control
};

// The windows: Friction Stretch's eight slots, then Bounce Delay's.
constexpr int kNumWindows = 2 * kNumSlots;
struct LiveWindow
{
    bool on = false;
    SourceKind kind = SourceKind::None; int index = 0;
    uint32_t cellKey = 0;          // Cell source: the node it listens to
    LiveSpec spec;                 // the effect without the hit
    LiveMain main;
    float level = 0.7f; bool replace = false;
    std::vector<ResolvedRoute> routes;
};

struct LiveFollow { int row = 0; GridFollow f; };

struct LiveState
{
    bool oneShotOn = true;
    std::vector<LiveNode> nodes;                                   // sorted by key
    std::array<std::array<LiveSpec, kNumInserts>, kNumPads> inserts {};
    std::array<std::array<LiveMain, kNumInserts>, kNumPads> insertMain {};
    std::array<bool, kNumPads> hasInserts {}, lateInserts {};      // lateInserts: one of them needs the sound a frame ahead
    std::array<LiveWindow, kNumWindows> windows {};
    std::array<std::vector<int>, kNumPads> padWindows;             // the windows listening to each lane
    std::array<std::vector<int>, GridPattern::kSize> rowWindows;   // ... and to each Layermax row
    std::vector<LiveSpec> zoneFx;                                  // by zone (kind 0: none)
    bool anyLatency = false;       // a spectral effect somewhere: hits are prepared a frame ahead
    MidiSettings midi;
    SongSettings song;
    std::array<std::vector<LiveFollow>, kNumPads> follow;          // by lane
    bool anyFollowShift = false, anyFollowFill = false;
    ChainSettings chain;                                           // the sound chain
    std::array<LaneTone, kNumPads> lanes {};                       // each lane's own effects, switches and amounts
    std::array<LayerMix, kNumLayers> layerMix {};                  // each layer's level, mute and solo
    StereoSettings stereo;                                         // the Stereoroom (step 6)
    bool stereoAny = false;                                        // a node on its stage

    // does anything in it go through an effect?
    bool anyEffect() const noexcept
    {
        for (const auto& n : nodes) if (n.spec.on()) return true;
        for (bool b : hasInserts) if (b) return true;
        for (const auto& w : windows) if (w.on) return true;
        for (const auto& f : zoneFx) if (f.on()) return true;
        return false;
    }

    const LiveNode* nodeAt (int scene, int pad, int step) const noexcept
    {
        const uint32_t k = nodeKey (scene, pad, step);
        size_t lo = 0, hi = nodes.size();
        while (lo < hi) { const size_t mid = (lo + hi) / 2; if (nodes[mid].key < k) lo = mid + 1; else hi = mid; }
        return lo < nodes.size() && nodes[lo].key == k ? &nodes[lo] : nullptr;
    }
};

inline void applyBounceMod (BounceParams& p, int param, float m) noexcept
{
    float* t[] = { &p.bounciness, &p.distStart, &p.distEnd, &p.speed, &p.panRandom, &p.width, &p.space, &p.wet, &p.around, &p.ring, &p.size, &p.climb, &p.lowCut, &p.duck };
    const float range[] = { 0.5f, 20.0f, 20.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 12.0f, 600.0f, 1.0f }, least[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.25f, -12.0f, 20.0f, 0 };
    if (param < 0 || param >= (int) std::size (t)) return;
    *t[param] = std::max (least[param], *t[param] + m * range[param]);
    if (param == 0) p.bounciness = std::min (0.97f, p.bounciness);
}
inline void applyStretchMod (StretchParams& p, int param, float m) noexcept
{
    float* t[] = { &p.stretch, &p.creep, &p.peel, &p.freeze, &p.screechHz, &p.adhesive, &p.rasp, &p.roll, &p.strip, &p.width, &p.decayMs, &p.wet, &p.tear, &p.rush, &p.panRandom, &p.drive, &p.lowCut };
    const float range[] = { 63.0f, 1.0f, 1.0f, 1.0f, 3000.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 3000.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 600.0f }, least[] = { 1.0f, 0, 0, 0, 60.0f, 0, 0, 0, 0, 0, 5.0f, 0, 0, -1.0f, 0, 0, 20.0f };
    if (param < 0 || param >= (int) std::size (t)) return;
    *t[param] = std::max (least[param], *t[param] + m * range[param]);
}

inline std::unique_ptr<LiveState> buildLiveState (const Project& P)
{
    auto out = std::make_unique<LiveState>();
    LiveState& S = *out;
    S.midi = P.midi; S.song = P.song;
    S.stereo = P.stereo;
    S.stereoAny = false;
    for (int k = 0; k < kStageNodes; ++k)       // a node counts only while its layer is in the preset
    {
        auto& pl = S.stereo.places[(size_t) k];
        if (pl.on && ! layerExists (P, layerOfStageNode (k))) pl.on = false;
        S.stereoAny = S.stereoAny || pl.on;
    }
    S.oneShotOn = P.matrix.oneShotOn;
    S.chain = P.chain; S.lanes = P.lanes; S.layerMix = P.layerMix;
    for (int k = 0; k < kNumLayers; ++k) if ((P.inUse & useBit (k)) == 0 && useBit (k) != 0) S.layerMix[(size_t) k].mute = true;   // not in the preset: not heard
    auto latent = [&] (const LiveSpec& s) { if (LiveFx::latencyOf (s) > 0) S.anyLatency = true; };

    // inserts
    for (int p = 0; p < kNumPads; ++p)
    {
        for (int k = 0; k < kNumInserts; ++k)
        {
            const auto& c = P.padFx[(size_t) p].inserts[(size_t) k];
            if (c.kind == CellFx::None) continue;
            S.hasInserts[(size_t) p] = true;
            S.inserts[(size_t) p][(size_t) k] = liveSpecOf (c); S.insertMain[(size_t) p][(size_t) k] = liveMainOf (c); latent (S.inserts[(size_t) p][(size_t) k]);
            if (LiveFx::latencyOf (S.inserts[(size_t) p][(size_t) k]) > 0) S.lateInserts[(size_t) p] = true;
        }
    }

    // routes
    std::vector<ResolvedRoute> cellRoutes, windowRoutes;
    for (const auto& r : P.mod.routes)
    {
        ResolvedRoute rr; rr.src = r.src; rr.depth = r.depth;
        if (! parseDest (r.dest, rr.dest, rr.target, rr.param)) continue;
        if (rr.dest == Dest::CellMain) cellRoutes.push_back (rr);
        else if (rr.dest == Dest::FsParam || rr.dest == Dest::BdParam) windowRoutes.push_back (rr);
    }
    for (int k = 0; k < kLevers; ++k)            // the levers on them
        for (const auto& t : P.levers[(size_t) k].targets)
        {
            ResolvedRoute rr; rr.src = (ModSrc) ((int) ModSrc::Lever1 + k); rr.depth = t.depth;
            if (! parseDest (t.dest, rr.dest, rr.target, rr.param)) continue;
            if (rr.dest == Dest::CellMain) cellRoutes.push_back (rr); else if (rr.dest == Dest::FsParam || rr.dest == Dest::BdParam) windowRoutes.push_back (rr);
        }

    // nodes
    const auto& cells = P.matrix.oneShot.cells;
    for (size_t ci = 0; ci < cells.size(); ++ci)
    {
        const auto& c = cells[ci];
        if (c.fx.kind == CellFx::None) continue;
        LiveNode n;
        n.scene = std::max (0, std::min (c.scene, kNumScenes - 1));
        n.pad = std::max (0, std::min (c.pad, kNumPads - 1)); n.step = std::max (0, std::min (c.step, Pattern::kMaxSteps - 1));
        n.span = std::max (1, c.span); n.height = c.height; n.cellIndex = (int) ci;
        n.key = nodeKey (n.scene, n.pad, n.step);
        n.main = liveMainOf (c.fx);
        n.spec = liveSpecOf (c.fx);
        n.main.apply (n.spec, n.height);
        if (n.spec.kind == 3 && n.spec.stretch.gateBeats <= 0.0) n.spec.stretch.gateBeats = n.span * 0.25;      // held for as long as the node reaches
        for (const auto& r : cellRoutes) if (r.target == (int) ci) n.routes.push_back (r);
        latent (n.spec);
        S.nodes.push_back (std::move (n));
    }
    std::stable_sort (S.nodes.begin(), S.nodes.end(), [] (const LiveNode& a, const LiveNode& b) { return a.key < b.key; });
    // the first node on a hit wins (as before)
    S.nodes.erase (std::unique (S.nodes.begin(), S.nodes.end(), [] (const LiveNode& a, const LiveNode& b) { return a.key == b.key; }), S.nodes.end());

    // the windows
    for (int wi = 0; wi < kNumWindows; ++wi)
    {
        const bool friction = wi < kNumSlots; const int slot = wi % kNumSlots;
        const auto& f = P.fs[(size_t) slot]; const auto& b = P.bd[(size_t) slot]; const SlotSource src = friction ? f.src : b.src;
        LiveWindow& w = S.windows[(size_t) wi];
        if (! (friction ? f.on : b.on) || src.kind == SourceKind::None) continue;
        w.on = true; w.kind = src.kind; w.index = src.index; w.level = friction ? f.level : b.level; w.replace = friction ? f.replace : b.replace;
        const CellFx fx = friction ? CellFx::friction (f.p) : CellFx::bouncing (b.p); w.spec = liveSpecOf (fx); w.spec.wetOnly = true; w.main = liveMainOf (fx);
        for (const auto& r : windowRoutes) if (r.target == slot && (r.dest == Dest::FsParam) == friction) w.routes.push_back (r);
        if (w.kind == SourceKind::Pad && w.index >= 0 && w.index < kNumPads) S.padWindows[(size_t) w.index].push_back (wi);
        else if (w.kind == SourceKind::GridRow && w.index >= 0 && w.index < GridPattern::kSize) S.rowWindows[(size_t) w.index].push_back (wi);
        else if (w.kind == SourceKind::Cell && w.index >= 0 && w.index < (int) cells.size())
        {
            const auto& c = cells[(size_t) w.index];
            w.cellKey = nodeKey (std::max (0, std::min (c.scene, kNumScenes - 1)), std::max (0, std::min (c.pad, kNumPads - 1)), std::max (0, std::min (c.step, Pattern::kMaxSteps - 1)));
        }
        else w.on = false;
    }

    // zone effects
    S.zoneFx.resize (P.keymap.zones.size());
    for (size_t zi = 0; zi < P.keymap.zones.size(); ++zi)
    {
        const auto& z = P.keymap.zones[zi];
        if (z.fx.kind == CellFx::None) continue;
        S.zoneFx[zi] = liveSpecOf (z.fx);
        latent (S.zoneFx[zi]);
    }

    // Layermax rows that follow a lane
    for (int row = 0; row < (int) P.grid.follow.size() && row < GridPattern::kSize; ++row)
    {
        const auto& f = P.grid.follow[(size_t) row];
        if (! f.on || f.lane < 0 || f.lane >= kNumPads) continue;
        S.follow[(size_t) f.lane].push_back ({ row, f });
        if (f.mode == 1) S.anyFollowFill = true;
        else if (std::fabs (f.offsetMs) > 0.01f) S.anyFollowShift = true;
    }
    return out;
}
} // namespace nb
