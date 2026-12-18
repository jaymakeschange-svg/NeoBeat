// NeoBeat 3.0 - the sound chain: everything NeoBeat plays passes through it, so every sound carries a little
// of NeoBeat's own character (the user's design, 18 Dec 2026; docs/PROPOSED-FEATURES.md, "The sound engine").
//
//   lanes and everything else, summed  >  x reference  >  Colour  >  bus compressor  >  transient designer  >
//   disperser  >  mastering EQ (+ its harmonic stage)  >  master volume  >  peak control  >  dither
//
// Colour, the compressor, the transient designer, the EQ and the peak control are Airwindows' BussColors4,
// Logical4, Point, Stonefire and ClipOnly2 (Source/dsp/airwindows, each proven sample-identical to the
// original by tools/airwindows/null_test.sh). Each runs without its own dither; Airwindows' floating-point
// dither is applied once, here, at the very end. The disperser and the harmonic stage are NeoBeat's own.
//
// The mix reaches Colour at a fixed reference level (the old master's -9 dB), so 20% colour means the same
// colour whatever the master volume; the master volume is applied after the EQ, ahead of the peak control.
#pragma once

#include "airwindows/BussColors4.h"
#include "airwindows/ClipOnly2.h"
#include "airwindows/Logical4.h"
#include "airwindows/Point.h"
#include "airwindows/Stonefire.h"
#include "ChainSettings.h"
#include "Disperser.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nb
{
// The harmonic stage under the mastering EQ: each of the EQ's three bands gains odd harmonics in step with
// how far its knob is boosted. The weight grows with the fourth power of the boost, so nothing is added while a
// knob is flat or cut, little through most of its travel, and the harmonics only become plain near the top.
class EqHarmonics
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        lowL.lowpass (sr, 250.0); lowR = lowL;
        highL.highpass (sr, 6000.0); highR = highL;
    }
    void set (float air, float fire, float stone) noexcept { wAir = weight (air); wFire = weight (fire); wStone = weight (stone); }
    bool active() const noexcept { return wAir > 0.0f || wFire > 0.0f || wStone > 0.0f; }

    void process (float* L, float* R, int n) noexcept
    {
        if (! active()) return;
        for (int i = 0; i < n; ++i)
        {
            L[i] += harmonics (L[i], lowL, highL);
            R[i] += harmonics (R[i], lowR, highR);
        }
    }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass (double sr, double f) { design (sr, f, true); }
        void highpass (double sr, double f) { design (sr, f, false); }
        void design (double sr, double f, bool low)
        {
            constexpr double pi = 3.14159265358979323846;     // MSVC has no M_PI without _USE_MATH_DEFINES
            const double w = 2.0 * pi * f / sr, c = std::cos (w), alpha = std::sin (w) / (2.0 * 0.70710678), a0 = 1.0 + alpha;
            b0 = (low ? (1.0 - c) : (1.0 + c)) * 0.5 / a0; b1 = (low ? (1.0 - c) : -(1.0 + c)) / a0; b2 = b0;
            a1 = -2.0 * c / a0; a2 = (1.0 - alpha) / a0;
        }
        double run (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    // Stonefire's own filters already add a trace of harmonics as a band is boosted (a loud 100 Hz tone's 3rd at
    // -33 dB with Stone at 0.75, -30 dB at full); this stage leaves that alone through most of the travel (+0.1 dB
    // at 0.75) and takes the 3rd to -17 dB at full (tools/test_chain.cpp measures both).
    static float weight (float knob) noexcept { const float u = std::max (0.0f, (knob - 0.5f) * 2.0f); return u * u * u * u; }
    static double sat (double x) noexcept { constexpr double g = 2.0; return std::tanh (g * x) / g - x; }   // only what the curve adds

    float harmonics (float x, Biquad& low, Biquad& high) noexcept
    {
        const double lo = low.run (x), hi = high.run (x), mid = x - lo - hi;
        return (float) (wStone * sat (lo) + wFire * sat (mid) + wAir * sat (hi));
    }

    double sr = 48000.0;
    Biquad lowL, lowR, highL, highR;
    float wAir = 0.0f, wFire = 0.0f, wStone = 0.0f;
};

// Point's own amount (its B control, 0.5 = untouched) for a transient knob reading -1..+1, the mix's and each
// lane's alike. Above zero the knob stops at Point +0.8: measured on single hits and on factory patterns, the
// lift of the attacks grows up to there (a kick's crest +4.1 dB), and past it Point's slow follower stops
// catching up, so it lifts the whole sound instead (+6 dB at +1, the crest back where it was).
inline float pointAmount (float knob) noexcept
{
    const float k = std::max (-1.0f, std::min (1.0f, knob));
    return 0.5f + 0.5f * (k > 0.0f ? 0.8f * k : k);
}

class MasterChain
{
public:
    static constexpr float kReference = 0.35f;     // -9 dB: the level the mix reaches Colour at

    // ClipOnly2 looks one 44.1 kHz sample ahead, so the chain delays everything by this many samples
    int latency() const noexcept { return std::max (1, std::min (16, (int) std::floor (sr / 44100.0))); }

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        colour.prepare (sampleRate); comp.prepare (sampleRate); point.prepare (sampleRate);
        eq.prepare (sampleRate); clip.prepare (sampleRate);
        colour.noise = comp.noise = point.noise = eq.noise = clip.noise = false;   // the dither comes once, at the end
        disperser.prepare (sampleRate);
        harmonics.prepare (sampleRate);
        apply (settings, true);
    }

    void reset() noexcept
    {
        colour.reset (0x9E3779B9u, 0x7F4A7C15u); comp.reset (0x85EBCA6Bu, 0xC2B2AE35u); point.reset (0x27D4EB2Fu, 0x165667B1u);
        eq.reset (0xD3A2646Cu, 0xFD7046C5u); clip.reset (0u, 0u);
        colour.noise = comp.noise = point.noise = eq.noise = clip.noise = false;
        disperser.reset();
        fpdL = 0x2545F491u; fpdR = 0x9E3779B1u;
        apply (settings, true);
    }

    void apply (const ChainSettings& s, bool force = false) noexcept
    {
        if (! force && s == settings) return;
        settings = s;
        colour.A = (std::max (0, std::min (s.colourMode, ChainSettings::kColourModes - 1)) + 0.5f) / ChainSettings::kColourModes;
        colour.B = 0.5f; colour.C = 0.5f; colour.D = clamp01 (s.colourAmount);
        comp.A = clamp01 (s.compThreshold); comp.B = clamp01 (s.compRatio); comp.C = clamp01 (s.compSpeed);
        comp.D = clamp01 (s.compMakeup); comp.E = clamp01 (s.compMix);
        point.A = 0.5f; point.B = pointAmount (s.transient); point.C = clamp01 (s.transientSpeed);
        point.ceiling = std::pow (10.0, std::max (0.0f, s.transientCeilingDb) / 20.0);
        disperser.set (s.disperserAmount, s.disperserFrequency, s.disperserPinch);
        eq.A = clamp01 (s.air); eq.B = clamp01 (s.fire); eq.C = clamp01 (s.stone); eq.D = clamp01 (s.range);
        harmonics.set (s.air, s.fire, s.stone);
    }
    const ChainSettings& current() const noexcept { return settings; }

    // Colour to the EQ, in place. The mix must already be at the reference level.
    void processTone (float* L, float* R, int n) noexcept
    {
        float* io[2] = { L, R };
        colour.processReplacing (io, io, n);
        if (settings.compOn) comp.processReplacing (io, io, n);
        if (settings.transientOn) point.processReplacing (io, io, n);
        if (settings.disperserOn) disperser.process (L, R, n);
        eq.processReplacing (io, io, n);
        harmonics.process (L, R, n);
    }

    // The peak control and the dither, in place, after the master volume.
    void processOutput (float* L, float* R, int n) noexcept
    {
        float* io[2] = { L, R };
        clip.processReplacing (io, io, n);
        // Airwindows' 32-bit floating-point dither, as each of its plugins ends (here once for the chain)
        for (int i = 0; i < n; ++i)
        {
            int expon;
            double l = L[i], r = R[i];
            frexpf ((float) l, &expon);
            fpdL ^= fpdL << 13; fpdL ^= fpdL >> 17; fpdL ^= fpdL << 5;
            l += ((double (fpdL) - uint32_t (0x7fffffff)) * 5.5e-36l * std::pow (2, expon + 62));
            frexpf ((float) r, &expon);
            fpdR ^= fpdR << 13; fpdR ^= fpdR >> 17; fpdR ^= fpdR << 5;
            r += ((double (fpdR) - uint32_t (0x7fffffff)) * 5.5e-36l * std::pow (2, expon + 62));
            L[i] = (float) l; R[i] = (float) r;
        }
    }

private:
    static float clamp01 (float v) noexcept { return std::max (0.0f, std::min (1.0f, v)); }

    double sr = 48000.0;
    ChainSettings settings;
    aw::BussColors4 colour;
    aw::Logical4 comp;
    aw::Point point;
    Disperser disperser;
    aw::Stonefire eq;
    EqHarmonics harmonics;
    aw::ClipOnly2 clip;
    uint32_t fpdL = 0x2545F491u, fpdR = 0x9E3779B1u;
};
} // namespace nb
