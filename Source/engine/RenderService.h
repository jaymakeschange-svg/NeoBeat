// NeoBeat 3.1 — the render worker. Every effect runs live (LiveState.h, FxUnits.h); what is still made ahead, on this
// thread, are the sounds they start from:
//   Lane hits       each lane's own hit at three strengths, where an effect, a node or a window works on it
//   Layermax rows   the kit's sounds, as samples for the grid
//   Sample view     the sample mangled box by box, each box acting on its time span and band
//   Grain source    the hit the Sequencer view's SMP engine takes grains from
// The editor submits the inputs whenever something changes; the worker renders what is missing (a content hash finds what
// is already done) and publishes a new RtState after each result. Replaced audio is freed here, once nothing plays it any more.
#pragma once

#include "../neobeat/dsp/NoTinyNumbers.h"
#include "../neobeat/shared/rooms/Bands.h"
#include "Engine.h"
#include "Kits.h"
#include "LiveState.h"
#include "Project.h"
#include "../neobeat/engine/Sequencer.h"
#include <chrono>
#include <condition_variable>
#include <functional>
#include <list>
#include <map>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace nb
{
// ------------------------------------------------------------------ what the audio thread reads
struct RtCell { int pad = 0, step = 0, scene = 0; };                                   // a node, for the keys that play one
struct RtZone { Zone z; std::shared_ptr<const SampleData> sample; };

struct RtState
{
    float sr = 48000.0f;
    std::array<std::shared_ptr<const SampleData>, kNumPads> padSample {};   // Sample view result
    std::array<float, kNumPads> padSampleRms {};
    std::vector<RtCell> cells;
    std::array<std::array<RenderedPtr, 3>, kNumPads> padDry {};             // each lane's own hit at three strengths, for the live effects
    std::vector<ZoneLayer> layers;
    std::vector<RtZone> zones;
    std::shared_ptr<const std::vector<std::array<PadSettings, kNumPads>>> kitPads;       // every kit as it comes, for the keys that play one
    std::shared_ptr<const std::vector<GridPattern>> grid;
    std::vector<std::shared_ptr<const SampleData>> gridSamples;
    int gridCurrent = 0; bool gridPlay = false; float gridLevel = 0.8f;
    bool seqOn = true;
    SeqPreset seq;
    std::shared_ptr<const SampleData> grains;
    ModState mod;
    std::array<std::vector<ResolvedRoute>, kNumPads> padRoutes;
    std::vector<ResolvedRoute> seqRoutes, gridRoutes, masterRoutes;
    std::vector<ResolvedRoute> swingRoutes, jackRoutes, sceneRoutes;     // the levers on the swing, on IDM Jack (step 5) and on the scene (step 9)
    // What the levers move on the other Drums layers' lanes: a lever on every lane reaches theirs too, and one put on
    // a lane of theirs ("drums<N>/pad/<lane>/<macro>") reaches only that lane. Other sources stay on the first layer.
    std::array<std::array<std::vector<ResolvedRoute>, kNumPads>, kMaxDrums - 1> copyRoutes;
    float glue = 0.4f;
};

// What the editor hands over.
struct RenderInputs
{
    Project project;
    std::array<PadSettings, kNumPads> pads {};
    // (on the heap: four scenes are 98 KB, and a RenderInputs on a Windows stack, whose threads get 1 MB, must stay small)
    std::vector<Pattern> scenes = std::vector<Pattern> ((size_t) kNumScenes);
    double bpm = 120.0;
    float swing = 0.62f;
    std::map<std::string, std::shared_ptr<const SampleData>> files;   // loaded by the editor
    // BANDS, so an export hears it: the bank as the window set it, and the ALL send
    bc::BandsState bands;
    float bandsAll = 0.0f;
    // and as the first Drums layer's lanes are muted and the levers stand
    std::array<bool, kNumPads> mute {};
    std::array<float, kLevers> levers = [] { std::array<float, kLevers> a {}; a.fill (0.5f); return a; }();
};

// What the editor draws: the Sample view before and after, and the sounds the effects' windows work on.
struct DisplayData
{
    RenderedPtr sampleIn, sampleOut;
    std::array<RenderedPtr, kNumPads> lanes {};                       // a lane's own hit, where an effect works on it
    std::vector<std::shared_ptr<const SampleData>> rows;              // Layermax's rows
};

inline PadSettings kitPadSettings (const Library& lib, int kit, int pad)
{
    PadSettings ps;
    const auto& ks = kits();
    if (ks.empty()) return ps;
    const auto& kp = ks[(size_t) std::max (0, std::min (kit, (int) ks.size() - 1))].pads[(size_t) pad];
    const int si = std::max (0, lib.find (kp.sound));
    ps.sound = si; ps.tune = kp.tune; ps.decay = kp.decay; ps.tone = kp.tone; ps.drive = kp.drive;
    ps.hollow = kp.hollow >= 0.0f ? kp.hollow : lib.sounds[(size_t) si].defaultHollow;
    ps.evolve = kp.evolve; ps.pan = kp.pan; ps.levelDb = kp.levelDb; ps.choke = kp.choke;
    if (lib.sounds[(size_t) si].hasRoom) ps.space = -1.0f;            // a sound made in a room of its own comes with it
    return ps;
}

// Seconds from the bar's start to a 16th step, with swing (odd steps late).
inline double stepSeconds16 (int step, double bpm, float swing)
{
    const double s16 = 15.0 / std::max (1.0, bpm);
    return 2.0 * s16 * (step >> 1) + ((step & 1) ? 2.0 * s16 * swing : 0.0);
}

class RenderService
{
public:
    explicit RenderService (RtPublisher<RtState>& p) : pub (p) {}
    ~RenderService() { stop(); }

    void start (float sampleRate)
    {
        {
            std::lock_guard<std::mutex> lock (mutex);
            if (worker.joinable() && ! quit && sampleRate == sr) return;   // already running at this rate
        }
        stop();
        {
            std::lock_guard<std::mutex> lock (mutex);
            // a new rate: everything renders again for it, from the last inputs (the editor only resubmits on edits)
            if (sampleRate != sr) { cache.clear(); sr = sampleRate; engineReady = false; if (current) dirty = true; }
            quit = false;
        }
        worker = std::thread ([this] { run(); });
    }

    void stop()
    {
        { std::lock_guard<std::mutex> lock (mutex); quit = true; }
        cv.notify_all();
        if (worker.joinable()) worker.join();
    }

    void submit (std::unique_ptr<RenderInputs> in)
    {
        { std::lock_guard<std::mutex> lock (mutex); next = std::move (in); }
        cv.notify_all();
    }

    // Renders everything for these inputs on the calling thread (tests, the offline renderer).
    void renderNow (const RenderInputs& in, float sampleRate)
    {
        if (sampleRate != sr) { cache.clear(); sr = sampleRate; engineReady = false; }
        process (in, false);
    }

    // Until every sound asked for is there, or the time is up. Only for a host that renders without playing (an export).
    bool wait (int milliseconds)
    {
        std::unique_lock<std::mutex> lock (mutex);
        return settled.wait_for (lock, std::chrono::milliseconds (milliseconds), [this] { return quit || (next == nullptr && ! dirty && ! working); });
    }

    int jobsTotal() const noexcept { return total.load(); }
    int jobsDone() const noexcept { return done.load(); }
    bool busy() const noexcept { return isBusy.load(); }
    std::string currentJob() const { std::lock_guard<std::mutex> lock (labelMutex); return label; }
    std::shared_ptr<const DisplayData> display() const { std::lock_guard<std::mutex> lock (labelMutex); return shown; }

private:
    // ------------------------------------------------------------------ thread
    void run()
    {
        const NoTinyNumbers noTiny;                          // a tail that has all but died costs no more than any other sound
        while (true)
        {
            {
                std::unique_lock<std::mutex> lock (mutex);
                cv.wait_for (lock, std::chrono::milliseconds (120), [this] { return quit || dirty || next != nullptr; });
                if (quit) break;
                if (next) { current = std::move (next); dirty = true; }
                working = current != nullptr && dirty; dirty = false;
            }
            pub.collect();
            purgeGraveyard();
            if (! working) continue;
            const bool whole = process (*current, true);
            { std::lock_guard<std::mutex> lock (mutex); dirty = ! whole; working = false; }      // interrupted: newer inputs are waiting
            settled.notify_all();
        }
        settled.notify_all();
    }

    bool newerWaiting()
    {
        std::lock_guard<std::mutex> lock (mutex);
        return next != nullptr || quit;
    }

    void ensureEngine()
    {
        if (engineReady) return;
        if (! engine) engine = std::make_unique<Engine> (2 * Engine::kVoicesPerPad);
        engine->prepare (sr);
        engineReady = true;
    }

    // ------------------------------------------------------------------ the cache
    RenderedPtr find (uint64_t key) const
    {
        const auto it = cache.find (key);
        return it == cache.end() ? nullptr : it->second;
    }
    RenderedPtr keep (uint64_t key, Rendered&& r)
    {
        auto p = std::make_shared<const Rendered> (std::move (r));
        cache[key] = p;
        return p;
    }
    // What was replaced may still be playing: it is freed here once nothing else holds it, never on the audio thread.
    void purgeGraveyard() { graveyard.remove_if ([] (const std::shared_ptr<const void>& p) { return p.use_count() == 1; }); }
    void bury (std::shared_ptr<const void> p) { if (p) graveyard.push_back (std::move (p)); }
    // Sounds nobody wants now are kept a while, in case a knob comes back to where it was: 48 of them, or 64 MB.
    void evict (const std::vector<uint64_t>& wanted)
    {
        const std::unordered_set<uint64_t> w (wanted.begin(), wanted.end());
        size_t spare = 0, bytes = 0;
        for (const auto& c : cache) if (w.count (c.first) == 0) { ++spare; bytes += (size_t) c.second->size() * 8; }
        if (spare <= 48 && bytes <= (size_t) 64 << 20) return;
        for (auto it = cache.begin(); it != cache.end();) if (w.count (it->first) == 0) { bury (it->second); it = cache.erase (it); } else ++it;
    }

    // ------------------------------------------------------------------ hashing
    static void hashPad (Hasher& h, const PadSettings& p)
    {
        h.i (p.sound).f (p.tune).f (p.decay).f (p.tone).f (p.drive).f (p.hollow).f (p.evolve).i (p.choke).f (p.body).f (p.fat).f (p.space)
         .i (p.character).i (p.useSample).u (SampleData::of (p.sample)).f (p.sampleRms).i (p.place).i (p.variation).i (p.gesture).f (p.gestureSeconds)
         .i (p.bounces).f (p.bounceFlight).f (p.restitution).f (p.width).i ((p.patchRoom ? 1 : 0) + (p.fromHit ? 2 : 0));
    }
    static void hashFx (Hasher& h, const CellFx& c)
    {
        h.i ((int) c.kind);
        if (c.kind == CellFx::Library) { h.i ((int) c.fx).u (c.settings.seed); for (float v : c.settings.p) h.f (v); }
        else if (c.kind == CellFx::FrictionStretchFx) hashStretch (h, c.stretch);
        else if (c.kind == CellFx::BounceDelayFx) hashBounce (h, c.bounce);
    }

    // ------------------------------------------------------------------ renders
    static PadSettings neutral (PadSettings p) { p.levelDb = 0.0f; p.pan = 0.0f; return p; }
    // a lane as the voices hear it: its own effects, switches and amounts, laid over its knobs (the lane-effect
    // rule), so a prepared hit sounds as the same hit played live
    static PadSettings laneOf (const RenderInputs& in, int pad)
    {
        PadSettings ps = in.pads[(size_t) pad];
        applyLaneTone (ps, in.project.lanes[(size_t) pad]);
        return ps;
    }

    uint64_t dryKey (const PadSettings& ps, float vel) const
    {
        Hasher h; h.s ("dry").f (sr); hashPad (h, neutral (ps)); h.f (vel); return h.h;
    }
    RenderedPtr dry (const PadSettings& ps, float vel)
    {
        const uint64_t k = dryKey (ps, vel);
        if (auto r = find (k)) return r;
        ensureEngine();
        Rendered out;
        engine->renderHit (neutral (ps), vel, 8.0f, out);
        return keep (k, std::move (out));
    }

    // one effect on a sound, stereo in, stereo out
    void applyFx (const CellFx& fx, const Rendered& in, double bpm, Rendered& out)
    {
        out.sampleRate = sr;
        if (fx.kind == CellFx::None || in.size() == 0) { out.l = in.l; out.r = in.r; return; }
        ensureEngine();
        renderCell (fx, in.l.data(), in.r.data(), std::min (in.size(), (int) (4.0f * sr)), sr, bpm, 0.0, engine->lib().tables.rolls, out.l, out.r);
        fadeTo (out, (int) (24.0f * sr), (int) (0.5f * sr));
    }

    static void fadeTo (Rendered& r, int len, int fadeLen)
    {
        if (r.size() <= len) return;
        const int end = std::min (r.size(), len + fadeLen);
        for (int i = len; i < end; ++i) { const float g = 1.0f - (float) (i - len) / (float) fadeLen; r.l[(size_t) i] *= g; r.r[(size_t) i] *= g; }
        r.l.resize ((size_t) end); r.r.resize ((size_t) end);
    }

    static Rendered fromSample (const SampleData& s, float sr)
    {
        Rendered r; r.sampleRate = sr;
        const int n = (int) (s.right.empty() ? s.left.size() : std::min (s.left.size(), s.right.size()));
        if (n == 0) return r;
        const double ratio = s.sampleRate / sr;
        const int m = std::max (1, (int) (n / ratio));
        r.l.resize ((size_t) m); r.r.resize ((size_t) m);
        const auto& R = s.right.empty() ? s.left : s.right;
        if (ratio == 1.0) { r.l = s.left; r.r = R; r.l.resize ((size_t) m); r.r.resize ((size_t) m); return r; }
        const auto& sinc = SincReader::get();                 // band-limited, so the top end stays (fix N1)
        const int table = sinc.tableFor (ratio);
        for (int i = 0; i < m; ++i)
        {
            const double x = i * ratio;
            sinc.readPair (s.left.data(), R.data(), n, x, table, r.l[(size_t) i], r.r[(size_t) i]);
        }
        return r;
    }

    // ------------------------------------------------------------------ the Sample view
    static void fftLocal (std::vector<std::complex<float>>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = 2.0 * 3.14159265358979 / (double) len * (inverse ? 1 : -1);
            const std::complex<float> wl ((float) std::cos (ang), (float) std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (size_t j = 0; j < len / 2; ++j)
                {
                    const auto u = a[i + j], v = a[i + j + len / 2] * w;
                    a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl;
                }
            }
        }
        if (inverse) for (auto& x : a) x /= (float) n;
    }

    // split x into the band [lo, hi] (soft edges of a sixth of an octave) and the rest
    void bandSplit (const std::vector<float>& x, float lo, float hi, std::vector<float>& band) const
    {
        size_t n = 1; while (n < x.size() * 2) n <<= 1;
        std::vector<std::complex<float>> a (n);
        for (size_t i = 0; i < x.size(); ++i) a[i] = x[i];
        fftLocal (a, false);
        const float edge = std::pow (2.0f, 1.0f / 6.0f);
        for (size_t k = 0; k <= n / 2; ++k)
        {
            const float f = (float) k * sr / (float) n;
            float w = 1.0f;
            if (f < lo) w = f <= lo / edge ? 0.0f : (f - lo / edge) / (lo - lo / edge);
            else if (f > hi) w = f >= hi * edge ? 0.0f : 1.0f - (f - hi) / (hi * edge - hi);
            w = w * w * (3.0f - 2.0f * w);
            a[k] *= w;
            if (k > 0 && k < n / 2) a[n - k] *= w;
        }
        fftLocal (a, true);
        band.resize (x.size());
        for (size_t i = 0; i < x.size(); ++i) band[i] = a[i].real();
    }

    Rendered mangle (const SamplePreset& sp, const Rendered& src, const ModState&, double bpm)
    {
        Rendered out = src;
        const int len = src.size();
        if (len < 32) return out;
        for (const auto& op : sp.ops)
        {
            if (op.fx.kind == CellFx::None) continue;
            const int a = std::max (0, std::min (len - 1, (int) ((double) std::min (op.c0, op.c1) / 32.0 * len)));
            const int b = std::max (a + 16, std::min (len, (int) ((double) std::max (op.c0, op.c1) / 32.0 * len)));
            const float lo = std::max (20.0f, std::min (op.fLo, op.fHi)), hi = std::min (0.45f * sr, std::max (op.fLo, op.fHi));
            Rendered seg, band, rest;
            seg.sampleRate = band.sampleRate = sr;
            seg.l.assign (out.l.begin() + a, out.l.begin() + b); seg.r.assign (out.r.begin() + a, out.r.begin() + b);
            bandSplit (seg.l, lo, hi, band.l); bandSplit (seg.r, lo, hi, band.r);
            CellFx fx = op.fx;
            const float height = std::log2 (hi / lo) / std::log2 (16000.0f / 30.0f);   // the box's height: its main control
            applyHeight (fx, std::max (0.0f, std::min (1.0f, height)));
            Rendered proc; applyFx (fx, band, bpm, proc);
            const int pl = proc.size();
            if (a + pl > (int) out.l.size()) { out.l.resize ((size_t) (a + pl), 0.0f); out.r.resize ((size_t) (a + pl), 0.0f); }
            for (int i = 0; i < b - a; ++i)
            {
                // remove the band from the original span, keep the dry part of the mix
                out.l[(size_t) (a + i)] -= op.mix * band.l[(size_t) i];
                out.r[(size_t) (a + i)] -= op.mix * band.r[(size_t) i];
            }
            for (int i = 0; i < pl; ++i)
            {
                out.l[(size_t) (a + i)] += op.mix * proc.l[(size_t) i];
                out.r[(size_t) (a + i)] += op.mix * proc.r[(size_t) i];
            }
        }
        // keep it in range
        float pk = 0.0f; for (size_t i = 0; i < out.l.size(); ++i) pk = std::max (pk, std::max (std::fabs (out.l[i]), std::fabs (out.r[i])));
        if (pk > 0.98f) { const float g = 0.98f / pk; for (auto& v : out.l) v *= g; for (auto& v : out.r) v *= g; }
        return out;
    }

    // ------------------------------------------------------------------ one pass
    struct Need { uint64_t key; int priority; std::function<RenderedPtr()> make; std::string what; };
    struct Keys
    {
        uint64_t sample = 0, sampleSrc = 0, grain = 0;
        std::vector<uint64_t> rows;                 // Layermax's rows that play a lane's sound; 0: a file's
        std::array<std::array<uint64_t, 3>, kNumPads> dry {};
    };

    bool process (const RenderInputs& in, bool interruptible)
    {
        ensureEngine();
        const auto& P = in.project;
        const double bpm = std::max (20.0, in.bpm);
        std::vector<Need> needs;
        std::vector<uint64_t> wanted;

        auto state = std::make_unique<RtState>();
        RtState& S = *state;
        S.sr = sr;
        S.glue = P.glue;
        S.mod = P.mod;
        // the lanes whose hit an effect works on
        std::array<bool, kNumPads> needDry {};
        auto need = [&needDry] (int pad) { if (pad >= 0 && pad < kNumPads) needDry[(size_t) pad] = true; };
        for (const auto& c : P.matrix.oneShot.cells) if (c.fx.kind != CellFx::None) need (c.pad);
        for (int p = 0; p < kNumPads; ++p) for (const auto& c : P.padFx[(size_t) p].inserts) if (c.kind != CellFx::None) need (p);
        for (const auto& w : P.fs) if (w.on && w.src.kind == SourceKind::Pad) need (w.src.index);
        for (const auto& w : P.bd) if (w.on && w.src.kind == SourceKind::Pad) need (w.src.index);
        for (const auto& z : P.keymap.zones) if (z.fx.kind != CellFx::None && z.src == ZoneSource::Pad) need (z.index);

        // ---- routes, and what the levers move (a lever's target is a route from that lever)
        auto resolve = [&S] (ModSrc src, const std::string& dest, float depth)
        {
            ResolvedRoute rr; rr.src = src; rr.depth = depth;
            const int copy = isLever (src) ? copyOfDest (dest) : -1;
            if (copy >= 0)
            {   // a lane of another Drums layer: only a lever can be put there
                if (copy < kMaxDrums - 1 && parseDest (dest.substr (dest.find ('/') + 1), rr.dest, rr.target, rr.param) && (int) rr.dest <= (int) Dest::PadSpace)
                    for (int p = 0; p < kNumPads; ++p) if (rr.target < 0 || rr.target == p) S.copyRoutes[(size_t) copy][(size_t) p].push_back (rr);
                return;
            }
            if (! parseDest (dest, rr.dest, rr.target, rr.param)) return;
            if ((int) rr.dest <= (int) Dest::PadSpace)
            {
                for (int p = 0; p < kNumPads; ++p) if (rr.target < 0 || rr.target == p) S.padRoutes[(size_t) p].push_back (rr);
                if (isLever (src) && rr.target < 0)      // a lever on every lane: every Drums layer's lanes
                    for (auto& c : S.copyRoutes) for (auto& v : c) v.push_back (rr);
            }
            else if (rr.dest == Dest::SeqLevel || rr.dest == Dest::SeqPan || rr.dest == Dest::SeqPitch) S.seqRoutes.push_back (rr);
            else if (rr.dest == Dest::GridLevel || rr.dest == Dest::GridPan || rr.dest == Dest::GridPitch) S.gridRoutes.push_back (rr);
            else if (rr.dest == Dest::Master) S.masterRoutes.push_back (rr);
            else if (rr.dest == Dest::Swing) S.swingRoutes.push_back (rr);
            else if (rr.dest == Dest::Jack) S.jackRoutes.push_back (rr);
            else if (rr.dest == Dest::Scene) S.sceneRoutes.push_back (rr);
        };
        for (const auto& r : P.mod.routes) resolve (r.src, r.dest, r.depth);
        for (int l = 0; l < kLevers; ++l)
            for (const auto& t : P.levers[(size_t) l].targets) resolve ((ModSrc) ((int) ModSrc::Lever1 + l), t.dest, t.depth);
        // ---- kits (for Kit zones): the same for as long as the plug-in is open
        if (! kitTable)
        {
            auto t = std::make_shared<std::vector<std::array<PadSettings, kNumPads>>> (kits().size());
            for (size_t k = 0; k < t->size(); ++k) for (int p = 0; p < kNumPads; ++p) (*t)[k][(size_t) p] = kitPadSettings (engine->lib(), (int) k, p);
            kitTable = std::move (t);
        }
        S.kitPads = kitTable;

        Keys K;
        // ---- the lanes' own hits
        static constexpr float kLayers[3] = { 0.4f, 0.7f, 1.0f };
        for (int p = 0; p < kNumPads; ++p)
        {
            if (! needDry[(size_t) p]) continue;
            const PadSettings ps = laneOf (in, p);
            for (int L = 0; L < 3; ++L)
            {
                const float v = kLayers[L]; const uint64_t dk = dryKey (ps, v);
                K.dry[(size_t) p][(size_t) L] = dk; wanted.push_back (dk);
                needs.push_back ({ dk, 0, [this, ps, v] { return dry (ps, v); }, "Lane " + std::to_string (p + 1) + " hit" });
            }
        }

        // ---- the nodes, for the keys that play one
        for (const auto& c : P.matrix.oneShot.cells)
            S.cells.push_back ({ std::max (0, std::min (c.pad, kNumPads - 1)), std::max (0, std::min (c.step, Pattern::kMaxSteps - 1)), std::max (0, std::min (c.scene, kNumScenes - 1)) });

        // ---- grid samples
        S.gridCurrent = std::max (0, std::min (P.grid.current, 15));
        S.gridPlay = P.grid.play; S.gridLevel = P.grid.level;
        {
            Hasher gh; for (const auto& pat : P.grid.patterns) { gh.i (pat.length).i (pat.rate).f (pat.swing); gh.bytes (pat.cells.data(), pat.cells.size() * 4); }
            if (! lastGrid || gh.h != lastGridHash) { lastGrid = std::make_shared<const std::vector<GridPattern>> (P.grid.patterns); lastGridHash = gh.h; }
            S.grid = lastGrid;
        }
        {   // its rows: the lanes' sounds, or a list of files, in which an empty name is the lane's sound again
            const bool lanes = P.grid.useKit || P.grid.files.empty(); const int rows = lanes ? kNumPads : (int) P.grid.files.size();
            K.rows.assign ((size_t) rows, 0);
            for (int row = 0; row < rows; ++row)
            {
                if (! lanes && ! P.grid.files[(size_t) row].empty())
                {
                    const auto it = in.files.find (P.grid.files[(size_t) row]);
                    S.gridSamples.push_back (it != in.files.end() ? it->second : nullptr); continue;
                }
                PadSettings ps = laneOf (in, row % kNumPads); ps.fromHit = true;      // on its column: a row has nobody to start it early
                if (ps.useSample && ps.sample) { S.gridSamples.push_back (ps.sample); continue; }
                const uint64_t k = dryKey (ps, 0.85f); wanted.push_back (k);
                K.rows[(size_t) row] = k;
                S.gridSamples.push_back (find (k) ? asSample (k, *find (k)) : nullptr);
                if (row < kNumPads || std::find (K.rows.begin(), K.rows.begin() + row, k) == K.rows.begin() + row) needs.push_back ({ k, 8, [this, ps] { return dry (ps, 0.85f); }, "Grid row " + std::to_string (row + 1) });
            }
        }

        // ---- key map
        S.layers = P.keymap.layers;
        for (size_t zi = 0; zi < P.keymap.zones.size(); ++zi)
        {
            const auto& z = P.keymap.zones[zi];
            RtZone rz; rz.z = z;
            if (z.src == ZoneSource::Sample && ! z.file.empty())
            {
                const auto it = in.files.find (z.file);
                if (it != in.files.end()) rz.sample = it->second;
            }
            S.zones.push_back (rz);
        }

        // ---- the Sample view
        const auto& sp = P.matrix.sample;
        uint64_t& sampleKey = K.sample; uint64_t& sampleSrcKey = K.sampleSrc;
        std::function<RenderedPtr()> sampleSrc;
        {
            const int pad = std::max (0, std::min (sp.pad, kNumPads - 1));
            if (! sp.file.empty())
            {
                const auto it = in.files.find (sp.file);
                if (it != in.files.end() && it->second)
                {
                    const auto smp = it->second;
                    Hasher h; h.s ("smp-file").u (SampleData::of (smp)).f (sr); sampleSrcKey = h.h;
                    const float rate = sr;
                    sampleSrc = [smp, rate] { return std::make_shared<const Rendered> (fromSample (*smp, rate)); };
                }
            }
            else
            {
                const PadSettings ps = laneOf (in, pad);
                sampleSrcKey = dryKey (ps, 0.9f);
                sampleSrc = [this, ps] { return dry (ps, 0.9f); };
            }
            if (sampleSrc)
            {
                wanted.push_back (sampleSrcKey);
                needs.push_back ({ sampleSrcKey, 6, sampleSrc, "Sample view source" });
                if (P.matrix.sampleOn && ! sp.ops.empty())
                {
                    Hasher h; h.s ("mangle").u (sampleSrcKey).d (bpm);
                    for (const auto& op : sp.ops) { h.i (op.c0).i (op.c1).f (op.fLo).f (op.fHi).f (op.mix); hashFx (h, op.fx); }
                    sampleKey = h.h; wanted.push_back (sampleKey);
                    const SamplePreset spc = sp; const ModState ms = P.mod;
                    auto srcFn = sampleSrc; const uint64_t sk = sampleSrcKey;
                    needs.push_back ({ sampleKey, 6, [this, spc, ms, srcFn, sk, bpm]
                    {
                        RenderedPtr s = find (sk); if (! s) { s = srcFn(); if (s) cache[sk] = s; }
                        if (! s) return RenderedPtr();
                        return std::make_shared<const Rendered> (mangle (spc, *s, ms, bpm));
                    }, "Sample view" });
                    if (auto r = find (sampleKey)) setPadSample (S, pad, r);
                }
            }
        }

        // ---- the Sequencer view
        S.seqOn = P.matrix.seqOn;
        S.seq = P.matrix.seq;
        if (S.seq.engine == MarkEngine::Smp)
        {
            const int gp = S.seq.samplePad >= 0 ? std::min (S.seq.samplePad, kNumPads - 1) : 0;
            PadSettings ps = laneOf (in, gp); ps.fromHit = true;
            if (ps.useSample && ps.sample) S.grains = ps.sample;
            else
            {
                const uint64_t k = dryKey (ps, 0.9f); wanted.push_back (k); K.grain = k;
                if (auto r = find (k)) S.grains = grainCache (k, *r);
                needs.push_back ({ k, 7, [this, ps] { return dry (ps, 0.9f); }, "Grain source" });
            }
        }

        // publish what is ready, then render what is missing
        sort (needs);
        int missing = 0; for (const auto& n : needs) if (! find (n.key)) ++missing;
        total.store (missing); done.store (0);
        isBusy.store (missing > 0);
        publishState (S, in, K);
        auto lastPublish = std::chrono::steady_clock::now();
        for (const auto& n : needs)
        {
            if (find (n.key)) continue;
            if (interruptible && newerWaiting()) { isBusy.store (false); return false; }
            { std::lock_guard<std::mutex> lock (labelMutex); label = n.what; }
            RenderedPtr r;
            try { r = n.make(); } catch (...) { r = nullptr; }
            if (! r) { Rendered empty; empty.sampleRate = sr; r = std::make_shared<const Rendered> (std::move (empty)); }
            cache[n.key] = r;
            done.fetch_add (1);
            const auto now = std::chrono::steady_clock::now();
            if (now - lastPublish > std::chrono::milliseconds (150)) { publishState (S, in, K); lastPublish = now; }
        }
        publishState (S, in, K);
        { std::lock_guard<std::mutex> lock (labelMutex); label.clear(); }
        isBusy.store (false);
        evict (wanted);
        return true;
    }

    static void sort (std::vector<Need>& needs)
    {
        std::stable_sort (needs.begin(), needs.end(), [] (const Need& a, const Need& b) { return a.priority < b.priority; });
    }

    std::shared_ptr<const SampleData> asSample (uint64_t key, const Rendered& r)
    {
        const auto it = converted.find (key);
        if (it != converted.end()) return it->second;
        if (converted.size() > 96) { for (auto& c : converted) bury (c.second); converted.clear(); }
        auto s = std::make_shared<SampleData>();
        s->left = r.l; s->right = r.r; s->sampleRate = r.sampleRate;
        converted[key] = s;
        return s;
    }

    std::shared_ptr<const SampleData> grainCache (uint64_t key, const Rendered& r)
    {
        if (grainKey == key && grainData) return grainData;
        auto s = std::make_shared<SampleData>();
        s->left = r.l; s->right = r.r; s->sampleRate = r.sampleRate;
        bury (grainData);
        grainData = s; grainKey = key;
        return grainData;
    }

    void setPadSample (RtState& S, int pad, const RenderedPtr& r)
    {
        if (! r || r->size() == 0) return;
        if (sampleOutOf != r || ! sampleOut)
        {
            auto s = std::make_shared<SampleData>();
            s->left = r->l; s->right = r->r; s->sampleRate = r->sampleRate; s->path = "Sample view";
            double sum = 0.0; int last = 1;
            for (int i = 0; i < r->size(); ++i) { sum += 0.5 * ((double) r->l[(size_t) i] * r->l[(size_t) i] + (double) r->r[(size_t) i] * r->r[(size_t) i]); if (std::fabs (r->l[(size_t) i]) > 1.0e-4f) last = i + 1; }
            sampleOutRms = (float) std::sqrt (sum / std::max (last, 1));
            bury (sampleOut);
            sampleOut = s; bury (sampleOutOf); sampleOutOf = r;         // held, not only its address remembered: a later one could be put in the same place
        }
        S.padSample[(size_t) pad] = sampleOut;
        S.padSampleRms[(size_t) pad] = sampleOutRms;
    }

    // fill in whatever is ready now and publish a copy
    void publishState (RtState& S, const RenderInputs& in, const Keys& K)
    {
        for (int p = 0; p < kNumPads; ++p)
            for (int L = 0; L < 3; ++L) if (K.dry[(size_t) p][(size_t) L] != 0) S.padDry[(size_t) p][(size_t) L] = find (K.dry[(size_t) p][(size_t) L]);
        const int pad = std::max (0, std::min (in.project.matrix.sample.pad, kNumPads - 1));
        if (K.sample != 0) if (auto r = find (K.sample)) setPadSample (S, pad, r);
        if (S.seq.engine == MarkEngine::Smp && ! S.grains && K.grain != 0) if (auto r = find (K.grain)) S.grains = grainCache (K.grain, *r);
        for (size_t row = 0; row < K.rows.size() && row < S.gridSamples.size(); ++row)
            if (K.rows[row] != 0 && ! S.gridSamples[row]) if (auto r = find (K.rows[row])) S.gridSamples[row] = asSample (K.rows[row], *r);
        pub.publish (std::make_unique<RtState> (S));
        // what the editor draws
        auto d = std::make_shared<DisplayData>();
        if (K.sampleSrc != 0) d->sampleIn = find (K.sampleSrc);
        for (size_t p = 0; p < d->lanes.size(); ++p) d->lanes[p] = S.padDry[p][2];
        d->rows = S.gridSamples;
        if (K.sample != 0) d->sampleOut = find (K.sample);
        std::lock_guard<std::mutex> lock (labelMutex);
        shown = d;
    }

    RtPublisher<RtState>& pub;
    std::unique_ptr<Engine> engine;
    bool engineReady = false;
    float sr = 0.0f;
    std::unordered_map<uint64_t, RenderedPtr> cache;
    std::list<std::shared_ptr<const void>> graveyard;
    std::shared_ptr<const std::vector<std::array<PadSettings, kNumPads>>> kitTable;
    std::shared_ptr<const std::vector<GridPattern>> lastGrid; uint64_t lastGridHash = 0;
    std::unordered_map<uint64_t, std::shared_ptr<const SampleData>> converted;
    std::shared_ptr<const SampleData> sampleOut, grainData; RenderedPtr sampleOutOf; uint64_t grainKey = 0; float sampleOutRms = 0.05f;

    std::thread worker;
    mutable std::mutex mutex, labelMutex;
    std::condition_variable cv, settled;
    std::unique_ptr<RenderInputs> next;
    std::unique_ptr<RenderInputs> current;   // the inputs being (or last) rendered: the worker's, or start()'s while it is stopped
    bool quit = false, dirty = false, working = false;       // under the mutex (`working` is written by the worker alone)
    std::atomic<int> total { 0 }, done { 0 };
    std::atomic<bool> isBusy { false };
    std::string label;
    std::shared_ptr<const DisplayData> shown = std::make_shared<DisplayData>();
};
} // namespace nb
