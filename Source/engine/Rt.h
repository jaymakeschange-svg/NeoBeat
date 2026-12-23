// NeoBeat 2.0 — real-time plumbing: rendered audio, a lock-free publisher for the state the audio
// thread reads, and a content hasher for the render cache.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nb
{
// A short queue from one thread to one other, without locks: the notes the editor plays, in the order they were played.
template <class T, int N> struct ShortQueue
{
    bool push (const T& x) noexcept
    {
        const int w = to.load (std::memory_order_relaxed), next = (w + 1) % N;
        if (next == from.load (std::memory_order_acquire)) return false;          // full: nobody is taking them out
        items[(size_t) w] = x; to.store (next, std::memory_order_release); return true;
    }
    bool pop (T& x) noexcept
    {
        const int r = from.load (std::memory_order_relaxed);
        if (r == to.load (std::memory_order_acquire)) return false;
        x = items[(size_t) r]; from.store ((r + 1) % N, std::memory_order_release); return true;
    }
private:
    std::array<T, N> items {}; std::atomic<int> from { 0 }, to { 0 };
};

// BANDS: where a lane's send goes. Read at the one place each sound path adds its output to the
// mix - a live voice, a prepared copy, a live effect unit - because that is where the lane is
// still known. A lane at send s puts s of itself on the bus and keeps `duck` of its direct path:
// 1 - s (1 - dry). So a lane turned fully up sounds the way the bank was set by ear, wet 1.0 over
// dry 0.4 (docs/DECISIONS.md, "BANDS - the defaults"); at 0 nothing about the lane changes. A
// null bus is off.
struct BandSend
{
    const float* send = nullptr;          // per lane, 0..1
    const float* duck = nullptr;          // per lane
    float* L = nullptr; float* R = nullptr;
    int lanes = 0;
    bool to (int pad) const noexcept { return L != nullptr && pad >= 0 && pad < lanes && send[pad] > 0.0f; }
};

// The four kinds of layer a preset holds (NeoBeat 3.0, step 3). A sound belongs to the layer it comes from:
// Drums - the 16 lanes, their prepared hits, effects and windows, One Shot, and lanes played from keys;
// Matrixxxer - the Draw view's marks; Layermax - the grid; Sampler - the key map's Sample and Kit zones.
// Step 4 adds up to three more Drums layers and three more Sampler layers (the user, 18 Dec: four of each, one
// Matrixxxer, one Layermax). The first four keep their numbers, so a project saved after step 3 loads as it was.
enum Layer : int
{
    kLayerDrums = 0, kLayerMatrix = 1, kLayerGrid = 2, kLayerSampler = 3,
    kLayerDrums2 = 4, kLayerDrums3 = 5, kLayerDrums4 = 6,
    kLayerSampler2 = 7, kLayerSampler3 = 8, kLayerSampler4 = 9,
    kNumLayers = 10
};
constexpr int kMaxDrums = 4, kMaxSamplers = 4;
// the n-th Drums or Sampler layer (0-based) and back; -1 where a layer is of another kind
constexpr int drumsLayer (int n) noexcept { return n <= 0 ? kLayerDrums : kLayerDrums2 + (n - 1); }
constexpr int samplerLayer (int n) noexcept { return n <= 0 ? kLayerSampler : kLayerSampler2 + (n - 1); }
constexpr int drumsIndex (int layer) noexcept { return layer == kLayerDrums ? 0 : (layer >= kLayerDrums2 && layer <= kLayerDrums4 ? layer - kLayerDrums2 + 1 : -1); }
constexpr int samplerIndex (int layer) noexcept { return layer == kLayerSampler ? 0 : (layer >= kLayerSampler2 && layer <= kLayerSampler4 ? layer - kLayerSampler2 + 1 : -1); }
// what kind a layer is: kLayerDrums, kLayerMatrix, kLayerGrid or kLayerSampler
constexpr int layerKind (int layer) noexcept { return drumsIndex (layer) >= 0 ? kLayerDrums : samplerIndex (layer) >= 0 ? kLayerSampler : layer; }

// Each layer's gain across one segment - its level, mute and solo - ramped from where the last segment
// ended, so moving a layer's level or muting it never clicks. Every source multiplies its output by
// at (its layer, its sample index) before anything leaves it, room and BANDS sends included.
struct LayerGains
{
    std::array<float, kNumLayers> from = ones(), step {};
    static std::array<float, kNumLayers> ones() noexcept { std::array<float, kNumLayers> a {}; a.fill (1.0f); return a; }
    float at (int layer, int i) const noexcept
    {
        const int k = layer < 0 || layer >= kNumLayers ? 0 : layer;
        return from[(size_t) k] + step[(size_t) k] * (float) i;
    }
    bool unity (int layer) const noexcept
    {
        const int k = layer < 0 || layer >= kNumLayers ? 0 : layer;
        return from[(size_t) k] == 1.0f && step[(size_t) k] == 0.0f;
    }
};

// Each lane's own bus while its transient designer is on (Engine::laneOut). A lane's voices, its prepared
// hits and its effect units all sum there, so the designer hears the whole lane; the engine works each
// bus once per segment, before the sound chain. A lane without one goes straight into the mix.
// From step 6 a lane on the Stereoroom's stage has a bus too, and so does a layer placed there as one node
// (Matrixxxer, Layermax, a Sampler): a sound of such a layer goes to its layer's bus first. A tab with effects has
// one as well (TabFx.h), Drums included.
struct LaneOut
{
    float* const* L = nullptr;            // per lane; null for a lane that goes straight into the mix
    float* const* R = nullptr;
    bool* used = nullptr;
    int lanes = 0;
    float* const* layerL = nullptr;       // per layer (kNumLayers); null for a layer with no place on the stage and no effects
    float* const* layerR = nullptr;
    bool* layerUsed = nullptr;
    // points l/r at the layer's bus or the lane's bus when there is one, and leaves them as given otherwise
    void pick (int pad, int layer, float*& l, float*& r) const noexcept
    {
        const bool lane = L != nullptr && pad >= 0 && pad < lanes && L[pad] != nullptr;
        // a Drums lane keeps its own bus (its transient designer, its place on the stage) when its whole tab has one
        // too, for the tab's effects: the lane's bus is put into the tab's afterwards (Engine::mixLanes)
        if (layerL != nullptr && layer >= 0 && layer < kNumLayers && layerL[layer] != nullptr && ! (layer == kLayerDrums && lane))
        {
            l = layerL[layer]; r = layerR[layer]; layerUsed[layer] = true;
            return;
        }
        if (! lane) return;
        l = L[pad]; r = R[pad]; used[pad] = true;
    }
};

// A rendered sound at the engine's sample rate.
struct Rendered
{
    std::vector<float> l, r;
    float sampleRate = 48000.0f;
    int size() const noexcept { return (int) l.size(); }
};
using RenderedPtr = std::shared_ptr<const Rendered>;

// One writer (any non-audio thread, serialised by a mutex) publishes immutable objects; the audio
// thread reads the newest between beginBlock and endBlock. Replaced objects are kept until the
// audio thread can no longer be holding them, then freed by the writer side (never on the audio thread).
template <typename T>
class RtPublisher
{
public:
    ~RtPublisher()
    {
        delete current.load();
        for (auto& r : retired) delete r.ptr;
    }

    // ---- audio thread
    const T* beginBlock() noexcept
    {
        epoch.fetch_add (1, std::memory_order_seq_cst);   // odd: inside a block
        return current.load (std::memory_order_seq_cst);
    }
    void endBlock() noexcept { epoch.fetch_add (1, std::memory_order_seq_cst); }

    // ---- writer threads
    void publish (std::unique_ptr<T> next)
    {
        std::lock_guard<std::mutex> lock (mutex);
        T* old = current.exchange (next.release(), std::memory_order_seq_cst);
        const uint64_t e = epoch.load (std::memory_order_seq_cst);
        if (old != nullptr) retired.push_back ({ old, e });
        collectLocked();
    }
    void collect() { std::lock_guard<std::mutex> lock (mutex); collectLocked(); }
    size_t pending() { std::lock_guard<std::mutex> lock (mutex); return retired.size(); }
    // the newest object, for writer-side reads (never freed while the caller holds the lock it returns)
    const T* peek() const noexcept { return current.load(); }

private:
    struct Retired { T* ptr; uint64_t epoch; };
    void collectLocked()
    {
        const uint64_t now = epoch.load (std::memory_order_seq_cst);
        for (size_t i = 0; i < retired.size();)
        {
            const auto& r = retired[i];
            // retired outside a block (even epoch): the audio thread will load the new pointer next.
            // retired inside a block (odd): wait for that block to end.
            const bool safe = (r.epoch % 2 == 0) || now > r.epoch;
            if (safe) { delete r.ptr; retired[i] = retired.back(); retired.pop_back(); }
            else ++i;
        }
    }
    std::atomic<T*> current { nullptr };
    std::atomic<uint64_t> epoch { 0 };
    std::mutex mutex;
    std::vector<Retired> retired;
};

// FNV-1a over the fields that decide a render.
struct Hasher
{
    uint64_t h = 1469598103934665603ull;
    Hasher& bytes (const void* p, size_t n) noexcept
    {
        const auto* b = (const uint8_t*) p;
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
        return *this;
    }
    Hasher& f (float v) noexcept { return bytes (&v, sizeof v); }
    Hasher& d (double v) noexcept { return bytes (&v, sizeof v); }
    Hasher& i (int64_t v) noexcept { return bytes (&v, sizeof v); }
    Hasher& u (uint64_t v) noexcept { return bytes (&v, sizeof v); }
    Hasher& s (const std::string& v) noexcept { i ((int64_t) v.size()); return bytes (v.data(), v.size()); }
};
} // namespace nb
