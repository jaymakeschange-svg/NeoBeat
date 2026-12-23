// NeoBeat — MaterialLab space and gestures, in real time.
//
// A port of materiallab/spatial.py and gesture.py by Marbelite.
//   * Two listening points on the object (done in the voices: MaterialBody /
//     StretchVoice take the place's width and f_d).
//   * Surroundings: early reflections (sparse taps, different for each ear) and
//     a diffuse tail in 8 bands whose decay shortens with frequency; the two
//     points share the long wavelengths (coherence sinc(2 f d / c)). Generated
//     exactly as room_ir() does, then convolved (a shared bus per place).
//   * Distance (Chowning 1971): the direct sound falls as 1/r, the room only as
//     1/sqrt(r), air takes the highs; a moving object is delayed by r / c, so
//     it bends in pitch (Doppler).
//   * Gestures: one drawn stroke y(t) in [-1, 1] moves pitch, distance (log),
//     room send, width and pan together, each between its value at the bottom
//     and the top of the canvas. Bounces: each flight lasts e times the last,
//     each impact is e times slower (e = 0.79, measured from the wooden ball);
//     e > 1 is impossible: the object gains energy.
// These are what the Matrixxxer effects and the modulation matrix drive: the
// ObjectPlacer's controls (distance, width, send, pan) and the strike pitch are
// modulation destinations; a gesture is a modulation source.
#pragma once

#include "Butterworth.h"
#include "FastMath.h"
#include "LiveFft.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <random>
#include <vector>

namespace nb
{
constexpr float kSpeedOfSound = 343.0f;

// spatial.Space
struct PlaceSpec
{
    const char* name = "calibrated";
    float f_d = 12000.0f, q = 1.2f, width = 1.0f, distance = 1.0f, room = 6.0f, rt60 = 1.4f, hf_ratio = 0.35f;
    float wet = 0.3f, early = 0.15f, pan = 0.0f, ears = 0.6f;
};

// tools/stereo_demo.py PLACES (built on spatial.CALIBRATED)
inline PlaceSpec placePreset (int i)
{
    PlaceSpec c;   // calibrated
    switch (i)
    {
        case 0: c.name = "mono and dry"; c.width = 0.0f; c.wet = 0.0f; c.early = 0.0f; break;
        case 1: c.name = "calibrated"; break;
        case 2: c.name = "close and dry"; c.distance = 0.5f; c.wet = 0.12f; c.early = 0.08f; break;
        case 3: c.name = "far away"; c.distance = 12.0f; break;
        case 4: c.name = "small room"; c.room = 3.0f; c.rt60 = 0.45f; c.wet = 0.35f; break;
        case 5: c.name = "large hall"; c.room = 25.0f; c.rt60 = 3.2f; c.wet = 0.45f; c.early = 0.25f; break;
        case 6: c.name = "narrow"; c.width = 0.35f; break;
        case 7: c.name = "hyper-wide"; c.width = 2.2f; c.f_d = 4000.0f; break;
        default: break;
    }
    return c;
}
constexpr int kNumPlaces = 8;

// Energy of a unit direct sound heard in a place (direct 1/r^2, room (wet^2 + early taps)/r).
inline float placeEnergy (const PlaceSpec& sp)
{
    const float r = std::max (sp.distance, 0.2f);
    float early = 0.0f;
    for (int k = 0; k < 8; ++k) { const float g = sp.early * std::pow (0.8f, (float) k) / (1.0f + 0.6f * k); early += g * g; }
    return 1.0f / (r * r) + (sp.wet * sp.wet + early) / r;
}
// The learner's listening files were level-matched place by place; so is NeoBeat: a place changes
// where the object is, not how loud the pad is (gestures keep their own distance dynamics).
inline float placeMakeup (const PlaceSpec& sp)
{
    return std::sqrt (placeEnergy (placePreset (1)) / std::max (placeEnergy (sp), 1.0e-6f));
}

// spatial.room_ir: stereo impulse response of the surroundings.
inline void roomImpulse (double fs, const PlaceSpec& sp, std::vector<float>& left, std::vector<float>& right, uint32_t seed = 5)
{
    std::mt19937_64 rng (seed);
    std::uniform_real_distribution<double> uni (0.0, 1.0);
    std::normal_distribution<double> nd;
    const int n = (int) (fs * std::min (sp.rt60 * 1.6 + 0.1, 6.0));
    left.assign ((size_t) n, 0.0f); right.assign ((size_t) n, 0.0f);
    const double t0 = sp.room / kSpeedOfSound;
    for (int ch = 0; ch < 2; ++ch)
        for (int k = 0; k < 8; ++k)
        {
            const double delay = t0 * (0.35 + 1.4 * uni (rng)) * (1.0 + 0.25 * k);
            const int i = (int) (delay * fs);
            const double sgn = uni (rng) < 0.5 ? -1.0 : 1.0;
            if (i < n) (ch == 0 ? left : right)[(size_t) i] += (float) (sp.early * std::pow (0.8, k) * sgn / (1.0 + 0.6 * k));
        }
    const int start = (int) (t0 * 1.2 * fs);
    const int m = n - start;
    if (m <= 0 || sp.wet <= 0.0f) return;
    std::vector<double> w1 ((size_t) m), w2 ((size_t) m), tl ((size_t) m, 0.0), tr ((size_t) m, 0.0);
    for (auto& v : w1) v = nd (rng);
    for (auto& v : w2) v = nd (rng);
    const double top = std::min (18000.0, 0.45 * fs);
    double edges[9];
    for (int b = 0; b <= 8; ++b) edges[b] = 60.0 * std::pow (top / 60.0, b / 8.0);
    for (int b = 0; b < 8; ++b)
    {
        const double fc = std::sqrt (edges[b] * edges[b + 1]);
        const double x = std::min (1.0, std::max (0.0, std::log2 (fc / 500.0) / std::log2 (16.0)));
        const double rt = sp.rt60 * (1.0 - (1.0 - sp.hf_ratio) * x);
        const double arg = 2.0 * fc * sp.ears / kSpeedOfSound;
        double coh = arg == 0.0 ? 1.0 : std::sin (3.14159265358979 * arg) / (3.14159265358979 * arg);
        coh = std::min (1.0, std::max (0.0, coh));
        SosCascade fa (butterBandpass (2, edges[b], edges[b + 1], fs)), fb (butterBandpass (2, edges[b], edges[b + 1], fs));
        const double fall = std::exp (-6.91 / std::max (rt, 0.02) / fs); double env = 1.0;
        for (int i = 0; i < m; ++i, env *= fall)
        {
            const double a = fa.process (w1[(size_t) i]), c = fb.process (w2[(size_t) i]);
            tl[(size_t) i] += a * env;
            tr[(size_t) i] += (coh * a + std::sqrt (1.0 - coh * coh) * c) * env;
        }
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& tail = ch == 0 ? tl : tr;
        double e = 0;
        for (int i = 0; i < m; ++i) { tail[(size_t) i] *= std::min (1.0, (i / fs) / 0.01); e += tail[(size_t) i] * tail[(size_t) i]; }
        const double g = sp.wet / (std::sqrt (e) + 1e-12);
        auto& out = ch == 0 ? left : right;
        for (int i = 0; i < m; ++i) out[(size_t) (start + i)] += (float) (tail[(size_t) i] * g);
    }
}

// ---------------------------------------------------------------------------
// The room bus: mono in, stereo out, one block of 512 samples late
// ---------------------------------------------------------------------------
// What a place answers, cut into blocks and turned into spectra: the first 8192 samples in blocks of 512, the rest in
// blocks of 4096. Worked out once for a sample rate and shared by every room of that kind that is open, in every NeoBeat
// (each engine had its own: 27 MB, and a fifth of a second to make).
struct RoomShape
{
    static constexpr int kB = 512, kN = 2 * kB, kRow = kB + 4;                           // a row: 513 bins, and room for fours
    static constexpr int kBigB = 4096, kBigN = 2 * kBigB, kBigRow = kBigB + 4, kHead = kBigN / kB;
    int parts = 1, rest = 0;                  // how many blocks of each size
    std::vector<float> first, later;          // block after block: left (real, imaginary), right (real, imaginary)

    static std::shared_ptr<const RoomShape> of (double fs, const PlaceSpec& sp)
    {
        struct Kept { double fs; std::array<float, 6> what; std::weak_ptr<const RoomShape> shape; };
        static std::mutex mutex; static std::vector<Kept> kept;
        const std::array<float, 6> what { sp.room, sp.rt60, sp.hf_ratio, sp.wet, sp.early, sp.ears };
        std::lock_guard<std::mutex> lock (mutex);       // whoever asks for the same one meanwhile waits for it, and shares it
        for (const auto& k : kept) if (k.fs == fs && k.what == what) if (auto s = k.shape.lock()) return s;
        auto s = std::make_shared<const RoomShape> (fs, sp);
        kept.erase (std::remove_if (kept.begin(), kept.end(), [] (const Kept& k) { return k.shape.expired(); }), kept.end());
        kept.push_back ({ fs, what, s });
        return s;
    }

    RoomShape (double fs, const PlaceSpec& sp)
    {
        std::vector<float> l, r;
        roomImpulse (fs, sp, l, r);
        const int n = (int) l.size();
        parts = std::max (1, std::min (kHead, (n + kB - 1) / kB));
        rest = std::max (0, (n - kHead * kB + kBigB - 1) / kBigB);
        first.assign ((size_t) (4 * parts * kRow), 0.0f); later.assign ((size_t) (4 * rest * kBigRow), 0.0f);
        for (int p = 0; p < parts; ++p) cut<kN> (l, r, p * kB, kB, &first[(size_t) (4 * p * kRow)], kRow);
        for (int p = 0; p < rest; ++p) cut<kBigN> (l, r, kHead * kB + p * kBigB, kBigB, &later[(size_t) (4 * p * kBigRow)], kBigRow);
    }

private:
    // both sides in one transform: left as the real part, right as the imaginary one
    template <int N>
    static void cut (const std::vector<float>& l, const std::vector<float>& r, int from, int count, float* out, int row)
    {
        std::vector<float> a ((size_t) N, 0.0f), b ((size_t) N, 0.0f);
        for (int i = 0; i < count && from + i < (int) l.size(); ++i) { a[(size_t) i] = l[(size_t) (from + i)]; b[(size_t) i] = r[(size_t) (from + i)]; }
        QuickFft<N>::run (a.data(), b.data(), false);
        for (int k = 0; k <= N / 2; ++k)
        {
            const float x = a[(size_t) k], y = b[(size_t) k], u = a[(size_t) ((N - k) & (N - 1))], v = b[(size_t) ((N - k) & (N - 1))];
            out[k] = 0.5f * (x + u); out[row + k] = 0.5f * (y - v); out[2 * row + k] = 0.5f * (y + v); out[3 * row + k] = 0.5f * (u - x);
        }
    }
};

// One room at work. The long part of its answer is worked out in blocks of 4096, over the time the next 4096 samples take
// to come in, a slice every 16 samples: no moment has much to do. (In blocks of 512 all the way, as until 22 December
// 2026, a hall took a tenth of a core.)
class RoomBus
{
    using S = RoomShape;
public:
    static constexpr int kB = S::kB;

    // phase: where in its blocks this room starts, so that several rooms do their transforms at different moments (the
    // output is the same for any phase: the latency is always one block of 512). Asks for memory; clear() does not.
    void configure (double fs, const PlaceSpec& sp, int phase = 0)
    {
        shape = S::of (fs, sp);
        start = ((phase % kB) + kB) % kB; startBig = (start / 64) % (S::kBigB / kB) * kB;
        came.assign ((size_t) (2 * shape->parts * S::kRow), 0.0f); cameBig.assign ((size_t) (2 * shape->rest * S::kBigRow), 0.0f);
        sum.assign ((size_t) (4 * S::kRow), 0.0f); sumBig.assign ((size_t) (shape->rest > 0 ? 4 * S::kBigRow : 0), 0.0f);
        const size_t big = shape->rest > 0 ? (size_t) S::kBigN : 0;
        inBig.assign (big, 0.0f); workRe.assign (big, 0.0f); workIm.assign (big, 0.0f);
        const size_t half = shape->rest > 0 ? (size_t) S::kBigB : 0;
        for (auto* v : { &playL, &playR, &nextL, &nextR }) v->assign (half, 0.0f);
        clear();
    }
    // silence, as it was configured
    void clear() noexcept
    {
        for (auto* v : { &came, &cameBig, &sum, &sumBig, &inBig, &playL, &playR, &nextL, &nextR }) std::fill (v->begin(), v->end(), 0.0f);
        in.fill (0.0f); outL.fill (0.0f); outR.fill (0.0f);
        pos = start; bigAt = startBig; head = headBig = 0; part = shape->parts; job = -1;
    }

    // adds what the room answers to l and r
    void process (const float* x, float* l, float* r, int n) noexcept
    {
        while (n > 0)
        {
            const int m = std::min (n, 16 - (pos & 15));
            for (int i = 0; i < m; ++i) { in[(size_t) (kB + pos + i)] = x[i]; l[i] += outL[(size_t) (pos + i)]; r[i] += outR[(size_t) (pos + i)]; }
            pos += m; x += m; l += m; r += m; n -= m;
            if (pos == kB) block(); else if ((pos & 15) == 0) slice();
        }
    }

private:
    // what came in some blocks ago, times part p of the answer
    void addFirst (int p, int ago) noexcept { gather (sum.data(), &came[(size_t) (2 * ((head + ago) % shape->parts) * S::kRow)], &shape->first[(size_t) (4 * p * S::kRow)], S::kRow); }
    void addLater (int p) noexcept { gather (sumBig.data(), &cameBig[(size_t) (2 * ((headBig + p) % shape->rest) * S::kBigRow)], &shape->later[(size_t) (4 * p * S::kBigRow)], S::kBigRow); }

    // the next piece of work: first what the coming block of 512 needs (that block itself has no spectrum yet, so the
    // newest one there is is one block old by then), after that the long part
    void slice() noexcept
    {
        if (part < shape->parts) { addFirst (part, part - 1); ++part; }
        else for (int k = 0; k <= shape->rest / 120 && job >= 0; ++k) laterWork();       // 128 slices are left for it in 4096 samples
    }
    void laterWork() noexcept
    {
        if (job < shape->rest) { addLater (job++); return; }
        back<S::kBigN> (sumBig.data(), S::kBigRow, workRe.data(), workIm.data());
        std::copy_n (workRe.data() + S::kBigB, S::kBigB, nextL.data()); std::copy_n (workIm.data() + S::kBigB, S::kBigB, nextR.data());
        job = -1;
    }

    void block() noexcept
    {
        pos = 0;
        for (; part < shape->parts; ++part) addFirst (part, part - 1);        // whatever the slices did not reach
        std::array<float, S::kN> re = in, im {};
        QuickFft<S::kN>::run (re.data(), im.data(), false);
        head = (head + shape->parts - 1) % shape->parts;
        float* c = &came[(size_t) (2 * head * S::kRow)];
        std::copy_n (re.data(), kB + 1, c); std::copy_n (im.data(), kB + 1, c + S::kRow);
        addFirst (0, 0);
        back<S::kN> (sum.data(), S::kRow, re.data(), im.data());
        std::copy_n (re.data() + kB, kB, outL.data()); std::copy_n (im.data() + kB, kB, outR.data());
        std::fill (sum.begin(), sum.end(), 0.0f); part = 1;
        if (shape->rest > 0)
        {
            for (int i = 0; i < kB; ++i) { outL[(size_t) i] += playL[(size_t) (bigAt + i)]; outR[(size_t) i] += playR[(size_t) (bigAt + i)]; }
            std::copy_n (in.data() + kB, kB, inBig.data() + S::kBigB + bigAt);
            if ((bigAt += kB) == S::kBigB) bigBlock();
        }
        std::copy_n (in.data() + kB, kB, in.data());
    }
    void bigBlock() noexcept
    {
        bigAt = 0;
        while (job >= 0) laterWork();                                  // done long ago
        std::swap (playL, nextL); std::swap (playR, nextR);
        std::copy_n (inBig.data(), S::kBigN, workRe.data()); std::fill (workIm.begin(), workIm.end(), 0.0f);
        QuickFft<S::kBigN>::run (workRe.data(), workIm.data(), false);
        headBig = (headBig + shape->rest - 1) % shape->rest;
        float* c = &cameBig[(size_t) (2 * headBig * S::kBigRow)];
        std::copy_n (workRe.data(), S::kBigB + 1, c); std::copy_n (workIm.data(), S::kBigB + 1, c + S::kBigRow);
        std::copy_n (inBig.data() + S::kBigB, S::kBigB, inBig.data());
        std::fill (sumBig.begin(), sumBig.end(), 0.0f); job = 0;
    }

    // s += x * h, four bins at a time; every row is `row` long, one after the other
    static void gather (float* s, const float* x, const float* h, int row) noexcept
    {
        for (int k = 0; k < row; k += 4)
        {
            const F4 xr = F4::load (x + k), xi = F4::load (x + row + k);
            for (int side = 0; side < 2; ++side)
            {
                const F4 hr = F4::load (h + 2 * side * row + k), hi = F4::load (h + (2 * side + 1) * row + k);
                float* a = s + 2 * side * row + k; float* b = s + (2 * side + 1) * row + k;
                (F4::load (a) + xr * hr - xi * hi).store (a); (F4::load (b) + xr * hi + xi * hr).store (b);
            }
        }
    }
    // both sides are real, so one transform brings back the pair: left in re, right in im
    template <int N>
    static void back (const float* s, int row, float* re, float* im) noexcept
    {
        for (int k = 0; k <= N / 2; ++k)
        {
            const float a = s[k], b = s[row + k], c = s[2 * row + k], d = s[3 * row + k];
            re[k] = a - d; im[k] = b + c;
            if (k > 0 && k < N / 2) { re[N - k] = a + d; im[N - k] = c - b; }
        }
        QuickFft<N>::run (re, im, true);
    }

    std::shared_ptr<const RoomShape> shape;
    int pos = 0, start = 0, head = 0, part = 0;                      // the blocks of 512
    int bigAt = 0, startBig = 0, headBig = 0, job = -1;              // the blocks of 4096; job: which part of the long answer comes next (-1: done)
    std::array<float, S::kN> in {};
    std::array<float, S::kB> outL {}, outR {};
    std::vector<float> came, cameBig, sum, sumBig;                   // the spectra of what came in, the newest at head; the sums
    std::vector<float> inBig, workRe, workIm, playL, playR, nextL, nextR;
};

// ---------------------------------------------------------------------------
// Gestures (gesture.Gesture) and bounces (gesture.bounce_times)
// ---------------------------------------------------------------------------
struct Gesture
{
    std::vector<std::pair<float, float>> points { { 0.0f, 1.0f }, { 1.0f, 1.0f } };   // (u 0..1, y -1..1) as drawn
    float pitchLo = 0, pitchHi = 0;          // semitones at y = -1 / +1 (applied to each strike)
    float distLo = 1, distHi = 1;            // metres (log-interpolated)
    float sendLo = 1, sendHi = 1;            // room send
    float widthLo = 1, widthHi = 1;          // side signal of the two listening points
    float panLo = 0, panHi = 0;
    float seconds = 3.0f;                    // how long the stroke takes

    float y (float u) const noexcept
    {
        if (u <= points.front().first) return points.front().second;
        for (size_t i = 1; i < points.size(); ++i)
            if (u <= points[i].first)
            {
                const auto& a = points[i - 1]; const auto& b = points[i];
                const float f = (u - a.first) / std::max (b.first - a.first, 1e-6f);
                return a.second + (b.second - a.second) * f;
            }
        return points.back().second;
    }
    static float lerp (float lo, float hi, float yy, bool logScale = false) noexcept
    {
        const float a = (yy + 1.0f) * 0.5f;
        return logScale ? std::exp (std::log (lo) + a * (std::log (hi) - std::log (lo))) : lo + a * (hi - lo);
    }
    float pitch (float u) const noexcept { return lerp (pitchLo, pitchHi, y (u)); }
    float distance (float u) const noexcept { return lerp (distLo, distHi, y (u), true); }
    float send (float u) const noexcept { return lerp (sendLo, sendHi, y (u)); }
    float width (float u) const noexcept { return lerp (widthLo, widthHi, y (u)); }
    float pan (float u) const noexcept { return lerp (panLo, panHi, y (u)); }
};

// gestures_demo.py: the strokes of the basketball demos
inline Gesture gesturePreset (int i)
{
    Gesture g;
    auto away = [&] { g.pitchLo = -7.0f; g.pitchHi = 0.0f; g.distLo = 18.0f; g.distHi = 1.0f; g.sendLo = 3.0f; g.sendHi = 1.0f; g.widthLo = 2.6f; g.widthHi = 1.0f; };
    switch (i)
    {
        case 1: away(); g.points = { { 0, 1 }, { 1, 1 } }; break;                                   // natural bounces
        case 2: away(); g.points = { { 0, 1 }, { 0.1f, 1 }, { 1, -1 } }; break;                     // bounce away (downward dash)
        case 3: g.points = { { 0, -1 }, { 1, 1 } }; g.pitchLo = -7; g.pitchHi = 5; g.distLo = 18; g.distHi = 1;
                g.sendLo = 3.0f; g.sendHi = 0.8f; g.widthLo = 2.6f; g.widthHi = 0.8f; break;        // about to impact (upward dash)
        case 4: g.points = { { 0, 1 }, { 0.1f, 1 }, { 1, -1 } }; g.pitchLo = 9; g.pitchHi = 0; g.distLo = 18; g.distHi = 1;
                g.sendLo = 3.0f; g.sendHi = 1.0f; g.widthLo = 3.5f; g.widthHi = 1.0f; break;        // impossible: recedes while rising
        case 5: away(); g.points = { { 0, 1 }, { 1, -1 } }; break;                                  // impossible: gains energy (with e = 1.12)
        default: break;                                                                             // 0: no gesture
    }
    return g;
}

struct Bounces
{
    std::vector<float> times, speeds;
};

inline Bounces bounceTimes (float firstFlight, float restitution, int count, float start = 0.05f)
{
    Bounces b;
    float t = start, flight = firstFlight, v = 1.0f;
    for (int i = 0; i < count; ++i)
    {
        b.times.push_back (t); b.speeds.push_back (v);
        flight *= restitution; v *= restitution; t += flight;
    }
    return b;
}

// ---------------------------------------------------------------------------
// Per voice: where the object is (the direct path) and what it sends to the room
// ---------------------------------------------------------------------------
class ObjectPlacer
{
public:
    void prepare (float sampleRate)
    {
        fs = sampleRate;
        size = 1; while (size < (int) (0.25f * fs) + 8) size <<= 1;     // up to ~85 m of travel
        dl.assign ((size_t) size, 0.0f); dr.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        std::fill (dl.begin(), dl.end(), 0.0f); std::fill (dr.begin(), dr.end(), 0.0f);
        w = 0; lpL = lpR = lpM = 0.0f;
    }
    // static place (spatial.place) or the start of a gesture
    void begin (const PlaceSpec& sp, float referenceDistance) noexcept
    {
        distance = std::max (sp.distance, 0.2f); r0 = std::max (referenceDistance, 0.2f);
        width = 1.0f; send = 1.0f; pan = sp.pan; airOnWet = true;
        curDelay = delayFor (distance);
        reset();
        setAir();
    }
    // live controls (Matrixxxer effects / modulation matrix destinations), set once per block
    void setDistance (float m) noexcept { distance = std::max (m, 0.2f); setAir(); }
    void setWidth (float x) noexcept { width = x; }
    void setSend (float x) noexcept { send = x; setLevels(); }
    void setPan (float x) noexcept { pan = std::min (1.0f, std::max (-1.0f, x)); setLevels(); }

    // dry object in; direct stereo out; mono room send out
    void process (float inL, float inR, float& outL, float& outR, float& roomSend) noexcept
    {
        // width: the side signal of the two listening points
        const float mid = 0.5f * (inL + inR), side = 0.5f * (inL - inR) * width;
        float l = mid + side, r = mid - side;
        // travel time: Doppler while moving
        dl[(size_t) w] = l; dr[(size_t) w] = r;
        const float want = delayFor (distance);
        curDelay += 0.0025f * (want - curDelay);
        l = readFrac (dl, curDelay); r = readFrac (dr, curDelay);
        w = (w + 1) & (size - 1);
        // 1/r and air
        lpL += airCoef * (l - lpL); lpR += airCoef * (r - lpR);
        outL = (airOn ? lpL : l) * levelL; outR = (airOn ? lpR : r) * levelR;
        const float m = 0.5f * (l + r);
        lpM += airCoef * (m - lpM);
        roomSend = (airOn && airOnWet ? lpM : m) * levelRoom;
    }

private:
    float delayFor (float m) const noexcept { return 2.0f + std::max (0.0f, m - r0) / kSpeedOfSound * fs; }
    // the direct sound falls as 1/r; the room hears the source whatever its distance, so its share grows as that fades
    void setLevels() noexcept
    {
        const float rr = std::max (distance, 0.2f), gl = std::sqrt (std::max (0.0f, 1.0f - pan)), gr = std::sqrt (std::max (0.0f, 1.0f + pan));
        levelL = gl / rr; levelR = gr / rr; levelRoom = send / std::sqrt (rr) * 0.5f * (gl + gr);
    }
    void setAir() noexcept
    {
        setLevels();
        airOn = distance > 1.0f;
        const float fc = std::min (0.45f * fs, std::max (1500.0f, 20000.0f / (1.0f + (distance - 1.0f) / 12.0f)));
        // first-order Butterworth low-pass as a one-pole (matched at the cutoff)
        airCoef = 1.0f - std::exp (-2.0f * 3.14159265f * fc / fs);
    }
    float readFrac (const std::vector<float>& b, float d) const noexcept
    {
        const float p = (float) w - d;
        const int i0 = (int) std::floor (p);
        const float fr = p - (float) i0;
        const float a = b[(size_t) (i0 & (size - 1))], c = b[(size_t) ((i0 + 1) & (size - 1))];
        return a + (c - a) * fr;
    }

    float fs = 48000.0f, distance = 1.0f, r0 = 1.0f, width = 1.0f, send = 1.0f, pan = 0.0f, curDelay = 2.0f, airCoef = 1.0f;
    float lpL = 0, lpR = 0, lpM = 0, levelL = 1, levelR = 1, levelRoom = 1;
    bool airOn = false, airOnWet = true;
    std::vector<float> dl, dr;
    int size = 1, w = 0;
};
} // namespace nb
