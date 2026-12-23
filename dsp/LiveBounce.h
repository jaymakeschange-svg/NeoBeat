// NeoBeat 3.1 — Bounce Delay, live: one hit's bounces, played as they land.
//
//   Where   BounceDelay::lay says where every bounce lands. A knob that moves lays the ones still in the air again; the
//           ones that sound keep the moment they landed and slide to their new level, side, width, dullness and pitch
//           within a few milliseconds. Nothing clicks, and the change is heard at once.
//   Pitch   one ball, so one speed: every bounce that sounds is read at the pitch the ball's flight gives at that moment.
//   3D      what two ears would hear: the far ear a little later (up to 0.6 ms) and duller. And a mono sound opens out as
//           it comes close, by a few short echoes that the two sides carry with opposite sign, so they are gone again when
//           the sides are added up.
//   Room    the first echoes of the walls, then a soft tail. The room hears a far bounce nearly as well as a near one, so
//           the further the ball is, the more room there is to it.
//   Surface what it lands on: every landing strikes it, as hard as the ball comes down (BounceSurface.h).
//   Climb   every bounce a step higher or lower than the last.
//   Mix     Low cut leaves the bass to the hit; Duck makes the bounces step back when the lane's next hit lands.
//
// Real-time rules: prepare() allocates everything; start(), update() and process() never allocate, lock or wait.
#pragma once

#include "../shared/StereoRoom.h"
#include "BounceDelay.h"
#include "BounceSurface.h"
#include "HitView.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace nb
{
// The space around one hit's bounces: only taken when a bounce needs it (3D or Room above 0).
class BounceSpace
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        walls.prepare (sr); tail.prepare (sr);
        size = 1; while (size < (int) (0.02f * sr)) size <<= 1;
        side.assign ((size_t) size, 0.0f);
        static constexpr float ms[kEchoes] = { 2.9f, 5.3f, 8.3f, 12.1f }, dl[kSoft] = { 2.3f, 5.1f, 7.7f }, dr[kSoft] = { 2.7f, 4.7f, 8.3f };
        for (int i = 0; i < kEchoes; ++i) at[i] = (int) (ms[i] * 0.001f * sr);
        for (int i = 0; i < kSoft; ++i) { sl[i] = (int) (dl[i] * 0.001f * sr); sR[i] = (int) (dr[i] * 0.001f * sr); }
        lowCoef = 1.0f - std::exp (-6.2831853f * 220.0f / sr);
        lines.assign ((size_t) (2 * kSoft * size), 0.0f);
    }
    // a hit begins: silence, and a room as big as the ball's longest way
    void clear (float farthest) noexcept
    {
        walls.reset(); tail.clear();
        std::fill (side.begin(), side.end(), 0.0f); std::fill (lines.begin(), lines.end(), 0.0f);
        w = 0; low = 0.0f;
        const float big = std::min (1.0f, std::max (0.0f, std::log2 (std::max (1.0f, farthest)) / 5.3f));       // 1 m .. 40 m
        walls.configure (0.45f + 1.1f * big, 6500.0f, 160.0f);
        tail.set (0.5f + 0.5f * big, 0.35f + 1.5f * big, 5200.0f - 1400.0f * big);
        seconds = 0.35f + 1.5f * big;
    }
    float tailSeconds() const noexcept { return seconds; }

    // the opening out of a mono sound: the same short echoes, plus on the left and minus on the right
    void open (const float* x, float* l, float* r, int m) noexcept
    {
        const int mask = size - 1;
        static constexpr float g[kEchoes] = { 0.55f, -0.46f, 0.38f, -0.30f };
        for (int i = 0; i < m; ++i)
        {
            low += lowCoef * (x[i] - low);
            side[(size_t) ((w + i) & mask)] = x[i] - low;                     // the bass stays in the middle
            float s = 0.0f; for (int k = 0; k < kEchoes; ++k) s += g[k] * side[(size_t) ((w + i - at[k]) & mask)];
            l[i] += s; r[i] -= s;
        }
    }
    // the room: adds what it answers, at this level (from .. to over the m samples)
    void room (const float* inL, const float* inR, float* l, float* r, int m, float from, float to) noexcept
    {
        float a[kMost], b[kMost], tl[kMost] = {}, tr[kMost] = {};
        const int mask = size - 1; const float d = (to - from) / (float) m;
        for (int i = 0; i < m; ++i)
        {
            // rubbed smooth before the tail, so a sharp hit does not rattle in it
            float x = inL[i], y = inR[i];
            for (int k = 0; k < kSoft; ++k) { x = soft (&lines[(size_t) (k * size)], sl[k], (w + i) & mask, mask, x); y = soft (&lines[(size_t) ((kSoft + k) * size)], sR[k], (w + i) & mask, mask, y); }
            a[i] = x; b[i] = y;
        }
        tail.process (a, b, tl, tr, m);
        for (int i = 0; i < m; ++i)
        {
            float el = 0.0f, er = 0.0f; walls.process (0.5f * (inL[i] + inR[i]), el, er);
            const float g = from + d * (float) (i + 1);
            l[i] += g * (0.42f * el + 0.5f * tl[i]); r[i] += g * (0.42f * er + 0.5f * tr[i]);
        }
    }
    void step (int m) noexcept { w = (w + m) & (size - 1); }

    static constexpr int kMost = 16;                 // samples a call, at most
private:
    static float soft (float* line, int delay, int i, int mask, float x) noexcept
    {
        const float d = line[(i - delay) & mask], v = x - 0.6f * d;
        line[i] = v; return d + 0.6f * v;
    }
    static constexpr int kEchoes = 4, kSoft = 3;
    float sr = 48000.0f, low = 0.0f, lowCoef = 0.03f, seconds = 1.0f;
    int size = 1024, w = 0, at[kEchoes] {}, sl[kSoft] {}, sR[kSoft] {};
    std::vector<float> side, lines;
    nsr::EarlyReflections walls; nsr::RoomVerb tail;
};

class BounceSpacePool
{
public:
    void prepare (int count, float sr) { blocks = std::vector<Block> ((size_t) count); for (auto& b : blocks) b.space.prepare (sr); }
    BounceSpace* acquire() noexcept { for (auto& b : blocks) if (! b.used) { b.used = true; return &b.space; } return nullptr; }
    void release (BounceSpace* p) noexcept { for (auto& b : blocks) if (&b.space == p) b.used = false; }
private:
    struct Block { BounceSpace space; bool used = false; };
    std::vector<Block> blocks;
};

class LiveBounce
{
public:
    void prepare (float sampleRate, BounceSpacePool* spaces, const RollBody* bodies = nullptr, int numBodies = 0) noexcept { sr = sampleRate; pool = spaces; space = nullptr; floor.prepare (sr, bodies, numBodies); earMax = std::min ((float) kEar - 3.0f, 0.00066f * sr); }

    // bpm and hitSeconds (the hit's place in the song) put the bounces on the swung grid. wetOnly: without the hit itself.
    void start (const BounceParams& settings, bool wetOnly, double bpmNow, double hitSeconds) noexcept
    {
        release();
        p = settings; bpm = bpmNow; hitTime = hitSeconds;
        plan();
        for (auto& b : ringing) b.on = false;
        now = 0; next = 0; seg = 1; last = -1.0e9; bend = 0.0; heardSpeed = 1.0; sounding = 0; ended = false;
        dryTo = wetOnly ? 0.0f : 1.0f; dry = dryTo; roomNow = p.space; roomLeft = 0; opened = 0;
        floor.clear(); floor.set (p.surface, p.size); dice = p.seed * 7919u + 1u + (uint32_t) std::llround (hitSeconds * 1000.0) * 31u; hitLoud = 0.0f; sendRatio = 1.0f;
        cut = {}; cutNow = cutOf (p.lowCut); cutting = p.lowCut > 20.5f; stepBack = stepTo = 0.0f; backFor = 0;
        takeSpace();
    }
    // new settings, while it plays
    void update (const BounceParams& settings, bool wetOnly) noexcept
    {
        const bool same = settings == p;
        dryTo = wetOnly ? 0.0f : 1.0f;
        if (same) return;
        p = settings; plan();
        floor.set (p.surface, p.size); cutting = cutting || p.lowCut > 20.5f;
        // what sounds: from what is heard now to what it should be, in a few milliseconds
        for (auto& r : ringing)
        {
            if (! r.on) continue;
            const Parts a = aimOf (r, r.n);
            for (size_t k = 0; k < kParts; ++k) r.off[k] = r.now[k] - a[k];
            r.glide = (int) (0.045f * sr);
        }
        const double t = (double) now / sr;
        seg = 1; findArc (t); bend = heardSpeed - speedOf (recede (t));
        // the next to land: the first still ahead, and not so close behind the last that one bounce is heard as two
        next = 0;
        while (next < count && (where[(size_t) next].t < t || where[(size_t) next].t < last + 0.4 * gridStep)) ++next;
        takeSpace();
    }
    // the lane's next hit lands: the bounces make room for it
    void nextHit() noexcept { backFor = (int) (0.05f * sr); }
    void release() noexcept { if (space != nullptr && pool != nullptr) pool->release (space); space = nullptr; }
    bool finished() const noexcept { return ended; }

    // in and out may be the same memory
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const HitView& hit, bool inputDone) noexcept
    {
        for (int i = 0; i < n;)
        {
            // as far as the next landing, and no more than a slice
            int m = std::min (n - i, kSlice - (int) (now & (kSlice - 1)));
            while (next < count)
            {
                const int64_t at = std::llround (where[(size_t) next].t * sr);
                if (at > now) { m = (int) std::min<int64_t> (m, at - now); break; }
                land (next++, hit);
            }
            float l[kSlice] = {}, r[kSlice] = {};
            slice (l, r, m, n - i, hit);
            if (cutting) lowCut (l, r, m);
            if (backFor > 0 || stepBack > 0.0f || stepTo > 0.0f) duck (l, r, m);
            const float c = dry == dryTo ? 0.0f : 1.0f - std::exp (-1.0f / (0.005f * sr));
            for (int j = 0; j < m; ++j)
            {
                dry += c * (dryTo - dry);
                const float x = inL[i + j], y = inR[i + j];
                outL[i + j] = l[j] + dry * x; outR[i + j] = r[j] + dry * y;
            }
            if (std::fabs (dryTo - dry) < 1.0e-4f) dry = dryTo;
            i += m; now += m;
        }
        if (inputDone && next >= count && sounding == 0 && roomLeft <= 0 && ! floor.ringing()) ended = true;
        if (inputDone && now > lastEnd) ended = true;                                // whatever happens, it ends
    }

private:
    static constexpr int kSlice = BounceSpace::kMost, kEar = 128, kVoices = 40, kMost = BounceDelay::kMost;
    // everything a bounce is heard with: its level in each ear, how wide, how dull in each ear, which ear is late (in
    // samples: + the left, - the right), and what it gives to the room and to the opening out
    enum : size_t { GainL, GainR, Width, AirL, AirR, Late, Send, Open, kParts };
    using Parts = std::array<float, kParts>;
    struct Landing { double t = 0.0; Parts parts {}; float hard = 0.0f, pitch = 1.0f; };
    struct Point { double t = 0.0; float x = 0.0f, y = 0.0f; };
    struct Ringing
    {
        bool on = false; int k = 0, n = 0, glide = 0, w = 0;
        double q = 0.0;                              // where it reads the hit
        float pitch = 1.0f;                          // how much faster than the ball's own pitch (Climb)
        Parts now {}, off {};                        // as it is heard, and what is left of the last change
        float zl = 0.0f, zr = 0.0f;
        std::array<float, kEar> el {}, er {};        // what each ear is about to hear, for the one that hears it later
    };

    void plan() noexcept
    {
        std::array<Bounce, kMost> b;
        count = BounceDelay::lay (p, bpm, hitTime, 0.0, b.data(), kMost);
        path[0] = { 0.0, p.distStart * std::sin (p.panCenter * 1.4f), p.distStart * std::cos (p.panCenter * 1.4f) };       // the hit itself
        const float rNear = std::max (0.5f, std::min (p.distStart, p.distEnd)), full = 1.4f + std::sin (1.4f);
        for (int k = 0; k < count; ++k)
        {
            const Bounce& q = b[(size_t) k]; Landing& a = where[(size_t) k];
            a.t = q.t - hitTime; a.hard = q.hard; a.pitch = BounceDelay::pitchOf (p, k);
            path[(size_t) k + 1] = { a.t, q.dist * std::sin (q.pan * 1.4f), q.dist * std::cos (q.pan * 1.4f) };
            const float g = q.gain * p.wet, away = std::fabs (q.pan), D = p.around;
            const float farther = 0.11f * D * away * away, near2 = 0.5f * (1.0f + away), far2 = 0.5f * (1.0f - away) + farther, norm = 2.0f / (near2 + far2);
            const float gn = g * std::sqrt (near2 * norm), gf = g * std::sqrt (far2 * norm);
            const float air = BounceDelay::airOf (q.dist, sr), dull = D * away <= 0.0f ? air : duller (air, 3000.0f / (D * away));
            const float late = D * earMax * (1.4f * away + std::sin (1.4f * away)) / full;
            const bool right = q.pan > 0.0f;          // it stands on the right: the left ear is the far one
            a.parts[GainL] = right ? gf : gn; a.parts[GainR] = right ? gn : gf; a.parts[Width] = q.width;
            a.parts[AirL] = right ? dull : air; a.parts[AirR] = right ? air : dull; a.parts[Late] = right ? late : -late;
            a.parts[Send] = g * std::min (3.0f, std::sqrt (q.dist / rNear));
            a.parts[Open] = D * g * std::min (1.0f, q.width);
        }
        kappa = 1.0 + 79.0 * (double) p.speed * p.speed;                          // how much faster than life it travels
        RateSpec gr = p.rate; gr.beats = p.gridBeats; gr.ms = p.gridMs; gridStep = std::max (1.0e-3, gr.stepSeconds (bpm));
        tailLen = std::max (16, (int) ((double) p.tail * sr)); fadeLen = std::max (1, std::min (tailLen / 2, (int) (0.05f * sr)));
        lastEnd = (int64_t) (((count > 0 ? where[(size_t) count - 1].t : 0.0) + p.tail + 8.0) * sr);
        farthest = std::max (p.distStart, p.distEnd);
    }
    // a one-pole's coefficient with this much more taken off the top
    float duller (float air, float hz) const noexcept
    {
        const float a = 1.0f - std::exp (-6.2831853f * std::min (hz, 0.45f * sr) / sr);
        return air >= 1.0f ? a : 1.0f / (1.0f / air + 1.0f / a - 1.0f);
    }

    // the arc between two landings the ball is on at t
    void findArc (double t) noexcept { while (seg <= count && path[(size_t) seg].t <= t) ++seg; }
    // how fast it goes away from the listener there, at t (m/s)
    double recede (double t) const noexcept
    {
        if (seg > count || count == 0) return 0.0;                               // it lies still
        const Point& a = path[(size_t) seg - 1]; const Point& b = path[(size_t) seg];
        const double G = std::max (1.0e-4, b.t - a.t), s = std::min (G, std::max (0.0, t - a.t));
        const double vx = (b.x - a.x) / G, vy = (b.y - a.y) / G, x = a.x + vx * s, y = a.y + vy * s;
        const double z = 0.5 * BounceDelay::kGravity * s * (G - s) - BounceDelay::kEar, vz = 0.5 * BounceDelay::kGravity * (G - 2.0 * s);
        return (x * vx + y * vy + z * vz) / std::sqrt (x * x + y * y + z * z + 1.0e-9);
    }
    double speedOf (double away) const noexcept { return std::min (4.0, std::max (0.25, 1.0 / std::max (0.05, 1.0 + kappa * away / BounceDelay::kSpeedOfSound))); }

    // where the settings want a bounce to be, n samples after it landed (a bounce there is no longer room for goes)
    Parts aimOf (const Ringing& r, int n) const noexcept
    {
        Parts a = count > 0 ? where[(size_t) std::min (r.k, count - 1)].parts : r.now;
        const float env = r.k >= count || n >= tailLen ? 0.0f : n > tailLen - fadeLen ? (float) (tailLen - n) / (float) fadeLen : 1.0f;
        for (size_t k : { GainL, GainR, Send, Open }) a[k] *= env;
        return a;
    }
    void land (int k, const HitView& hit) noexcept
    {
        Ringing* r = nullptr; int oldest = -1;
        for (auto& c : ringing) { if (! c.on) { r = &c; break; } if (c.n > oldest) { oldest = c.n; r = &c; } }
        r->on = true; r->k = k; r->n = 0; r->glide = 0; r->w = 0; r->q = 0.0; r->zl = r->zr = 0.0f; r->off = {};
        r->el.fill (0.0f); r->er.fill (0.0f);
        r->now = aimOf (*r, 0); r->pitch = where[(size_t) k].pitch;
        last = where[(size_t) k].t;
        if (p.surface > 0 && p.ring > 0.0f)
        {   // and what it lands on answers
            if (hitLoud <= 0.0f) hitLoud = loudOf (hit);
            const float g = 1.6f * p.ring * hitLoud, a = r->now[GainL] / std::max (1.0e-6f, where[(size_t) k].hard), b = r->now[GainR] / std::max (1.0e-6f, where[(size_t) k].hard);
            floor.strike (where[(size_t) k].hard, g * a * std::sqrt (where[(size_t) k].hard), g * b * std::sqrt (where[(size_t) k].hard), dice);
            sendRatio = r->now[Send] / std::max (1.0e-6f, 0.5f * (r->now[GainL] + r->now[GainR]));
        }
        if (opened == 0 && space != nullptr) opened = 1 + monoOf (hit);
    }
    // how loud the ear finds the hit in its first moments: what is below 150 Hz counts little
    float loudOf (const HitView& hit) const noexcept
    {
        const int n = std::min (hit.len, (int) (0.06f * sr)); double e = 0.0; float low = 0.0f, most = 0.0f; if (n < 8) return 0.1f;
        const float c = 1.0f - std::exp (-6.2831853f * 150.0f / sr);
        for (int i = 0; i < n; ++i) { const float x = 0.5f * (hit.l[i] + hit.r[i]); low += c * (x - low); const float y = std::fabs (x - low); e += (double) y * y; most = std::max (most, y); }
        return std::min (most, 3.0f * (float) std::sqrt (e / n)) + 1.0e-6f;
    }
    float cutOf (float hz) const noexcept { return 1.0f - std::exp (-6.2831853f * (hz > 20.5f ? hz : 1.0f) / sr); }
    // twelve decibels an octave off the bottom; the corner glides
    void lowCut (float* l, float* r, int m) noexcept
    {
        cutNow += (cutOf (p.lowCut) - cutNow) * std::min (1.0f, (float) m / (0.010f * sr));
        for (int j = 0; j < m; ++j)
        {
            cut[0] += cutNow * (l[j] - cut[0]); float x = l[j] - cut[0]; cut[1] += cutNow * (x - cut[1]); l[j] = x - cut[1];
            cut[2] += cutNow * (r[j] - cut[2]); float y = r[j] - cut[2]; cut[3] += cutNow * (y - cut[3]); r[j] = y - cut[3];
        }
    }
    // out of the way in a few milliseconds, and back over the next steps
    void duck (float* l, float* r, int m) noexcept
    {
        const float to = backFor > 0 ? p.duck : 0.0f, slow = std::min (0.45f, std::max (0.10f, 1.2f * (float) gridStep)); backFor -= m;
        const float was = stepBack, quick = 1.0f - std::exp (-(float) m / (0.0025f * sr));
        stepTo += (to - stepTo) * (to > stepTo ? quick : 1.0f - std::exp (-(float) m / (slow * sr))); stepBack += quick * (stepTo - stepBack);      // (one after the other: it sets off softly)
        if (to <= 0.0f && stepTo < 1.0e-3f && stepBack < 1.0e-3f) stepBack = stepTo = 0.0f;
        for (int j = 0; j < m; ++j) { const float d = was + (stepBack - was) * (float) (j + 1) / (float) m, g = (1.0f - d) * (1.0f - 0.7f * d); l[j] *= g; r[j] *= g; }
    }
    // how close to mono the hit is: 0 (wide already) .. 100
    static int monoOf (const HitView& hit) noexcept
    {
        if (hit.l == hit.r || hit.len < 8) return 100;
        double mid = 1.0e-12, side = 0.0;
        for (int i = 0; i < std::min (hit.len, 8192); i += 4) { const double a = hit.l[i] + hit.r[i], b = hit.l[i] - hit.r[i]; mid += a * a; side += b * b; }
        return (int) (100.0 * std::max (0.0, 1.0 - 5.0 * side / mid));
    }

    void slice (float* l, float* r, int m, int left, const HitView& hit) noexcept
    {
        // the ball's flight through this slice: how far each bounce is read on from where it was
        const double h = 1.0 / sr, t0 = (double) now * h, t1 = t0 + m * h;
        findArc (0.5 * (t0 + t1));                   // (a landing falls between two samples; the slice belongs to the arc its middle is on)
        double a = speedOf (recede (t0)), b = speedOf (recede (t1));
        if (bend != 0.0)
        {
            a += bend; bend *= std::exp (-(double) m / (0.012 * sr)); b += bend;
            if (std::fabs (bend) < 1.0e-5) bend = 0.0;
        }
        heardSpeed = b;
        float step[kSlice]; const double d = (b - a) / m, way = (a + 0.5 * d * m) * m;
        const float turn = 1.0f - std::exp (-(float) m / (0.012f * sr));
        for (int j = 0; j < m; ++j) step[j] = (float) ((a + 0.5 * d * j) * j);

        float sendL[kSlice] = {}, sendR[kSlice] = {}, open[kSlice] = {};
        const bool room = space != nullptr && (p.space > 0.0f || roomNow > 0.0f), widen = space != nullptr && opened > 1;
        sounding = 0;
        const bool there = hit.final || (hit.l != nullptr && hit.r != nullptr && hit.len > 3);      // (else there is nothing of the hit to read yet)
        for (auto& v : ringing)
        {
            if (! v.on || ! there) continue;
            if (const float to = where[(size_t) std::min (v.k, std::max (0, count - 1))].pitch; to != v.pitch && count > 0) v.pitch = std::fabs (to - v.pitch) < 1.0e-4f ? to : v.pitch + turn * (to - v.pitch);
            float scale = v.pitch; const double whole = way * scale;
            if (hit.final) { if (v.q + whole >= hit.len - 3) { finish (v, l, r, m, hit, step, room ? sendL : nullptr, sendR, widen ? open : nullptr); continue; } }
            else
            {   // the hit is still coming in: no faster than it does
                const double ready = std::max (0.0, (double) hit.len - 4.0 - v.q) * m / std::max (m, left);
                if (whole > ready) scale *= (float) (ready / whole);
            }
            ++sounding;
            ring (v, hit, step, scale, l, r, m, room ? sendL : nullptr, sendR, widen ? open : nullptr);
            v.q += way * scale;
        }
        if (floor.ringing())
        {
            float x[kSlice] = {}, y[kSlice] = {}; floor.run (x, y, m);
            for (int j = 0; j < m; ++j) { l[j] += x[j]; r[j] += y[j]; }
            if (room) for (int j = 0; j < m; ++j) { sendL[j] += sendRatio * x[j]; sendR[j] += sendRatio * y[j]; }
        }
        if (space == nullptr) return;
        if (widen) { const float g = 0.01f * (float) (opened - 1); for (int j = 0; j < m; ++j) open[j] *= g; space->open (open, l, r, m); }
        if (room || roomLeft > 0)
        {
            const float to = std::fabs (p.space - roomNow) < 1.0e-4f ? p.space : roomNow + (p.space - roomNow) * (1.0f - std::exp (-(float) m / (0.008f * sr)));
            space->room (sendL, sendR, l, r, m, roomNow, to); roomNow = to;
        }
        space->step (m);
        if (sounding > 0 || floor.ringing()) roomLeft = (int) ((p.space > 0.0f ? space->tailSeconds() : 0.02f) * sr); else roomLeft -= m;
    }
    // its last few samples: the hit ends inside this slice
    void finish (Ringing& v, float* l, float* r, int m, const HitView& hit, const float* step, float* sendL, float* sendR, float* open) noexcept
    {
        int k = 0; while (k < m && v.q + step[k] * v.pitch < hit.len - 3) ++k;
        if (k > 0) ring (v, hit, step, v.pitch, l, r, k, sendL, sendR, open);
        v.on = false;
    }
    // m samples of one bounce, added to what the two ears hear
    void ring (Ringing& v, const HitView& hit, const float* step, float scale, float* l, float* r, int m, float* sendL, float* sendR, float* open) noexcept
    {
        Parts to = aimOf (v, v.n + m);
        if (v.glide > 0)
        {
            v.glide -= m;
            const float keep = v.glide > 0 ? std::exp (-(float) m / (0.006f * sr)) : 0.0f;
            for (size_t k = 0; k < kParts; ++k) { v.off[k] *= keep; to[k] += v.off[k]; }
        }
        const float s = 1.0f / (float) m; Parts d; for (size_t k = 0; k < kParts; ++k) d[k] = (to[k] - v.now[k]) * s;
        // the hit, read at the ball's pitch
        float x[kSlice], y[kSlice]; const bool mono = hit.l == hit.r;
        const int i0 = (int) v.q; const float f0 = (float) (v.q - i0);
        const float* pl = hit.l + i0; const float* pr = hit.r + i0;
        for (int j = 0; j < m; ++j)
        {
            const float at = f0 + step[j] * scale; const int i = (int) at; const float f = at - (float) i;
            const int b4 = i0 + i > 0 ? i - 1 : i;
            x[j] = cubic4 (pl[b4], pl[i], pl[i + 1], pl[i + 2], f);
            if (! mono) y[j] = cubic4 (pr[b4], pr[i], pr[i + 1], pr[i + 2], f);
        }
        // its width, and the air it has crossed to each ear
        float zl = v.zl, zr = v.zr;
        if (mono)
            for (int j = 0; j < m; ++j)
            {
                const float t = (float) (j + 1);
                zl += (v.now[AirL] + d[AirL] * t) * (x[j] - zl); zr += (v.now[AirR] + d[AirR] * t) * (x[j] - zr);
                x[j] = zl; y[j] = zr;
            }
        else
            for (int j = 0; j < m; ++j)
            {
                const float t = (float) (j + 1), mid = 0.5f * (x[j] + y[j]), side = 0.5f * (x[j] - y[j]) * (v.now[Width] + d[Width] * t);
                zl += (v.now[AirL] + d[AirL] * t) * (mid + side - zl); zr += (v.now[AirR] + d[AirR] * t) * (mid - side - zr);
                x[j] = zl; y[j] = zr;
            }
        v.zl = zl; v.zr = zr;
        // the ear that hears it later
        if (v.now[Late] != 0.0f || to[Late] != 0.0f)
            for (int j = 0; j < m; ++j)
            {
                const int w = v.w = (v.w + 1) & (kEar - 1);
                v.el[(size_t) w] = x[j]; v.er[(size_t) w] = y[j];
                const float late = v.now[Late] + d[Late] * (float) (j + 1);
                if (late > 0.0f) x[j] = behind (v.el, w, late); else if (late < 0.0f) y[j] = behind (v.er, w, -late);
            }
        for (int j = 0; j < m; ++j)
        {
            const float t = (float) (j + 1);
            l[j] += (v.now[GainL] + d[GainL] * t) * x[j]; r[j] += (v.now[GainR] + d[GainR] * t) * y[j];
        }
        if (sendL != nullptr) for (int j = 0; j < m; ++j) { const float g = v.now[Send] + d[Send] * (float) (j + 1); sendL[j] += g * x[j]; sendR[j] += g * y[j]; }
        if (open != nullptr) for (int j = 0; j < m; ++j) open[j] += (v.now[Open] + d[Open] * (float) (j + 1)) * 0.5f * (x[j] + y[j]);
        v.now = to; v.n += m;
        if (v.n >= tailLen && v.glide <= 0) v.on = false;
    }
    static float behind (const std::array<float, kEar>& line, int w, float late) noexcept
    {
        const int i = (int) late; const float f = late - (float) i;
        const float a = line[(size_t) ((w - i) & (kEar - 1))], b = line[(size_t) ((w - i - 1) & (kEar - 1))];
        return a + f * (b - a);
    }
    void takeSpace() noexcept
    {
        if (space != nullptr || pool == nullptr || (p.space <= 0.0f && p.around <= 0.0f)) return;
        if ((space = pool->acquire()) != nullptr) space->clear (farthest);
    }

    float sr = 48000.0f, earMax = 31.0f, farthest = 10.0f, dry = 1.0f, dryTo = 1.0f, roomNow = 0.0f;
    BounceSpacePool* pool = nullptr; BounceSpace* space = nullptr;
    BounceParams p; double bpm = 120.0, hitTime = 0.0, kappa = 1.0, gridStep = 0.125, last = -1.0e9, bend = 0.0, heardSpeed = 1.0;
    std::array<Landing, kMost> where {}; std::array<Point, kMost + 1> path {};
    std::array<Ringing, kVoices> ringing {};
    int count = 0, next = 0, seg = 1, sounding = 0, tailLen = 1, fadeLen = 1, roomLeft = 0, opened = 0;      // opened: 0 not looked at yet, else 1 + how mono the hit is
    int64_t now = 0, lastEnd = 0;
    bool ended = false;
    BounceSurface floor; uint32_t dice = 1; float hitLoud = 0.0f, sendRatio = 1.0f;                        // what it lands on
    std::array<float, 4> cut {}; float cutNow = 0.0f, stepBack = 0.0f, stepTo = 0.0f; bool cutting = false; int backFor = 0;       // Low cut and Duck
};

// The same effect, made ahead of time into a buffer, the hit itself with it: for a box of the Sample view.
struct BouncedHit
{
    static void render (const BounceParams& p, double bpm, double hitTime, const float* inL, const float* inR, int n, float fs, std::vector<float>& outL, std::vector<float>& outR,
                        const RollBody* bodies = nullptr, int numBodies = 0)
    {
        outL.clear(); outR.clear(); if (n < 8) return;
        BounceSpacePool spaces; spaces.prepare (1, fs);
        const auto live = std::make_unique<LiveBounce>(); live->prepare (fs, &spaces, bodies, numBodies); live->start (p, false, bpm, hitTime);
        std::array<float, 256> l, r; const HitView hit { inL, inR, n, true };
        for (int64_t at = 0; ! live->finished() && at < (int64_t) (60.0 * fs); at += (int64_t) l.size())
        {
            for (int i = 0; i < (int) l.size(); ++i) { const bool in = at + i < n; l[(size_t) i] = in ? inL[at + i] : 0.0f; r[(size_t) i] = in ? inR[at + i] : 0.0f; }
            live->process (l.data(), r.data(), l.data(), r.data(), (int) l.size(), hit, at >= n);
            outL.insert (outL.end(), l.begin(), l.end()); outR.insert (outR.end(), r.begin(), r.end());
        }
        live->release();
    }
};
} // namespace nb
