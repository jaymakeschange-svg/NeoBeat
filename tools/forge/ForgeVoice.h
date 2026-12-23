// NeoBeat — the forge: what gives a stock sound its weight and its note (23 December 2026).
//
// The sound as it was goes in as the strike. Four things come out of it:
//   the body     one round tone that falls onto its note and rings out, as the bass drum of the first drum machines did:
//                a struck resonator, bent a little, so that it has a few warm harmonics which die before the note does;
//   the strings  two delay loops tuned to notes, with stiffness and a low-pass inside each, after the physical-modelling
//                synths of the nineties: the strike sets them ringing, their highs die first, and all their partials
//                belong to one object;
//   the box      a few broad resonances between the two, so that the middle isn't empty;
//   the wires    noise in a band of its own: snare wires, the breath of a hat.
// And on top the old sound itself, lower and darker than it was: that is what keeps it recognisable.
#pragma once

#include "Source/dsp/Core.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nb
{
struct ForgeSpec
{
    float noteHz = 65.406f;                                   // the note everything below is counted from
    // the old sound on top
    float own = 0.5f, ownSemis = 0.0f, ownLow = 150.0f, ownHigh = 7000.0f, ownFall = 0.0f, ownFloor = 1200.0f, ownBend = 0.0f, ownT60 = 0.0f, ownDelay = 0.0f, ownWide = 1.0f;
    // the body
    float body = 0.0f, bodyRatio = 1.0f, bodyT60 = 0.6f, bodyPunch = 0.3f, bodyPunchT60 = 0.12f, bodyAttack = 0.0012f,
          bodyHold = 0.0f, bodyDrop = 14.0f, bodyDropMs = 10.0f, bodyZap = 0.0f, bodyZapMs = 3.0f, bodySigh = 1.0f, bodySighMs = 120.0f, bodyBend = 0.6f, bodyBias = 0.25f, bodyPhase = 0.0f;
    float body2 = 0.0f, body2Ratio = 1.83f, body2T60 = 0.12f;
    // the strike into the strings: a mallet's push, a rub of noise, and the old sound
    float mallet = 0.0f, malletMs = 2.0f, rub = 0.0f, rubMs = 4.0f, rubHz = 2500.0f, strike = 0.0f, strikeHz = 2500.0f, strikeLow = 40.0f, strikeMs = 70.0f, place = 0.0f;
    float direct = 0.0f;                                      // the mallet itself, heard
    // the strings
    float s1 = 0.0f, s1Ratio = 2.0f, s1T60 = 0.8f, s1High = 0.15f, s1Spread = 2.05f, s1Pan = -0.2f, s1Drop = 0.0f;
    float s2 = 0.0f, s2Ratio = 3.0f, s2T60 = 0.6f, s2High = 0.12f, s2Spread = 2.1f, s2Pan = 0.2f, s2Drop = 0.0f;
    float series = 0.0f, dropMs = 40.0f;
    // the box
    float box = 0.0f, box1Hz = 180.0f, box1Q = 4.0f, box1 = 1.0f, box2Hz = 420.0f, box2Q = 5.0f, box2 = 0.7f, box3Hz = 850.0f, box3Q = 5.0f, box3 = 0.4f;
    // the wires
    float wires = 0.0f, wiresHz = 3000.0f, wiresQ = 0.6f, wiresLow = 700.0f, wiresT60 = 0.2f, wiresSnap = 0.4f, wiresSnapT60 = 0.03f, wiresAttack = 0.0005f, wiresWide = 0.5f;
    // six squares, as in the first electronic cymbals
    float metal = 0.0f, metalHz = 205.0f, metalBand = 5200.0f, metalQ = 1.2f, metalT60 = 0.12f, metalLow = 1500.0f, metalToStrings = 0.0f;
    // noise shaped in six bands an octave apart (450, 900, 1800, 3600, 7200, 14400 Hz; levels in dB): snares
    float hiss = 0.0f, h1 = -12.0f, h2 = -8.0f, h3 = -6.0f, h4 = -6.0f, h5 = -9.0f, h6 = -15.0f, hissAttackMs = 0.5f, hissHoldMs = 5.0f, hissT60 = 0.4f, hissTop = 0.8f, hissWide = 0.35f, hissShift = 0.0f, hissFrom = 0.0f, hissLow = 0.0f, hissHigh = 0.0f, hissGateMs = 0.0f;
    // what comes before the hit: a knock and a stretch of level noise, as in a camera's shutter (all of it lies before the beat)
    float leadMs = 0.0f, lead = 0.0f, l1 = -14.0f, l2 = -8.0f, l3 = -9.0f, l4 = -8.0f, l5 = -5.0f, l6 = -9.0f, leadRise = 0.0f, knock = 0.0f, knockHz = 900.0f, knockT60 = 0.03f, knock2 = 0.0f, knock2Ms = 90.0f, knock2Hz = 2200.0f;
    // the room the hit stands in: dense, held level, and shut after a while; low end in the middle, top wide
    float air = 0.0f, airPreMs = 6.0f, airSize = 1.0f, airT60 = 1.4f, airDamp = 6000.0f, airLow = 110.0f, airSlam = 0.5f, airGateMs = 250.0f, airFadeMs = 25.0f, airWide = 1.0f, airWideHz = 500.0f;
    float gateMs = 0.0f, gateFadeMs = 12.0f;                  // the hit itself shut after a while (0: left to ring)
    // the whole: a slow bend of the note, the last warmth, the tilt
    float wob = 0.0f, wobHz = 6.0f, wobT60 = 0.5f, rise = 0.0f, riseMs = 60.0f;
    float into = 1.0f, warm = 0.3f, tilt = 0.0f, low = 0.0f, lowHz = 110.0f, top = 0.0f, topHz = 6000.0f, level = 1.0f, length = 3.0f, velBright = 0.6f, velDrop = 0.5f, soft = 0.0f, vary = 0.25f;
};

#define NB_FORGE_KEYS(X) \
 X(noteHz) X(own) X(ownSemis) X(ownLow) X(ownHigh) X(ownFall) X(ownFloor) X(ownBend) X(ownT60) X(ownDelay) X(ownWide) \
 X(body) X(bodyRatio) X(bodyT60) X(bodyPunch) X(bodyPunchT60) X(bodyAttack) X(bodyHold) X(bodyDrop) X(bodyDropMs) X(bodyZap) X(bodyZapMs) X(bodySigh) X(bodySighMs) X(bodyBend) X(bodyBias) X(bodyPhase) \
 X(body2) X(body2Ratio) X(body2T60) X(mallet) X(malletMs) X(rub) X(rubMs) X(rubHz) X(strike) X(strikeHz) X(strikeLow) X(strikeMs) X(place) X(direct) \
 X(s1) X(s1Ratio) X(s1T60) X(s1High) X(s1Spread) X(s1Pan) X(s1Drop) X(s2) X(s2Ratio) X(s2T60) X(s2High) X(s2Spread) X(s2Pan) X(s2Drop) X(series) X(dropMs) \
 X(box) X(box1Hz) X(box1Q) X(box1) X(box2Hz) X(box2Q) X(box2) X(box3Hz) X(box3Q) X(box3) \
 X(wires) X(wiresHz) X(wiresQ) X(wiresLow) X(wiresT60) X(wiresSnap) X(wiresSnapT60) X(wiresAttack) X(wiresWide) \
 X(metal) X(metalHz) X(metalBand) X(metalQ) X(metalT60) X(metalLow) X(metalToStrings) \
 X(hiss) X(h1) X(h2) X(h3) X(h4) X(h5) X(h6) X(hissAttackMs) X(hissHoldMs) X(hissT60) X(hissTop) X(hissWide) X(hissShift) X(hissFrom) X(hissLow) X(hissHigh) X(hissGateMs) \
 X(leadMs) X(lead) X(l1) X(l2) X(l3) X(l4) X(l5) X(l6) X(leadRise) X(knock) X(knockHz) X(knockT60) X(knock2) X(knock2Ms) X(knock2Hz) \
 X(air) X(airPreMs) X(airSize) X(airT60) X(airDamp) X(airLow) X(airSlam) X(airGateMs) X(airFadeMs) X(airWide) X(airWideHz) X(gateMs) X(gateFadeMs) \
 X(wob) X(wobHz) X(wobT60) X(rise) X(riseMs) X(into) X(warm) X(tilt) X(low) X(lowHz) X(top) X(topHz) X(level) X(length) X(velBright) X(velDrop) X(soft) X(vary)

// One delay loop: read, eight all-passes (the stiffness), a low-pass and a little loss, and round again.
// Its lowest partial is on the note exactly: the all-passes' and the low-pass's own delay is counted in.
class ForgeString
{
public:
    static constexpr int kPasses = 8;
    void prepare (float sampleRate) { sr = sampleRate; int n = 1; while (n < (int) (sr / 24.0f) + 8) n <<= 1; line.assign ((size_t) n, 0.0f); mask = n - 1; }
    // spread: how far the second partial stands from the first (2: an octave, a plain string; 2.4: a bell's minor third
    // above it; 2.76: a bar). The all-passes are worked out from it, so that both partials land where they are wanted.
    void start (float hz, float t60, float high, float spread) noexcept
    {
        std::fill (line.begin(), line.end(), 0.0f); ap.fill (0.0f); lp = 0.0f; at = 0;
        hz = ls::clampf (hz, 26.0f, sr * 0.2f); w0 = ls::kTwoPi * hz / sr; period = sr / hz;
        // the low-pass: a partial at 3 kHz dies in `high` of the time that the note does
        const float hi = std::min (3000.0f, sr * 0.3f), T = 1.0f / hz, wh = ls::kTwoPi * hi / sr;
        const float dB = 60.0f * T * (1.0f / std::max (0.01f, t60 * ls::clampf (high, 0.01f, 1.0f)) - 1.0f / std::max (0.01f, t60));
        const float R = std::pow (10.0f, dB / 10.0f);
        b = 0.0f;
        if (hi > hz * 1.2f && R > 1.0001f)
        {
            const float p = std::cos (wh) - R * std::cos (w0), q = 1.0f - R;      // q b^2 - 2 p b + q = 0
            const float d = p * p - q * q; if (d > 0.0f) { b = (p + std::sqrt (d)) / q; if (b < 0.0f || b >= 1.0f) b = (p - std::sqrt (d)) / q; }
            b = ls::clampf (b, 0.0f, 0.985f);
        }
        const float m0 = (1.0f - b) / std::sqrt (1.0f - 2.0f * b * std::cos (w0) + b * b);
        g = std::min (0.99998f, std::pow (10.0f, -3.0f * T / std::max (0.01f, t60)) / m0);
        // the stiffness: fewer all-passes reach further
        passes = spread < 2.004f ? 0 : spread < 2.2f ? 8 : spread < 2.62f ? 6 : 5; a = 0.0f;
        if (passes > 0)
        {
            float lo = 0.01f, up = 1.0f - 4.0f / period;              // the part of the loop the all-passes take
            for (int k = 0; k < 18; ++k)
            {
                const float mid = 0.5f * (lo + up), r = std::max (0.02f, mid * period / (float) passes); a = (1.0f - r) / (1.0f + r);
                const float left = ls::kTwoPi - lag (w0);             // the plain delay's share of the first partial's way round
                (left * spread + lag (w0 * spread) < 2.0f * ls::kTwoPi ? up : lo) = mid;       // short of a second turn there: the second partial lies further out than wanted
            }
        }
        inner = lag (w0) / w0 + 1.0f;                            // what the loop's own parts delay the note by, and one sample for the way round
        delay = std::max (2.0f, period - inner);
    }
    // how far the all-passes and the low-pass turn a tone, in radians
    float lag (float w) const noexcept
    {
        const float s1 = std::sin (w), c1 = std::cos (w);
        return (passes > 0 ? (float) passes * (w - 2.0f * std::atan2 (a * s1, 1.0f + a * c1)) : 0.0f) + std::atan2 (b * s1, 1.0f - b * c1);
    }
    float process (float x, float bend) noexcept                 // bend: the note's ratio now (1: on the note)
    {
        const float d = bend == 1.0f ? delay : std::max (2.0f, period / bend - inner);
        const int whole = (int) d; const float f = d - (float) whole;
        const int i = at - whole;
        const float y0 = line[(size_t) ((i + 1) & mask)], y1 = line[(size_t) (i & mask)], y2 = line[(size_t) ((i - 1) & mask)], y3 = line[(size_t) ((i - 2) & mask)];
        const float c0 = -f * (f - 1.0f) * (f - 2.0f) / 6.0f, c1 = (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f, c2 = -(f + 1.0f) * f * (f - 2.0f) * 0.5f, c3 = (f + 1.0f) * f * (f - 1.0f) / 6.0f;
        float v = c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3; const float out = v;
        for (int k = 0; k < passes; ++k) { const float y = a * v + ap[(size_t) k]; ap[(size_t) k] = v - a * y; v = y; }
        lp += (1.0f - b) * (v - lp); v = lp * g;
        at = (at + 1) & mask; line[(size_t) at] = ls::flushTiny (x + v);
        return out;
    }
    float w0 = 0, period = 100, inner = 0, a = 0, b = 0, g = 0;
private:
    std::vector<float> line; int mask = 0, at = 0, passes = 0; float sr = 48000.0f, delay = 100.0f, lp = 0.0f; std::array<float, kPasses> ap {};
};

// The room: two short scramblers, then eight delays that feed each other, so that it is dense from the start.
class ForgeRoom
{
public:
    void prepare (float sampleRate) { sr = sampleRate; int n = 1; while (n < (int) (sr * 0.075f)) n <<= 1; mask = n - 1; for (auto& l : line) l.assign ((size_t) n, 0.0f); for (auto& l : sc) l.assign ((size_t) n, 0.0f); pre.assign ((size_t) n, 0.0f); }
    void start (const ForgeSpec& s, float decay) noexcept
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f); for (auto& l : sc) std::fill (l.begin(), l.end(), 0.0f); std::fill (pre.begin(), pre.end(), 0.0f); lp.fill (0.0f); at = 0;
        static constexpr float ms[8] = { 7.31f, 9.13f, 11.71f, 14.29f, 17.93f, 21.17f, 25.33f, 29.87f }, sm[4] = { 1.13f, 2.37f, 3.71f, 5.93f };
        const float size = ls::clampf (s.airSize, 0.2f, 2.2f);
        for (int k = 0; k < 8; ++k) { d[(size_t) k] = std::max (3, (int) (ms[k] * size * 0.001f * sr) | 1); g[(size_t) k] = std::pow (10.0f, -3.0f * (float) d[(size_t) k] / (std::max (0.05f, s.airT60) * decay * sr)); }
        for (int k = 0; k < 4; ++k) dsc[(size_t) k] = std::max (3, (int) (sm[k] * std::sqrt (size) * 0.001f * sr) | 1);
        dPre = std::min (mask - 1, (int) (s.airPreMs * 0.001f * sr)); damp = 1.0f - std::exp (-ls::kTwoPi * std::min (s.airDamp, sr * 0.45f) / sr);
        hp1.set (s.airLow, 0.7071f, sr); hp1.reset(); sideC = 1.0f - std::exp (-ls::kTwoPi * s.airWideHz / sr); sideLow = 0.0f; drive = 1.0f + 14.0f * s.airSlam * s.airSlam; wide = s.airWide;
    }
    void process (float x, float& l, float& r) noexcept
    {
        float lo, ba, hi; hp1.process (x, lo, ba, hi); pre[(size_t) at] = hi; float v = pre[(size_t) ((at - dPre) & mask)];
        for (int k = 0; k < 4; ++k) { const float z = sc[(size_t) k][(size_t) ((at - dsc[(size_t) k]) & mask)], w = v - 0.62f * z; sc[(size_t) k][(size_t) at] = w; v = z + 0.62f * w; }
        float y[8], sum = 0.0f;
        for (int k = 0; k < 8; ++k) { const float z = line[(size_t) k][(size_t) ((at - d[(size_t) k]) & mask)]; lp[(size_t) k] += damp * (z - lp[(size_t) k]); y[k] = lp[(size_t) k] * g[(size_t) k]; sum += y[k]; }
        sum *= 0.25f;
        for (int k = 0; k < 8; ++k) line[(size_t) k][(size_t) at] = ls::flushTiny (((k & 1) ? -v : v) * 0.35f + y[k] - sum);
        at = (at + 1) & mask;
        float a = y[0] - y[1] + y[2] + y[3] - y[4] + y[5] - y[6] - y[7], b = y[0] + y[1] - y[2] + y[3] + y[4] - y[5] - y[6] + y[7];
        a = squash (a); b = squash (b);
        const float m = 0.5f * (a + b); float sd = 0.5f * (a - b); sideLow += sideC * (sd - sideLow); sd = (sd - sideLow) * wide; l = m + sd; r = m - sd;
    }
private:
    float squash (float x) const noexcept { const float z = x * drive; return z / std::sqrt (1.0f + z * z) / std::sqrt (drive); }
    std::array<std::vector<float>, 8> line; std::array<std::vector<float>, 4> sc; std::vector<float> pre; std::array<int, 8> d {}; std::array<int, 4> dsc {}; std::array<float, 8> g {}, lp {};
    ls::StateVariableFilter hp1; float sr = 48000.0f, damp = 1, drive = 1, wide = 1, sideC = 0, sideLow = 0; int mask = 0, at = 0, dPre = 0;
};

class ForgeVoice
{
public:
    void prepare (float sampleRate) { sr = sampleRate; one.prepare (sr); two.prepare (sr); room.prepare (sr); comb.assign ((size_t) (sr / 24.0f) + 4, 0.0f); own.assign ((size_t) (sr * 0.06f) + 4, 0.0f); ownR = own; }

    void start (const ForgeSpec& spec, float velocity, float semis, float decay, uint32_t seed) noexcept
    {
        s = spec; const float v = ls::clampf (velocity, 0.02f, 1.0f); vel = v; n = 0; rng = ls::Rng (seed * 7919u + 11u);
        ratio = std::exp2 (semis / 12.0f); const float note = s.noteHz * ratio;
        const float r1 = rng.bipolar() * s.vary, r2 = rng.bipolar() * s.vary, r3 = rng.bipolar() * s.vary; const float bright = std::exp2 (s.velBright * 2.0f * (v - 0.85f) + 0.25f * r1); softN = s.soft * 0.001f * sr;
        auto rad = [&] (float t) { return ls::t60ToRadius (std::max (0.004f, t * decay), sr); };
        // body
        f0 = note * s.bodyRatio; const float deep = (1.0f + s.velDrop * (v - 0.85f)) / 12.0f; drop = s.bodyDrop * deep; dropR = std::exp (-1000.0f / (std::max (0.2f, s.bodyDropMs) * sr)); zap = s.bodyZap * deep; zapR = std::exp (-1000.0f / (std::max (0.2f, s.bodyZapMs) * sr)); sigh = s.bodySigh / 12.0f; sighR = std::exp (-1000.0f / (std::max (1.0f, s.bodySighMs) * sr)); holdN = (int64_t) (s.bodyHold * 0.001f * decay * sr);
        ph = s.bodyPhase; ph2 = s.bodyPhase; main = 1.0f - s.bodyPunch; punch = s.bodyPunch; mainR = rad (s.bodyT60); punchR = rad (s.bodyPunchT60); two2 = s.body2; two2R = rad (s.body2T60);
        attackN = std::max (1.0f, s.bodyAttack * sr); biasOut = s.bodyBias / std::sqrt (1.0f + s.bodyBias * s.bodyBias); biasGain = std::pow (1.0f + s.bodyBias * s.bodyBias, 1.5f); dcX = dcY = 0.0f;
        // strike
        malletN = std::max (2.0f, s.malletMs * (1.0f + 0.2f * r3) * 0.001f * sr / std::sqrt (bright)); rubR = std::exp (-1000.0f / (std::max (0.2f, s.rubMs) * sr)); rubLevel = s.rub;
        rubF.set (std::min (s.rubHz * bright, sr * 0.45f), 0.7f, sr); rubF.reset(); strikeF.set (std::min (s.strikeHz * bright, sr * 0.45f), 0.6f, sr); strikeF.reset(); strikeLowC = 1.0f - std::exp (-ls::kTwoPi * s.strikeLow / sr); strikeLowY = 0; strikeFall = 1.0f; strikeFallR = std::exp (-1000.0f / (std::max (1.0f, s.strikeMs) * sr)); stringLowC = 1.0f - std::exp (-ls::kTwoPi * 0.35f * note * s.s1Ratio / sr); stringLowY = stringLowZ = 0.0f;
        std::fill (comb.begin(), comb.end(), 0.0f); combAt = 0; combN = s.place > 0.001f ? std::min ((int) comb.size() - 1, (int) (s.place * (1.0f + 0.25f * r2) * sr / (note * s.s1Ratio))) : 0;
        // strings
        one.start (note * s.s1Ratio, s.s1T60 * decay, s.s1High, s.s1Spread); two.start (note * s.s2Ratio, s.s2T60 * decay, s.s2High, s.s2Spread);
        stringDropR = std::exp (-1000.0f / (std::max (1.0f, s.dropMs) * sr)); d1 = s.s1Drop / 12.0f; d2 = s.s2Drop / 12.0f;
        // box
        for (int k = 0; k < 3; ++k) { auto& b = boxF[(size_t) k]; const float hz[3] = { s.box1Hz, s.box2Hz, s.box3Hz }, q[3] = { s.box1Q, s.box2Q, s.box3Q }; b.set (std::min (hz[k] * std::sqrt (ratio), sr * 0.4f), q[k], sr); b.reset(); }
        // wires and metal
        wireF.set (std::min (s.wiresHz * bright, sr * 0.45f), s.wiresQ, sr); wireF2 = wireF; wireF.reset(); wireF2.reset(); wireH.set (std::min (s.wiresLow, sr * 0.4f), 0.7f, sr); wireH.reset(); wireH2 = wireH;
        wire = 1.0f - s.wiresSnap; wireSnap = s.wiresSnap; wireR = rad (s.wiresT60); wireSnapR = rad (s.wiresSnapT60); wireAttackN = std::max (1.0f, s.wiresAttack * sr);
        metalOn = s.metal > 0.0f || s.metalToStrings > 0.0f; metalLevel = 1.0f; metalR = rad (s.metalT60); metalF.set (std::min (s.metalBand * bright, sr * 0.45f), s.metalQ, sr); metalF.reset(); metalH.set (s.metalLow, 0.7f, sr); metalH.reset();
        for (int k = 0; k < 6; ++k) sq[(size_t) k] = rng.uniform();
        // six bands of noise, what comes before the hit, the room, the gates
        leadN = (int64_t) (s.leadMs * 0.001f * sr);
        {
            const float lv[6] = { s.h1, s.h2, s.h3, s.h4, s.h5, s.h6 }, ld[6] = { s.l1, s.l2, s.l3, s.l4, s.l5, s.l6 }; const float shift = std::exp2 ((s.hissShift + 0.5f * semis) / 12.0f);
            for (int k = 0; k < 6; ++k)
            {
                const float hz = std::min (sr * 0.42f, 450.0f * (float) (1 << k) * shift); auto& f = hissF[(size_t) k]; f.set (hz, 1.0f, sr); f.reset(); hissG[(size_t) k] = f; const float even = std::sqrt (450.0f / hz) * 3.2f * f.k;      // every band equally loud at 0 dB
                hissLevel[(size_t) k] = ls::dbToGain (lv[k] + (float) (k - 2) * 1.6f * s.velBright * (v - 0.9f) * 5.0f) * even * s.hiss; leadLevel[(size_t) k] = ls::dbToGain (ld[k]) * even * s.lead;
                hissR[(size_t) k] = rad (s.hissT60 * std::pow (std::max (0.05f, s.hissTop), (float) k / 5.0f)); hissE[(size_t) k] = 1.0f;
            }
            hissTL.set (std::min (std::max (200.0f, s.hissHigh) * shift, sr * 0.45f), 0.8f, sr); hissTL.reset(); hissTR = hissTL; hissBL.set (std::max (20.0f, s.hissLow) * shift, 0.8f, sr); hissBL.reset(); hissBR = hissBL;
            hissGateN = s.hissGateMs > 0.0f ? leadN + (int64_t) (s.hissGateMs * 0.001f * decay * sr) : 0;
            hissAttackN = std::max (1.0f, s.hissAttackMs * 0.001f * sr); hissHoldN = (int64_t) (s.hissHoldMs * 0.001f * decay * sr); leadStep = leadN > 0 ? std::exp (s.leadRise * 0.1151293f / (float) leadN) : 1.0f; leadE = s.leadRise > 0.0f ? ls::dbToGain (-s.leadRise) : 1.0f;
            knockE = s.knock; knockR = rad (s.knockT60); knockW = std::min (s.knockHz * std::sqrt (ratio), sr * 0.3f) / sr; knockP = 0.0f; knock2N = leadN + (int64_t) (s.knock2Ms * 0.001f * sr); knock2E = s.knock2; knock2W = std::min (s.knock2Hz * std::sqrt (ratio), sr * 0.3f) / sr; knock2P = 0.0f;
        }
        airOn = s.air > 0.0f; if (airOn) room.start (s, 1.0f);
        airGateN = leadN + (int64_t) (s.airGateMs * 0.001f * std::sqrt (decay) * sr); airFadeN = std::max (1.0f, s.airFadeMs * 0.001f * sr); gateN = s.gateMs > 0.0f ? leadN + (int64_t) (s.gateMs * 0.001f * decay * sr) : 0; gateFadeN = std::max (1.0f, s.gateFadeMs * 0.001f * sr);
        // the old sound on top
        ownHp.set (s.ownLow, 0.7071f, sr); ownHp.reset(); ownHp2 = ownHp; ownHighNow = -1.0f; ownLp.reset(); ownLp2.reset(); ownLevel = 1.0f; ownR60 = s.ownT60 > 0.0f ? rad (s.ownT60) : 1.0f; ownFallR = s.ownFall > 0.0f ? std::exp (-32.0f / (s.ownFall * decay * sr)) : 1.0f; ownOpen = 1.0f; ownBright = bright;
        std::fill (own.begin(), own.end(), 0.0f); std::fill (ownR.begin(), ownR.end(), 0.0f); ownAt = 0; ownN = std::min ((int) own.size() - 1, (int) (s.ownDelay * sr));
        // the whole
        wobPh = 0.0f; wobLevel = s.wob; wobR = rad (s.wobT60); riseNow = s.rise; riseR = std::exp (-1000.0f / (std::max (1.0f, s.riseMs) * sr));
        lowC = 1.0f - std::exp (-ls::kTwoPi * s.lowHz / sr); topC = 1.0f - std::exp (-ls::kTwoPi * std::min (s.topHz, sr * 0.45f) / sr); tiltC = 1.0f - std::exp (-ls::kTwoPi * 900.0f / sr); lL = lR = tL = tR = mL = mR = 0.0f;
        lowG = ls::dbToGain (s.low) - 1.0f; topG = ls::dbToGain (s.top) - 1.0f; tiltLo = ls::dbToGain (-s.tilt); tiltHi = ls::dbToGain (s.tilt);
        level = s.level * std::pow (v / 0.85f, 1.3f); lengthN = leadN + (int64_t) (s.length * std::max (1.0f, decay) * sr); active = true; bend = 1.0f; slow = 0; leadIn = 0.0f;
    }
    bool isActive() const noexcept { return active; }
    bool atHit() const noexcept { return n >= leadN; }          // the old sound starts here

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        if (! active) { outL = outR = 0.0f; return; }
        // the note's slow bends, worked out every 8 samples
        if (slow == 0)
        {
            float semi = 0.0f;
            if (wobLevel > 1.0e-4f) { semi += wobLevel * std::sin (ls::kTwoPi * wobPh); wobPh += 8.0f * s.wobHz / sr; wobLevel *= std::pow (wobR, 8.0f); }
            if (std::fabs (riseNow) > 1.0e-4f) { semi += riseNow; riseNow *= std::pow (riseR, 8.0f); }
            bendTo = semi == 0.0f ? 1.0f : std::exp2 (semi / 12.0f); bendStep = (bendTo - bend) / 8.0f; slow = 8;
        }
        bend += bendStep; if (--slow == 0) bend = bendTo;
        const int64_t since = n - leadN; const bool hit = since >= 0; const float t = (float) std::max ((int64_t) 0, since);
        float L = 0.0f, R = 0.0f;
        if (hit)
        {

        // --- the body
        float bodyOut = 0.0f;
        if (s.body > 0.0f)
        {
            const float up = drop + zap + sigh, f = std::min (sr * 0.4f, f0 * bend * (up > 0.0002f || up < -0.0002f ? std::exp2 (up) : 1.0f)); drop *= dropR; zap *= zapR; sigh *= sighR;
            ph += f / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float in = t < attackN ? 0.5f - 0.5f * std::cos (ls::kPi * t / attackN) : 1.0f;
            float x = (main + punch) * std::sin (ls::kTwoPi * ph);
            if (two2 > 1.0e-5f) { ph2 += f * s.body2Ratio / sr; if (ph2 >= 1.0f) ph2 -= 1.0f; x += two2 * std::sin (ls::kTwoPi * ph2); two2 *= two2R; }
            if (since >= holdN) { main *= mainR; punch *= punchR; }
            x *= in;
            if (s.bodyBend > 0.0f)
            {
                const float k = s.bodyBend * (0.4f + 0.7f * vel), z = x * k + s.bodyBias; x = (z / std::sqrt (1.0f + z * z) - biasOut) * biasGain / k;
                const float y = x - dcX + 0.9985f * dcY; dcX = x; dcY = ls::flushTiny (y); x = y;
            }
            bodyOut = x * s.body;
        }
        // --- the strike
        const float inM = 0.5f * (inL + inR);
        float push = 0.0f; if (t < malletN) push = 0.5f - 0.5f * std::cos (ls::kTwoPi * t / malletN);
        float strike = push * s.mallet;
        if (rubLevel > 1.0e-5f) { float lo, ba, hi; rubF.process (rng.bipolar(), lo, ba, hi); strike += lo * rubLevel; rubLevel *= rubR; }
        if (s.strike > 0.0f && strikeFall > 1.0e-5f) { float lo, ba, hi; strikeF.process (inM, lo, ba, hi); strikeLowY += strikeLowC * (lo - strikeLowY); strike += (lo - strikeLowY) * s.strike * strikeFall; strikeFall *= strikeFallR; }
        // --- the metal
        float metalOut = 0.0f;
        if (metalOn && metalLevel > 1.0e-5f)
        {
            static constexpr float r[6] = { 1.0f, 1.4826f, 1.8003f, 2.5460f, 2.6303f, 3.8967f };
            float x = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                const float dt = s.metalHz * ratio * r[k] * bend / sr; float& p = sq[(size_t) k]; p += dt; if (p >= 1.0f) p -= 1.0f;
                x += (p < 0.5f ? 1.0f : -1.0f) + blep (p, dt) - blep (p < 0.5f ? p + 0.5f : p - 0.5f, dt);
            }
            float lo, ba, hi; metalF.process (x * (1.0f / 6.0f) * metalLevel, lo, ba, hi); float lo2, ba2, hi2; metalH.process (ba, lo2, ba2, hi2); metalLevel *= metalR;
            metalOut = hi2 * s.metal; strike += ba * s.metalToStrings;
        }
        // --- the strings
        float y1 = 0.0f, y2 = 0.0f;
        if (s.s1 > 0.0f || s.s2 > 0.0f)
        {
            stringLowY += stringLowC * (strike - stringLowY); stringLowZ += stringLowC * (strike - stringLowY - stringLowZ); const float hp = strike - stringLowY - stringLowZ; float x = hp;
            if (combN > 0) { comb[(size_t) combAt] = hp; int i = combAt - combN; if (i < 0) i += (int) comb.size(); x = hp - 0.85f * comb[(size_t) i]; if (++combAt >= (int) comb.size()) combAt = 0; }
            const float b1 = d1 != 0.0f ? bend * std::exp2 (d1) : bend, b2 = d2 != 0.0f ? bend * std::exp2 (d2) : bend; d1 *= stringDropR; d2 *= stringDropR; if (std::fabs (d1) < 2.0e-5f) d1 = 0.0f; if (std::fabs (d2) < 2.0e-5f) d2 = 0.0f;
            y1 = one.process (x, b1);
            if (s.s2 > 0.0f) y2 = two.process (s.series > 0.0f ? x * (1.0f - s.series) + y1 * s.series : x, b2);
            y1 *= s.s1; y2 *= s.s2;
        }
        // --- the box: fed by the strike and by what rings
        float boxOut = 0.0f;
        if (s.box > 0.0f)
        {
            const float x = strike + 0.3f * (y1 + y2) + 0.25f * bodyOut; const float g[3] = { s.box1, s.box2, s.box3 };
            for (int k = 0; k < 3; ++k) { float lo, ba, hi; boxF[(size_t) k].process (x, lo, ba, hi); boxOut += ba * boxF[(size_t) k].k * g[k]; }
            boxOut *= s.box;
        }
        const float mid = bodyOut + boxOut + metalOut + strike * s.direct;
        L += mid + y1 * (1.0f - 0.7f * std::max (0.0f, s.s1Pan)) + y2 * (1.0f - 0.7f * std::max (0.0f, s.s2Pan));
        R += mid + y1 * (1.0f + 0.7f * std::min (0.0f, s.s1Pan)) + y2 * (1.0f + 0.7f * std::min (0.0f, s.s2Pan));
        // --- the wires
        if (s.wires > 0.0f)
        {
            const float e = (wire + wireSnap) * (t < wireAttackN ? t / wireAttackN : 1.0f); wire *= wireR; wireSnap *= wireSnapR;
            const float a = rng.bipolar(), b = rng.bipolar(); const float w = s.wiresWide; float lo, ba, hi, lo2, ba2, hi2;
            wireF.process ((a + w * b) * e, lo, ba, hi); wireH.process (ba, lo2, ba2, hi2); L += hi2 * s.wires;
            wireF2.process ((a - w * b) * e, lo, ba, hi); wireH2.process (ba, lo2, ba2, hi2); R += hi2 * s.wires;
        }
        // --- the old sound on top
        if (s.own > 0.0f)
        {
            if ((since & 31) == 0)
            {
                const float hz = std::min (sr * 0.45f, ownBright * (s.ownFall > 0.0f ? s.ownFloor + (s.ownHigh - s.ownFloor) * ownOpen : s.ownHigh)); ownOpen *= ownFallR;
                if (std::fabs (hz - ownHighNow) > 0.002f * hz) { ownHighNow = hz; const float a1 = ownLp.ic1, a2 = ownLp.ic2, b1 = ownLp2.ic1, b2 = ownLp2.ic2; ownLp.set (hz, 0.62f, sr); ownLp2 = ownLp; ownLp.ic1 = a1; ownLp.ic2 = a2; ownLp2.ic1 = b1; ownLp2.ic2 = b2; }
            }
            own[(size_t) ownAt] = inL; ownR[(size_t) ownAt] = inR; int i = ownAt - ownN; if (i < 0) i += (int) own.size(); float a = own[(size_t) i], b = ownR[(size_t) i]; if (++ownAt >= (int) own.size()) ownAt = 0;
            const float mm = 0.5f * (a + b), ss = 0.5f * (a - b) * s.ownWide; a = mm + ss; b = mm - ss;
            float lo, ba, hi; ownHp.process (a, lo, ba, hi); ownLp.process (hi, a, ba, lo); ownHp2.process (b, lo, ba, hi); ownLp2.process (hi, b, ba, lo);
            if (s.ownBend > 0.0f) { const float k = 1.0f + 6.0f * s.ownBend; a = std::tanh (a * k) / k * (1.0f + 1.5f * s.ownBend); b = std::tanh (b * k) / k * (1.0f + 1.5f * s.ownBend); }
            L += a * s.own * ownLevel; R += b * s.own * ownLevel; ownLevel *= ownR60;
        }
        }
        // --- the noise in six bands, before the hit and from it on
        if (s.hiss > 0.0f || s.lead > 0.0f)
        {
            const float a = rng.bipolar(), b = rng.bipolar(), w = s.hissWide; const float e = hit && s.hiss > 0.0f ? (t < hissAttackN ? s.hissFrom + (1.0f - s.hissFrom) * t / hissAttackN : 1.0f) : 0.0f;
            if (! hit) { leadIn = std::min (1.0f, leadIn + 1.0f / (0.0006f * sr)); leadE *= leadStep; } else leadE *= 0.9985f;
            float x = 0.0f, y = 0.0f; const bool falls = hit && since >= hissHoldN;
            for (size_t k = 0; k < 6; ++k)
            {
                const float g = e * hissE[k] * hissLevel[k] + leadE * leadIn * leadLevel[k]; if (falls) hissE[k] *= hissR[k];
                float lo, ba, hi; hissF[k].process ((a + w * b) * g, lo, ba, hi); x += ba; hissG[k].process ((a - w * b) * g, lo, ba, hi); y += ba;
            }
            if (s.hissHigh > 0.0f) { float ba, hi; hissTL.process (x, x, ba, hi); hissTR.process (y, y, ba, hi); }
            if (s.hissLow > 0.0f) { float lo, ba; hissBL.process (x, lo, ba, x); hissBR.process (y, lo, ba, y); }
            if (hissGateN > 0 && n >= hissGateN) { const float q = 1.0f - ls::smoothstep ((float) (n - hissGateN) / (0.02f * sr)); x *= q; y *= q; }
            L += x; R += y;
        }
        if (knockE > 1.0e-5f) { knockP += knockW; const float k = knockE * (std::sin (ls::kTwoPi * knockP) + 0.5f * std::sin (ls::kTwoPi * 2.31f * knockP)); knockE *= knockR; L += k; R += k; }
        if (knock2E > 1.0e-5f && n >= knock2N) { knock2P += knock2W; const float k = knock2E * (std::sin (ls::kTwoPi * knock2P) + 0.6f * std::sin (ls::kTwoPi * 1.73f * knock2P)); knock2E *= knockR; L += 0.8f * k; R += k; }
        if (gateN > 0 && n >= gateN) { const float q = 1.0f - ls::smoothstep ((float) (n - gateN) / gateFadeN); L *= q; R *= q; }
        // --- the room
        if (airOn)
        {
            float a, b; room.process (0.5f * (L + R), a, b); const float q = n < airGateN ? 1.0f : 1.0f - ls::smoothstep ((float) (n - airGateN) / airFadeN); L += a * s.air * q; R += b * s.air * q;
        }
        // --- the whole: tilt, low and top, and a last soft bend that holds it together
        L *= s.into; R *= s.into;
        if (s.tilt != 0.0f) { tL += tiltC * (L - tL); tR += tiltC * (R - tR); L = tL * tiltLo + (L - tL) * tiltHi; R = tR * tiltLo + (R - tR) * tiltHi; }
        if (lowG != 0.0f) { lL += lowC * (L - lL); lR += lowC * (R - lR); L += lL * lowG; R += lR * lowG; }
        if (topG != 0.0f) { mL += topC * (L - mL); mR += topC * (R - mR); L += (L - mL) * topG; R += (R - mR) * topG; }
        if (s.warm > 0.0f)
        {
            const float k = 0.5f + 2.5f * s.warm; auto w = [k] (float x) { const float z = x * k; return z / std::sqrt (1.0f + z * z) / k; };
            L = w (L); R = w (R);
        }
        float fade = 1.0f; const int64_t left = lengthN - n; const int64_t f = (int64_t) (0.04f * sr); if (left < f) fade = ls::smoothstep ((float) left / (float) f);
        if (softN > 0.0f && hit && t < softN * 6.0f) fade *= 1.0f - std::exp (-t / softN);
        outL = L * level * fade; outR = R * level * fade;
        if (++n >= lengthN) active = false;
    }

private:
    ForgeRoom room; bool airOn = false; int64_t leadN = 0, airGateN = 0, gateN = 0, knock2N = 0, hissHoldN = 0, hissGateN = 0; float airFadeN = 1, gateFadeN = 1, hissAttackN = 1, leadE = 1, leadStep = 1, leadIn = 0, knockE = 0, knockR = 0, knockW = 0, knockP = 0, knock2E = 0, knock2W = 0, knock2P = 0;
    ls::StateVariableFilter hissTL, hissTR, hissBL, hissBR; std::array<ls::StateVariableFilter, 6> hissF, hissG; std::array<float, 6> hissLevel {}, leadLevel {}, hissR {}, hissE {};
    static float blep (float t, float dt) noexcept { if (t < dt) { t /= dt; return t + t - t * t - 1.0f; } if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; } return 0.0f; }
    ForgeSpec s; float sr = 48000.0f, vel = 1, ratio = 1, level = 1; int64_t n = 0, lengthN = 0; bool active = false; ls::Rng rng;
    int64_t holdN = 0; float f0 = 50, drop = 0, dropR = 0, zap = 0, zapR = 0, sigh = 0, sighR = 0, ph = 0, ph2 = 0, main = 0, mainR = 0, punch = 0, punchR = 0, two2 = 0, two2R = 0, attackN = 1, biasOut = 0, biasGain = 1, dcX = 0, dcY = 0;
    float softN = 0, malletN = 1, rubR = 0, rubLevel = 0, strikeFall = 0, strikeFallR = 0, strikeLowC = 0, strikeLowY = 0, stringLowC = 0, stringLowY = 0, stringLowZ = 0; ls::StateVariableFilter rubF, strikeF; std::vector<float> comb; int combAt = 0, combN = 0;
    ForgeString one, two; float stringDropR = 0, d1 = 0, d2 = 0; std::array<ls::StateVariableFilter, 3> boxF;
    ls::StateVariableFilter wireF, wireF2, wireH, wireH2; float wire = 0, wireSnap = 0, wireR = 0, wireSnapR = 0, wireAttackN = 1;
    bool metalOn = false; float metalLevel = 0, metalR = 0; ls::StateVariableFilter metalF, metalH; std::array<float, 6> sq {};
    ls::StateVariableFilter ownHp, ownHp2, ownLp, ownLp2; float ownHighNow = 0, ownLevel = 1, ownR60 = 1, ownFallR = 1, ownOpen = 1, ownBright = 1; std::vector<float> own, ownR; int ownAt = 0, ownN = 0;
    float wobPh = 0, wobLevel = 0, wobR = 0, riseNow = 0, riseR = 0, bend = 1, bendTo = 1, bendStep = 0; int slow = 0;
    float lowC = 0, topC = 0, tiltC = 0, lL = 0, lR = 0, tL = 0, tR = 0, mL = 0, mR = 0, lowG = 0, topG = 0, tiltLo = 1, tiltHi = 1;
};
} // namespace nb
