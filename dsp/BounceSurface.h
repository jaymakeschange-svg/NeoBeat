// NeoBeat 3.1 — what Bounce Delay's ball lands on: one object, struck again by every landing.
//
//   Bodies   the learned ones (a basketball, a bucket, a can ...): their strongest partials.
//   Latex    a stretched sheet: a membrane's partials, soon gone. A hard landing stretches it, so its pitch begins high and
//            falls back.
//   Water    answers with bubbles. Each sings at the pitch of its size (Minnaert: about 3.3 kHz for a radius of 1 mm), dies
//            the faster the smaller it is, and climbs a little on its way up (van den Doel).
//   A blow   is a soft one: the harder it comes down, the shorter the touch, and the brighter the ring.
//
// Real-time rules: no memory of its own to manage, no locks, no waiting.
#pragma once

#include "FastMath.h"
#include "RollBody.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nb
{
class BounceSurface
{
public:
    enum Kind { None, Rubber, Latex, Water, Bucket, Can, Metal, Pan, Pvc, Tube, kKinds };
    static const char* nameOf (int kind) noexcept
    {
        static const char* n[] = { "None", "Rubber", "Latex", "Water", "Bucket", "Can", "Metal", "Pan", "PVC pipe", "Tube" };
        return n[std::max (0, std::min ((int) kKinds - 1, kind))];
    }
    static constexpr int kMost = 16;                 // samples a call, at most

    // bodies: the learned ones, in the order basketball, bucket, can, clank, pan, PVC pipe, tube (none: plain ones are used)
    void prepare (float sampleRate, const RollBody* learned, int numLearned) noexcept { sr = sampleRate; bodies = learned; numBodies = numLearned; kind = None; clear(); }
    void clear() noexcept { lr = {}; li = {}; rr = {}; ri = {}; wait = {}; bend = 0.0f; left = 0; splash[0] = splash[1] = 0.0f; smooth = {}; }
    // another object, or another size of it: what still rings goes on at the new pitches
    void set (int newKind, float newSize) noexcept
    {
        newKind = std::max (0, std::min ((int) kKinds - 1, newKind)); newSize = std::max (0.25f, std::min (4.0f, newSize));
        if (newKind == kind && newSize == size) return;
        if (newKind != kind) wait = {};                                    // no bubble of an earlier time comes up later
        kind = newKind; size = newSize;
        if (kind == None || kind == Water) return;
        const Make m = makeOf (kind); touch = m.touch; bendBy = m.bend; bendFor = m.bendSeconds;
        double heard = 0.0; slowest = 1000.0f;
        for (size_t k = 0; k < kModes; ++k)
        {
            float f = 0.0f, a = 0.0f, d = 60.0f;
            if (kind == Latex)
            {   // a round membrane's partials; rubber swallows the high ones soon
                static constexpr float part[18] = { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.6f, 3.652f, 4.06f, 4.154f, 4.601f, 4.61f, 4.832f, 4.904f, 5.084f, 5.132f };
                if (k < 18) { f = 124.0f * part[k]; a = (k % 3 == 1 ? 0.7f : 1.0f) / (0.4f + 0.6f * part[k]); d = 19.0f + 15.0f * (part[k] - 1.0f) * part[k]; }
            }
            else if (const RollBody* b = bodyOf (kind)) { if ((int) k < b->count) { f = b->hz[k]; a = b->level[k]; d = b->fall[k]; } }
            else if (k < 8) { f = m.plain * (1.0f + 1.37f * (float) k + 0.31f * (float) (k * k)); a = 1.0f / (1.0f + 0.35f * (float) k); d = m.plainFall * (1.0f + 0.4f * (float) k); }
            a *= f * f / (f * f + m.low * m.low); d = std::max (f < 260.0f ? 11.0f : 2.6f, std::min (500.0f, d)) / std::sqrt (size); f /= size;
            if (f < 30.0f || f > 0.44f * sr) { f = 0.0f; a = 0.0f; }
            hz[k] = f; strong[k] = a; fall[k] = d; keep[k] = std::exp (-d / sr); climb[k] = 0.0f;
            if (a > 0.0f) { const double w = a * std::sqrt (ear (f)) / (1.0f + (f / touch) * (f / touch)); heard += w * w / (2.0 * d); slowest = std::min (slowest, d); }
        }
        const float even = heard > 0.0 ? (float) (0.105 / std::sqrt (heard)) : 0.0f;            // every object about as loud as the others: half way between what is measured and what the ear says
        for (auto& a : strong) a *= m.loud * std::min (even, 6.0f);
    }
    // a landing. blow: how hard (0..1); l and r: how loud it is in each ear
    void strike (float blow, float l, float r, uint32_t& dice) noexcept
    {
        if (kind == None || blow <= 0.0f || (l <= 0.0f && r <= 0.0f)) return;
        if (kind == Water) { pour (blow, l, r, dice); return; }
        const float corner = 1.0f / (touch * (0.35f + 0.75f * std::sqrt (blow)));
        for (size_t k = 0; k < kModes; ++k)
        {
            if (strong[k] <= 0.0f) continue;
            const float w = hz[k] * corner, a = strong[k] / (1.0f + w * w) * (0.88f + 0.24f * roll (dice));          // never quite the same spot
            lr[k] += a * l; rr[k] += a * r;
        }
        bend = std::min (1.5f * bendBy, bend + bendBy * blow);
        left = std::max (left, (int) (sr * std::min (3.0f, 9.0f / slowest)));
    }
    bool ringing() const noexcept { return left > 0; }
    // m samples of it, added
    void run (float* l, float* r, int m) noexcept
    {
        if (left <= 0) return;
        left -= m; if (left <= 0) { clear(); return; }
        const float dt = (float) m / sr;
        if (kind == Water) begin (m);
        const F4 turn (quick::kTurn / sr * (1.0f + bend)), one (1.0f), step (dt);
        F4 suml[kMost], sumr[kMost];
        for (size_t g = 0; g < kModes; g += 4)
        {
            const F4 f = F4::load (&hz[g]); F4 sn, cs; quick::sinCos (F4::least (F4 (3.0f), f * turn), sn, cs);
            const F4 k = F4::load (&keep[g]), c = k * cs, s = k * sn;
            F4 a = F4::load (&lr[g]), b = F4::load (&li[g]), d = F4::load (&rr[g]), e = F4::load (&ri[g]);
            for (int j = 0; j < m; ++j)
            {
                const F4 a2 = a * c - b * s, b2 = a * s + b * c, d2 = d * c - e * s, e2 = d * s + e * c;
                a = a2; b = b2; d = d2; e = e2; suml[j] += b; sumr[j] += e;
            }
            a.store (&lr[g]); b.store (&li[g]); d.store (&rr[g]); e.store (&ri[g]);
            (f * (one + F4::load (&climb[g]) * step)).store (&hz[g]);
        }
        for (int j = 0; j < m; ++j) { l[j] += sum (suml[j]); r[j] += sum (sumr[j]); }
        if (bend > 0.0f) { bend *= std::exp (-dt / bendFor); if (bend < 1.0e-4f) bend = 0.0f; }
        if (splash[0] + splash[1] > 1.0e-5f) spray (l, r, m);
    }

private:
    static constexpr size_t kModes = RollBody::kMost;
    using Modes = std::array<float, kModes>;
    // what it is: up to which frequency a hard landing makes it ring, and how far and how long a blow bends its pitch
    struct Make { float touch, bend, bendSeconds, plain, plainFall, low, loud; };          // low: a small thing does not carry what is below
    static Make makeOf (int kind) noexcept
    {
        static constexpr Make m[] = {
            { 2000, 0.0f, 1.0f, 0, 0, 0, 0 },                 { 1700, 0.05f, 0.016f, 95, 26, 60, 1.25f },    { 900, 0.34f, 0.045f, 0, 0, 90, 0.8f },     { 0, 0.0f, 1.0f, 0, 0, 0, 0 },
            { 2600, 0.012f, 0.03f, 210, 24, 90, 0.9f },       { 4200, 0.006f, 0.02f, 520, 20, 420, 1.1f },   { 7000, 0.0f, 0.02f, 690, 9, 480, 1.0f },   { 6000, 0.012f, 0.05f, 340, 6, 170, 1.2f },
            { 3400, 0.0f, 0.02f, 260, 30, 110, 0.9f },        { 3600, 0.0f, 0.02f, 310, 18, 420, 1.1f } };
        return m[std::max (0, std::min ((int) kKinds - 1, kind))];
    }
    const RollBody* bodyOf (int k) const noexcept
    {
        static constexpr int at[] = { -1, 0, -1, -1, 1, 2, 3, 4, 5, 6 };
        const int b = at[std::max (0, std::min ((int) kKinds - 1, k))]; return bodies != nullptr && b >= 0 && b < numBodies ? bodies + b : nullptr;
    }
    static float roll (uint32_t& d) noexcept { d ^= d << 13; d ^= d >> 17; d ^= d << 5; return (float) (d >> 8) * (1.0f / 16777216.0f); }
    static float sum (F4 x) noexcept { float v[4]; x.store (v); return v[0] + v[1] + v[2] + v[3]; }
    // how loud the ear finds a frequency (the A curve, 1 at 1 kHz)
    static double ear (double f) noexcept
    {
        const double s = f * f, a = 12194.0 * 12194.0;
        return 1.2589 * a * s * s / ((s + 20.6 * 20.6) * std::sqrt ((s + 107.7 * 107.7) * (s + 737.9 * 737.9)) * (s + a));
    }

    // ---- water: a splash, and the bubbles it leaves behind
    void pour (float blow, float l, float r, uint32_t& dice) noexcept
    {
        const int n = 6 + (int) (5.0f * std::sqrt (blow) * roll (dice) + 5.0f * blow); float after = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            size_t at = 0; float least = 1.0e9f;                                              // the quietest place
            for (size_t k = 0; k < kModes; ++k) { const float x = wait[k] > 0 ? 1.0e8f : std::fabs (lr[k]) + std::fabs (li[k]) + std::fabs (rr[k]) + std::fabs (ri[k]); if (x < least) { least = x; at = k; } }
            const float u = roll (dice), mm = size * (i == 0 ? (3.6f + 3.4f * u) * (0.55f + 0.45f * blow) : 0.9f * std::pow (6.5f, u * u));      // the first is the big one
            const float radius = 0.001f * std::max (0.25f, mm), d = 0.13f / radius + 0.0072f / (radius * std::sqrt (radius));
            const float f = std::min (0.4f * sr, 3.26f / radius), loud = 1.7f * std::pow (blow, 0.6f) * std::min (1.6f, std::sqrt (mm / 3.0f)) * (0.35f + 0.65f * roll (dice)), side = 0.6f * roll (dice) - 0.3f;
            after += i == 0 ? 0.004f * roll (dice) : -0.026f * std::log (std::max (0.02f, roll (dice)));
            lr[at] = li[at] = rr[at] = ri[at] = 0.0f; wait[at] = 1 + (int) (after * sr);
            hz[at] = f; keep[at] = std::exp (-d / sr); climb[at] = d * (i == 0 ? 0.06f + 0.07f * roll (dice) : 0.10f * roll (dice)); al[at] = loud * l * (1.0f - side); ar[at] = loud * r * (1.0f + side);
        }
        splash[0] += 1.5f * blow * l; splash[1] += 1.5f * blow * r; noise = dice | 1u;
        left = std::max (left, (int) (sr * (after + 0.5f)));
    }
    void begin (int m) noexcept { for (size_t k = 0; k < kModes; ++k) if (wait[k] > 0 && (wait[k] -= m) <= 0) { wait[k] = 0; lr[k] = al[k]; rr[k] = ar[k]; } }
    void spray (float* l, float* r, int m) noexcept
    {
        const float die = std::exp (-1.0f / (0.016f * sr)), a = 1.0f - std::exp (-quick::kTurn * 5200.0f / sr), b = 1.0f - std::exp (-quick::kTurn * 900.0f / sr);
        for (int j = 0; j < m; ++j)
        {
            const float x = 2.0f * roll (noise) - 1.0f, y = 2.0f * roll (noise) - 1.0f;
            smooth[0] += a * (x - smooth[0]); smooth[1] += a * (y - smooth[1]); smooth[2] += b * (smooth[0] - smooth[2]); smooth[3] += b * (smooth[1] - smooth[3]);
            l[j] += splash[0] * (smooth[0] - smooth[2]); r[j] += splash[1] * (smooth[1] - smooth[3]); splash[0] *= die; splash[1] *= die;
        }
    }

    float sr = 48000.0f, size = 1.0f, touch = 2000.0f, bend = 0.0f, bendBy = 0.0f, bendFor = 0.02f, slowest = 20.0f;
    const RollBody* bodies = nullptr; int numBodies = 0, kind = None, left = 0;
    Modes hz {}, strong {}, fall {}, keep {}, climb {}, lr {}, li {}, rr {}, ri {}, al {}, ar {};      // each partial: its pitch, how strong a blow makes it, how it dies; and how it stands now in each ear
    std::array<int, kModes> wait {};                                                               // a bubble that has yet to begin, in samples
    float splash[2] {}; std::array<float, 4> smooth {}; uint32_t noise = 1;
};
} // namespace nb
