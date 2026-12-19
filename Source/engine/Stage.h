#pragma once

// The Stereoroom's sound (step 6): each placed node's strip, the stage they all play onto, and what the stage
// does as a whole. The law is the shared engine's (Source/neobeat/shared/StereoRoom.h: placementFor, RoomVerb,
// BassMono); this is how NeoBeat runs it.
//
// The strip is NeoBeat's own rather than the shared nsr::Strip for one reason: cost. The shared one works out a
// cosine and a sine for every sample, which is nothing for one element and a lot for sixty-four lanes. Here the
// two channel gains are worked out once per segment, where the node should be when the segment ends, and the
// strip moves to them in a straight line. A segment is at most 1024 samples and usually far fewer, so the
// straight line never strays far from the equal-power curve: a node swaying ear to ear once a beat keeps its
// power within 0.01 dB (tools/test_chain.cpp, section 9).

#include "Project.h"
#include <algorithm>
#include <cmath>

namespace nb
{

class StageStrip
{
public:
    void prepare (float sampleRate) noexcept { sr = std::max (8000.0f, sampleRate); primed = false; zl = zr = 0.0f; }

    // Where the node should be when the next n samples are done. The first aim lands at once.
    void aim (const nsr::Placement& p, int n) noexcept
    {
        const float g = p.gain * 1.41421356f;          // referred to the middle: an untouched node stays at unity
        const float tl = g * std::cos (p.angle), tr = g * std::sin (p.angle);
        const float ts = p.mono ? 0.0f : p.side;
        cut = p.cutoff;
        // a node at the front is not filtered at all, so one put on the stage and left there is untouched
        filter = cut < 19000.0f;
        a = filter ? 1.0f - std::exp (-6.283185307179586f * std::max (20.0f, cut) / sr) : 1.0f;
        if (! primed || n <= 0)
        {
            gl = tl; gr = tr; side = ts; send = p.send;
            dgl = dgr = dside = dsend = 0.0f; left = 0; primed = true;
            return;
        }
        const float k = 1.0f / (float) n;
        dgl = (tl - gl) * k; dgr = (tr - gr) * k; dside = (ts - side) * k; dsend = (p.send - send) * k;
        left = n; tgl = tl; tgr = tr; tside = ts; tsend = p.send;
    }

    // The node's own sound into the stage, and what it sends to the room.
    void process (const float* inL, const float* inR, float* outL, float* outR, float* sendL, float* sendR, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            if (left > 0)
            {
                if (--left == 0) { gl = tgl; gr = tgr; side = tside; send = tsend; }
                else { gl += dgl; gr += dgr; side += dside; send += dsend; }
            }
            const float mid = 0.5f * (inL[i] + inR[i]), sd = 0.5f * (inL[i] - inR[i]) * side;
            float l = mid + sd, r = mid - sd;          // mid/side: the mono sum is unchanged by any width
            if (filter) { zl += a * (l - zl); zr += a * (r - zr); l = zl; r = zr; }
            l *= gl; r *= gr;
            outL[i] += l; outR[i] += r;
            sendL[i] += l * send; sendR[i] += r * send;
        }
        if (! filter) zl = zr = 0.0f;
    }

    bool isPrimed() const noexcept { return primed; }
    void unprime() noexcept { primed = false; zl = zr = 0.0f; }

private:
    float sr = 48000.0f, cut = 20000.0f, a = 1.0f, zl = 0.0f, zr = 0.0f;
    float gl = 1.0f, gr = 1.0f, side = 1.0f, send = 0.0f;
    float dgl = 0.0f, dgr = 0.0f, dside = 0.0f, dsend = 0.0f;
    float tgl = 1.0f, tgr = 1.0f, tside = 1.0f, tsend = 0.0f;
    int left = 0;
    bool primed = false, filter = false;
};

// Where the placed sound goes this segment, handed to each Drums engine: the stage and the room's send, and the
// strips of that engine's own 16 lanes (null where the lane is not on the stage). Layers that are one node each
// (Matrixxxer, Layermax, the Samplers) get a bus of their own, which the players, the effect units and any
// voice of that layer write to instead of the mix.
struct StageBus
{
    float* L = nullptr; float* R = nullptr;            // the stage
    float* sendL = nullptr; float* sendR = nullptr;    // the room
    StageStrip* const* laneStrip = nullptr;            // kNumPads, per lane
    float* const* layerL = nullptr; float* const* layerR = nullptr;   // kNumLayers; null: that layer goes to the mix
    bool* layerUsed = nullptr;
    bool on() const noexcept { return L != nullptr; }
    StageStrip* strip (int lane) const noexcept { return laneStrip != nullptr && lane >= 0 && lane < kNumPads ? laneStrip[lane] : nullptr; }
    bool pickLayer (int layer, float*& l, float*& r) const noexcept
    {
        if (layerL == nullptr || layer < 0 || layer >= kNumLayers || layerL[layer] == nullptr) return false;
        l = layerL[layer]; r = layerR[layer]; layerUsed[layer] = true;
        return true;
    }
};

// The room's three knobs in the shared FDN's terms.
inline float stageSeconds (const nsr::Stage& s) noexcept { return 0.25f + 2.75f * std::clamp (s.decay, 0.0f, 1.0f); }     // 0.25 to 3 s
inline float stageDampHz (const nsr::Stage& s) noexcept { return 1500.0f * std::pow (2.0f, 4.0f * (1.0f - std::clamp (s.damp, 0.0f, 1.0f))); }  // 24 kHz to 1.5 kHz
} // namespace nb
