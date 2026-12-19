// NeoBeat 2.0 — the player pool: plays rendered audio (One Shot cells, pad inserts, window slots,
// zone effects) and samples (grid rows, key-map sample zones), with pitch, pan, chokes, the voice's
// continuous modulation and the pad's real-time algorithm.
//
// Voices hold shared pointers to what they play, so a buffer the render worker replaces stays alive
// until the voice ends. (The worker also keeps replaced buffers for two minutes, so the audio thread
// is never the one that frees them in practice.)
#pragma once

#include "ModSystem.h"
#include "Rt.h"
#include "Sources.h"

namespace nb
{
struct PlayRequest
{
    RenderedPtr rendered;
    std::shared_ptr<const SampleData> sample;
    float gain = 1.0f, pan = 0.0f, semis = 0.0f;
    int pad = -1;           // for the tap, chokes and per-pad polyphony (-1: none)
    int choke = 0;          // choke group (0 none)
    int bus = 0;            // 0 kit, 1 grid, 2 slots (level groups)
    int layer = -1;         // the layer it belongs to (Rt.h); -1: Layermax for the grid bus, else Drums
    const PadAlgo* algo = nullptr; float algoOffset = 0.0f; float pitchHz = 200.0f;
    float fadeInMs = 0.0f;
    double startPos = 0.0;   // start this many source samples in (a render joined late)
    VoiceMod mod;            // continuous modulation lanes (state/frame pointers set by the caller)
};

class PlayerVoice
{
public:
    bool active = false;
    int pad = -1, choke = 0, bus = 0, layer = kLayerDrums;
    uint64_t order = 0;
    VoiceMod mod;

    void start (const PlayRequest& r, float engineSr, uint64_t ord) noexcept
    {
        rendered = r.rendered; sample = r.sample;
        if (rendered) { L = rendered->l.data(); R = rendered->r.data(); len = rendered->size(); srcRate = rendered->sampleRate; }
        else if (sample) { L = sample->left.data(); R = sample->right.empty() ? sample->left.data() : sample->right.data(); len = (int) sample->left.size(); srcRate = sample->sampleRate; }
        else { active = false; return; }
        if (len <= 1) { active = false; return; }
        sr = engineSr; pad = r.pad; choke = r.choke; bus = r.bus; order = ord;
        layer = r.layer >= 0 ? r.layer : (r.bus == 1 ? kLayerGrid : kLayerDrums);
        baseInc = (double) srcRate / sr * std::exp2 (r.semis / 12.0);
        pos = std::max (0.0, std::min (r.startPos, (double) (len - 2))); gain = r.gain; basePan = r.pan;
        chokeGain = 1.0f; choking = false; chokeStep = 1.0f / std::max (1.0f, 0.006f * sr);
        fade = r.fadeInMs > 0.0f ? 0.0f : 1.0f; fadeStep = r.fadeInMs > 0.0f ? 1.0f / (r.fadeInMs * 0.001f * sr) : 1.0f;
        algoOn = false;
        if (r.algo != nullptr && r.algo->type > 0) { algo.start (*r.algo, sr, r.pitchHz, r.algoOffset); algoOn = algo.on(); }
        tick = 0;
        mod.t = 0.0;
        mod.update (0, sr);
        applyMod (true);
        active = true;
    }

    void stopNow() noexcept { active = false; rendered.reset(); sample.reset(); }
    void startChoke() noexcept { choking = true; }

    // adds into the outputs
    void render (float* outL, float* outR, int n, float* tap, int tapPad, const BandSend& band = {}, const LaneOut& lanes = {},
                 const LayerGains* layers = nullptr) noexcept
    {
        if (! active) return;
        const bool scaled = layers != nullptr && ! layers->unity (layer);
        lanes.pick (pad, layer, outL, outR);    // the lane's own bus (transient designer, Stereoroom), or its layer's
        const bool sends = band.to (pad);
        for (int i = 0; i < n; ++i)
        {
            if (tick-- <= 0) { tick = 31; if (mod.active()) { mod.update (32, sr); applyMod (false); } }
            if (rampLeft > 0) { if (--rampLeft == 0) { gL = toL; gR = toR; } else { gL += dGL; gR += dGR; } }
            const int i0 = (int) pos;
            if (i0 >= len - 1) { finish(); return; }
            float l, r;
            if (inc == 1.0 && pos == (double) i0) { l = L[i0]; r = R[i0]; }          // at its own speed: as stored
            else                                                                        // band-limited (fix N1)
            {
                const auto& sinc = SincReader::get();
                l = sinc.read (L, len, pos, sincTable);
                r = sinc.read (R, len, pos, sincTable);
            }
            pos += inc;
            if (algoOn) algo.process (l, r);
            if (fade < 1.0f) { fade = std::min (1.0f, fade + fadeStep); l *= fade; r *= fade; }
            if (choking)
            {
                chokeGain -= chokeStep;
                if (chokeGain <= 0.0f) { finish(); return; }
                l *= chokeGain; r *= chokeGain;
            }
            float ol = l * gL, orr = r * gR;
            if (scaled) { const float lg = layers->at (layer, i); ol *= lg; orr *= lg; }
            if (tap != nullptr && pad == tapPad) tap[i] += 0.5f * (ol + orr);
            if (sends) { band.L[i] += ol * band.send[pad]; band.R[i] += orr * band.send[pad]; ol *= band.duck[pad]; orr *= band.duck[pad]; }
            outL[i] += ol; outR[i] += orr;
        }
    }

private:
    void finish() noexcept { active = false; rendered.reset(); sample.reset(); }
    // Level and pan glide to each new value over the 32 samples until the next (step 5: they jumped, which a fast
    // source or a lever moved quickly made audible as steps); a hit starts at its first value. Pitch still steps:
    // the read speed changing every 32 samples does not click.
    void applyMod (bool jump) noexcept
    {
        const float pan = std::max (-1.0f, std::min (1.0f, basePan + (mod.active() ? mod.pan : 0.0f)));
        const float g = gain * (mod.active() ? mod.levelMul : 1.0f);
        toL = g * (pan > 0.0f ? 1.0f - pan : 1.0f);
        toR = g * (pan < 0.0f ? 1.0f + pan : 1.0f);
        if (jump) { gL = toL; gR = toR; rampLeft = 0; }
        else { dGL = (toL - gL) / 32.0f; dGR = (toR - gR) / 32.0f; rampLeft = 32; }
        inc = baseInc * (mod.active() ? std::exp2 (mod.pitch / 12.0) : 1.0);
        sincTable = SincReader::get().tableFor (inc);
    }
    RenderedPtr rendered;
    std::shared_ptr<const SampleData> sample;
    const float* L = nullptr; const float* R = nullptr;
    int len = 0, tick = 0;
    float sr = 48000.0f, srcRate = 48000.0f, gain = 1.0f, basePan = 0.0f, gL = 1.0f, gR = 1.0f;
    float toL = 1.0f, toR = 1.0f, dGL = 0.0f, dGR = 0.0f;
    int rampLeft = 0;
    float chokeGain = 1.0f, chokeStep = 0.01f, fade = 1.0f, fadeStep = 1.0f;
    bool choking = false, algoOn = false;
    double pos = 0.0, inc = 1.0, baseInc = 1.0;
    int sincTable = 0;
    AlgoState algo;
};

class PlayerPool
{
public:
    static constexpr int kVoices = 64;

    void prepare (float sampleRate) noexcept { sr = sampleRate; for (auto& v : voices) v.stopNow(); }

    PlayerVoice* play (const PlayRequest& r) noexcept
    {
        if (! r.rendered && ! r.sample) return nullptr;
        if (r.choke > 0) chokeGroup (r.choke);
        PlayerVoice* target = nullptr;
        for (auto& v : voices) if (! v.active) { target = &v; break; }
        if (target == nullptr)
            for (auto& v : voices) if (target == nullptr || v.order < target->order) target = &v;
        target->mod = r.mod;
        target->start (r, sr, ++counter);
        return target->active ? target : nullptr;
    }

    void chokeGroup (int g) noexcept { if (g > 0) for (auto& v : voices) if (v.active && v.choke == g) v.startChoke(); }
    void chokePad (int pad) noexcept { for (auto& v : voices) if (v.active && v.pad == pad) v.startChoke(); }
    void allOff() noexcept { for (auto& v : voices) if (v.active) v.startChoke(); }

    void render (float* L, float* R, int n, float* tap, int tapPad, const BandSend& band = {}, const LaneOut& lanes = {},
                 const LayerGains* layers = nullptr) noexcept
    {
        for (auto& v : voices) if (v.active) v.render (L, R, n, tap, tapPad, band, lanes, layers);
    }
    int activeCount() const noexcept { int c = 0; for (auto& v : voices) c += v.active ? 1 : 0; return c; }

private:
    std::array<PlayerVoice, kVoices> voices;
    float sr = 48000.0f;
    uint64_t counter = 0;
};
} // namespace nb
