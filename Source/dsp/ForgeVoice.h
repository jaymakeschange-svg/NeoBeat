// NeoBeat — the forge: the voice of the stock sounds made in December 2026.
//
// Asked for on 23 December 2026: the stock sounds rounder, heavier and more musical, and still their own, "like if the roland
// 808 met the yamaha vp1", with the depth of the kicks and snares in the user's own records. An older NeoBeat sound (or none)
// goes in as the strike, and these come out:
//
//   the body     one round tone that falls onto its note and rings out, as the bass drum of the first drum machines did: bent
//                a little, so that it has a few warm harmonics, which die before the note does. It falls in semitones, as a
//                pitch envelope does (measured in his kicks: about 28 over the note, in steps of 25 to 40 ms), and can hold its
//                full level for a while first, as his do;
//   the strings  two delay loops tuned to notes, with stiffness and a low-pass inside each, after the physical-modelling synths
//                of the nineties: the strike sets them ringing, their highs die first, and all their partials belong to one
//                object. How far the second partial stands from the first is chosen, so that both land on notes;
//   the box      three broad resonances between the two, so that the middle isn't empty;
//   the noise    in six bands an octave apart, each as loud as wanted: the wires of a snare, a clap, the curtain of a camera;
//   the lead     what comes before the hit, for a sound in two halves (the sequencer starts it early);
//   the room     dense, held at one level and shut after a while, in the middle below and wide on top. That is where the depth
//                of his snares comes from. It is on the lane's Space knob.
//
// And on top the old sound itself, lower and darker than it was: that is what keeps it recognisable.
// The settings of every sound are plain text (patches/forge), as those of the older sounds are.
#pragma once

#include "Core.h"
#include "../neobeat/dsp/FastMath.h"
#include "../neobeat/shared/PlainText.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace nb
{
struct ForgeSpec
{
    float noteHz = 65.406f;                                   // the note everything below is counted from
    // the old sound on top: level, tuning, what is cut off below and above, how fast its top closes (seconds, down to ownFloor),
    // how much it is bent, and how long it lasts
    float own = 0.5f, ownSemis = 0.0f, ownLow = 150.0f, ownHigh = 7000.0f, ownFall = 0.0f, ownFloor = 1200.0f, ownBend = 0.0f, ownT60 = 0.0f, ownWide = 1.0f;
    // the body. Its fall: bodyDrop semitones, gone in steps of bodyDropMs, with a faster one (bodyZap) and a slower one
    // (bodySigh) beside it. hertz: the falls are counted as shares of the note instead, as the first versions were
    float body = 0.0f, bodyRatio = 1.0f, bodyT60 = 0.6f, bodyPunch = 0.3f, bodyPunchT60 = 0.12f, bodyAttack = 0.0012f, bodyHold = 0.0f,
          bodyDrop = 14.0f, bodyDropMs = 10.0f, bodyZap = 0.0f, bodyZapMs = 3.0f, bodySigh = 1.0f, bodySighMs = 120.0f, hertz = 0.0f,
          bodyBend = 0.6f, bodyBias = 0.25f, bodyPhase = 0.0f, body2 = 0.0f, body2Ratio = 1.83f, body2T60 = 0.12f;
    // what strikes the strings and the box: a mallet's push, a rub of noise, the old sound; and where (place: a share of the string)
    float mallet = 0.0f, malletMs = 2.0f, rub = 0.0f, rubMs = 4.0f, rubHz = 2500.0f, strike = 0.0f, strikeHz = 2500.0f, strikeLow = 40.0f, strikeMs = 70.0f, place = 0.0f, direct = 0.0f;
    // the strings: level, note, length, how much of that a partial at 3 kHz lasts, the second partial's distance, place in the picture, fall in semitones
    float s1 = 0.0f, s1Ratio = 2.0f, s1T60 = 0.8f, s1High = 0.15f, s1Spread = 2.05f, s1Pan = -0.2f, s1Drop = 0.0f;
    float s2 = 0.0f, s2Ratio = 3.0f, s2T60 = 0.6f, s2High = 0.12f, s2Spread = 2.1f, s2Pan = 0.2f, s2Drop = 0.0f;
    float series = 0.0f, dropMs = 40.0f;
    float box = 0.0f, box1Hz = 180.0f, box1Q = 4.0f, box1 = 1.0f, box2Hz = 420.0f, box2Q = 5.0f, box2 = 0.7f, box3Hz = 850.0f, box3Q = 5.0f, box3 = 0.4f;
    // plain wires: one band of noise (the first snares and hats)
    float wires = 0.0f, wiresHz = 3000.0f, wiresQ = 0.6f, wiresLow = 700.0f, wiresT60 = 0.2f, wiresSnap = 0.4f, wiresSnapT60 = 0.03f, wiresAttack = 0.0005f, wiresWide = 0.5f;
    // six squares through a band, as in the first electronic cymbals
    float metal = 0.0f, metalHz = 205.0f, metalBand = 5200.0f, metalQ = 1.2f, metalT60 = 0.12f, metalLow = 1500.0f, metalToStrings = 0.0f;
    // noise in six bands (450, 900, 1800, 3600, 7200, 14400 Hz), in dB; hissTop: how long the top band lasts against the lowest.
    // claps: so many short bursts before it opens, clapMs apart
    float hiss = 0.0f, h1 = -12.0f, h2 = -8.0f, h3 = -6.0f, h4 = -6.0f, h5 = -9.0f, h6 = -15.0f, hissAttackMs = 0.5f, hissHoldMs = 5.0f, hissT60 = 0.4f, hissTop = 0.8f, hissWide = 0.35f, hissShift = 0.0f,
          hissLow = 0.0f, hissHigh = 0.0f, hissGateMs = 0.0f, claps = 0.0f, clapMs = 11.0f;
    // before the hit: so many ms of noise in the same bands, rising by leadRise dB, with a knock at its start; and a knock after the hit
    float leadMs = 0.0f, lead = 0.0f, l1 = -14.0f, l2 = -8.0f, l3 = -9.0f, l4 = -8.0f, l5 = -5.0f, l6 = -9.0f, leadRise = 0.0f, knock = 0.0f, knockHz = 900.0f, knockT60 = 0.03f, knock2 = 0.0f, knock2Ms = 90.0f, knock2Hz = 2200.0f;
    // the room (airSlam: how evenly it is held), and the hit itself shut after a while (0: left to ring)
    float air = 0.0f, airPreMs = 6.0f, airSize = 1.0f, airT60 = 1.4f, airDamp = 6000.0f, airLow = 110.0f, airSlam = 0.5f, airGateMs = 250.0f, airFadeMs = 25.0f, airWide = 1.0f, airWideHz = 500.0f, gateMs = 0.0f, gateFadeMs = 12.0f;
    // the whole: a wobble of the note, a rise into it (semitones), the last warmth and what goes into it, low, top and level
    float wob = 0.0f, wobHz = 6.0f, wobT60 = 0.5f, rise = 0.0f, riseMs = 60.0f;
    float into = 1.0f, warm = 0.3f, tilt = 0.0f, low = 0.0f, lowHz = 110.0f, top = 0.0f, topHz = 6000.0f, level = 1.0f, length = 3.0f, velBright = 0.6f, velDrop = 0.5f, soft = 0.0f, vary = 0.25f;
};

#define NB_FORGE_KEYS(X) \
 X(noteHz) X(own) X(ownSemis) X(ownLow) X(ownHigh) X(ownFall) X(ownFloor) X(ownBend) X(ownT60) X(ownWide) \
 X(body) X(bodyRatio) X(bodyT60) X(bodyPunch) X(bodyPunchT60) X(bodyAttack) X(bodyHold) X(bodyDrop) X(bodyDropMs) X(bodyZap) X(bodyZapMs) X(bodySigh) X(bodySighMs) X(hertz) X(bodyBend) X(bodyBias) X(bodyPhase) \
 X(body2) X(body2Ratio) X(body2T60) X(mallet) X(malletMs) X(rub) X(rubMs) X(rubHz) X(strike) X(strikeHz) X(strikeLow) X(strikeMs) X(place) X(direct) \
 X(s1) X(s1Ratio) X(s1T60) X(s1High) X(s1Spread) X(s1Pan) X(s1Drop) X(s2) X(s2Ratio) X(s2T60) X(s2High) X(s2Spread) X(s2Pan) X(s2Drop) X(series) X(dropMs) \
 X(box) X(box1Hz) X(box1Q) X(box1) X(box2Hz) X(box2Q) X(box2) X(box3Hz) X(box3Q) X(box3) \
 X(wires) X(wiresHz) X(wiresQ) X(wiresLow) X(wiresT60) X(wiresSnap) X(wiresSnapT60) X(wiresAttack) X(wiresWide) \
 X(metal) X(metalHz) X(metalBand) X(metalQ) X(metalT60) X(metalLow) X(metalToStrings) \
 X(hiss) X(h1) X(h2) X(h3) X(h4) X(h5) X(h6) X(hissAttackMs) X(hissHoldMs) X(hissT60) X(hissTop) X(hissWide) X(hissShift) X(hissLow) X(hissHigh) X(hissGateMs) X(claps) X(clapMs) \
 X(leadMs) X(lead) X(l1) X(l2) X(l3) X(l4) X(l5) X(l6) X(leadRise) X(knock) X(knockHz) X(knockT60) X(knock2) X(knock2Ms) X(knock2Hz) \
 X(air) X(airPreMs) X(airSize) X(airT60) X(airDamp) X(airLow) X(airSlam) X(airGateMs) X(airFadeMs) X(airWide) X(airWideHz) X(gateMs) X(gateFadeMs) \
 X(wob) X(wobHz) X(wobT60) X(rise) X(riseMs) X(into) X(warm) X(tilt) X(low) X(lowHz) X(top) X(topHz) X(level) X(length) X(velBright) X(velDrop) X(soft) X(vary)

// A sound's settings from its text: "key=value" words, # to the end of a line is a remark. Lays them over what is there, so a
// variation says only what differs. from: the old sound that strikes it ("none": it needs none). like: the sound it varies.
// Returns what it could not read, or nothing.
inline std::string parseForgeText (const std::string& text, ForgeSpec& s, std::string& from, std::string& like)
{
    std::string wrong; size_t i = 0;
    while (i < text.size())
    {
        const char c = text[i];
        if (c == '#') { while (i < text.size() && text[i] != '\n') ++i; continue; }
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') { ++i; continue; }
        size_t e = i; while (e < text.size() && text[e] != ' ' && text[e] != '\n' && text[e] != '\r' && text[e] != '\t') ++e;
        const std::string word = text.substr (i, e - i); i = e;
        const size_t q = word.find ('='); if (q == std::string::npos) { wrong += word + " "; continue; }
        const std::string k = word.substr (0, q), v = word.substr (q + 1);
        if (k == "from") { from = v; continue; }
        if (k == "like") { like = v; continue; }
        const char* end = nullptr; const float x = (float) nsr::plainNumber (v.c_str(), &end); bool known = false;       // (0.35 is 0.35 in every language)
       #define NB_FORGE_SET(name) if (! known && k == #name) { s.name = x; known = true; }
        NB_FORGE_KEYS (NB_FORGE_SET)
       #undef NB_FORGE_SET
        if (! known || end == v.c_str() || *end != 0 || ! std::isfinite (x)) wrong += word + " ";
    }
    return wrong;
}

// One delay loop: read, all-passes (the stiffness), a low-pass and a little loss, and round again.
// Its lowest partial is on the note exactly: what the all-passes and the low-pass delay it by is counted in.
class ForgeString
{
public:
    void prepare (float sampleRate) { sr = sampleRate; int n = 1; while (n < (int) (sr / 24.0f) + 8) n <<= 1; line.assign ((size_t) n, 0.0f); mask = n - 1; }

    // spread: how far the second partial stands from the first (2: an octave, a plain string; 2.4: a bell, a minor third above
    // the octave; 2.76: a bar). The all-passes are worked out from it, so that both partials land where they are wanted.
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
            float lo = 0.01f, up = 1.0f - 4.0f / period;              // the part of the loop that the all-passes take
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

private:
    // how far the all-passes and the low-pass turn a tone, in radians
    float lag (float w) const noexcept
    {
        const float s1 = std::sin (w), c1 = std::cos (w);
        return (passes > 0 ? (float) passes * (w - 2.0f * std::atan2 (a * s1, 1.0f + a * c1)) : 0.0f) + std::atan2 (b * s1, 1.0f - b * c1);
    }
    std::vector<float> line; std::array<float, 8> ap {};
    int mask = 0, at = 0, passes = 0; float sr = 48000.0f, w0 = 0, period = 100, inner = 0, a = 0, b = 0, g = 0, delay = 100, lp = 0;
};

// The room: four short scramblers, then eight delays that feed each other, so that it is dense from the start.
class ForgeRoom
{
public:
    static constexpr float kMostSize = 1.8f;
    void prepare (float sampleRate)
    {
        sr = sampleRate; size_t n = (size_t) most (40.0f, 1.0f);
        for (int k = 0; k < 4; ++k) n += (size_t) most (kScramble[k], std::sqrt (kMostSize));
        for (int k = 0; k < 8; ++k) n += (size_t) most (kLine[k], kMostSize);
        store.assign (n, 0.0f);
    }
    void start (const ForgeSpec& s, float decay) noexcept
    {
        const float size = ls::clampf (s.airSize, 0.2f, kMostSize); size_t from = 0;
        auto ring = [&] (Ring& r, int length, int room) { r.n = std::min (length, room); r.at = 0; r.x = store.data() + from; std::fill (r.x, r.x + r.n, 0.0f); from += (size_t) room; };
        ring (pre, (int) (std::min (s.airPreMs, 39.0f) * 0.001f * sr), most (40.0f, 1.0f));
        for (int k = 0; k < 4; ++k) ring (sc[(size_t) k], std::max (3, (int) (kScramble[k] * std::sqrt (size) * 0.001f * sr) | 1), most (kScramble[k], std::sqrt (kMostSize)));
        for (int k = 0; k < 8; ++k)
        {
            auto& r = line[(size_t) k]; ring (r, std::max (3, (int) (kLine[k] * size * 0.001f * sr) | 1), most (kLine[k], kMostSize));
            g[(size_t) k] = std::pow (10.0f, -3.0f * (float) r.n / (std::max (0.05f, s.airT60) * decay * sr)); lp[(size_t) k] = 0.0f;
        }
        damp = 1.0f - std::exp (-ls::kTwoPi * std::min (s.airDamp, sr * 0.45f) / sr);
        hp.set (s.airLow, 0.7071f, sr); hp.reset(); sideC = 1.0f - std::exp (-ls::kTwoPi * s.airWideHz / sr); sideLow = 0.0f;
        drive = 1.0f + 14.0f * s.airSlam * s.airSlam; back = 1.0f / std::sqrt (drive); wide = s.airWide;
    }
    void process (float x, float& l, float& r) noexcept
    {
        float lo, ba, v; hp.process (x, lo, ba, v);
        if (pre.n > 0) v = pre.swap (v);
        for (auto& q : sc) { const float z = q.x[q.at], w = v - 0.62f * z; q.put (w); v = z + 0.62f * w; }
        float y[8], sum = 0.0f;
        for (size_t k = 0; k < 8; ++k) { lp[k] += damp * (line[k].x[line[k].at] - lp[k]); y[k] = lp[k] * g[k]; sum += y[k]; }
        sum *= 0.25f; const float in = v * 0.35f;
        for (size_t k = 0; k < 8; ++k) line[k].put (ls::flushTiny (((k & 1) ? -in : in) + y[k] - sum));
        // held level: bent hard, so that what rings on stays nearly as loud as what came first
        const float a = bent (y[0] - y[1] + y[2] + y[3] - y[4] + y[5] - y[6] - y[7]), b = bent (y[0] + y[1] - y[2] + y[3] + y[4] - y[5] - y[6] + y[7]);
        const float m = 0.5f * (a + b); float sd = 0.5f * (a - b); sideLow += sideC * (sd - sideLow); sd = (sd - sideLow) * wide; l = m + sd; r = m - sd;
    }

private:
    static constexpr float kLine[8] = { 7.31f, 9.13f, 11.71f, 14.29f, 17.93f, 21.17f, 25.33f, 29.87f }, kScramble[4] = { 1.13f, 2.37f, 3.71f, 5.93f };
    struct Ring
    {
        float* x = nullptr; int n = 0, at = 0;
        void put (float v) noexcept { x[at] = v; if (++at >= n) at = 0; }
        float swap (float v) noexcept { const float z = x[at]; put (v); return z; }
    };
    int most (float ms, float size) const noexcept { return (int) (ms * size * 0.001f * sr) + 4; }
    float bent (float x) const noexcept { const float z = x * drive; return z / std::sqrt (1.0f + z * z) * back; }
    std::vector<float> store; Ring pre; std::array<Ring, 4> sc; std::array<Ring, 8> line; std::array<float, 8> g {}, lp {};
    ls::StateVariableFilter hp; float sr = 48000.0f, damp = 1, drive = 1, back = 1, wide = 1, sideC = 0, sideLow = 0;
};

// Six bands of noise, left and right: twelve filters, worked out four at a time.
class ForgeNoise
{
public:
    // levels: six for the hit, six for what comes before it
    void start (const ForgeSpec& s, float velocity, float shift, float sr) noexcept
    {
        const float hits[6] = { s.h1, s.h2, s.h3, s.h4, s.h5, s.h6 }, before[6] = { s.l1, s.l2, s.l3, s.l4, s.l5, s.l6 }, up = std::sqrt (sr / 48000.0f);
        alignas (16) float a1_[12], a2_[12], a3_[12], h_[12], l_[12];
        for (int k = 0; k < 6; ++k)
        {
            const float hz = std::min (sr * 0.42f, 450.0f * (float) (1 << k) * shift), g = std::tan (ls::kPi * ls::clampf (hz, 10.0f, sr * 0.49f) / sr), a1 = 1.0f / (1.0f + g * (g + 1.0f));
            const float even = std::sqrt (450.0f / hz) * 3.2f * up;                 // every band equally loud at 0 dB, at every sample rate
            for (int c = 0; c < 2; ++c)
            {
                const int q = 6 * c + k; a1_[q] = a1; a2_[q] = g * a1; a3_[q] = g * g * a1;
                h_[q] = ls::dbToGain (hits[k] + (float) (k - 2) * 8.0f * s.velBright * (velocity - 0.9f)) * even * s.hiss; l_[q] = ls::dbToGain (before[k]) * even * s.lead;
            }
        }
        for (int i = 0; i < 3; ++i) { a1[i] = F4::load (a1_ + 4 * i); a2[i] = F4::load (a2_ + 4 * i); a3[i] = F4::load (a3_ + 4 * i); hit[i] = F4::load (h_ + 4 * i); lead[i] = F4::load (l_ + 4 * i); c1[i] = c2[i] = F4 (0.0f); left[i] = F4 (1.0f); }
    }
    void falls (const std::array<float, 6>& perSample) noexcept { alignas (16) float r[12]; for (int k = 0; k < 6; ++k) r[k] = r[k + 6] = perSample[(size_t) k]; for (int i = 0; i < 3; ++i) fall[i] = F4::load (r + 4 * i); }
    // l, r: this sample's noise for each side; e, before: how open the hit's and the lead's are now
    void process (float l, float r, float e, float before, bool falling, float& outL, float& outR) noexcept
    {
        const F4 in[3] = { F4 (l), F4 (l, l, r, r), F4 (r) }, oe (e), ob (before), two (2.0f); alignas (16) float b[12];
        for (int i = 0; i < 3; ++i)
        {
            const F4 x = in[i] * (oe * left[i] * hit[i] + ob * lead[i]), v3 = x - c2[i], v1 = a1[i] * c1[i] + a2[i] * v3, v2 = c2[i] + a2[i] * c1[i] + a3[i] * v3;
            c1[i] = two * v1 - c1[i]; c2[i] = two * v2 - c2[i]; v1.store (b + 4 * i); if (falling) left[i] = left[i] * fall[i];
        }
        outL = b[0] + b[1] + b[2] + b[3] + b[4] + b[5]; outR = b[6] + b[7] + b[8] + b[9] + b[10] + b[11];
    }

private:
    F4 a1[3], a2[3], a3[3], hit[3], lead[3], c1[3], c2[3], left[3], fall[3];
};

class ForgeVoice
{
public:
    void prepare (float sampleRate) { sr = sampleRate; one.prepare (sr); two.prepare (sr); room.prepare (sr); comb.assign ((size_t) (sr / 24.0f) + 4, 0.0f); active = false; }

    // room01: how much of the sound's own room is heard (1: as it was made; the lane's Space knob). fromHit: without what the
    // sound has before its hit.
    void start (const ForgeSpec& spec, float velocity, float semis, float decay, uint32_t seed, float room01 = 1.0f, bool fromHit = false) noexcept
    {
        s = spec; const float v = ls::clampf (velocity, 0.02f, 1.0f); vel = v; n = 0; quiet = 0; heard = 0.0f; rng = ls::Rng (seed * 7919u + 11u);
        ratio = std::exp2 (semis / 12.0f); const float note = s.noteHz * ratio, up = std::sqrt (sr / 48000.0f);
        // How hard, where and with how much of the mallet: the sound's own way of being struck, the same at every hit (grain), and a
        // little of the hit's own beside it, so that no two are quite alike. (With all of it new at every hit, the partials of
        // a clank came out up to 6 dB louder or quieter from one hit to the next: another sound each time.)
        grain = ls::Rng (12345u * 7919u + 11u); auto drawn = [&] { const float a = grain.bipolar(); return (a + 0.3f * rng.bipolar()) * s.vary; };
        const float r1 = drawn(), r2 = drawn(), r3 = drawn();
        const float bright = std::exp2 (s.velBright * 2.0f * (v - 0.85f) + 0.25f * r1); softN = s.soft * 0.001f * sr;
        auto rad = [&] (float t) { return ls::t60ToRadius (std::max (0.004f, t * decay), sr); };
        auto step = [&] (float ms, float least) { return std::exp (-1000.0f / (std::max (least, ms) * sr)); };       // what is left after a sample of a fall in steps of ms
        // the body
        const float deep = (1.0f + s.velDrop * (v - 0.85f)) * (s.hertz > 0.0f ? 1.0f : 1.0f / 12.0f);
        f0 = note * s.bodyRatio; drop = s.bodyDrop * deep; dropR = step (s.bodyDropMs, 0.2f); zap = s.bodyZap * deep; zapR = step (s.bodyZapMs, 0.2f);
        sigh = s.bodySigh * (s.hertz > 0.0f ? 1.0f : 1.0f / 12.0f); sighR = step (s.bodySighMs, 1.0f); holdN = (int64_t) (s.bodyHold * 0.001f * decay * sr);
        ph = ph2 = s.bodyPhase; main = 1.0f - s.bodyPunch; punch = s.bodyPunch; mainR = rad (s.bodyT60); punchR = rad (s.bodyPunchT60); second = s.body2; secondR = rad (s.body2T60);
        attackN = std::max (1.0f, s.bodyAttack * sr); biasOut = s.bodyBias / std::sqrt (1.0f + s.bodyBias * s.bodyBias); biasGain = std::pow (1.0f + s.bodyBias * s.bodyBias, 1.5f); dcX = dcY = 0.0f; dcKeep = 1.0f - 72.0f / sr;
        // the strike
        malletN = std::max (2.0f, s.malletMs * (1.0f + 0.2f * r3) * 0.001f * sr / std::sqrt (bright)); rubR = step (s.rubMs, 0.2f); rubLevel = s.rub; own31 = 0.31f * up; grainA = grainB = grainAt = 0.0f; grainStep = 48000.0f / sr;
        rubF.set (std::min (s.rubHz * bright, sr * 0.45f), 0.7f, sr); rubF.reset(); strikeF.set (std::min (s.strikeHz * bright, sr * 0.45f), 0.6f, sr); strikeF.reset(); strikeLowC = 1.0f - std::exp (-ls::kTwoPi * s.strikeLow / sr); strikeLowY = 0.0f;
        strikeFall = 1.0f; strikeFallR = step (s.strikeMs, 1.0f); stringLowC = 1.0f - std::exp (-ls::kTwoPi * 0.35f * note * s.s1Ratio / sr); stringLowY = stringLowZ = 0.0f;
        combAt = 0; combN = 0;
        if (s.place > 0.001f)
        {   // where along the string it is struck. In whole samples of 48 kHz, where the sounds were made, and carried over to the
            // rate as it is: on a high note one sample more or less is another balance of its partials.
            const float far = (float) (int) (s.place * (1.0f + 0.25f * r2) * 48000.0f / (note * s.s1Ratio)) * sr / 48000.0f;
            combN = std::min ((int) comb.size() - 2, (int) far); combF = far - (float) combN; std::fill (comb.begin(), comb.end(), 0.0f);
        }
        // the strings, the box
        stringsOn = s.s1 > 0.0f || s.s2 > 0.0f;
        if (stringsOn) { one.start (note * s.s1Ratio, s.s1T60 * decay, s.s1High, s.s1Spread); if (s.s2 > 0.0f) two.start (note * s.s2Ratio, s.s2T60 * decay, s.s2High, s.s2Spread); }
        stringDropR = step (s.dropMs, 1.0f); d1 = s.s1Drop / 12.0f; d2 = s.s2Drop / 12.0f;
        const float boxHz[3] = { s.box1Hz, s.box2Hz, s.box3Hz }, boxQ[3] = { s.box1Q, s.box2Q, s.box3Q };
        for (int k = 0; k < 3; ++k) { auto& b = boxF[(size_t) k]; b.set (std::min (boxHz[k] * std::sqrt (ratio), sr * 0.4f), boxQ[k], sr); b.reset(); }
        // the wires and the metal
        wireF.set (std::min (s.wiresHz * bright, sr * 0.45f), s.wiresQ, sr); wireF.reset(); wireF2 = wireF; wireH.set (std::min (s.wiresLow, sr * 0.4f), 0.7f, sr); wireH.reset(); wireH2 = wireH;
        wire = (1.0f - s.wiresSnap) * up; wireSnap = s.wiresSnap * up; wireR = rad (s.wiresT60); wireSnapR = rad (s.wiresSnapT60); wireAttackN = std::max (1.0f, s.wiresAttack * sr);
        metalOn = s.metal > 0.0f || s.metalToStrings > 0.0f; metalLevel = 1.0f; metalR = rad (s.metalT60); metalF.set (std::min (s.metalBand * bright, sr * 0.45f), s.metalQ, sr); metalF.reset(); metalH.set (s.metalLow, 0.7f, sr); metalH.reset();
        for (auto& p : squares) p = grain.uniform();
        // the noise in bands, what comes before the hit, the gates
        leadN = (int64_t) (s.leadMs * 0.001f * sr); noiseOn = s.hiss > 0.0f || (s.lead > 0.0f && leadN > 0);
        if (noiseOn)
        {
            const float shift = std::exp2 ((s.hissShift + 0.5f * semis) / 12.0f); std::array<float, 6> r;
            for (int k = 0; k < 6; ++k) r[(size_t) k] = rad (s.hissT60 * std::pow (std::max (0.05f, s.hissTop), (float) k / 5.0f));
            noise.start (s, v, shift, sr); noise.falls (r);
            hissTL.set (std::min (std::max (200.0f, s.hissHigh) * shift, sr * 0.45f), 0.8f, sr); hissTL.reset(); hissTR = hissTL; hissBL.set (std::max (20.0f, s.hissLow) * shift, 0.8f, sr); hissBL.reset(); hissBR = hissBL;
        }
        hissGateN = s.hissGateMs > 0.0f ? leadN + (int64_t) (s.hissGateMs * 0.001f * decay * sr) : 0; hissAttackN = std::max (1.0f, s.hissAttackMs * 0.001f * sr);
        clapN = (int64_t) (s.clapMs * 0.001f * sr); clapsN = (int64_t) (s.claps + 0.5f) * clapN; clapE = 0.0f; clapR = std::exp (-4.2f / std::max (1.0f, (float) clapN)); clapIn = 1.0f - std::exp (-1.0f / (0.00012f * sr)); clapY = 0.0f;
        hissHoldN = clapsN + (int64_t) (s.hissHoldMs * 0.001f * decay * sr);
        leadStep = leadN > 0 ? std::exp (s.leadRise * 0.1151293f / (float) leadN) : 1.0f; leadE = s.leadRise > 0.0f ? ls::dbToGain (-s.leadRise) : 1.0f; leadIn = 0.0f;
        knockE = s.knock; knockR = rad (s.knockT60); knockW = std::min (s.knockHz * std::sqrt (ratio), sr * 0.3f) / sr; knockP = 0.0f;
        knock2N = leadN + (int64_t) (s.knock2Ms * 0.001f * sr); knock2E = s.knock2; knock2W = std::min (s.knock2Hz * std::sqrt (ratio), sr * 0.3f) / sr; knock2P = 0.0f;
        airLevel = s.air * std::max (0.0f, room01); airOn = airLevel > 0.0005f; if (airOn) room.start (s, 1.0f);
        airGateN = leadN + (int64_t) (s.airGateMs * 0.001f * std::sqrt (decay) * sr); airFadeN = std::max (1.0f, s.airFadeMs * 0.001f * sr);
        gateN = s.gateMs > 0.0f ? leadN + (int64_t) (s.gateMs * 0.001f * decay * sr) : 0; gateFadeN = std::max (1.0f, s.gateFadeMs * 0.001f * sr);
        // the old sound on top
        ownHp.set (s.ownLow, 0.7071f, sr); ownHp.reset(); ownHp2 = ownHp; ownHighNow = -1.0f; ownLp.reset(); ownLp2.reset(); ownLevel = 1.0f; ownR = s.ownT60 > 0.0f ? rad (s.ownT60) : 1.0f; ownFallR = s.ownFall > 0.0f ? std::exp (-32.0f / (s.ownFall * decay * sr)) : 1.0f; ownOpen = 1.0f; ownBright = bright;
        // the whole
        wobPh = 0.0f; wobLevel = s.wob; wobR = std::pow (rad (s.wobT60), 8.0f); riseNow = s.rise; riseR = std::pow (step (s.riseMs, 1.0f), 8.0f); bend = 1.0f; bendStep = 0.0f; bendTo = 1.0f; slow = 0;
        lowC = 1.0f - std::exp (-ls::kTwoPi * s.lowHz / sr); topC = 1.0f - std::exp (-ls::kTwoPi * std::min (s.topHz, sr * 0.45f) / sr); tiltC = 1.0f - std::exp (-ls::kTwoPi * 900.0f / sr); lL = lR = tL = tR = mL = mR = 0.0f;
        lowG = ls::dbToGain (s.low) - 1.0f; topG = ls::dbToGain (s.top) - 1.0f; tiltLo = ls::dbToGain (-s.tilt); tiltHi = ls::dbToGain (s.tilt); warmK = 0.5f + 2.5f * s.warm;
        level = s.level * std::pow (v / 0.85f, 1.3f); lengthN = leadN + (int64_t) (s.length * std::max (1.0f, decay) * sr); active = true;
        if (fromHit) { n = leadN; knockE = 0.0f; }
    }

    bool isActive() const noexcept { return active; }
    bool wantsStrike() const noexcept { return n >= leadN; }          // from here on the old sound is wanted, a sample at a time
    void stop() noexcept { active = false; }
    // how much of it is heard now, for whoever looks for a place to take. One that has only just begun is not to be taken.
    float stillHeard() const noexcept { return n < leadN + (int64_t) (0.05f * sr) ? 1.0e6f : heard; }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        if (! active) { outL = outR = 0.0f; return; }
        // the note's slow bends, worked out every 8 samples
        if (slow == 0)
        {
            float semi = 0.0f;
            if (wobLevel > 1.0e-4f) { semi += wobLevel * std::sin (ls::kTwoPi * wobPh); wobPh += 8.0f * s.wobHz / sr; wobLevel *= wobR; }
            if (std::fabs (riseNow) > 1.0e-4f) { semi += riseNow; riseNow *= riseR; }
            bendTo = semi == 0.0f ? 1.0f : std::exp2 (semi / 12.0f); bendStep = (bendTo - bend) / 8.0f; slow = 8;
        }
        bend += bendStep; if (--slow == 0) bend = bendTo;
        const int64_t since = n - leadN; const bool hit = since >= 0; float L = 0.0f, R = 0.0f;
        if (hit) strikeIt ((float) since, since, inL, inR, L, R);
        if (noiseOn) addNoise ((float) since, since, hit, L, R);
        if (knockE > 1.0e-5f) { knockP += knockW; const float k = knockE * (std::sin (ls::kTwoPi * knockP) + 0.5f * std::sin (ls::kTwoPi * 2.31f * knockP)); knockE *= knockR; L += k; R += k; }
        if (knock2E > 1.0e-5f && n >= knock2N) { knock2P += knock2W; const float k = knock2E * (std::sin (ls::kTwoPi * knock2P) + 0.6f * std::sin (ls::kTwoPi * 1.73f * knock2P)); knock2E *= knockR; L += 0.8f * k; R += k; }
        if (gateN > 0 && n >= gateN) { const float q = 1.0f - ls::smoothstep ((float) (n - gateN) / gateFadeN); L *= q; R *= q; }
        if (airOn)
        {
            const float q = n < airGateN ? 1.0f : 1.0f - ls::smoothstep ((float) (n - airGateN) / airFadeN);
            if (q <= 0.0f) airOn = false;                       // shut: it need not be worked out any more
            else { float a, b; room.process (0.5f * (L + R), a, b); L += a * airLevel * q; R += b * airLevel * q; }
        }
        // the whole: tilt, low and top, and a last soft bend that holds it together
        L *= s.into; R *= s.into;
        if (s.tilt != 0.0f) { tL += tiltC * (L - tL); tR += tiltC * (R - tR); L = tL * tiltLo + (L - tL) * tiltHi; R = tR * tiltLo + (R - tR) * tiltHi; }
        if (lowG != 0.0f) { lL += lowC * (L - lL); lR += lowC * (R - lR); L += lL * lowG; R += lR * lowG; }
        if (topG != 0.0f) { mL += topC * (L - mL); mR += topC * (R - mR); L += (L - mL) * topG; R += (R - mR) * topG; }
        if (s.warm > 0.0f) { const float x = L * warmK, y = R * warmK; L = x / std::sqrt (1.0f + x * x) / warmK; R = y / std::sqrt (1.0f + y * y) / warmK; }
        float g = level; const int64_t left = lengthN - n, fade = (int64_t) (0.04f * sr); if (left < fade) g *= ls::smoothstep ((float) left / (float) fade);
        if (softN > 0.0f && hit && (float) since < softN * 6.0f) g *= 1.0f - std::exp (-(float) since / softN);
        outL = L * g; outR = R * g;
        // it ends at its length, or once nothing has been heard of it for a tenth of a second
        const float now = std::fabs (outL) + std::fabs (outR); heard = now > heard ? now : heard * 0.9995f;
        quiet = now < 6.0e-6f && hit ? quiet + 1 : 0;
        if (++n >= lengthN || quiet > (int) (0.1f * sr)) active = false;
    }

private:
    // everything that starts with the hit: the body, the strike and what it sets ringing, and the old sound
    void strikeIt (float t, int64_t since, float inL, float inR, float& L, float& R) noexcept
    {
        float bodyOut = 0.0f;
        if (s.body > 0.0f)
        {
            const float up = drop + zap + sigh, f = std::min (sr * 0.4f, f0 * bend * (s.hertz > 0.0f ? 1.0f + up : up > 0.0002f || up < -0.0002f ? std::exp2 (up) : 1.0f)); drop *= dropR; zap *= zapR; sigh *= sighR;
            ph += f / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float in = t < attackN ? 0.5f - 0.5f * std::cos (ls::kPi * t / attackN) : 1.0f;
            float x = (main + punch) * std::sin (ls::kTwoPi * ph);
            if (second > 1.0e-5f) { ph2 += f * s.body2Ratio / sr; if (ph2 >= 1.0f) ph2 -= 1.0f; x += second * std::sin (ls::kTwoPi * ph2); second *= secondR; }
            if (since >= holdN) { main *= mainR; punch *= punchR; }
            x *= in;
            if (s.bodyBend > 0.0f)
            {
                const float k = s.bodyBend * (0.4f + 0.7f * vel), z = x * k + s.bodyBias; x = (z / std::sqrt (1.0f + z * z) - biasOut) * biasGain / k;
                const float y = x - dcX + dcKeep * dcY; dcX = x; dcY = ls::flushTiny (y); x = y;
            }
            bodyOut = x * s.body;
        }
        // the strike
        float strike = t < malletN ? (0.5f - 0.5f * std::cos (ls::kTwoPi * t / malletN)) * s.mallet : 0.0f;
        if (rubLevel > 1.0e-5f)
        {   // the grain runs at 48 kHz whatever the rate, so that it is the same grain: how it meets the mallet is part of the sound
            if (since == 0) { grainA = grain.bipolar(); grainB = grain.bipolar(); }
            float lo, ba, hi; rubF.process (0.95f * (grainA + grainAt * (grainB - grainA)) + own31 * rng.bipolar(), lo, ba, hi); strike += lo * rubLevel; rubLevel *= rubR;
            for (grainAt += grainStep; grainAt >= 1.0f; grainAt -= 1.0f) { grainA = grainB; grainB = grain.bipolar(); }
        }
        if (s.strike > 0.0f && strikeFall > 1.0e-5f) { float lo, ba, hi; strikeF.process (0.5f * (inL + inR), lo, ba, hi); strikeLowY += strikeLowC * (lo - strikeLowY); strike += (lo - strikeLowY) * s.strike * strikeFall; strikeFall *= strikeFallR; }
        // the metal: six squares with softened corners
        float metalOut = 0.0f;
        if (metalOn && metalLevel > 1.0e-5f)
        {
            static constexpr float r[6] = { 1.0f, 1.4826f, 1.8003f, 2.5460f, 2.6303f, 3.8967f }; float x = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                const float dt = s.metalHz * ratio * r[k] * bend / sr; float& p = squares[(size_t) k]; p += dt; if (p >= 1.0f) p -= 1.0f;
                x += (p < 0.5f ? 1.0f : -1.0f) + corner (p, dt) - corner (p < 0.5f ? p + 0.5f : p - 0.5f, dt);
            }
            float lo, ba, hi, lo2, ba2, hi2; metalF.process (x * (1.0f / 6.0f) * metalLevel, lo, ba, hi); metalH.process (ba, lo2, ba2, hi2); metalLevel *= metalR;
            metalOut = hi2 * s.metal; strike += ba * s.metalToStrings;
        }
        // the strings: struck at a place, so that some of their partials are missing, as on a real one. Nothing far below the note
        // goes in: a push is one-sided, and the loops would hold on to it
        float y1 = 0.0f, y2 = 0.0f;
        if (stringsOn)
        {
            stringLowY += stringLowC * (strike - stringLowY); stringLowZ += stringLowC * (strike - stringLowY - stringLowZ); const float clean = strike - stringLowY - stringLowZ; float x = clean;
            if (combN > 0) { comb[(size_t) combAt] = clean; int i = combAt - combN; if (i < 0) i += (int) comb.size(); const int j = i > 0 ? i - 1 : (int) comb.size() - 1; x = clean - 0.85f * (comb[(size_t) i] + combF * (comb[(size_t) j] - comb[(size_t) i])); if (++combAt >= (int) comb.size()) combAt = 0; }
            const float b1 = d1 != 0.0f ? bend * std::exp2 (d1) : bend, b2 = d2 != 0.0f ? bend * std::exp2 (d2) : bend; d1 *= stringDropR; d2 *= stringDropR; if (std::fabs (d1) < 2.0e-5f) d1 = 0.0f; if (std::fabs (d2) < 2.0e-5f) d2 = 0.0f;
            y1 = one.process (x, b1);
            if (s.s2 > 0.0f) y2 = two.process (s.series > 0.0f ? x * (1.0f - s.series) + y1 * s.series : x, b2);
            y1 *= s.s1; y2 *= s.s2;
        }
        // the box, fed by the strike and by what rings
        float boxOut = 0.0f;
        if (s.box > 0.0f)
        {
            const float x = strike + 0.3f * (y1 + y2) + 0.25f * bodyOut, g[3] = { s.box1, s.box2, s.box3 };
            for (int k = 0; k < 3; ++k) { auto& b = boxF[(size_t) k]; float lo, ba, hi; b.process (x, lo, ba, hi); boxOut += ba * b.k * g[k]; }
            boxOut *= s.box;
        }
        const float mid = bodyOut + boxOut + metalOut + strike * s.direct;
        L += mid + y1 * (1.0f - 0.7f * std::max (0.0f, s.s1Pan)) + y2 * (1.0f - 0.7f * std::max (0.0f, s.s2Pan));
        R += mid + y1 * (1.0f + 0.7f * std::min (0.0f, s.s1Pan)) + y2 * (1.0f + 0.7f * std::min (0.0f, s.s2Pan));
        if (s.wires > 0.0f)
        {
            const float e = (wire + wireSnap) * (t < wireAttackN ? t / wireAttackN : 1.0f); wire *= wireR; wireSnap *= wireSnapR;
            const float a = rng.bipolar(), b = rng.bipolar(), w = s.wiresWide; float lo, ba, hi, lo2, ba2, hi2;
            wireF.process ((a + w * b) * e, lo, ba, hi); wireH.process (ba, lo2, ba2, hi2); L += hi2 * s.wires;
            wireF2.process ((a - w * b) * e, lo, ba, hi); wireH2.process (ba, lo2, ba2, hi2); R += hi2 * s.wires;
        }
        if (s.own > 0.0f)
        {
            if ((since & 31) == 0)
            {
                const float hz = std::min (sr * 0.45f, ownBright * (s.ownFall > 0.0f ? s.ownFloor + (s.ownHigh - s.ownFloor) * ownOpen : s.ownHigh)); ownOpen *= ownFallR;
                if (std::fabs (hz - ownHighNow) > 0.002f * hz) { ownHighNow = hz; const float a1 = ownLp.ic1, a2 = ownLp.ic2, b1 = ownLp2.ic1, b2 = ownLp2.ic2; ownLp.set (hz, 0.62f, sr); ownLp2 = ownLp; ownLp.ic1 = a1; ownLp.ic2 = a2; ownLp2.ic1 = b1; ownLp2.ic2 = b2; }
            }
            const float mm = 0.5f * (inL + inR), ss = 0.5f * (inL - inR) * s.ownWide; float a = mm + ss, b = mm - ss;
            float lo, ba, hi; ownHp.process (a, lo, ba, hi); ownLp.process (hi, a, ba, lo); ownHp2.process (b, lo, ba, hi); ownLp2.process (hi, b, ba, lo);
            if (s.ownBend > 0.0f) { const float k = 1.0f + 6.0f * s.ownBend, g = (1.0f + 1.5f * s.ownBend) / k; a = std::tanh (a * k) * g; b = std::tanh (b * k) * g; }
            L += a * s.own * ownLevel; R += b * s.own * ownLevel; ownLevel *= ownR;
        }
    }

    void addNoise (float t, int64_t since, bool hit, float& L, float& R) noexcept
    {
        const float a = rng.bipolar(), b = rng.bipolar(), w = s.hissWide; float e = 0.0f;
        if (hit && s.hiss > 0.0f)
        {
            if (since < clapsN) { if (since % clapN == 0) clapE = 1.0f; clapE *= clapR; clapY += clapIn * (clapE - clapY); e = clapY; }
            else { const float q = t - (float) clapsN; e = q < hissAttackN ? std::max (clapY, q / hissAttackN) : 1.0f; }
        }
        if (! hit) { leadIn = std::min (1.0f, leadIn + 1.0f / (0.0006f * sr)); leadE *= leadStep; } else leadE *= dcKeep;
        float x, y; noise.process (a + w * b, a - w * b, e, s.lead > 0.0f ? leadE * leadIn : 0.0f, hit && since >= hissHoldN, x, y);
        if (s.hissHigh > 0.0f) { float ba, hi; hissTL.process (x, x, ba, hi); hissTR.process (y, y, ba, hi); }
        if (s.hissLow > 0.0f) { float lo, ba; hissBL.process (x, lo, ba, x); hissBR.process (y, lo, ba, y); }
        if (hissGateN > 0 && n >= hissGateN) { const float q = 1.0f - ls::smoothstep ((float) (n - hissGateN) / (0.02f * sr)); x *= q; y *= q; if (q <= 0.0f) noiseOn = false; }
        L += x; R += y;
    }

    // the corner of a square wave, rounded over one sample on either side
    static float corner (float t, float dt) noexcept { if (t < dt) { t /= dt; return t + t - t * t - 1.0f; } if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; } return 0.0f; }

    ForgeSpec s; float sr = 48000.0f, vel = 1, ratio = 1, level = 1; int64_t n = 0, lengthN = 0; int quiet = 0; bool active = false; ls::Rng rng, grain;
    float heard = 0.0f;
    int64_t holdN = 0, leadN = 0, airGateN = 0, gateN = 0, knock2N = 0, hissHoldN = 0, hissGateN = 0, clapN = 1, clapsN = 0;
    float f0 = 50, drop = 0, dropR = 0, zap = 0, zapR = 0, sigh = 0, sighR = 0, ph = 0, ph2 = 0, main = 0, mainR = 0, punch = 0, punchR = 0, second = 0, secondR = 0, attackN = 1, biasOut = 0, biasGain = 1, dcX = 0, dcY = 0, dcKeep = 0;
    float softN = 0, malletN = 1, rubR = 0, rubLevel = 0, strikeFall = 0, strikeFallR = 0, strikeLowC = 0, strikeLowY = 0, stringLowC = 0, stringLowY = 0, stringLowZ = 0;
    ls::StateVariableFilter rubF, strikeF; std::vector<float> comb; int combAt = 0, combN = 0; float combF = 0.0f, own31 = 0.31f, grainA = 0, grainB = 0, grainAt = 0, grainStep = 1;
    ForgeString one, two; bool stringsOn = false; float stringDropR = 0, d1 = 0, d2 = 0; std::array<ls::StateVariableFilter, 3> boxF;
    ls::StateVariableFilter wireF, wireF2, wireH, wireH2; float wire = 0, wireSnap = 0, wireR = 0, wireSnapR = 0, wireAttackN = 1;
    bool metalOn = false; float metalLevel = 0, metalR = 0; ls::StateVariableFilter metalF, metalH; std::array<float, 6> squares {};
    ForgeNoise noise; bool noiseOn = false; ls::StateVariableFilter hissTL, hissTR, hissBL, hissBR; float hissAttackN = 1, clapE = 0, clapR = 0, clapY = 0, clapIn = 0, leadE = 1, leadStep = 1, leadIn = 0;
    float knockE = 0, knockR = 0, knockW = 0, knockP = 0, knock2E = 0, knock2W = 0, knock2P = 0;
    ForgeRoom room; bool airOn = false; float airLevel = 0, airFadeN = 1, gateFadeN = 1;
    ls::StateVariableFilter ownHp, ownHp2, ownLp, ownLp2; float ownHighNow = 0, ownLevel = 1, ownR = 1, ownFallR = 1, ownOpen = 1, ownBright = 1;
    float wobPh = 0, wobLevel = 0, wobR = 0, riseNow = 0, riseR = 0, bend = 1, bendTo = 1, bendStep = 0; int slow = 0;
    float lowC = 0, topC = 0, tiltC = 0, lL = 0, lR = 0, tL = 0, tR = 0, mL = 0, mR = 0, lowG = 0, topG = 0, tiltLo = 1, tiltHi = 1, warmK = 1;
};

// The forge voices of one engine. A hit takes one for as long as it sounds: each needs about 90 KB for its strings and its room,
// which a voice that plays another kind of sound would only carry around. When all are taken, the one that began first gives up its
// place. One thread uses it (the engine's own), so nothing here waits for anything.
class ForgePool
{
public:
    struct Slot { ForgeVoice voice; Slot** holder = nullptr; uint64_t order = 0; };
    void prepare (float sampleRate, int howMany) { slots.clear(); slots.resize ((size_t) howMany); for (auto& s : slots) s.voice.prepare (sampleRate); counter = 0; }
    // mine: where the taker keeps it. It is emptied when another hit needs the place.
    Slot* take (Slot** mine) noexcept
    {
        // a free place, or else that of the sound that is heard least, and of two alike the older one's
        Slot* best = nullptr; float least = 0.0f;
        for (auto& s : slots)
        {
            if (s.holder == nullptr) { best = &s; break; }
            if (const float h = s.voice.stillHeard(); best == nullptr || h < least || (h == least && s.order < best->order)) { best = &s; least = h; }
        }
        if (best == nullptr) return nullptr;
        if (best->holder != nullptr) *best->holder = nullptr;
        best->holder = mine; best->order = ++counter; best->voice.stop(); return best;
    }
    static void give (Slot*& s) noexcept { if (s != nullptr) { s->voice.stop(); s->holder = nullptr; s = nullptr; } }

private:
    std::vector<Slot> slots; uint64_t counter = 0;
};
} // namespace nb
