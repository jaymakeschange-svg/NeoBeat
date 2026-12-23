// NeoBeat — the Matrixxxer's cell effects: what a One Shot cell does to the hit it sits on, or a Sample
// cell to its slice. A cell can hold any of the 24 library effects (MatrixFx.h), Friction Stretch or
// Bounce Delay, each with its own settings. A One Shot cell's runs live (LiveState.h); a Sample cell's is made when it changes.
#pragma once

#include "../neobeat/dsp/MatrixFx.h"
#include "../neobeat/dsp/LiveFriction.h"
#include "../neobeat/dsp/LiveBounce.h"
#include "Rt.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace nb
{
struct CellFx
{
    enum Kind { None, Library, FrictionStretchFx, BounceDelayFx };
    Kind kind = None;
    MatrixFx fx = MatrixFx::Freezing;
    FxSettings settings;
    StretchParams stretch;
    BounceParams bounce;

    static CellFx library (MatrixFx f) { CellFx c; c.kind = Library; c.fx = f; c.settings = FxSettings::defaults (f); return c; }
    static CellFx friction (const StretchParams& p) { CellFx c; c.kind = FrictionStretchFx; c.stretch = p; return c; }
    static CellFx bouncing (const BounceParams& p) { CellFx c; c.kind = BounceDelayFx; c.bounce = p; return c; }
};

// ------------------------------------------------------------------ cell height -> main control
// In the Sample view a cell's height (0..1) sets its effect's main control: the one that makes the
// effect go further or last longer. Each effect names that control and the range the height sweeps.
//   curve: log for times, rates and counts with a wide range, lin otherwise.
//   invert: a higher cell lowers the value (Freezing's decay: higher cell = slower decay = longer hold).
//   keepSign: the height sets the size, the sign the user chose stays (a shift down stays down).
struct MainControl
{
    int index = 0;          // parameter index (library effects); -1 for Friction Stretch / Bounce Delay
    const char* name = "";
    float lo = 0, hi = 1;   // value at height 0 and at height 1 (before invert)
    bool log = false, invert = false, keepSign = false;

    float valueAt (float h) const
    {
        h = std::min (1.0f, std::max (0.0f, h));
        if (invert) h = 1.0f - h;
        if (log && lo > 0 && hi > 0) return lo * std::pow (hi / lo, h);
        return lo + (hi - lo) * h;
    }
    float heightOf (float v) const
    {
        v = std::fabs (v);
        float h = (log && lo > 0 && hi > 0) ? std::log (std::max (1e-9f, v) / lo) / std::log (hi / lo) : (v - lo) / (hi - lo);
        h = std::min (1.0f, std::max (0.0f, h));
        return invert ? 1.0f - h : h;
    }
};

inline MainControl mainControl (MatrixFx fx)
{
    switch (fx)
    {
        case MatrixFx::Averaging:      return { 0, "frames",      2,    64,   true };
        case MatrixFx::Blurring:       return { 0, "blur",        30,   5000, true };
        case MatrixFx::DroneMaker:     return { 0, "smoothing",   0.3f, 10,   true };
        case MatrixFx::Freezing:       return { 0, "decay",       0.5f, 40,   true, true };   // higher = holds longer
        case MatrixFx::GateHold:       return { 1, "hold",        40,   4000, true };
        case MatrixFx::Weave:          return { 0, "snapshot",    30,   1000, true };
        case MatrixFx::Shimmer:        return { 0, "jitter",      0,    100 };
        case MatrixFx::Shuffle:        return { 0, "amount",      0,    100 };
        case MatrixFx::Pulsing:        return { 0, "on",          10,   1000, true };
        case MatrixFx::Harmonizer:     return { 0, "shift 1",     0,    24,   false, false, true };
        case MatrixFx::BinShift:       return { 0, "shift",       0,    200,  false, false, true };
        case MatrixFx::PitchShift:     return { 0, "interval",    0,    24,   false, false, true };
        case MatrixFx::Stretch:        return { 0, "alpha",       0,    1,    false, false, true };
        case MatrixFx::Tracing:        return { 1, "keep",        2,    512,  true };
        case MatrixFx::Filterbank:     return { 2, "count",       1,    64 };
        case MatrixFx::GlidingFilters: return { 2, "glide",       0,    4 };
        case MatrixFx::Granulation:    return { 2, "delay",       0,    2000 };
        case MatrixFx::Emergence:      return { 2, "depth",       0,    1 };
        case MatrixFx::PartialGlide:   return { 3, "limit",       0,    36 };
        case MatrixFx::IdeeFixer:      return { 6, "length",      0.5f, 30,   true };
        case MatrixFx::Chorus:         return { 1, "depth",       0,    20 };
        case MatrixFx::CombFilterbank: return { 3, "feedback",    0.5f, 0.995f };
        case MatrixFx::GrainStreamer:  return { 1, "repeats",     1,    32 };
        case MatrixFx::SuperFilterbank:return { 3, "q",           2,    200,  true };
        default:                       return {};
    }
}

inline MainControl mainControl (const CellFx& c)
{
    if (c.kind == CellFx::FrictionStretchFx) return { -1, "stretch", 1, 64, true };
    if (c.kind == CellFx::BounceDelayFx)     return { -1, "bounciness", 0.3f, 0.95f };
    return mainControl (c.fx);
}

// Set the cell's main control from its height (0..1). Counts round to whole numbers.
inline void applyHeight (CellFx& c, float height)
{
    const MainControl m = mainControl (c);
    float v = m.valueAt (height);
    if (c.kind == CellFx::Library)
    {
        if (m.index < 0 || m.index >= (int) c.settings.p.size()) return;
        const auto& q = matrixFxInfo()[(size_t) c.fx].params[(size_t) m.index];
        if (q.unit[0] == '\0' && m.hi > 2 && std::string (m.name) != "amount") v = std::round (v);   // frames, count, repeats
        if (m.keepSign && c.settings.p[(size_t) m.index] < 0) v = -v;
        c.settings.p[(size_t) m.index] = std::min (q.hi, std::max (q.lo, v));
    }
    else if (c.kind == CellFx::FrictionStretchFx) c.stretch.stretch = v;
    else if (c.kind == CellFx::BounceDelayFx)     c.bounce.bounciness = v;
}

// The height that shows a cell's current main control (to draw the cell).
inline float heightOf (const CellFx& c)
{
    const MainControl m = mainControl (c);
    if (c.kind == CellFx::Library && m.index >= 0 && m.index < (int) c.settings.p.size()) return m.heightOf (c.settings.p[(size_t) m.index]);
    if (c.kind == CellFx::FrictionStretchFx) return m.heightOf (c.stretch.stretch);
    if (c.kind == CellFx::BounceDelayFx)     return m.heightOf (c.bounce.bounciness);
    return 0.0f;
}

// What the settings are, as a number: the same settings, the same number.
inline void hashRate (Hasher& h, const RateSpec& r) { h.i (r.tempo).d (r.beats).d (r.ms).f (r.swing); }
inline void hashBounce (Hasher& h, const BounceParams& p)
{
    hashRate (h, p.rate);
    h.d (p.gridBeats).d (p.gridMs).f (p.bounciness).i (p.maxBounces).f (p.distStart).f (p.distEnd).f (p.speed).f (p.panRandom).f (p.panCenter).f (p.width).f (p.room).f (p.wet).f (p.tail)
     .u (p.seed).f (p.around).f (p.space).i (p.surface).f (p.ring).f (p.size).f (p.climb).f (p.lowCut).f (p.duck).bytes (p.panAt.data(), p.panAt.size()).bytes (p.distAt.data(), p.distAt.size());
}
inline void hashStretch (Hasher& h, const StretchParams& p)
{
    hashRate (h, p.rate);
    h.f (p.stretch).f (p.creep).f (p.holdFade).f (p.snap).f (p.slipMs).f (p.grit).f (p.tear).f (p.tape).f (p.attackMs).f (p.wet).u (p.seed).f (p.peel).f (p.freeze).f (p.screechHz).f (p.adhesive)
     .f (p.grainMs).f (p.rasp).f (p.roll).i (p.rollBody).f (p.rollSize).f (p.strip).f (p.width).d (p.gateBeats).d (p.gateMs).f (p.decayMs).f (p.rush).f (p.panRandom).f (p.drive).f (p.lowCut).i ((int64_t) p.lines.size());
    for (const auto& l : p.lines) h.i (l.on).f (l.fLo).f (l.fHi).f (l.edge).f (l.offset).f (l.tilt).f (l.spray).f (l.level).f (l.pan);
}

// Render one effect on a sound (stereo), for the Sample view's boxes. hitTime/bpm put the tempo-synced effects on the song's
// grid. The result may be longer than the input (tails); for Bounce Delay it holds the dry sound plus the bounces.
inline void renderCell (const CellFx& c, const float* inL, const float* inR, int n, float fs, double bpm, double hitTime, const std::vector<RollBody>& rolls,
                        std::vector<float>& outL, std::vector<float>& outR)
{
    switch (c.kind)
    {
        case CellFx::None: outL.assign (inL, inL + n); outR.assign (inR, inR + n); return;
        case CellFx::Library: { MatrixFxEngine e; e.process (c.fx, c.settings, inL, inR, n, fs, outL, outR); return; }
        case CellFx::FrictionStretchFx:
        {
            FrictionStretch f; f.render (c.stretch, bpm, hitTime, 0.0, inL, inR, n, fs, outL, outR, rolls.data(), (int) rolls.size()); return;
        }
        case CellFx::BounceDelayFx:
        {
            BouncedHit::render (c.bounce, bpm, hitTime, inL, inR, n, fs, outL, outR, rolls.data(), (int) rolls.size());
            return;
        }
    }
}
} // namespace nb
