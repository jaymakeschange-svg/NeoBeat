// NeoBeat 3.1 — the effects, live. The 24 library effects (MatrixFx.h describes them), Bounce Delay (LiveBounce.h) and
// Friction Stretch (LiveFriction.h) as streaming processors: sound goes in block by block, the effect comes out at once, and a control
// that moves is heard in the next block, also on a tail that is still ringing.
//
// The spectral effects need the sound 2048 samples ahead (one FFT frame). A hit is a known sound (a
// rendered hit or a sample), so the unit that hosts the effect feeds it that far ahead and nothing is
// late. Effects that play pieces of the hit again (Bounce Delay, Friction Stretch, Grain Streamer, Idee Fixer) read it
// from the hit itself (HitView).
//
// Real-time rules: prepare() allocates everything; start(), update() and process() never allocate,
// lock or wait.
#pragma once

#include "FastMath.h"
#include "LiveBounce.h"
#include "LiveFft.h"
#include "LiveFriction.h"
#include "MatrixFx.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace nb
{
// What a live effect is and how it is set. Plain data: the audio thread copies it.
struct LiveSpec
{
    uint8_t kind = 0;                 // 0 none, 1 library, 2 Bounce Delay, 3 Friction Stretch
    MatrixFx fx = MatrixFx::Freezing;
    std::array<float, 8> p {};        // library parameters, in matrixFxInfo() order
    uint32_t seed = 1;
    BounceParams bounce;
    StretchParams stretch;
    bool wetOnly = false;             // Bounce Delay: the bounces without the hit itself (a slot beside the dry hit)
    uint64_t version = 0;             // changes whenever anything above does
    bool on() const noexcept { return kind != 0; }
    // the same effect (another needs a new hit to begin), and the same effect set differently
    bool alike (const LiveSpec& o) const noexcept { return kind == o.kind && (kind != 1 || fx == o.fx); }
    bool differs (const LiveSpec& o) const noexcept { return kind == 1 ? p != o.p : kind == 2 ? bounce != o.bounce || wetOnly != o.wetOnly : kind == 3 && stretch != o.stretch; }
};

// ------------------------------------------------------------------ shared memory for the effects that need a lot
// Frame memory for the effects that look back (Averaging and Weave a little, Granulation two seconds),
// delay lines for the chorus and the combs. A few blocks each, taken at a hit's start and given back at
// its end, so the many effects that need none stay small.
class LiveHistPool
{
public:
    static constexpr int kBins = LiveFft::kN / 2 + 1;
    void prepare (int count, int numFrames)
    {
        frames = std::max (8, numFrames);
        blocks.assign ((size_t) count, {});
        for (auto& b : blocks) { b.data.assign ((size_t) 2 * (size_t) frames * 2 * kBins, 0.0f); b.used = false; }   // [ch][frame][mag|freq][bin]
    }
    float* acquire() noexcept { for (auto& b : blocks) if (! b.used) { b.used = true; return b.data.data(); } return nullptr; }
    void release (float* p) noexcept { for (auto& b : blocks) if (b.data.data() == p) b.used = false; }
    int frames = 64;
private:
    struct Block { std::vector<float> data; bool used = false; };
    std::vector<Block> blocks;
};

class LiveDelayPool
{
public:
    static constexpr int kLines = 24;
    void prepare (int count, float sr)
    {
        ringSize = 1; while (ringSize < (int) (sr / 20.0f) + 16) ringSize <<= 1;
        blocks.assign ((size_t) count, {});
        for (auto& b : blocks) { b.data.assign ((size_t) ringSize * kLines, 0.0f); b.used = false; }
    }
    float* acquire() noexcept
    {
        for (auto& b : blocks) if (! b.used) { b.used = true; std::fill (b.data.begin(), b.data.end(), 0.0f); return b.data.data(); }
        return nullptr;
    }
    void release (float* p) noexcept { for (auto& b : blocks) if (b.data.data() == p) b.used = false; }
    int ringSize = 4096;
private:
    struct Block { std::vector<float> data; bool used = false; };
    std::vector<Block> blocks;
};

class LiveMemoryPool
{
public:
    void prepare (int count, size_t floats) { blocks.assign ((size_t) count, {}); for (auto& b : blocks) b.data.assign (floats, 0.0f); }
    float* acquire() noexcept { for (auto& b : blocks) if (! b.used) { b.used = true; return b.data.data(); } return nullptr; }
    void release (const float* p) noexcept { for (auto& b : blocks) if (b.data.data() == p) b.used = false; }
private:
    struct Block { std::vector<float> data; bool used = false; };
    std::vector<Block> blocks;
};

struct LiveFxPools
{
    LiveHistPool small, big;
    LiveDelayPool delay;
    BounceSpacePool spaces;
    LiveMemoryPool frames;                        // Friction Stretch: what Freeze holds
    std::vector<RollBody> rolls;                  // ... and what the tape is on (none: a cardboard tube)
    void prepare (float sr, int numSmall = 10, int numBig = 4, int numDelay = 10, int numSpaces = 12, int numFrames = 10)
    {
        frames.prepare (numFrames, LiveFriction::frameMemory());
        small.prepare (numSmall, 66);
        big.prepare (numBig, (int) (2.05f * sr / 256.0f) + 4);
        delay.prepare (numDelay, sr);
        spaces.prepare (numSpaces, sr);
    }
};

// ------------------------------------------------------------------ one live effect
class LiveFx
{
public:
    static constexpr int kN = LiveFft::kN, kBins = kN / 2 + 1;
    static constexpr int kPadded = kBins + 3;                      // the bins, rounded up to whole fours
    static constexpr int kGrains = 96, kStreams = 48;

    void prepare (float sampleRate, LiveFxPools* sharedPools)
    {
        sr = sampleRate; pools = sharedPools;
        LiveFft::tables();
        for (auto& c : ch)
        {
            c.in.assign (kN, 0.0f); c.out.assign (2 * kN, 0.0f); c.lastPh.assign (kPadded, 0.0f); c.synPh.assign (kPadded, 0.0f);
            for (auto* v : { &c.m1, &c.f1, &c.timer, &c.hold, &c.phase, &c.rate, &c.magIn, &c.freqIn, &c.magOut, &c.freqOut }) v->assign (kPadded, 0.0f);
            c.sumM.assign (kPadded, 0.0); c.sumF.assign (kPadded, 0.0);
            c.perm.assign (kBins, 0);
        }
        magA = ch[0].magIn.data(); freqA = ch[0].freqIn.data(); magO = ch[0].magOut.data(); freqO = ch[0].freqOut.data();
        eRing.assign (kN, 0.0f);
        re.assign (kN + 4, 0.0f); im.assign (kN + 4, 0.0f);
        for (auto* v : { &octave, &work0, &work1, &work2 }) v->assign (kPadded, 0.0f);
        landing.assign (kPadded, 0);
        for (int b = 0; b < kPadded; ++b) octave[(size_t) b] = std::log2 (std::max (20.0f, (float) b * binHz()) / 1000.0f);
        owner.assign (kBins, -1); peaks.assign (kBins, 0); idx.assign (kBins, 0); keep.assign (kBins, 0);
        ringSize = pools != nullptr ? pools->delay.ringSize : 4096;
        balls.prepare (sr, pools != nullptr ? &pools->spaces : nullptr, pools != nullptr && ! pools->rolls.empty() ? pools->rolls.data() : nullptr, pools != nullptr ? (int) pools->rolls.size() : 0);
        tape.prepare (sr, pools != nullptr && ! pools->rolls.empty() ? pools->rolls.data() : nullptr, pools != nullptr ? (int) pools->rolls.size() : 0);
        active = false;
    }

    int latency() const noexcept { return spectral ? kN : 0; }
    // the level trim it settled on (0 until it has heard enough)
    float measuredGain() const noexcept { return spec.kind == 3 ? tape.measuredGain() : learned; }
    bool isActive() const noexcept { return active; }
    bool finished() const noexcept { return done; }
    const LiveSpec& current() const noexcept { return spec; }

    // bpm and hitSeconds (the hit's place in the song) put Bounce Delay's bounces on the swung grid.
    // economy: half the frames (when many effects sound at once): lighter, a little rougher on pitch effects.
    // knownGain: the level trim this effect needed the last time it played with these settings (0: not
    // known yet, it finds it as it plays). exact: the settings have not changed since, so it is used as it is.
    void start (const LiveSpec& s, double bpmNow, double hitSeconds, float knownGain = 0.0f, bool exact = false, bool economy = false) noexcept
    {
        release();
        hop = economy ? 512 : 256;
        spec = s; bpm = bpmNow; hitTime = hitSeconds;
        prior = knownGain > 0.0f ? knownGain : 1.0f; priorExact = exact && knownGain > 0.0f;
        gain = gainTarget = prior; rawPeak = 1.0e-9f; learned = 0.0f;
        spectral = spec.kind == 1 && (int) spec.fx < (int) MatrixFx::IdeeFixer;
        inCount = 0; inputLen = -1; done = false; active = spec.kind != 0;
        ein = eout = 0.0;
        if (spectral)
        {
            for (auto& c : ch)
            {
                for (auto* v : { &c.in, &c.out, &c.lastPh, &c.synPh, &c.m1, &c.f1, &c.timer, &c.hold, &c.phase, &c.rate }) std::fill (v->begin(), v->end(), 0.0f);
                c.m2 = 0.0f; c.m2Set = false; c.lastSnap = -1.0e9; c.lastShuffle = -1.0e9; c.permSet = false; c.filtCount = 0; c.frameNo = 0;
                c.histCount = 0; c.histHead = 0; c.summed = 0;
                c.rng.seed (spec.seed * 7919u + 13u);
            }
            std::fill (eRing.begin(), eRing.end(), 0.0f);
            alike = true; differed = false;
        }
        if (spec.kind == 1)
        {
            const auto fx = spec.fx;
            if (pools != nullptr && (fx == MatrixFx::Averaging || fx == MatrixFx::Weave || fx == MatrixFx::Granulation))
            {
                histPool = fx == MatrixFx::Granulation ? &pools->big : &pools->small;
                hist = histPool->acquire(); histFrames = histPool->frames;
            }
            if (pools != nullptr && (fx == MatrixFx::Chorus || fx == MatrixFx::CombFilterbank)) delayMem = pools->delay.acquire();   // the chorus (2 lines), the combs (24)
            for (auto& b : bq) b = {};
            for (auto& l : lp) l = 0.0f;
            numGrains = 0; numStreams = 0;
            tdRng.seed (fx == MatrixFx::IdeeFixer ? spec.seed * 31u + 3u : spec.seed * 53u + 9u);
            nextCapture = 0.0; nextCloud = 0.0;
        }
        if (spec.kind == 2) balls.start (spec.bounce, spec.wetOnly, bpm, hitTime);
        if (spec.kind == 3)
        {
            if (pools != nullptr) held = pools->frames.acquire();
            tape.start (spec.stretch, bpm, hitTime, knownGain, priorExact, held);
        }
        setTails();
    }

    // new settings for a sound that is already playing
    void update (const LiveSpec& s) noexcept
    {
        if (! active || ! s.alike (spec)) return;                         // another effect altogether: the next hit takes it
        spec = s;
        if (spec.kind == 2) balls.update (spec.bounce, spec.wetOnly);
        if (spec.kind == 3) tape.update (spec.stretch);
        setTails();
    }

    void stop() noexcept { release(); active = false; done = true; }
    // the lane it is on has been hit again (Bounce Delay steps back for it)
    void nextHit() noexcept { if (active && spec.kind == 2) balls.nextHit(); }

    // does this effect play pieces of the hit again (so it needs the hit itself, HitView)?
    static bool needsHit (const LiveSpec& s) noexcept
    {
        return s.kind >= 2 || (s.kind == 1 && (s.fx == MatrixFx::GrainStreamer || s.fx == MatrixFx::IdeeFixer));
    }
    static int latencyOf (const LiveSpec& s) noexcept { return s.kind == 1 && (int) s.fx < (int) MatrixFx::IdeeFixer ? kN : 0; }

    // n samples in, n samples out (out is written, not added). inputDone: the sound has ended (in is silence).
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const HitView& hit, bool inputDone) noexcept
    {
        if (! active) { for (int i = 0; i < n; ++i) { outL[i] = inL[i]; outR[i] = inR[i]; } return; }
        if (inputDone && inputLen < 0) inputLen = inCount;
        if (spec.kind == 2) { balls.process (inL, inR, outL, outR, n, hit, inputDone); done = balls.finished(); return; }
        if (spec.kind == 3) { tape.process (outL, outR, n, hit); done = tape.finished(); inCount += n; return; }
        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f, r = 0.0f;
            const float xl = inL[i], xr = inR[i];
            const int64_t s = inCount - latency();     // the output sample this call produces
            float eIn = xl * xl + xr * xr;
            if (spectral)
            {
                const int w = (int) (inCount & (kN - 1));
                eIn = eRing[(size_t) w]; eRing[(size_t) w] = xl * xl + xr * xr;   // the input, a frame ago: what this output answers
                ch[0].in[(size_t) w] = xl; ch[1].in[(size_t) w] = xr;
                differed = differed || xl != xr;
                ++inCount;
                if (inCount >= kN / 2 && ((inCount - kN / 2) % hop) == 0) frame();
                if (s >= 0)
                {
                    const int o = (int) (s & (2 * kN - 1));
                    l = ch[0].out[(size_t) o]; r = alike ? l : ch[1].out[(size_t) o];
                    ch[0].out[(size_t) o] = 0.0f; ch[1].out[(size_t) o] = 0.0f;
                }
            }
            else
            {
                timeDomain (xl, xr, l, r, hit);
                ++inCount;
            }
            if (s >= 0)
            {
                // as loud as what went in: the running energies of the input and the output, over the hit itself
                // (the settled value is kept for the next hit: measuredGain())
                const bool during = inputLen < 0 || s < inputLen;
                rawPeak = std::max (rawPeak, std::max (std::fabs (l), std::fabs (r)));
                if (during) { ein += eIn; eout += (double) l * l + (double) r * r; }
                if ((s & 31) == 0 && ein > 1.0e-12 && eout > 1.0e-12)
                {
                    const float target = std::min ((float) std::min (7.94, std::max (0.126, std::sqrt (ein / eout))), 0.95f / rawPeak);
                    if (! during || s > (int64_t) (0.03f * sr)) learned = target;
                    if (! priorExact && during)
                    {
                        const float trust = std::min (1.0f, (float) s / (0.2f * sr));   // the first moments tell little
                        gainTarget = prior * std::pow (target / prior, trust);
                    }
                }
                gain += (gainTarget - gain) * gainCoef;
                if (gain * rawPeak > 0.95f) gain = 0.95f / rawPeak;       // a first hit with wild settings: held back at once, not after it has been heard
                l *= gain; r *= gain;
            }
            // the tail's end
            if (inputLen >= 0 && s >= inputLen)
            {
                const int64_t into = s - inputLen;
                if (into >= tailN) { l = 0.0f; r = 0.0f; done = true; }
                else if (into > tailN - fadeN) { const float g = (float) (tailN - into) / (float) fadeN; l *= g; r *= g; }
            }
            outL[i] = l; outR[i] = r;
        }
        // whatever went wrong, a host must never be sent a number that is none: it can silence a track until it is loaded again
        if (n > 0 && ! std::isfinite (outL[n - 1] + outR[n - 1])) { std::fill (outL, outL + n, 0.0f); std::fill (outR, outR + n, 0.0f); stop(); }
    }

private:
    // ================================================================= shared
    void release() noexcept
    {
        if (hist != nullptr && histPool != nullptr) histPool->release (hist);
        if (delayMem != nullptr && pools != nullptr) pools->delay.release (delayMem);
        if (held != nullptr && pools != nullptr) pools->frames.release (held);
        balls.release();
        hist = nullptr; delayMem = nullptr; held = nullptr;
    }
    const float* P() const noexcept { return spec.p.data(); }
    static float princarg (float p) noexcept { return p - 6.2831853f * std::floor ((p + 3.14159265f) / 6.2831853f); }
    float binHz() const noexcept { return sr / kN; }
    static uint32_t hash (uint32_t x) noexcept { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
    static float hash01 (uint32_t x) noexcept { return (float) (hash (x) & 0xffffff) / 16777216.0f; }

    void setTails() noexcept
    {
        const float* p = P();
        float tail = 0.1f;
        if (spec.kind == 1)
            switch (spec.fx)
            {
                case MatrixFx::Blurring: tail = p[2]; break;
                case MatrixFx::DroneMaker: tail = p[5]; break;
                case MatrixFx::Freezing: tail = p[1]; break;
                case MatrixFx::GateHold: tail = p[5]; break;
                case MatrixFx::Weave: tail = p[4]; break;
                case MatrixFx::Granulation: tail = p[5] + p[2] / 1000.0f; break;
                case MatrixFx::IdeeFixer: tail = p[6]; break;          // the cloud's whole length (from the hit's start)
                case MatrixFx::Chorus: tail = 0.3f; break;
                case MatrixFx::CombFilterbank: tail = p[6]; break;
                case MatrixFx::GrainStreamer: tail = p[6]; break;
                case MatrixFx::SuperFilterbank: tail = 0.5f; break;
                default: break;
            }
        tailN = (int64_t) (std::max (0.05f, tail) * sr) + (spectral ? kN : 0);
        fadeN = (int64_t) std::min ((double) tailN, 0.03 * sr);
        gainCoef = 1.0f - std::exp (-1.0f / (0.015f * sr));
        if (spec.kind == 1 && spec.fx == MatrixFx::SuperFilterbank) designBank();
        if (spec.kind == 1 && spec.fx == MatrixFx::CombFilterbank)
            for (size_t k = 0; k < teeth.size(); ++k)
            {   // a comb above half the sample rate would read what is not written yet, and run away: it stays silent
                const float d = sr / std::max (20.0f, p[0] * std::pow (2.0f, p[2] * (float) k / 12.0f)); teeth[k] = d < 2.0f ? 0.0f : std::min ((float) ringSize - 8.0f, d);
            }
    }

    // ================================================================= spectral
    struct Chan
    {
        std::vector<float> in, out, lastPh, synPh;
        std::vector<float> m1, f1, timer, hold, phase, rate;
        std::vector<float> magIn, freqIn, magOut, freqOut;      // a frame as it came in, and as it goes out: how loud each bin is, and its exact pitch
        std::vector<double> sumM, sumF; int summed = 0;         // Averaging: the running sums over the last frames
        std::vector<int> perm;
        float m2 = 0.0f; bool m2Set = false, permSet = false;
        double lastSnap = -1.0e9, lastShuffle = -1.0e9;
        std::array<std::array<float, 6>, 16> filt {};
        int filtCount = 0, frameNo = 0, histCount = 0, histHead = 0;
        std::mt19937 rng { 1u };
        // the other side has done the work for both so far: everything it has gathered (what came in is this side's own)
        void goOnFrom (const Chan& o) noexcept
        {
            out = o.out; lastPh = o.lastPh; synPh = o.synPh; m1 = o.m1; f1 = o.f1; timer = o.timer; hold = o.hold; phase = o.phase; rate = o.rate;
            sumM = o.sumM; sumF = o.sumF; summed = o.summed; perm = o.perm; m2 = o.m2; m2Set = o.m2Set; permSet = o.permSet; lastSnap = o.lastSnap; lastShuffle = o.lastShuffle;
            filt = o.filt; filtCount = o.filtCount; frameNo = o.frameNo; histCount = o.histCount; histHead = o.histHead; rng = o.rng;
        }
    };
    float uni (Chan& c) noexcept { return (float) (c.rng() >> 8) * (1.0f / 16777216.0f); }
    float gauss (Chan& c) noexcept
    {   // Box-Muller (no library distribution: those may keep state and differ between platforms)
        const float u1 = std::max (1.0e-7f, uni (c)), u2 = uni (c);
        return std::sqrt (-2.0f * std::log (u1)) * std::cos (6.2831853f * u2);
    }
    float* histMag (int c, int slot) noexcept { return hist + ((size_t) c * (size_t) histFrames + (size_t) slot) * 2 * kBins; }
    float* histFreq (int c, int slot) noexcept { return histMag (c, slot) + kBins; }

    void put (int k, float f, float m) noexcept
    {
        if (k <= 0 || k >= kBins - 1 || m <= 0.0f) return;
        if (m > magO[k]) freqO[k] = f;
        magO[k] += m;
    }
    void deposit (float f, float m) noexcept { put ((int) std::lround (f / binHz()), f, m); }
    // the partials of bins from..to, moved to the pitches f and as loud as m
    void depositAll (const float* f, const float* m, int from, int to) noexcept
    {
        const F4 inv (1.0f / binHz());
        for (int b = from & ~3; b <= to; b += 4) (F4::load (f + b) * inv).storeRounded (landing.data() + b);
        for (int b = from; b <= to; ++b) put (landing[(size_t) b], f[b], m[b]);
    }

    float loudest() const noexcept
    {
        F4 pk (1.0e-12f); for (int b = 0; b < kPadded; b += 4) pk = F4::most (pk, F4::load (magA + b));
        float x[4]; pk.store (x); return std::max (std::max (x[0], x[1]), std::max (x[2], x[3]));
    }
    // each bin's peak (the partial it belongs to), or -1
    void peakOf (float thresholdDb) noexcept
    {
        std::fill (owner.begin(), owner.end(), -1);
        const float pk = loudest();
        const float thr = pk * std::pow (10.0f, thresholdDb / 20.0f);
        int np = 0;
        for (int b = 2; b < kBins - 2; ++b)
            if (magA[(size_t) b] > thr && magA[(size_t) b] >= magA[(size_t) b - 1] && magA[(size_t) b] > magA[(size_t) b + 1]) peaks[(size_t) np++] = b;
        for (int i = 0; i < np; ++i)
        {
            int lo = peaks[(size_t) i], hi = peaks[(size_t) i];
            while (lo > 1 && magA[(size_t) lo - 1] < magA[(size_t) lo] && (i == 0 || lo - 1 > peaks[(size_t) i - 1])) --lo;
            while (hi < kBins - 2 && magA[(size_t) hi + 1] < magA[(size_t) hi] && (i + 1 == np || hi + 1 < peaks[(size_t) i + 1])) ++hi;
            for (int b = lo; b <= hi; ++b) owner[(size_t) b] = peaks[(size_t) i];
        }
    }

    // One step of both sides. Two real sounds fit into one complex FFT, each way: the left as its real part, the right as
    // its imaginary part. While both sides are the same (most drum hits), one of them is worked out and stands for both.
    void frame() noexcept
    {
        const auto& T = LiveFft::tables();
        const bool same = alike && ! differed && ! apart();
        if (alike && ! same) { ch[1].goOnFrom (ch[0]); alike = false; }
        const int w = (int) (inCount & (kN - 1));          // the oldest sample in the ring
        const float* wl = ch[0].in.data(); const float* wr = ch[1].in.data(); const float* win = T.win.data();
        for (int i = 0; i < kN - w; ++i) { re[(size_t) i] = wl[w + i] * win[i]; im[(size_t) i] = wr[w + i] * win[i]; }
        for (int i = kN - w; i < kN; ++i) { re[(size_t) i] = wl[w + i - kN] * win[i]; im[(size_t) i] = wr[w + i - kN] * win[i]; }
        LiveFft::run (re.data(), im.data(), false);
        re[kN] = re[0]; im[kN] = im[0];
        const int sides = same ? 1 : 2;
        {
            // how far a bin's own pitch turns from one frame to the next: a pattern of eight bins (of four, with half the frames)
            const float q = quick::kPi * (hop == 256 ? 0.25f : 0.5f), o = hop == 256 ? quick::kPi : 0.0f;
            const F4 expect[2] = { F4 (0.0f, q, 2.0f * q, 3.0f * q), F4 (o, o + q, o + 2.0f * q, o + 3.0f * q) };
            const F4 half (0.5f), k1 ((float) kN / (quick::kTurn * (float) hop)), bh (binHz()), four (4.0f);
            F4 n (0.0f, 1.0f, 2.0f, 3.0f);
            for (int b = 0; b < kPadded; b += 4, n += four)
            {
                const F4 zr = F4::load (re.data() + b), zi = F4::load (im.data() + b), yr = F4::loadBack (re.data() + kN - 3 - b), yi = F4::loadBack (im.data() + kN - 3 - b);
                const F4 part[2][2] = { { half * (zr + yr), half * (zi - yi) }, { half * (zi + yi), half * (yr - zr) } };
                for (int c = 0; c < sides; ++c)
                {
                    auto& C = ch[(size_t) c]; const F4 r = part[c][0], i = part[c][1], ph = quick::atan2 (i, r);
                    const F4 dev = quick::wrapped (ph - F4::load (C.lastPh.data() + b) - expect[(b >> 2) & 1]);
                    ph.store (C.lastPh.data() + b); F4::root (r * r + i * i).store (C.magIn.data() + b);
                    ((n + dev * k1) * bh).store (C.freqIn.data() + b);
                }
            }
        }
        const int64_t frameIndex = (inCount - kN / 2) / hop;
        const int64_t start = inCount - kN;
        const double t = (double) frameIndex * hop / sr;
        for (int c = 0; c < sides; ++c)
        {
            auto& C = ch[(size_t) c]; magA = C.magIn.data(); freqA = C.freqIn.data(); magO = C.magOut.data(); freqO = C.freqOut.data();
            std::fill (C.magOut.begin(), C.magOut.end(), 0.0f); std::fill (C.freqOut.begin(), C.freqOut.end(), 0.0f);
            processFrame (C, c, t, inputLen >= 0 && start >= inputLen);
        }
        // and back: the two sides again as one
        {
            const F4 k2 (quick::kTurn * (float) hop / sr), none (0.0f);
            F4 part[2][2]; float ends[4] {};
            for (int b = 0; b < kPadded; b += 4)
            {
                for (int c = 0; c < sides; ++c)
                {
                    auto& C = ch[(size_t) c]; const F4 ph = quick::wrapped (F4::load (C.synPh.data() + b) + k2 * F4::load (C.freqOut.data() + b)), m = F4::most (none, F4::load (C.magOut.data() + b));
                    ph.store (C.synPh.data() + b); F4 sn, cs; quick::sinCos (ph, sn, cs); part[c][0] = m * cs; part[c][1] = m * sn;
                }
                if (same) { part[1][0] = none; part[1][1] = none; }
                (part[0][0] - part[1][1]).store (re.data() + b); (part[0][1] + part[1][0]).store (im.data() + b);
                if (b == 0) { ends[0] = part[0][0].first(); ends[1] = part[1][0].first(); }
                if (b == kBins - 1) { ends[2] = part[0][0].first(); ends[3] = part[1][0].first(); }
                (part[0][0] + part[1][1]).store (work0.data() + b); (part[1][0] - part[0][1]).store (work1.data() + b);
            }
            for (int b = 1; b < kBins - 4; b += 4) { F4::load (work0.data() + b).storeBack (re.data() + kN - 3 - b); F4::load (work1.data() + b).storeBack (im.data() + kN - 3 - b); }
            for (int b = kBins - 4; b < kBins - 1; ++b) { re[(size_t) (kN - b)] = work0[(size_t) b]; im[(size_t) (kN - b)] = work1[(size_t) b]; }
            re[0] = ends[0]; im[0] = ends[1]; re[kBins - 1] = ends[2]; im[kBins - 1] = ends[3];          // the lowest and the highest bin have no turn
        }
        LiveFft::run (re.data(), im.data(), true);
        const F4 norm (hop == 256 ? 1.0f / 3.0f : 1.0f / 1.5f);   // what the overlapping Hann-squared windows sum to
        float* ol = ch[0].out.data(); float* orr = ch[1].out.data();
        for (int i = (int) std::max<int64_t> (0, -start); i < kN; i += 4)
        {
            const int o = (int) ((start + i) & (2 * kN - 1)); const F4 g = F4::load (win + i) * norm;
            (F4::load (ol + o) + F4::load (re.data() + i) * g).store (ol + o);
            if (! same) (F4::load (orr + o) + F4::load (im.data() + i) * g).store (orr + o);
        }
    }
    // an effect that treats the two sides differently, whatever comes in
    bool apart() const noexcept { return spec.fx == MatrixFx::Emergence && spec.p[3] != 0.0f; }

    // One frame of an effect: magA/freqA in, magO/freqO out (both zeroed before). The rules are MatrixFx.h's.
    void processFrame (Chan& s, int c, double t, bool after) noexcept
    {
        const float* p = P();
        const float hopS = (float) hop / sr;
        const float bh = binHz();
        const float hopRatio = (float) hop / 256.0f;       // the settings count frames of 256
        const uint32_t seed = spec.seed;
        switch (spec.fx)
        {
            case MatrixFx::Averaging:
            {
                const int N = std::max (1, std::min (histFrames, (int) std::lround (p[0] / hopRatio)));
                if (hist == nullptr) { passThrough(); break; }
                // the sums over the last N frames, kept: the newest comes in, the oldest goes out
                auto weigh = [&] (int from, double by) { const float* hm = histMag (c, from); const float* hf = histFreq (c, from); double* m = s.sumM.data(); double* w = s.sumF.data(); for (int b = 0; b < kBins; ++b) { m[b] += by * (double) hm[b]; w[b] += by * (double) (hm[b] * hf[b]); } };
                auto ago = [&] (int k) { return (s.histHead - k + 2 * histFrames) % histFrames; };      // 1: the last one kept
                remember (s, c);
                const int use = std::min (N, s.histCount);
                if (s.summed == 0 || (s.summed != use && s.summed != use - 1) || (use == histFrames && s.summed == use))
                {   // the start, or another number of frames: added up anew
                    std::fill (s.sumM.begin(), s.sumM.end(), 0.0); std::fill (s.sumF.begin(), s.sumF.end(), 0.0);
                    for (int k = 1; k <= use; ++k) weigh (ago (k), 1.0);
                }
                else { weigh (ago (1), 1.0); if (s.summed == use) weigh (ago (use + 1), -1.0); }
                s.summed = use;
                const double each = 1.0 / use;
                for (int b = 0; b < kBins; ++b)
                {
                    const double w = s.sumM[(size_t) b];
                    magO[b] = p[1] * (float) (std::max (0.0, w) * each) + (1 - p[1]) * magA[b];
                    freqO[b] = w > 1.0e-9 ? (float) (s.sumF[(size_t) b] / w) : freqA[b];
                }
                break;
            }
            case MatrixFx::Blurring:
            {
                const F4 g (1.0f - std::exp (-hopS / std::max (0.005f, p[0] / 1000.0f))), wet (p[1]), dry (1 - p[1]), none (0.0f);
                for (int b = 0; b < kPadded; b += 4)
                {
                    const F4 m = F4::load (magA + b), x = F4::load (freqA + b); F4 m1 = F4::load (s.m1.data() + b), f1 = F4::load (s.f1.data() + b);
                    m1 += g * (m - m1); f1 = F4::pick (f1 == none, x, f1); f1 += g * (x - f1);
                    m1.store (s.m1.data() + b); f1.store (s.f1.data() + b); (wet * m1 + dry * m).store (magO + b); f1.store (freqO + b);
                }
                break;
            }
            case MatrixFx::DroneMaker:
            {
                const float g = after ? 0.0f : 1.0f - std::exp (-hopS / std::max (0.05f, p[0]));
                const float fadeK = std::exp (-hopS / std::max (0.5f, p[5] * 0.5f));
                const F4 grow (g), fade (after ? fadeK : 1.0f), bh4 (bh), up (4.0f), none (0.0f); F4 n (0.0f, 1.0f, 2.0f, 3.0f), most (1.0e-12f);
                for (int b = 0; b < kPadded; b += 4, n += up)
                {
                    F4 m1 = F4::load (s.m1.data() + b) * fade, f1 = F4::load (s.f1.data() + b);
                    m1 += grow * (F4::load (magA + b) * up - m1); f1 = F4::pick (f1 == none, n * bh4, f1); f1 += grow * (F4::load (freqA + b) - f1);
                    m1.store (s.m1.data() + b); f1.store (s.f1.data() + b); most = F4::most (most, m1);
                }
                float x4[4]; most.store (x4); const float pk = std::max (std::max (x4[0], x4[1]), std::max (x4[2], x4[3]));
                const float comb = p[1] * (1.0f + 0.03f * std::sin (6.2831853f * p[4] * (float) t));
                const F4 gate (pk * std::pow (10.0f, p[3] / 20.0f)), one (1.0f), half (0.5f), turn (comb > 1.0f ? quick::kTurn / comb : 0.0f), wet (comb > 1.0f ? p[2] : 0.0f), drift (0.7f * (float) t), apiece (0.37f), little (0.0015f);
                n = F4 (0.0f, 1.0f, 2.0f, 3.0f);
                for (int b = 0; b < kPadded; b += 4, n += up)
                {
                    const F4 m1 = F4::load (s.m1.data() + b), f1 = F4::load (s.f1.data() + b), cc = half + half * quick::cos (f1 * turn), cc2 = cc * cc;
                    ((m1 & (m1 >= gate)) * ((one - wet) + wet * cc2 * cc2)).store (magO + b);
                    (f1 * (one + little * quick::sin (drift + apiece * n))).store (freqO + b);
                }
                break;
            }
            case MatrixFx::Freezing:
            {
                const F4 dec (std::pow (10.0f, -p[0] * hopS / 20.0f)), wet (p[2]), dry (1 - p[2]);
                for (int b = 0; b < kPadded; b += 4)
                {
                    const F4 m = F4::load (magA + b); F4 m1 = F4::load (s.m1.data() + b) * dec, f1 = F4::load (s.f1.data() + b);
                    const F4 louder = m > m1; m1 = F4::pick (louder, m, m1); f1 = F4::pick (louder, F4::load (freqA + b), f1);
                    m1.store (s.m1.data() + b); f1.store (s.f1.data() + b); (wet * m1 + dry * m).store (magO + b); f1.store (freqO + b);
                }
                break;
            }
            case MatrixFx::GateHold:
            {
                if (s.frameNo == 0) std::fill (s.timer.begin(), s.timer.end(), -1.0f);
                const float pk = loudest();
                if (! s.m2Set) { s.m2 = pk; s.m2Set = true; }
                s.m2 = std::max (s.m2 * std::pow (0.999f, hopRatio), pk);
                const float thr = s.m2 * std::pow (10.0f, p[0] / 20.0f);
                const float fade = std::max (0.001f, p[2] / 1000.0f), dec = std::pow (10.0f, -p[3] * hopS / 20.0f);
                for (int b = 0; b < kBins; ++b)
                {
                    float& tm = s.timer[(size_t) b];
                    if (tm < 0.0f && magA[(size_t) b] > thr)
                    {
                        tm = 0.0f; s.m1[(size_t) b] = magA[(size_t) b]; s.f1[(size_t) b] = freqA[(size_t) b];
                        s.hold[(size_t) b] = std::max (0.02f, p[1] / 1000.0f * (1.0f + p[4] * (2.0f * uni (s) - 1.0f)));
                    }
                    if (tm >= 0.0f)
                    {
                        const float H = s.hold[(size_t) b];
                        const float env = std::min ({ 1.0f, tm / fade, std::max (0.0f, (H - tm) / fade) });
                        magO[(size_t) b] = s.m1[(size_t) b] * env; freqO[(size_t) b] = s.f1[(size_t) b];
                        s.m1[(size_t) b] *= dec;
                        tm += hopS;
                        if (tm > H) tm = -1.0f;
                    }
                }
                break;
            }
            case MatrixFx::Weave:
            {
                const int K = std::max (2, std::min (8, (int) p[1]));
                if (hist != nullptr && ! after && t - s.lastSnap >= p[0] / 1000.0f)
                {
                    remember (s, c); s.lastSnap = t;
                }
                const float live = after ? 0.0f : p[3];
                for (int b = 0; b < kBins; ++b) { magO[b] = live * magA[b]; freqO[b] = freqA[b]; }
                const double inSec = inputLen >= 0 ? (double) inputLen / sr : t;
                const float fadeOut = after ? std::exp (-(float) (t - inSec) / std::max (0.3f, p[4] * 0.35f)) : 1.0f;
                const int n = std::min (K, s.histCount);
                for (int k = 0; k < n && hist != nullptr; ++k)
                {
                    // the snapshots, oldest first (as they were saved)
                    const int at = (s.histHead - n + k + 2 * histFrames) % histFrames;
                    const float wv = 0.5f + 0.5f * std::sin (6.2831853f * p[2] * (float) t + 6.2831853f * (float) k / (float) n);
                    const float w = wv * wv * fadeOut;
                    const float* hm = histMag (c, at); const float* hf = histFreq (c, at);
                    const F4 w4 (w);
                    for (int b = 0; b < kBins - 1; b += 4)
                    {
                        const F4 m = w4 * F4::load (hm + b), o = F4::load (magO + b);
                        F4::pick (m > o, F4::load (hf + b), F4::load (freqO + b)).store (freqO + b); (o + m).store (magO + b);
                    }
                    magO[kBins - 1] += w * hm[kBins - 1];
                }
                break;
            }
            case MatrixFx::Shimmer:
            {
                if (s.frameNo == 0) for (int b = 0; b < kBins; ++b) { s.phase[(size_t) b] = 6.2831853f * hash01 ((uint32_t) b * 3u + 1u); s.rate[(size_t) b] = 0.5f + hash01 ((uint32_t) b * 7u + 5u); }
                // the dice first, in the order they were always thrown; then everything four at a time
                for (int b = 0; b < kBins; ++b)
                {
                    work0[(size_t) b] = freqA[b] > p[4] ? uni (s) : 0.0f;
                    work1[(size_t) b] = std::max (1.0e-7f, uni (s)); work2[(size_t) b] = uni (s);
                }
                for (int b = kBins; b < kPadded; ++b) { work0[(size_t) b] = 0.0f; work1[(size_t) b] = 1.0f; work2[(size_t) b] = 0.0f; }
                const F4 on (quick::kTurn * p[2] * hopS), one (1.0f), half (0.5f), deep (p[1]), from (p[4]), perFrom (1.0f / p[4]), loud (p[3] / 20.0f * 3.32192809f), turn (quick::kTurn), spread (p[0] / 1200.0f);
                for (int b = 0; b < kPadded; b += 4)
                {
                    const F4 ph = quick::wrapped (F4::load (s.phase.data() + b) + on * F4::load (s.rate.data() + b)), x = F4::load (freqA + b), high = x > from; ph.store (s.phase.data() + b);
                    const F4 m = F4::load (magA + b) * (one - deep * (half + half * quick::sin (ph)));
                    const F4 fizz = quick::exp2 (loud * F4::least (one, (x - from) * perFrom + F4 (0.3f))) * (F4 (0.6f) + F4 (0.8f) * F4::load (work0.data() + b));
                    const F4 bell = F4::root (F4 (-1.38629436f) * quick::log2 (F4::load (work1.data() + b))) * quick::cos (turn * F4::load (work2.data() + b));      // a throw around zero, near ones likelier
                    F4::pick (high, m * fizz, m).store (work0.data() + b); (x * quick::exp2 (spread * bell)).store (work1.data() + b);
                }
                depositAll (work1.data(), work0.data(), 0, kBins - 1);
                break;
            }
            case MatrixFx::Shuffle:
            {
                const int G = std::max (1, (int) p[2]), groups = kBins / G;
                if (t - s.lastShuffle >= p[3] / 1000.0f || ! s.permSet)
                {
                    s.lastShuffle = t; s.permSet = true;
                    for (int g = 0; g < groups; ++g) s.perm[(size_t) g] = g;
                    const int range = std::max (1, (int) p[1] / G);
                    for (int g = 0; g < groups; ++g)
                        if (uni (s) * 100.0f < p[0])
                        {
                            const int h = std::min (groups - 1, std::max (0, g + (int) std::lround ((2.0f * uni (s) - 1.0f) * range)));
                            std::swap (s.perm[(size_t) g], s.perm[(size_t) h]);
                        }
                }
                for (int g = 0; g < groups; ++g)
                    for (int j = 0; j < G; ++j)
                    {
                        const int src = s.perm[(size_t) g] * G + j, dst = g * G + j;
                        if (src >= kBins || dst >= kBins || src < 0) continue;
                        magO[(size_t) dst] = magA[(size_t) src];
                        freqO[(size_t) dst] = freqA[(size_t) src] + (float) (dst - src) * bh;
                    }
                break;
            }
            case MatrixFx::Pulsing:
            {
                if (s.frameNo == 0) for (int b = 0; b < kBins; ++b) { s.timer[(size_t) b] = hash01 ((uint32_t) b * 13u + 3u) * p[0] / 1000.0f; s.hold[(size_t) b] = 1.0f; }
                const float tm = std::pow (p[4], (float) t);
                auto lim = [&] (float d)
                {
                    const float lo = 0.005f, hi = 2.0f;
                    if (d <= hi) return std::max (lo, d);
                    if (p[5] > 0.5f) return lo + std::fmod (d - lo, hi - lo);
                    const float span = hi - lo, u = std::fmod (d - lo, 2 * span); return lo + (u < span ? u : 2 * span - u);
                };
                const F4 l2on (std::log2 (std::max (1.0e-3f, p[2]))), l2off (std::log2 (std::max (1.0e-3f, p[3]))), sOn (p[0] / 1000.0f * tm), sOff (p[1] / 1000.0f * tm);
                for (int b = 0; b < kPadded; b += 4) { const F4 o = F4::load (octave.data() + b); (sOn * quick::exp2 (l2on * o)).store (work0.data() + b); (sOff * quick::exp2 (l2off * o)).store (work1.data() + b); }
                for (int b = 0; b < kBins; ++b)
                {
                    const float on = lim (work0[(size_t) b]), off = lim (work1[(size_t) b]);
                    float& tmr = s.timer[(size_t) b]; float& st = s.hold[(size_t) b];
                    tmr += hopS;
                    if (st > 0.5f && tmr > on) { st = 0; tmr = 0; } else if (st < 0.5f && tmr > off) { st = 1; tmr = 0; }
                    const float edge = std::min (1.0f, tmr / 0.006f);
                    magO[(size_t) b] = magA[(size_t) b] * (st > 0.5f ? edge : 1.0f - edge);
                    freqO[(size_t) b] = freqA[(size_t) b];
                }
                break;
            }
            case MatrixFx::Harmonizer:
            {
                for (int b = 0; b < kBins; ++b) { magO[(size_t) b] = p[6] * magA[(size_t) b]; freqO[(size_t) b] = freqA[(size_t) b]; }
                for (int k = 0; k < 3; ++k)
                {
                    const float r = std::pow (2.0f, p[(size_t) k] / 12.0f), lv = p[(size_t) (3 + k)];
                    if (lv <= 0) continue;
                    const F4 r4 (r), lv4 (lv); for (int b = 0; b < kPadded; b += 4) { (F4::load (freqA + b) * r4).store (work0.data() + b); (F4::load (magA + b) * lv4).store (work1.data() + b); }
                    depositAll (work0.data(), work1.data(), 1, kBins - 1);
                }
                break;
            }
            case MatrixFx::BinShift:
            {
                const int sh = (int) std::lround (p[0]);
                for (int b = 0; b < kBins; ++b) { magO[(size_t) b] = (1 - p[1]) * magA[(size_t) b]; freqO[(size_t) b] = freqA[(size_t) b]; }
                const F4 by ((float) sh * bh), wet (p[1]); for (int b = 0; b < kPadded; b += 4) { (F4::load (freqA + b) + by).store (work0.data() + b); (F4::load (magA + b) * wet).store (work1.data() + b); }
                depositAll (work0.data(), work1.data(), 1, kBins - 1);
                break;
            }
            case MatrixFx::PitchShift:
            {
                peakOf (p[3]);
                const float r = std::pow (2.0f, p[0] / 12.0f);
                for (int b = 1; b < kBins; ++b)
                {
                    const int pkb = owner[(size_t) b];
                    work0[(size_t) b] = pkb < 0 ? 0.0f : p[1] > 0.5f ? freqA[b] + p[2] * bh : freqA[b] + freqA[pkb] * (r - 1.0f);      // (0: put nowhere)
                }
                depositAll (work0.data(), magA, 1, kBins - 1);
                break;
            }
            case MatrixFx::Stretch:
            {
                float beta = p[1];
                if (p[2] > 0)
                {
                    float v = 0; const float pk = loudest();
                    if (! s.m2Set) { s.m2 = pk; s.m2Set = true; }
                    s.m2 = std::max (s.m2 * std::pow (0.995f, hopRatio), pk);
                    const float amp = std::min (1.0f, pk / std::max (1.0e-9f, s.m2));
                    switch ((int) std::lround (p[3]))
                    {
                        case 0: v = 2.0f * uni (s) - 1.0f; break;
                        case 1: v = std::sin (6.2831853f * p[4] * (float) t); break;
                        case 2: v = 2.0f * amp - 1.0f; break;
                        default: v = 1.0f - 2.0f * amp; break;
                    }
                    beta += p[2] * 0.5f * v;
                    if (p[5] > 0) { const float q = 0.02f + 0.3f * p[5]; beta = std::round (beta / q) * q; }
                }
                const float ny = 0.5f * sr;
                const F4 per (1.0f / ny), beta4 (beta), alpha (p[0]), half (0.5f * ny);
                for (int b = 0; b < kPadded; b += 4) { const F4 x = F4::load (freqA + b), w = x * per; (x + (beta4 + alpha * w) * w * half).store (work0.data() + b); }
                depositAll (work0.data(), magA, 1, kBins - 1);
                break;
            }
            case MatrixFx::Tracing:
            {
                std::fill (keep.begin(), keep.end(), (uint8_t) 0);
                const int mode = (int) std::lround (p[0]);
                if (mode == 0)
                {
                    for (int b = 0; b < kBins; ++b) idx[(size_t) b] = b;
                    const int K = std::min (kBins, std::max (1, (int) p[1]));
                    std::nth_element (idx.begin(), idx.begin() + (K - 1), idx.end(), [&] (int x, int y) { return magA[(size_t) x] > magA[(size_t) y]; });
                    for (int k = 0; k < K; ++k) keep[(size_t) idx[(size_t) k]] = 1;
                }
                else if (mode == 1) { for (int b = 0; b < kBins; ++b) { const float f = (float) b * bh; keep[(size_t) b] = f >= p[3] && f <= p[4]; } }
                else
                {
                    const float pk = loudest();
                    const float thr = pk * std::pow (10.0f, p[5] / 20.0f);
                    for (int b = 0; b < kBins; ++b) keep[(size_t) b] = magA[(size_t) b] >= thr;
                }
                const bool inv = p[2] > 0.5f;
                for (int b = 0; b < kBins; ++b) { const bool k = (keep[(size_t) b] != 0) != inv; magO[(size_t) b] = k ? magA[(size_t) b] : 0.0f; freqO[(size_t) b] = freqA[(size_t) b]; }
                break;
            }
            case MatrixFx::Filterbank:
            {
                std::array<float, 64> centres {}; int nc = 0;
                const int count = std::max (1, std::min (64, (int) p[2]));
                for (int k = 0; k < count; ++k)
                {
                    float f = p[1] < 0.01f ? p[0] * (float) (k + 1) : p[0] * std::pow (2.0f, p[1] * (float) k / 12.0f);
                    f *= std::pow (2.0f, p[4] * (2.0f * hash01 ((uint32_t) k * 31u + seed) - 1.0f) / 1200.0f);
                    if (f < 0.45f * sr) centres[(size_t) nc++] = std::log2 (std::max (1.0f, f));
                }
                const float wc = std::max (1.0f, p[3]);
                const float makeup = std::min (8.0f, std::sqrt ((float) kBins / std::max (1.0f, (float) nc * (wc / 30.0f) * 3.0f)));
                pitches();
                for (int i = 0; i < nc; ++i) around (centres[(size_t) i], 1200.0f / wc, 1.0f);
                through (makeup);
                break;
            }
            case MatrixFx::GlidingFilters:
            {
                const int count = std::max (1, std::min (16, (int) p[0]));
                if (s.filtCount != count)
                {
                    s.filtCount = count;
                    for (int i = 0; i < count; ++i) { s.filt[(size_t) i] = {}; s.filt[(size_t) i][4] = uni (s) * p[4] / 1000.0f; }
                }
                for (int i = 0; i < count; ++i)
                {
                    auto& q = s.filt[(size_t) i];
                    if (q[5] < 0.5f)
                    {
                        q[4] -= hopS;
                        if (q[4] <= 0)
                        {
                            q[5] = 1; q[2] = 0; q[3] = std::max (0.05f, p[3] / 1000.0f * (0.5f + uni (s)));
                            q[0] = p[5] * std::pow (p[6] / std::max (1.0f, p[5]), uni (s));
                            q[1] = p[2] * (2.0f * uni (s) - 1.0f);
                        }
                    }
                    else
                    {
                        q[2] += hopS; q[0] *= std::pow (2.0f, q[1] * hopS);
                        if (q[2] > q[3] || q[0] < 30.0f || q[0] > 0.45f * sr) { q[5] = 0; q[4] = p[4] / 1000.0f * (0.5f + uni (s)); }
                    }
                }
                pitches();
                for (int i = 0; i < count; ++i)
                {
                    const auto& q = s.filt[(size_t) i];
                    const float env = q[5] < 0.5f ? 0.0f : std::min ({ 1.0f, q[2] / (0.2f * q[3]), (q[3] - q[2]) / (0.2f * q[3]) });
                    if (env > 0.0f) around (std::log2 (std::max (1.0f, q[0])), 1200.0f / std::max (1.0f, p[1]), env);
                }
                through (4.0f);
                break;
            }
            case MatrixFx::Granulation:
            {
                if (hist == nullptr) { passThrough(); break; }
                const int newest = s.histHead;
                remember (s, c);
                const int bands = std::max (1, (int) p[1]);
                const float grainS = std::max (0.01f, p[0] / 1000.0f);
                for (int k = 0; k < bands; ++k)
                {
                    const float lo = 40.0f * std::pow (18000.0f / 40.0f, (float) k / bands), hi = 40.0f * std::pow (18000.0f / 40.0f, (float) (k + 1) / bands);
                    const float off = hash01 ((uint32_t) k * 101u + seed);
                    const int gi = (int) std::floor (t / grainS + off);
                    const uint32_t key = (uint32_t) (gi * 977 + k * 131) + seed * 17u;
                    if (hash01 (key) > p[4]) continue;
                    const float delay = p[2] / 1000.0f * hash01 (key * 3u + 1u);
                    const float shift = std::pow (2.0f, p[3] * (2.0f * hash01 (key * 5u + 2u) - 1.0f) / 12.0f);
                    const float ph = (float) std::fmod (t / grainS + off, 1.0);
                    const float env = std::sin (3.14159265f * ph);
                    const int back = (int) std::lround (delay * sr / hop);
                    if (back >= s.histCount) continue;
                    const int at = (newest - back + 2 * histFrames) % histFrames, b0 = (int) (lo / bh), b1 = std::min (kBins - 1, (int) (hi / bh));
                    const float* hm = histMag (c, at); const float* hf = histFreq (c, at);
                    for (int b = b0; b <= b1; ++b) { work0[(size_t) b] = hf[b] * shift; work1[(size_t) b] = hm[b] * env * 1.4f; }
                    depositAll (work0.data(), work1.data(), b0, b1);
                }
                break;
            }
            case MatrixFx::Emergence:
            {
                peakOf (p[4]);
                int known = -1; float env = 0.0f;                         // the bins of one partial swell together: worked out once
                for (int b = 0; b < kBins; ++b)
                {
                    const int pkb = owner[(size_t) b];
                    if (pkb < 0) { magO[b] = magA[b] * (1 - p[2]); freqO[b] = freqA[b]; continue; }
                    if (pkb == known) { magO[b] = magA[b] * env; freqO[b] = freqA[b]; continue; }
                    known = pkb;
                    const float pitch = 12.0f * std::log2 (std::max (20.0f, freqA[(size_t) pkb]) / 440.0f);
                    const uint32_t key = (uint32_t) (int) std::lround (pitch * 2.0f + 400.0f) * 2654435761u + seed;
                    const float rate = p[0] * (1.0f + p[1] * (2.0f * hash01 (key) - 1.0f) * 0.9f);
                    const float ph0 = 6.2831853f * hash01 (key ^ 0x5bd1e995u) + (c == 1 ? 3.14159265f * p[3] : 0.0f);
                    env = (1 - p[2]) + p[2] * std::pow (0.5f + 0.5f * std::sin (6.2831853f * rate * (float) t + ph0), 1.5f);
                    magO[(size_t) b] = magA[(size_t) b] * env; freqO[(size_t) b] = freqA[(size_t) b];
                }
                break;
            }
            case MatrixFx::PartialGlide:
            {
                peakOf (p[4]);
                int known = -1; float by = 1.0f;                          // the bins of one partial glide together
                for (int b = 1; b < kBins; ++b)
                {
                    const int pkb = owner[(size_t) b];
                    if (pkb < 0) { work0[(size_t) b] = freqA[b]; continue; }
                    if (pkb == known) { work0[(size_t) b] = freqA[b] * by; continue; }
                    known = pkb;
                    const float pitch = 12.0f * std::log2 (std::max (20.0f, freqA[(size_t) pkb]) / 440.0f);
                    const uint32_t key = (uint32_t) (int) std::lround (pitch + 200.0f) * 2246822519u + seed;
                    const float dir = p[2] + (1.0f - std::fabs (p[2])) * (hash01 (key) < 0.5f ? -1.0f : 1.0f);
                    const float rate = p[0] * (1.0f - p[1] + p[1] * hash01 (key * 7u + 3u)) * (dir >= 0 ? 1.0f : -1.0f) * std::max (0.2f, std::fabs (dir));
                    const float st = std::max (-p[3], std::min (p[3], rate * (float) t));
                    by = std::pow (2.0f, st / 12.0f); work0[(size_t) b] = freqA[b] * by;
                }
                depositAll (work0.data(), magA, 1, kBins - 1);
                break;
            }
            default: passThrough(); break;
        }
        ++s.frameNo;
    }
    void passThrough() noexcept { std::copy_n (magA, kBins, magO); std::copy_n (freqA, kBins, freqO); }
    // this frame, for the effects that look back (while both sides are the same, for both of them)
    void remember (Chan& s, int c) noexcept
    {
        for (int side = c; side <= (alike ? 1 : c); ++side) { std::copy_n (magA, kBins, histMag (side, s.histHead)); std::copy_n (freqA, kBins, histFreq (side, s.histHead)); }
        s.histHead = (s.histHead + 1) % histFrames; s.histCount = std::min (s.histCount + 1, histFrames);
    }
    // Filters by pitch: `pitches` takes every partial's pitch in octaves; `around` opens a bell at one pitch, k per octave
    // wide; `through` lets the partials pass. A bin's partial is never more than a few bins away, so a bell looks only there.
    void pitches() noexcept
    {
        for (int b = 0; b < kPadded; b += 4) quick::log2 (F4::most (F4 (1.0f), F4::load (freqA + b))).store (work0.data() + b);
        std::fill (work1.begin(), work1.end(), 0.0f);
    }
    void around (float centre, float k, float level) noexcept
    {
        const float per = 1.0f / binHz(), wide = 4.0f / k; const int reach = hop == 256 ? 6 : 4;
        const int b0 = std::max (0, (int) (std::exp2 (centre - wide) * per) - reach) & ~3, b1 = std::min (kBins - 1, (int) (std::min (1.0e6f, std::exp2 (centre + wide)) * per) + reach);
        const F4 c4 (centre), k4 (k), l4 (level), edge (4.0f), fall (-0.5f * 1.44269504f);
        for (int b = b0; b <= b1; b += 4)
        {
            const F4 d = (F4::load (work0.data() + b) - c4) * k4, in = F4::size (d) < edge;
            if (F4::any (in)) (F4::load (work1.data() + b) + (in & (l4 * quick::exp2 (fall * d * d)))).store (work1.data() + b);
        }
    }
    void through (float level) noexcept
    {
        const F4 one (1.0f), l4 (level);
        for (int b = 0; b < kPadded; b += 4) { (F4::load (magA + b) * F4::least (one, F4::load (work1.data() + b)) * l4).store (magO + b); F4::load (freqA + b).store (freqO + b); }
        magO[0] = freqO[0] = 0.0f;                                       // (nothing below the first bin)
    }

    // ================================================================= time domain
    // a delay line in delayMem: the sample `delay` samples before the one about to be written at index i
    float ringRead (int line, int64_t i, float delay) const noexcept
    {
        const double pos = (double) i - delay;
        if (pos < 0.0) return 0.0f;
        const int64_t i0 = (int64_t) pos; const float f = (float) (pos - (double) i0);
        const float* m = delayMem + (size_t) line * (size_t) ringSize;
        const int mask = ringSize - 1;
        auto at = [&] (int64_t k) { return k < 0 || k >= i ? 0.0f : m[(size_t) (k & mask)]; };
        const float y0 = at (i0 - 1), y1 = at (i0), y2 = at (i0 + 1), y3 = at (i0 + 2);
        return ((((0.5f * (y3 - y0) + 1.5f * (y1 - y2)) * f + (y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3)) * f + 0.5f * (y2 - y0)) * f + y1);
    }
    void ringWrite (int line, int64_t i, float v) noexcept { delayMem[(size_t) line * (size_t) ringSize + (size_t) (i & (ringSize - 1))] = v; }

    struct Grain { double q0 = 0, rho = 1; float amp = 0, gl = 1, gr = 1; int k = 0, n = 0; };
    struct Stream { int64_t c0 = 0, next = 0; int k = 0; float amp = 1, rho = 1, pan = 0; };
    float tdUni() noexcept { return (float) (tdRng() >> 8) * (1.0f / 16777216.0f); }
    void addGrain (const Grain& g) noexcept { if (numGrains < kGrains) grains[(size_t) numGrains++] = g; }
    void renderGrains (float& l, float& r, const HitView& hit) noexcept
    {
        for (int g = 0; g < numGrains;)
        {
            auto& G = grains[(size_t) g];
            const double q = G.q0 + G.k * G.rho;
            const bool beyond = q >= hit.len - 2;
            if (G.k >= G.n || (beyond && hit.final)) { grains[(size_t) g] = grains[(size_t) --numGrains]; continue; }
            if (! beyond)
            {
                const float w = std::sin (3.14159265f * (float) G.k / (float) G.n);
                const float a = G.amp * w * w;
                l += a * cubicAt (hit.l, hit.len, q) * G.gl;
                r += a * cubicAt (hit.r, hit.len, q) * G.gr;
            }
            ++G.k; ++g;
        }
    }

    void designBank() noexcept
    {
        const float* p = P();
        bankCount = 0;
        const int count = std::max (1, std::min (32, (int) p[1]));
        for (int k = 0; k < count; ++k)
        {
            const float f = p[0] * std::pow (2.0f, p[2] * (float) k / 12.0f);
            if (f >= 0.45f * sr) break;
            const float w0 = 6.2831853f * f / sr, al = std::sin (w0) / (2.0f * std::max (0.5f, p[3]));
            const float a0 = 1 + al;
            auto& c = bank[(size_t) bankCount++];
            c[0] = al / a0; c[1] = -al / a0; c[2] = -2 * std::cos (w0) / a0; c[3] = (1 - al) / a0;
            c[4] = std::pow (10.0f, p[4] * std::log2 (f / 1000.0f) / 20.0f) * std::sqrt (p[3] / 10.0f) / std::sqrt ((float) count) * 1.6f;
        }
    }

    void timeDomain (float xl, float xr, float& l, float& r, const HitView& hit) noexcept
    {
        const float* p = P();
        const int64_t i = inCount;
        const bool during = inputLen < 0;
        switch (spec.fx)
        {
            case MatrixFx::Chorus:
            {
                if (delayMem == nullptr) { l = xl; r = xr; break; }
                const int V = std::max (1, std::min (4, (int) p[4]));
                if (const int in = (int) (i & 15); in == 0)
                {   // the voices' delays: every sixteenth sample, and a straight line between
                    for (int v = 0; v < V; ++v)
                        for (int side = 0; side < 2; ++side)
                        {
                            auto at = [&] (int64_t k) { const double ph = p[0] * ((double) k / sr) + (double) v / V + 0.25 * side; return std::min ((float) ringSize - 8.0f, (p[2] + p[1] * (0.5f + 0.5f * quick::sin (quick::kTurn * (float) (ph - std::floor (ph))))) / 1000.0f * sr); };
                            auto& s = sweep[(size_t) (2 * v + side)]; s[0] = at (i); s[1] = (at (i + 16) - s[0]) / 16.0f;
                        }
                }
                float wl = 0, wr = 0, fbL = 0, fbR = 0; const float along = (float) (i & 15);
                for (int v = 0; v < V; ++v)
                {
                    const auto& a = sweep[(size_t) (2 * v)]; const auto& b = sweep[(size_t) (2 * v + 1)];
                    const float yl = ringRead (0, i, a[0] + a[1] * along), yr = ringRead (1, i, b[0] + b[1] * along);
                    wl += yl; wr += yr; if (v == 0) { fbL = yl; fbR = yr; }
                }
                ringWrite (0, i, xl + p[3] * fbL); ringWrite (1, i, xr + p[3] * fbR);
                l = (1 - p[5]) * xl + p[5] * wl / std::sqrt ((float) V);
                r = (1 - p[5]) * xr + p[5] * wr / std::sqrt ((float) V);
                break;
            }
            case MatrixFx::CombFilterbank:
            {
                if (delayMem == nullptr) { l = xl; r = xr; break; }
                const int count = std::max (1, std::min (12, (int) p[1]));
                const float g = 1.0f / std::sqrt ((float) count) * (1.0f - p[3]) * 4.0f;
                float sl = 0, sr2 = 0;
                for (int k = 0; k < count; ++k)
                {
                    if (teeth[(size_t) k] <= 0.0f) continue;
                    const float yl = ringRead (2 * k, i, teeth[(size_t) k]), yr = ringRead (2 * k + 1, i, teeth[(size_t) k]);
                    float& a = lp[(size_t) (2 * k)]; float& b = lp[(size_t) (2 * k + 1)];
                    a += (1.0f - p[4]) * (yl - a); b += (1.0f - p[4]) * (yr - b);
                    ringWrite (2 * k, i, xl + p[3] * a); ringWrite (2 * k + 1, i, xr + p[3] * b);
                    sl += yl; sr2 += yr;
                }
                l = p[5] * g * sl + (during ? (1 - p[5]) * xl : 0.0f);
                r = p[5] * g * sr2 + (during ? (1 - p[5]) * xr : 0.0f);
                break;
            }
            case MatrixFx::SuperFilterbank:
            {
                float sl = 0, sr2 = 0;
                for (int k = 0; k < bankCount; ++k)
                {
                    const auto& c = bank[(size_t) k]; auto& q = bq[(size_t) k];
                    const float yl = c[0] * xl + c[1] * q[1] - c[2] * q[2] - c[3] * q[3]; q[1] = q[0]; q[0] = xl; q[3] = q[2]; q[2] = yl;
                    const float yr = c[0] * xr + c[1] * q[5] - c[2] * q[6] - c[3] * q[7]; q[5] = q[4]; q[4] = xr; q[7] = q[6]; q[6] = yr;
                    sl += c[4] * yl; sr2 += c[4] * yr;
                }
                l = p[5] * sl + (during ? (1 - p[5]) * xl : 0.0f);
                r = p[5] * sr2 + (during ? (1 - p[5]) * xr : 0.0f);
                break;
            }
            case MatrixFx::GrainStreamer:
            {
                const float g = std::max (0.005f, p[0] / 1000.0f);
                const int gN = std::max (8, (int) (g * sr)), reps = std::max (1, (int) p[1]);
                const float stream = std::max (0.005f, p[2] / 1000.0f), cap = std::max (0.01f, p[3] / 1000.0f);
                if (during && (double) i >= nextCapture)
                {   // a new capture: its grains are taken from here
                    if (numStreams < kStreams) { Stream s; s.c0 = i; s.next = i; s.pan = 0.6f * (2.0f * tdUni() - 1.0f); streams[(size_t) numStreams++] = s; }
                    nextCapture += (double) cap * sr;
                }
                for (int k = 0; k < numStreams;)
                {
                    auto& s = streams[(size_t) k];
                    if (i >= s.next)
                    {
                        const float pan = s.pan * ((s.k & 1) ? -1.0f : 1.0f);
                        Grain G; G.q0 = (double) s.c0; G.rho = s.rho; G.amp = 0.6f * s.amp; G.n = gN;
                        G.gl = std::sqrt (0.5f * (1 - pan)) * 1.41f; G.gr = std::sqrt (0.5f * (1 + pan)) * 1.41f;
                        addGrain (G);
                        s.amp *= p[4]; s.rho *= std::pow (2.0f, p[5] / 12.0f);
                        ++s.k; s.next = s.c0 + (int64_t) ((double) s.k * stream * sr);
                    }
                    if (s.k >= reps) { streams[(size_t) k] = streams[(size_t) --numStreams]; continue; }
                    ++k;
                }
                renderGrains (l, r, hit);
                break;
            }
            case MatrixFx::IdeeFixer:
            {
                const float g = std::max (0.005f, p[2] / 1000.0f), sp = std::max (0.002f, p[3] / 1000.0f);
                const double total = (double) p[6] * sr;
                while ((double) i >= nextCloud && nextCloud < total)
                {
                    const int n = std::max (4, hit.len);
                    Grain G;
                    G.q0 = std::min (0.999f, std::max (0.0f, p[0] + p[1] * (tdUni() * 2.0f - 1.0f))) * (float) n;
                    const float semis = p[4] + p[5] * (tdUni() * 2.0f - 1.0f);
                    G.rho = std::pow (2.0f, semis / 12.0f);
                    G.n = std::max (8, (int) (g * sr));
                    const float pan = tdUni() * 2.0f - 1.0f;
                    G.gl = std::sqrt (0.5f * (1 - pan)) * 1.41f; G.gr = std::sqrt (0.5f * (1 + pan)) * 1.41f;
                    G.amp = 0.7f;
                    addGrain (G);
                    nextCloud += (double) sp * (0.6f + 0.8f * tdUni()) * sr;
                }
                renderGrains (l, r, hit);
                // the cloud has its own length: it ends there whatever the hit does
                if ((double) i >= total && numGrains == 0) { if (inputLen < 0) inputLen = inCount; }
                break;
            }
            default: l = xl; r = xr; break;
        }
    }

    // ================================================================= state
    float sr = 48000.0f;
    int hop = 256;
    LiveFxPools* pools = nullptr;
    LiveHistPool* histPool = nullptr;
    float* hist = nullptr;
    int histFrames = 64;
    LiveSpec spec;
    bool spectral = false, active = false, done = false;
    double bpm = 120.0, hitTime = 0.0;
    int64_t inCount = 0, inputLen = -1, tailN = 4800, fadeN = 1440;
    double ein = 0.0, eout = 0.0;
    float gain = 1.0f, gainTarget = 1.0f, gainCoef = 0.001f, prior = 1.0f, rawPeak = 1.0e-9f, learned = 0.0f;
    bool priorExact = false;
    std::array<Chan, 2> ch;
    bool alike = true, differed = false;       // so far both sides have been the same: one of them is worked out for both
    std::vector<float> eRing, re, im, octave, work0, work1, work2;
    float *magA = nullptr, *freqA = nullptr, *magO = nullptr, *freqO = nullptr;      // the frame of the side at work
    std::vector<int32_t> landing;
    std::vector<int> owner, peaks, idx;
    std::vector<uint8_t> keep;
    // time domain
    float* delayMem = nullptr; int ringSize = 4096;
    std::array<float, 24> lp {};
    std::array<float, 12> teeth {};                       // the combs' lengths, in samples
    std::array<std::array<float, 2>, 8> sweep {};         // the chorus's delays: where each is, and how fast it moves
    std::array<std::array<float, 5>, 32> bank {}; int bankCount = 0;
    std::array<std::array<float, 8>, 32> bq {};
    std::array<Grain, kGrains> grains {}; int numGrains = 0;
    std::array<Stream, kStreams> streams {}; int numStreams = 0;
    std::mt19937 tdRng { 1u };
    double nextCapture = 0.0, nextCloud = 0.0;
    LiveBounce balls;                 // Bounce Delay
    LiveFriction tape; float* held = nullptr;       // Friction Stretch
};
} // namespace nb
