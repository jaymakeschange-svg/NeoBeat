// The sound of rooms in late-nineties games, as two effects of NeoBeat's own: a room and an echo.
//
// The method is the one those engines' room settings are known for, and only the method: a very low sample
// rate without much care on the way in or out, a reverb that is little more than two delays feeding back on
// themselves whose lengths wander, one long echo that grows duller each time round, and a left side that
// arrives late, which is the only stereo there is. No engine's code and none of its room values are here:
// the rooms below, their sizes and their names are NeoBeat's own.
//
// Everything is allocated in prepare(); process() runs on the audio thread.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nb
{
struct GameRoomPreset
{
    const char* name;
    float size;        // the first delay, ms; the second is a fixed odd ratio of it
    float back;        // how much of each delay goes round again, 0..1
    float wander;      // how far the delays' lengths move, ms
    float dull;        // the room's own low-pass, Hz (0: none)
    float echoMs, echoBack;      // the room's long echo (0: none)
    float late;        // how late the left side is, ms
    float rate;        // the rate the room runs at, Hz
    float trim;        // dB, so that every room gives back about as much as the others
};

inline const std::array<GameRoomPreset, 16>& gameRooms()
{
    static const std::array<GameRoomPreset, 16> r { {
        { "Tiled cell",      7.3f, 0.62f, 0.15f, 5200.0f,   0.0f, 0.00f,  4.0f, 22050.0f, 1.0f },
        { "Locker",          4.1f, 0.78f, 0.05f, 3400.0f,   0.0f, 0.00f,  2.5f, 11025.0f, -3.0f },
        { "Air duct",       11.7f, 0.86f, 0.35f, 2300.0f,   0.0f, 0.00f,  7.0f, 11025.0f, -7.0f },
        { "Corridor",       18.9f, 0.70f, 0.20f, 4600.0f, 121.0f, 0.18f, 11.0f, 22050.0f, -2.0f },
        { "Stairwell",      27.1f, 0.81f, 0.45f, 3900.0f, 163.0f, 0.26f, 14.0f, 22050.0f, -5.0f },
        { "Concrete hall",  34.7f, 0.84f, 0.30f, 5400.0f,   0.0f, 0.00f, 19.0f, 22050.0f, -5.5f },
        { "Loading bay",    43.9f, 0.80f, 0.55f, 4200.0f, 227.0f, 0.22f, 23.0f, 16000.0f, -5.5f },
        { "Hangar",         57.3f, 0.88f, 0.70f, 3600.0f, 311.0f, 0.30f, 31.0f, 16000.0f, -8.5f },
        { "Silo",           22.3f, 0.93f, 0.60f, 2700.0f,   0.0f, 0.00f, 17.0f, 11025.0f, -11.0f },
        { "Tunnel",         39.1f, 0.87f, 0.90f, 2100.0f, 271.0f, 0.42f, 27.0f, 11025.0f, -7.5f },
        { "Drain",          13.3f, 0.90f, 1.30f, 1700.0f,   0.0f, 0.00f,  9.0f, 11025.0f, -7.5f },
        { "Under water",    29.9f, 0.89f, 2.60f,  780.0f,   0.0f, 0.00f, 21.0f, 11025.0f, -4.5f },
        { "Canyon",         61.7f, 0.45f, 0.25f, 4800.0f, 487.0f, 0.52f, 37.0f, 22050.0f, 0.0f },
        { "Laboratory",      9.7f, 0.74f, 0.10f, 7600.0f,  83.0f, 0.12f,  6.0f, 32000.0f, -2.0f },
        { "Reactor",        24.7f, 0.95f, 1.80f, 1900.0f, 197.0f, 0.35f, 13.0f,  8000.0f, -10.5f },
        { "Far side",       71.3f, 0.92f, 3.40f, 1300.0f, 613.0f, 0.60f, 41.0f, 11025.0f, -4.5f },
    } };
    return r;
}

// A delay line in whole samples of the low rate, whose length wanders: every so often it picks a new length
// near the set one and crossfades to it, which is where the wobble of these rooms comes from.
class WanderingDelay
{
public:
    void prepare (int most) { buf.assign ((size_t) std::max (8, most), 0.0f); reset (1u); }
    void reset (uint32_t seed) noexcept { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; now = next = 1.0f; fade = 0; wait = 0; rng = seed | 1u; }
    void set (float samples, float wander) noexcept { base = samples; range = wander; }
    float read() noexcept
    {
        if (fade > 0)
        {
            const float a = (float) fade / (float) kFade; --fade;
            const float y = at (now) * a + at (next) * (1.0f - a);
            if (fade == 0) now = next;
            return y;
        }
        if (--wait <= 0)
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            const float u = (float) (rng >> 8) / 8388608.0f - 1.0f;            // -1..1
            next = std::max (1.0f, std::min ((float) buf.size() - 2.0f, std::floor (base + u * range)));
            wait = kEvery + (int) (rng % (uint32_t) kEvery);
            if (next != now) fade = kFade; else return at (now);
        }
        return at (now);
    }
    void write (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }

private:
    static constexpr int kFade = 96, kEvery = 480;
    float at (float d) const noexcept { int i = w - (int) d; while (i < 0) i += (int) buf.size(); return buf[(size_t) i]; }
    std::vector<float> buf;
    int w = 0, fade = 0, wait = 0;
    float base = 100.0f, range = 0.0f, now = 1.0f, next = 1.0f;
    uint32_t rng = 1u;
};

// The low rate itself: the sound is taken in as it comes, a sample held now and then, and given back joined by
// straight lines. `grain` 0 smooths both ends first; 1 leaves the edges in, as the old mixers did.
class LowRate
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { phase = 1.0; pre = post = 0.0f; from = to = 0.0f; }
    void set (float hz, float grain) noexcept
    {
        step = std::min (1.0, (double) hz / sr);
        const float cut = std::min (0.49f * (float) sr, 0.42f * hz * (1.0f + 3.0f * grain));
        a = 1.0f - std::exp (-6.2831853f * cut / (float) sr);
    }
    // give it a sample; `tick` says whether the low rate moved on, in which case `x` is the sample it takes
    bool in (float s, float& x) noexcept
    {
        pre += (s - pre) * a;
        phase += step;
        if (phase < 1.0) return false;
        phase -= 1.0; x = pre; return true;
    }
    void out (float y) noexcept { from = to; to = y; }
    float next() noexcept { const float y = from + (to - from) * (float) phase; post += (y - post) * a; return post; }

private:
    double sr = 48000.0, phase = 1.0, step = 1.0;
    float a = 1.0f, pre = 0.0f, post = 0.0f, from = 0.0f, to = 0.0f;
};

// ---------------------------------------------------------------- the room
class GameRoom
{
public:
    // each 0..1. A which room, B size, C decay, D wobble, E grain (how rough the low rate is left), F dry/wet
    float A = 0.35f, B = 0.5f, C = 0.5f, D = 0.5f, E = 0.7f, F = 0.35f;
    static constexpr int kRooms = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        low.prepare (sr);
        for (auto& c : comb) c.prepare ((int) (32000.0 * 0.32) + 8);
        blur.assign (512, 0.0f);
        echo.assign ((size_t) (32000.0 * 1.6) + 8, 0.0f);
        late.assign ((size_t) (sr * 0.09) + 8, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        low.reset(); comb[0].reset (0x2545F491u); comb[1].reset (0x9E3779B9u);
        std::fill (blur.begin(), blur.end(), 0.0f); std::fill (echo.begin(), echo.end(), 0.0f); std::fill (late.begin(), late.end(), 0.0f);
        bw = ew = lw = 0; lp0 = lp1 = lpe = 0.0f; room = -1;
    }

    void processReplacing (float** in, float** out, int n) noexcept
    {
        const int r = std::max (0, std::min (kRooms - 1, (int) (A * 15.999f)));
        const auto& p = gameRooms()[(size_t) r];
        const float size = std::pow (2.0f, (B - 0.5f) * 2.4f), hz = std::min (p.rate, (float) sr);
        const float back = p.back <= 0.0f ? 0.0f : std::pow (p.back, std::pow (4.0f, (0.5f - C) * 2.0f) * std::max (0.4f, 1.0f / size));      // the same time to die away at any size
        const float wob = p.wander * std::pow (D * 2.0f, 1.5f) * 0.001f * hz;
        low.set (hz, E);
        comb[0].set (p.size * size * 0.001f * hz, wob);
        comb[1].set (p.size * size * 0.7131f * 0.001f * hz, wob * 0.8f);
        const float ad = p.dull <= 0.0f ? 1.0f : 1.0f - std::exp (-6.2831853f * std::min (p.dull, 0.45f * hz) / hz);
        const int bd = std::max (1, std::min ((int) blur.size() - 1, (int) (0.0031f * size * hz)));
        const int ed = std::max (1, std::min ((int) echo.size() - 1, (int) (p.echoMs * size * 0.001f * hz)));
        const float eb = std::min (0.92f, p.echoBack * (0.4f + 1.2f * C));
        const int ld = std::max (0, std::min ((int) late.size() - 1, (int) (p.late * 0.001 * sr)));
        const float limit = std::min (0.985f, back), level = std::pow (10.0f, 0.05f * p.trim);
        for (int i = 0; i < n; ++i)
        {
            const float dl = in[0][i], dr = in[1][i];
            float x = 0.0f;
            if (low.in (0.5f * (dl + dr), x))
            {
                // the long echo first, duller each time round
                float e = 0.0f;
                if (p.echoMs > 0.0f)
                {
                    e = echo[(size_t) ((ew - ed + (int) echo.size()) % (int) echo.size())];
                    lpe += (e - lpe) * std::min (1.0f, ad * 0.8f);
                    echo[(size_t) ew] = x + lpe * eb; if (++ew >= (int) echo.size()) ew = 0;
                }
                const float s = x + e * eb;
                // two delays that feed themselves, their lengths wandering
                const float c0 = comb[0].read(), c1 = comb[1].read();
                lp0 += (c0 - lp0) * ad; lp1 += (c1 - lp1) * ad;
                comb[0].write (s + lp0 * limit); comb[1].write (s - lp1 * limit);
                // one short all-pass, so single hits do not ring as two clean pitches
                const float m = 0.5f * (c0 - c1), b = blur[(size_t) ((bw - bd + (int) blur.size()) % (int) blur.size())], v = m - 0.6f * b;
                blur[(size_t) bw] = v; if (++bw >= (int) blur.size()) bw = 0;
                float y = level * (b + 0.6f * v + (p.echoMs > 0.0f ? e * 0.7f : 0.0f));
                if (E > 0.0f) { const float q = 128.0f * std::pow (256.0f, 1.0f - E); y = std::round (y * q) / q; }        // few bits, when it is left rough
                low.out (y);
            }
            const float w = low.next();
            late[(size_t) lw] = w;
            const float wl = late[(size_t) ((lw - ld + (int) late.size()) % (int) late.size())];
            if (++lw >= (int) late.size()) lw = 0;
            out[0][i] = dl + (wl - dl) * F; out[1][i] = dr + (w - dr) * F;
        }
    }

private:
    double sr = 48000.0;
    LowRate low;
    std::array<WanderingDelay, 2> comb;
    std::vector<float> blur, echo, late;
    int bw = 0, ew = 0, lw = 0, room = -1;
    float lp0 = 0.0f, lp1 = 0.0f, lpe = 0.0f;
};

// ---------------------------------------------------------------- the echo
class GameEcho
{
public:
    // each 0..1. A time (20 ms to 1.2 s), B repeats, C how much duller each one is, D grain, E how late the left side is, F dry/wet
    float A = 0.5f, B = 0.45f, C = 0.5f, D = 0.7f, E = 0.3f, F = 0.35f;
    float seconds() const noexcept { return 0.02f * std::pow (60.0f, A); }
    static float timeFor (float s) noexcept { return std::max (0.0f, std::min (1.0f, std::log (std::max (0.02f, s) / 0.02f) / std::log (60.0f))); }

    void prepare (double sampleRate)
    {
        sr = sampleRate; low.prepare (sr);
        line.assign ((size_t) (32000.0 * 1.3) + 8, 0.0f); late.assign ((size_t) (sr * 0.09) + 8, 0.0f);
        reset();
    }
    void reset() noexcept { low.reset(); std::fill (line.begin(), line.end(), 0.0f); std::fill (late.begin(), late.end(), 0.0f); w = lw = 0; lp = 0.0f; now = next = -1; fade = 0; }

    void processReplacing (float** in, float** out, int n) noexcept
    {
        const float hz = std::min ((float) sr, 32000.0f * std::pow (0.25f, D));           // rougher runs lower, down to 8 kHz
        low.set (hz, D);
        const int want = std::max (1, std::min ((int) line.size() - 1, (int) (seconds() * hz)));
        if (now < 0) now = next = want;
        if (fade == 0 && want != now) { next = want; fade = kFade; }
        const float ad = 1.0f - std::exp (-6.2831853f * std::min (0.45f * hz, 9000.0f * std::pow (0.07f, C)) / hz), back = 0.97f * B;
        const int ld = std::max (0, std::min ((int) late.size() - 1, (int) (E * 0.085 * sr)));
        for (int i = 0; i < n; ++i)
        {
            const float dl = in[0][i], dr = in[1][i];
            float x = 0.0f;
            if (low.in (0.5f * (dl + dr), x))
            {
                auto at = [&] (int d) { return line[(size_t) ((w - d + (int) line.size()) % (int) line.size())]; };
                float y = at (now);
                if (fade > 0) { const float a = (float) fade / (float) kFade; y = y * a + at (next) * (1.0f - a); if (--fade == 0) now = next; }
                lp += (y - lp) * ad;
                line[(size_t) w] = x + lp * back; if (++w >= (int) line.size()) w = 0;
                low.out (lp);
            }
            const float q = low.next();
            late[(size_t) lw] = q;
            const float wl = late[(size_t) ((lw - ld + (int) late.size()) % (int) late.size())];
            if (++lw >= (int) late.size()) lw = 0;
            out[0][i] = dl + (wl - dl) * F; out[1][i] = dr + (q - dr) * F;
        }
    }

private:
    static constexpr int kFade = 256;
    double sr = 48000.0;
    LowRate low;
    std::vector<float> line, late;
    int w = 0, lw = 0, now = -1, next = -1, fade = 0;
    float lp = 0.0f;
};
} // namespace nb
