// NeoBeat — Bounce Delay: every repeat is the hit bouncing like a real ball, landing on the swung grid.
//
//   Timing.  The gaps shrink like a ball's: each is `bounciness` of the last, starting from Rate (a note
//   value or ms). Each landing snaps to the nearest point of the swung grid (Grid, with the swing bias),
//   never before the last one, so once the real gaps get shorter than the grid the tail becomes a roll at
//   the grid's step, until the ball has all but stopped (its real gap is a small part of a step).
//   Energy falls the same way: each bounce is `bounciness` of the last.
//   Space.  The ball travels from Distance start to end (at a steady speed, so most of the way is covered
//   by the long early bounces). Each bounce sounds where it landed: quieter and duller with distance
//   (1/r, air), narrower far away and wider up close, panned at random within Pan random of the centre,
//   and with more of the room the further it is.
//   Pitch.  The ball moves while it sounds: away and toward, and up and down on each arc. That motion is
//   a Doppler shift; Speed is how fast it travels, so more Speed bends harder (well past real speeds).
//
// Rendered per hit, offline (the hit is the pad's own sound, captured once): plan() places the bounces
// (also what the window draws as spheres), render() plays them.
#pragma once

#include "SwingGrid.h"
#include "MaterialSpace.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace nb
{
struct BounceParams
{
    RateSpec rate { true, 1.0, 400.0, 0.62f };   // the first gap: a quarter note (or 400 ms), and the swing bias
    double gridBeats = 0.25;                      // the bounces snap to this (tempo mode), 1/16 by default
    double gridMs = 60.0;                         // ... or this (ms mode)
    float bounciness = 0.78f;   // each gap, and each bounce's energy, this fraction of the last
    int maxBounces = 32;
    float distStart = 1.5f, distEnd = 10.0f;      // metres
    float speed = 0.3f;         // 0..1: how fast it travels (the pitch bend); above ~0.5 impossibly fast
    float panRandom = 0.5f;     // 0: every bounce at the centre; 1: anywhere across the field
    float panCenter = 0.0f;
    float width = 1.0f;         // the hit's own stereo width, up close
    float room = 0.25f;         // how much of the room each bounce excites
    float wet = 1.0f;
    float tail = 0.9f;          // seconds each bounce may ring
    uint32_t seed = 1;
    float around = 0.0f;        // 3D: heard as two ears would, and a mono sound opens out as it comes close (LiveBounce.h)
    float space = 0.0f;         // the room around the bounces while they play live (room above is the rendered effect's own)
    int surface = 0;            // what it lands on, and rings with every landing (BounceSurface::Kind; 0: nothing that rings)
    float ring = 0.5f;          // ... how loud
    float size = 1.0f;          // ... and how big: > 1 is lower
    float climb = 0.0f;         // semitones from each bounce to the next
    float lowCut = 20.0f;       // Hz: the bounces lose what is below, so a kick's do not pile up (20: nothing)
    float duck = 0.0f;          // how far the bounces step back when the lane's next hit lands
    // A new Bounce Delay starts in a room, in 3D, and leaves the bass to the hit. One that was saved before there was any of
    // this keeps the sound it had.
    static BounceParams fresh() { BounceParams p; p.around = 0.6f; p.space = 0.15f; p.lowCut = 90.0f; p.duck = 0.35f; return p; }
    // ---- placed by hand: the first bounces can be put somewhere else than where the ball would land. 0 leaves one to the ball
    static constexpr int kPlaced = 32;
    static constexpr float kNearest = 0.3f, kFarthest = 40.0f;
    std::array<uint8_t, kPlaced> panAt {};      // 1 .. 255: left to right (128 the middle)
    std::array<uint8_t, kPlaced> distAt {};     // 1 .. 255: 0.3 to 40 m, in even ratios
    void placePan (int k, float pan) noexcept { if (k >= 0 && k < kPlaced) panAt[(size_t) k] = (uint8_t) std::max (1L, std::min (255L, std::lround (128.0f + 127.0f * pan))); }
    void placeDist (int k, float metres) noexcept
    {
        const float m = std::max (kNearest, std::min (kFarthest, metres));
        if (k >= 0 && k < kPlaced) distAt[(size_t) k] = (uint8_t) std::max (1L, std::min (255L, std::lround (1.0f + 254.0f * std::log (m / kNearest) / std::log (kFarthest / kNearest))));
    }
    static float metresOf (uint8_t at) noexcept { return kNearest * std::pow (kFarthest / kNearest, ((float) at - 1.0f) / 254.0f); }
    void letGo (int k) noexcept { if (k >= 0 && k < kPlaced) panAt[(size_t) k] = distAt[(size_t) k] = 0; }
    bool placed (int k) const noexcept { return k >= 0 && k < kPlaced && (panAt[(size_t) k] != 0 || distAt[(size_t) k] != 0); }
    int numPlaced() const noexcept { int n = 0; for (int k = 0; k < kPlaced; ++k) n += placed (k) ? 1 : 0; return n; }

    void tidy() noexcept
    {
        rate.tidy(); keepWithin (gridBeats, 0.015625, 16.0, 0.25); keepWithin (gridMs, 1.0, 10000.0, 60.0); keepWithin (bounciness, 0.2, 0.97, 0.78); keepWithin (maxBounces, 1, 64, 32);
        keepWithin (distStart, kNearest, kFarthest, 1.5); keepWithin (distEnd, kNearest, kFarthest, 10.0); keepWithin (panCenter, -1, 1, 0); keepWithin (tail, 0.02, 10, 0.9);
        keepWithin (surface, 0, 99, 0); keepWithin (size, 0.25, 4, 1); keepWithin (climb, -12, 12, 0); keepWithin (lowCut, 20, 2000, 20);
        for (float* x : { &speed, &panRandom, &width, &room, &wet, &around, &space, &ring, &duck }) keepWithin (*x, 0, 1, 0);
    }
    bool operator== (const BounceParams& o) const noexcept
    {
        return rate.tempo == o.rate.tempo && rate.beats == o.rate.beats && rate.ms == o.rate.ms && rate.swing == o.rate.swing && gridBeats == o.gridBeats && gridMs == o.gridMs
            && bounciness == o.bounciness && maxBounces == o.maxBounces && distStart == o.distStart && distEnd == o.distEnd && speed == o.speed && panRandom == o.panRandom
            && panCenter == o.panCenter && width == o.width && room == o.room && wet == o.wet && tail == o.tail && seed == o.seed && around == o.around && space == o.space && surface == o.surface && ring == o.ring && size == o.size && climb == o.climb && lowCut == o.lowCut && duck == o.duck && panAt == o.panAt && distAt == o.distAt;
    }
    bool operator!= (const BounceParams& o) const noexcept { return ! (*this == o); }
};

struct Bounce { double t; float dist, pan, gain, width, hard; };   // one landing (the window draws these); hard: how hard it comes down, 1 the hit itself

class BounceDelay
{
public:
    static constexpr float kSpeedOfSound = 343.0f, kGravity = 9.81f, kEar = 1.2f;

    static constexpr int kMost = 64;         // as many bounces as the knob goes to

    std::vector<Bounce> plan (const BounceParams& p, double bpm, double hitTime, double barStart = 0.0) const
    {
        std::vector<Bounce> out ((size_t) kMost);
        out.resize ((size_t) lay (p, bpm, hitTime, barStart, out.data(), kMost));
        return out;
    }

    // Where one hit's bounces land, into out; how many there are is returned. Takes no memory: the live effect calls it
    // on the audio thread every time a knob moves, and the window draws what it says.
    static int lay (const BounceParams& p, double bpm, double hitTime, double barStart, Bounce* out, int most) noexcept
    {
        RateSpec gr = p.rate; gr.beats = p.gridBeats; gr.ms = p.gridMs;
        const SwingGrid grid = SwingGrid::make (gr, bpm, hitTime, barStart);
        const double e = std::min (0.97, std::max (0.2, (double) p.bounciness)), softer = std::pow (e, 0.6);
        double gap = std::max (grid.step, p.rate.stepSeconds (bpm)), phys = 0.0, amp = 1.0;
        int64_t last = grid.nearest (hitTime);
        std::mt19937 rng (p.seed * 2654435761u + 17u);
        int n = 0;
        most = std::min (most, std::max (1, p.maxBounces));
        while (n < most)
        {
            phys += gap;
            amp *= softer;                                      // each bounce a bit softer (a ball's impacts, heard)
            int64_t idx = grid.nearest (hitTime + phys);
            if (idx <= last) idx = last + 1;                    // never before the last landing: the roll
            last = idx;
            Bounce b {};
            b.t = grid.timeOf (idx);
            b.gain = b.hard = (float) amp;
            const float u = (float) (rng() >> 8) * (2.0f / 16777216.0f) - 1.0f;
            b.pan = std::min (1.0f, std::max (-1.0f, p.panCenter + p.panRandom * u));
            if (n < BounceParams::kPlaced && p.panAt[(size_t) n] != 0) b.pan = ((float) p.panAt[(size_t) n] - 128.0f) / 127.0f;
            out[n++] = b;
            gap *= e;
            if (amp < 0.003 || gap < 0.12 * grid.step) break;   // it has all but stopped
        }
        // the path: a steady speed from start to end over the whole bounce, but for the ones placed by hand
        const double span = n == 0 ? 1.0 : std::max (1.0e-3, out[n - 1].t - hitTime);
        const float rNear = std::max (0.5f, std::min (p.distStart, p.distEnd));
        for (int k = 0; k < n; ++k)
        {
            auto& b = out[k];
            const float u = (float) ((b.t - hitTime) / span);
            b.dist = std::max (0.3f, p.distStart + (p.distEnd - p.distStart) * u);
            if (k < BounceParams::kPlaced && p.distAt[(size_t) k] != 0) b.dist = BounceParams::metresOf (p.distAt[(size_t) k]);
            b.gain *= std::pow (rNear / std::max (b.dist, rNear * 0.5f), 0.7f);
            b.width = p.width * std::min (1.6f, std::max (0.08f, std::sqrt (1.0f / b.dist) * 1.2f));
        }
        return n;
    }
    // How much faster the k-th bounce (from 0) plays, by the steps from each one to the next: two octaves either way at most.
    static float pitchOf (const BounceParams& p, int k) noexcept { return p.climb == 0.0f ? 1.0f : std::exp2 (std::max (-24.0f, std::min (24.0f, p.climb * (float) (k + 1))) / 12.0f); }
    // How dull a bounce is, by the air it has crossed: a one-pole's coefficient.
    static float airOf (float dist, float fs) noexcept
    {
        if (dist <= 1.0f) return 1.0f;
        const float fc = std::min (0.45f * fs, std::max (1500.0f, 20000.0f / (1.0f + (dist - 1.0f) / 12.0f)));
        return 1.0f - std::exp (-6.2831853f * fc / fs);
    }

    // Adds the bounces of one hit into out (out[0] is time 0). hit starts at hitTime. roomSend: mono, adds.
    void render (const BounceParams& p, const std::vector<Bounce>& bounces, double hitTime,
                 const float* hitL, const float* hitR, int hitLen, float fs,
                 float* outL, float* outR, float* roomSend, int outLen) const
    {
        if (bounces.empty() || hitLen < 4) return;
        // the ball's flight: landing points in the plane (the hit itself is the first, at the start distance)
        struct Pt { double t; float x, y; };
        std::vector<Pt> path;
        path.push_back ({ hitTime, p.distStart * std::sin (p.panCenter * 1.4f), p.distStart * std::cos (p.panCenter * 1.4f) });
        for (const auto& b : bounces) path.push_back ({ b.t, b.dist * std::sin (b.pan * 1.4f), b.dist * std::cos (b.pan * 1.4f) });
        const float kappa = 1.0f + 79.0f * p.speed * p.speed;   // how much faster than life it travels
        auto distanceAt = [&] (double t) -> double
        {
            if (t <= path.front().t) return std::hypot ((double) path.front().x, (double) path.front().y, (double) kEar);
            size_t i = 1;
            while (i < path.size() && path[i].t < t) ++i;
            if (i >= path.size()) { const auto& q = path.back(); return std::hypot ((double) q.x, (double) q.y, (double) kEar); }
            const auto& a = path[i - 1]; const auto& b = path[i];
            const double G = std::max (1.0e-4, b.t - a.t), s = t - a.t, u = s / G;
            const double x = a.x + (b.x - a.x) * u, y = a.y + (b.y - a.y) * u;
            const double z = 0.5 * kGravity * G * s - 0.5 * kGravity * s * s;   // the arc: up and back down in G
            return std::hypot (x, y, z - kEar);
        };
        const double h = 1.0 / fs;
        for (const auto& b : bounces)
        {
            const int64_t start = (int64_t) std::llround (b.t * fs);
            const int len = (int) std::min ((double) p.tail * fs, (double) outLen - (double) start);
            if (len <= 0 || start < 0) continue;
            const float air = airOf (b.dist, fs);
            const float gl = std::sqrt (std::max (0.0f, 0.5f * (1.0f - b.pan))) * 1.41421356f;
            const float gr = std::sqrt (std::max (0.0f, 0.5f * (1.0f + b.pan))) * 1.41421356f;
            const float g = b.gain * p.wet;
            const float send = p.room * b.gain * std::min (3.0f, std::sqrt (b.dist / std::max (0.5f, std::min (p.distStart, p.distEnd))));   // the room hears a far one nearly as well
            const int fadeLen = (int) (0.05f * fs);
            double q = 0.0, dPrev = distanceAt (b.t);
            float lpL = 0, lpR = 0;
            for (int n = 0; n < len; ++n)
            {
                const double t = b.t + (n + 1) * h;
                const double d = distanceAt (t);
                const double vr = (d - dPrev) * fs; dPrev = d;          // m/s, away is positive
                const double rho = std::min (4.0, std::max (0.25, 1.0 / std::max (0.05, 1.0 + kappa * vr / kSpeedOfSound)));      // (faster than its own sound: as high as it goes)
                if (q >= hitLen - 2) break;
                float l = cubic (hitL, hitLen, q), r = cubic (hitR, hitLen, q);
                q += rho;
                const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * b.width;
                l = mid + side; r = mid - side;
                lpL += air * (l - lpL); lpR += air * (r - lpR);
                float env = 1.0f;
                if (n > len - fadeLen) env = (float) (len - n) / (float) fadeLen;
                const int64_t o = start + n;
                if (o >= outLen) break;
                outL[o] += g * env * lpL * gl;
                outR[o] += g * env * lpR * gr;
                if (roomSend) roomSend[o] += send * env * 0.5f * (lpL + lpR);
            }
        }
    }

private:
    static float cubic (const float* x, int n, double pos) noexcept
    {
        const int i = (int) pos; const float f = (float) (pos - i);
        auto at = [&] (int k) { return x[std::min (n - 1, std::max (0, k))]; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};
} // namespace nb
