// Shared by NeoBeat (and ready for Batchcut) — Preset Design: a folder of one-shots and a vibe in, 60 candidate
// presets out. Framework-free: it works on what was measured about the sounds, never on files, so the plugin decides
// how a folder is read and what a finished candidate becomes.
//
//   the sounds      each one measured (SoundAnalysis.h), and what it is like in the words a vibe uses (Vibes.h)
//   the recipe      one vibe, or two that share the work: one brings the rhythm, each part of the kit follows either
//   a candidate     a kit dealt from the sounds that fit and suit, no sound worn out over the sixty; a pattern from
//                   the vibe's families, taken apart and put together again on the swung grid; settings drawn inside
//                   the vibe's windows; tonal sounds tuned to one key; effects, levers, levels
//   the score       a kick, a snare and a hat are there; no two sounds alike on the same step; as busy as the vibe
//                   wants; a groove that moves like the ones the bank's patterns make; what you rated before
//   the order       the ten that score well and differ most from each other first, then the rest, best first
//
// Everything is drawn from one seed, so a design can be made again and a test can look at it twice.
#pragma once

#include "../engine/PatternBank.h"
#include "../gen/Generators.h"
#include "../gen/Scale.h"
#include "Learner.h"
#include "Loudness.h"
#include "Vibes.h"
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

namespace nsd
{
using gen::Rng;
constexpr int kLanes = 16;
inline float clamp01 (float x) noexcept { return std::max (0.0f, std::min (1.0f, x)); }
inline float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float lg (float x) noexcept { return std::log2 (std::max (1.0e-6f, x)); }

// ------------------------------------------------------------------ the sounds
struct Sound
{
    std::string name, path;              // the file's name without its ending, and where it is
    nbk::Features f;
    std::array<float, nbk::kDim> x {};
    std::array<float, nbk::kRoles> roles {};     // how well it fits each lane (Learner.h)
    std::array<float, nbk::kRoles> like {};      // how much you are likely to like it there, 0..1
    Qualities is {};
    float quality = 0.0f;                // how usable it is as a one-shot
    float lufs = -120.0f, gainDb = 0.0f; // how loud, and what brings it level with NeoBeat's own sounds
    float fileSeconds = 0.0f;
    bool cut = false;                    // a hit cut out of a long recording (for a vibe that cuts long sounds, or when all may)
    std::string aside;                   // why it was set aside; empty: it can be used
    bool usable() const noexcept { return aside.empty() && f.valid; }
};

// What was measured, in the words a vibe uses.
inline Qualities qualitiesOf (const nbk::Features& f, const std::array<float, nbk::kRoles>& roles)
{
    Qualities q {};
    const float flat = std::sqrt (clamp01 (f.flatness));
    q[Bright] = clamp01 ((lg (f.centroidHz) - lg (700.0f)) / (lg (9000.0f) - lg (700.0f)));
    q[Low] = clamp01 (1.25f * f.low + 0.35f * (1.0f - q[Bright]) - 0.1f);
    q[Short] = clamp01 (1.0f - lg (f.decayMs / 35.0f) / lg (600.0f / 35.0f));
    q[Long] = clamp01 (lg (f.seconds / 0.25f) / lg (2.5f / 0.25f));
    const float quick = clamp01 (1.0f - lg (std::max (1.5f, f.attackMs) / 1.5f) / lg (40.0f / 1.5f));
    q[Sharp] = quick * (0.6f + 0.4f * clamp01 ((f.crestDb - 8.0f) / 10.0f));
    q[Soft] = 1.0f - quick;
    q[Tonal] = clamp01 (1.35f * f.pitchStrength * (1.0f - flat));
    q[Ringing] = clamp01 (1.3f * (1.0f - 1.2f * flat)) * clamp01 (lg (f.centroidHz / 350.0f) / lg (1400.0f / 350.0f)) * clamp01 (lg (f.decayMs / 45.0f) / lg (380.0f / 45.0f));
    q[Noisy] = clamp01 (1.5f * flat - 0.2f);
    q[Falling] = clamp01 (f.pitchFall / 0.9f);
    const float sure = *std::max_element (roles.begin(), roles.end());
    q[Odd] = clamp01 (1.2f - 2.0f * sure + (f.onsets > 1 ? 0.2f : 0.0f));
    return q;
}

// What a file's name says it is ("BD Tight", "hh_open 03"): the lanes it points to. Names are how people sort their
// sounds, and a rule that hears only the audio takes a dusty snare for an open hat.
inline std::vector<int> namedLanes (const std::string& name)
{
    std::vector<std::string> w; std::string cur;
    for (size_t i = 0; i < name.size(); ++i)
    {   // words end at anything that is not a letter, and where a capital follows a small one ("OpenHat")
        const unsigned char c = (unsigned char) name[i];
        const bool letter = std::isalpha (c) != 0, turn = letter && std::isupper (c) != 0 && i > 0 && std::islower ((unsigned char) name[i - 1]) != 0;
        if ((! letter || turn) && ! cur.empty()) { w.push_back (cur); cur.clear(); }
        if (letter) cur += (char) std::tolower (c);
    }
    if (! cur.empty()) w.push_back (cur);
    auto has = [&] (std::initializer_list<const char*> any) { for (const auto& x : w) for (const char* a : any) if (x == a || x == std::string (a) + "s") return true; return false; };
    const bool open = has ({ "open", "oh", "ohh" });
    if (has ({ "kick", "kik", "bd", "bassdrum", "kck" })) return { 0, 1 };
    if (has ({ "clap", "clp", "handclap", "cp" })) return { 3 };
    if (has ({ "rim", "rimshot", "sidestick", "clave", "woodblock", "stick", "snap" })) return { 7 };
    if (has ({ "snare", "sd", "snr" })) return { 2, 3 };
    if (has ({ "shaker", "shk", "tamb", "tambourine", "maraca", "cabasa", "ride" })) return { 6 };
    if (has ({ "hat", "hihat", "hh", "ch", "chh", "closedhat", "openhat", "ohh", "oh" })) return open || has ({ "openhat" }) ? std::vector<int> { 5 } : std::vector<int> { 4, 6 };
    if (has ({ "crash", "cymbal", "cym", "splash" })) return { 5 };
    if (has ({ "tom", "conga", "bongo", "djembe", "tabla", "timbale", "timpani" })) return { 8 };
    if (has ({ "cowbell", "agogo", "metal", "clank", "pipe", "anvil", "triangle" })) return { 9 };
    if (has ({ "bell", "chime", "gong", "mallet", "vibe", "glock" })) return { 14 };
    if (has ({ "stab", "chord", "pluck", "synth", "keys", "piano", "vox", "vocal", "guitar" })) return { 13 };
    if (has ({ "horn", "brass", "sax", "flute", "string", "bass" })) return { 12 };
    if (has ({ "zap", "laser", "drop", "sweep", "fall" })) return { 11 };
    if (has ({ "perc", "percussion", "foley", "junk", "noise", "glitch", "click" })) return { 10, 7, 9 };
    if (has ({ "fx", "sfx", "riser", "atmos", "ambience", "ambient", "texture" })) return { 15 };
    return {};
}
// The lanes a name points to count for more, unless what is heard says it cannot be: a name is a strong hint, not proof.
inline void hint (std::array<float, nbk::kRoles>& roles, const std::vector<int>& lanes)
{
    if (lanes.empty()) return;
    float total = 0.0f;
    for (int l : lanes) roles[(size_t) l] = 5.0f * roles[(size_t) l] + 0.3f / (float) lanes.size();
    for (float x : roles) total += x;
    for (float& x : roles) x /= total;
}

// Why a file is no use as a one-shot, in words for the list; empty when it is fine.
inline std::string whyNot (const nbk::Features& f, float fileSeconds)
{
    char b[96];
    if (! f.valid || f.peakDb < -50.0f) return "silent";
    if (f.clipped > 0.02f) { std::snprintf (b, sizeof b, "clipped (%.0f%% of it at full scale)", (double) (f.clipped * 100.0f)); return b; }
    if (f.seconds > 4.2f) { std::snprintf (b, sizeof b, "too long for a one-shot (%.1f s)", (double) std::max (f.seconds, fileSeconds)); return b; }
    if (f.onsets > 3) { std::snprintf (b, sizeof b, "a loop: %d hits in one file", f.onsets); return b; }
    if (f.snrDb < 16.0f && f.seconds > 0.25f) { std::snprintf (b, sizeof b, "buried in noise (%.0f dB above it)", (double) f.snrDb); return b; }
    return {};
}

// Everything the designer needs to know about a sound. measure() is the slow part and touches nothing else, so a folder
// can be measured on several threads at once; place() asks the learner, one at a time.
inline Sound measure (const std::string& name, const std::string& path, const std::vector<float>& l, const std::vector<float>& r, double sr)
{
    Sound s;
    s.name = name; s.path = path;
    if (l.empty() || sr <= 0) { s.aside = "silent"; return s; }
    const auto& right = r.size() == l.size() ? r : l;
    const int n = (int) std::min<size_t> (l.size(), (size_t) (sr * 10.0));
    s.fileSeconds = (float) ((double) l.size() / sr);
    s.f = nbk::analyse (l.data(), right.data(), n, (float) sr);
    s.x = nbk::vectorOf (s.f);
    s.quality = nbk::musicalScore (s.f);
    const auto lv = nbk::measureLevel (l, right, sr);
    s.lufs = lv.lufs; s.gainDb = nbk::matchGainDb (lv);
    s.aside = whyNot (s.f, s.fileSeconds);
    return s;
}
inline void place (Sound& s, nbk::Learner& learner)
{
    s.roles = learner.roles (s.f);
    hint (s.roles, namedLanes (s.name));
    for (int k = 0; k < nbk::kRoles; ++k) s.like[(size_t) k] = learner.preference (s.f, k);
    s.is = qualitiesOf (s.f, s.roles);
}
inline Sound listen (const std::string& name, const std::string& path, const std::vector<float>& l, const std::vector<float>& r, double sr, nbk::Learner& learner)
{
    Sound s = measure (name, path, l, r, sr);
    place (s, learner);
    return s;
}

// Where a long recording holds hits worth cutting out: up to `most` stretches, each from just before its onset until
// it has died away or the next one starts, the clearest first.
struct Stretch { double from = 0.0, to = 0.0; float strength = 0.0f; };
inline std::vector<Stretch> hitsInside (const std::vector<float>& l, const std::vector<float>& r, double sr, int most)
{
    std::vector<Stretch> out;
    const int hop = std::max (1, (int) (0.005 * sr));
    const int frames = (int) (l.size() / (size_t) hop);
    if (frames < 40) return out;
    std::vector<float> e ((size_t) frames, 0.0f);
    const bool stereo = r.size() == l.size();
    for (int i = 0; i < frames; ++i)
    {
        double s = 0.0;
        for (int k = 0; k < hop; ++k) { const size_t j = (size_t) i * (size_t) hop + (size_t) k; const double v = stereo ? 0.5 * ((double) l[j] + r[j]) : (double) l[j]; s += v * v; }
        e[(size_t) i] = 10.0f * std::log10 ((float) (s / hop) + 1.0e-10f);
    }
    // an onset: a jump over the quietest of the 60 ms before it
    std::vector<Stretch> all;
    for (int i = 14; i + 6 < frames; ++i)
    {
        float before = 1.0e9f; for (int k = i - 13; k < i - 1; ++k) before = std::min (before, e[(size_t) k]);
        const float jump = e[(size_t) i] - before;
        if (jump < 9.0f || e[(size_t) i] < e[(size_t) (i - 1)] || e[(size_t) i] < -48.0f) continue;
        float peak = -200.0f; for (int k = i; k < i + 6; ++k) peak = std::max (peak, e[(size_t) k]);
        const double at = std::max (0.0, (double) (i * hop) / sr - 0.006);
        if (! all.empty() && at - all.back().from < 0.12) { if (jump > all.back().strength) all.back().strength = jump + 0.15f * (peak + 60.0f); continue; }
        all.push_back ({ at, at, jump + 0.15f * (peak + 60.0f) });
    }
    for (size_t i = 0; i < all.size(); ++i)
    {
        const double next = i + 1 < all.size() ? all[i + 1].from - 0.004 : (double) l.size() / sr;
        double end = std::min (next, all[i].from + 0.9);
        const int a = (int) (all[i].from * sr) / hop, b = std::min (frames, (int) (end * sr) / hop);
        float top = -200.0f; for (int k = a; k < b; ++k) top = std::max (top, e[(size_t) k]);
        int last = a; for (int k = a; k < b; ++k) if (e[(size_t) k] > top - 42.0f) last = k;
        end = std::min (end, (double) ((last + 3) * hop) / sr);
        all[i].to = end;
    }
    all.erase (std::remove_if (all.begin(), all.end(), [] (const Stretch& s) { return s.to - s.from < 0.03; }), all.end());
    std::stable_sort (all.begin(), all.end(), [] (const Stretch& a, const Stretch& b) { return a.strength > b.strength; });
    if ((int) all.size() > most) all.resize ((size_t) most);
    return all;
}

// ------------------------------------------------------------------ a candidate
struct LanePick
{
    int sound = -1;                      // which of the folder's sounds; -1: NeoBeat's own on this lane
    std::array<float, kSettings> v {};   // Tune .. Pan
    float levelDb = 0.0f, bands = 0.0f, space = 0.0f;      // space 0: off
    int choke = 0, place = -1;           // place -1: none, 0..7 one of MaterialLab's
    int algo = 0;                        // 0 none, 1 ring, 2 comb, 3 crush, 4 filter, 5 fold
    float algoAmount = 0.5f, algoMix = 0.5f;
};
struct EffectPick
{
    std::string what;                    // bounce, canyon, friction, warble, or one of the Matrixxxer's effects
    int lane = 0, scene = 0, step = -1;  // step -1: every hit of the lane
    std::map<std::string, float> v;
    uint32_t seed = 1;
};
struct ChainPick { std::vector<std::pair<std::string, std::map<std::string, float>>> effects; float levelDb = -12.0f; };
struct RoutePick { std::string source, dest; float depth = 0.0f; };       // source: "velocity", "random"
struct LeverPick { std::string name; std::vector<std::pair<std::string, float>> targets; };   // targets as the project writes them: "pad/2/tone"

struct ScoreCard { float parts = 0, clash = 0, busy = 0, suits = 0, quality = 0, groove = 0, balance = 0, yours = 0.5f; };

struct Candidate
{
    int id = 0;
    uint64_t seed = 0;
    std::string vibe, family, parent;    // what it was made with, and the pattern its rhythm started from
    float bpm = 120.0f, swing = 0.62f;
    int root = -1, own = 0;              // the key's note, 0 = C (-1: none); which of NeoBeat's kits fills the gaps
    bool city = false;                   // one of NeoBeat's city sounds stands on the last lane
    bool jackKey = false;                // a key holds IDM Jack
    std::array<LanePick, kLanes> lanes {};
    std::vector<nb::Pattern> scenes;     // scene A, and B when it has two worlds
    std::vector<nb::ChainLink> chain;    // the scenes in turn; empty: scene A goes round
    std::vector<EffectPick> effects;
    std::vector<ChainPick> chains;
    std::vector<RoutePick> routes;
    std::vector<LeverPick> levers;
    float bandsLength = 0.05f; int bandsClimb = 0;          // how the spectral delay is set, where a lane is sent to it
    ScoreCard card;
    float score = 0.0f, loud = 0.0f, peak = 0.0f;           // how loud its lanes add up to, and their highest peak (settle)
    bool best = false;                   // one of the marked ten
    int stars = 0, like = -1;            // your rating; which candidate it was made like
};

// ------------------------------------------------------------------ what you rated
// Each rating of a candidate moves the vibes it came from a little: the families of patterns, the effects and the feel
// you liked come up more often there. One line of text each, in a file, so nothing is hidden.
constexpr int kGenes = 12;
struct Rated { std::string vibe, family, effects, name; int stars = 3; std::array<float, kGenes> g {}; };

class Taste
{
public:
    std::vector<Rated> all;
    void rate (const Rated& r)
    {
        for (auto& o : all) if (o.name == r.name && o.vibe == r.vibe) { if (r.stars <= 0) { o = all.back(); all.pop_back(); } else o = r; return; }
        if (r.stars > 0) all.push_back (r);
        if (all.size() > 1000) all.erase (all.begin(), all.begin() + (long) (all.size() - 1000));
    }
    // how you felt about this vibe's candidates that had this family (or this effect): -2 .. 2, 0 when nothing is known
    float family (const std::string& vibe, const std::string& f) const { return lean (vibe, [&] (const Rated& r) { return r.family == f; }); }
    float effect (const std::string& vibe, const std::string& e) const { return lean (vibe, [&] (const Rated& r) { return (" " + r.effects + " ").find (" " + e + " ") != std::string::npos; }); }
    // 0..1: how near this one is to those you liked, 0.5 when nothing is known
    float guess (const std::string& vibe, const std::string& family, const std::array<float, kGenes>& g) const
    {
        float w = 0.0f, s = 0.0f;
        for (const auto& r : all)
        {
            float d = r.family == family ? 0.0f : 0.25f;
            for (int i = 0; i < kGenes; ++i) d += (g[(size_t) i] - r.g[(size_t) i]) * (g[(size_t) i] - r.g[(size_t) i]);
            const float near = std::exp (-d / (2.0f * 0.35f * 0.35f)) * (r.vibe == vibe ? 1.0f : 0.35f);
            w += near; s += near * ((float) r.stars - 3.0f) / 2.0f;
        }
        return 0.5f + 0.5f * s / (0.5f + w);
    }
    bool load (const std::string& path)
    {
        std::ifstream in (nsr::pathOf (path)); std::string line;
        if (! in || ! std::getline (in, line) || line.rfind ("NEOBEAT-VIBE-RATINGS 1", 0) != 0) return false;
        all.clear();
        while (std::getline (in, line))
        {
            const auto p = text::split (line, '|');
            if (p.size() < 6) continue;
            Rated r; r.vibe = p[0]; r.family = p[1]; r.stars = std::max (1, std::min (5, std::atoi (p[2].c_str())));
            nsr::PlainIn ss (p[3]); bool ok = true; for (auto& x : r.g) if (! (ss >> x)) ok = false;
            r.effects = p[4]; r.name = p[5];
            if (ok) all.push_back (r);
        }
        return true;
    }
    bool save (const std::string& path) const
    {
        std::ofstream out (nsr::pathOf (path), std::ios::trunc);
        if (! out) return false;
        nsr::plainOut (out);
        out << "NEOBEAT-VIBE-RATINGS 1\n";
        auto clean = [] (std::string s) { for (auto& c : s) if (c == '|' || c == '\n' || c == '\r') c = ' '; return s; };
        for (const auto& r : all)
        {
            out << clean (r.vibe) << '|' << clean (r.family) << '|' << r.stars << '|';
            for (int i = 0; i < kGenes; ++i) out << (i ? " " : "") << r.g[(size_t) i];
            out << '|' << clean (r.effects) << '|' << clean (r.name) << '\n';
        }
        return (bool) out;
    }

private:
    template <typename Fn> float lean (const std::string& vibe, Fn&& has) const
    {
        float s = 0.0f, n = 0.0f;
        for (const auto& r : all) if (r.vibe == vibe && has (r)) { s += (float) r.stars - 3.0f; n += 1.0f; }
        return n > 0.0f ? s / (n + 1.5f) : 0.0f;          // one rating moves it a little, several most of the way
    }
};

// ------------------------------------------------------------------ a pattern, looked at
// What a groove does, a bar at a time: enough to tell whether a new one moves like the ones written by hand.
struct Look
{
    float kicks = 0, snares = 0, ghosts = 0, hats = 0, percs = 0, hits = 0;    // a bar
    float offbeat = 0;        // share of the kick and percussion hits that fall between the beats' halves
    float down = 0;           // share of the bars that begin with a kick
    float back = 0;           // share of the bars with a strong snare somewhere
    float same = 0;           // how much of a bar comes back in the next
    float empty = 0;          // share of steps where nothing plays
};
inline bool strong (const nb::Step& s) noexcept { return s.vel >= 85; }
inline Look look (const nb::Pattern& p)
{
    Look k;
    const int bars = std::max (1, p.bars());
    int off = 0, moving = 0, quiet = 0, down = 0, back = 0; float same = 0.0f;
    for (int b = 0; b < bars; ++b)
    {
        bool snare = false; int together = 0, either = 0;
        for (int s = 0; s < 16; ++s)
        {
            const int at = b * 16 + s, next = ((b + 1) % bars) * 16 + s;
            bool any = false;
            for (int t = 0; t < kLanes; ++t)
            {
                const auto st = p.steps[(size_t) t][(size_t) at];
                const bool on = st.vel > 0 && at < p.length, then = p.steps[(size_t) t][(size_t) next].vel > 0;
                if (partOf (t) != PHat) { together += on && then ? 1 : 0; either += on || then ? 1 : 0; }
                if (! on) continue;
                any = true; k.hits += 1.0f;
                switch (partOf (t))
                {
                    case PKick: k.kicks += 1.0f; break;
                    case PSnare: case PClap: if (strong (st)) { k.snares += 1.0f; snare = true; } else k.ghosts += 1.0f; break;
                    case PHat: k.hats += 1.0f; break;
                    default: k.percs += 1.0f; break;
                }
                if (partOf (t) == PKick || partOf (t) >= PPerc) { ++moving; off += s % 4 != 0 ? 1 : 0; }
            }
            quiet += any ? 0 : 1;
        }
        down += p.steps[0][(size_t) (b * 16)].vel > 0 || p.steps[1][(size_t) (b * 16)].vel > 0 ? 1 : 0;
        back += snare ? 1 : 0;
        same += either > 0 ? (float) together / (float) either : 1.0f;
    }
    const float n = (float) bars;
    for (float* x : { &k.kicks, &k.snares, &k.ghosts, &k.hats, &k.percs, &k.hits }) *x /= n;
    k.offbeat = moving > 0 ? (float) off / (float) moving : 0.0f;
    k.down = (float) down / n; k.back = (float) back / n; k.same = same / n; k.empty = (float) quiet / (16.0f * n);
    return k;
}

// The bank's patterns by family, and how each family usually moves.
class Bank
{
public:
    struct Family { std::string name; std::vector<const nb::Preset*> members; std::array<float, 8> mean {}, spread {}; float usual = 1.0f; };
    static const Bank& get() { static const Bank b; return b; }
    const Family* find (const std::string& name) const { for (const auto& f : families) if (f.name == name) return &f; return nullptr; }
    std::vector<Family> families;
    static std::array<float, 8> measures (const Look& k) noexcept { return { k.kicks, k.snares, k.ghosts, k.hats, k.percs, 8.0f * k.offbeat, 6.0f * k.same, 6.0f * k.empty }; }
    // 1: moves like its family, 0: nothing like it
    float alike (const std::string& family, const Look& k) const
    {
        const auto* f = find (family);
        if (f == nullptr) return 0.5f;
        const auto m = measures (k); float z = 0.0f;
        for (int i = 0; i < 8; ++i) { const float d = (m[(size_t) i] - f->mean[(size_t) i]) / f->spread[(size_t) i]; z += std::min (9.0f, d * d); }
        return std::min (1.0f, std::exp (-0.5f * z / 8.0f / 1.6f) / f->usual);
    }

private:
    Bank()
    {
        auto add = [this] (const std::vector<nb::Preset>& list)
        {
            for (const auto& p : list)
            {
                Family* f = nullptr; for (auto& x : families) if (x.name == p.family) f = &x;
                if (f == nullptr) { families.push_back ({}); f = &families.back(); f->name = p.family; }
                f->members.push_back (&p);
            }
        };
        add (nb::presets()); add (nb::clubPresets()); add (nb::breakPresets()); add (nb::fluxPresets());
        for (auto& f : families)
        {
            std::vector<std::array<float, 8>> m; for (const auto* p : f.members) m.push_back (measures (look (p->pattern)));
            for (int i = 0; i < 8; ++i)
            {
                float a = 0.0f, v = 0.0f;
                for (const auto& x : m) a += x[(size_t) i] / (float) m.size();
                for (const auto& x : m) v += (x[(size_t) i] - a) * (x[(size_t) i] - a) / (float) m.size();
                f.mean[(size_t) i] = a; f.spread[(size_t) i] = std::max (0.9f, 1.3f * std::sqrt (v));       // never so narrow that only a copy fits
            }
            // what its own members score: a strict family's do well by it and a loose one's do not, so each is set against that
            float mean = 0.0f; for (const auto* p : f.members) mean += alike (f.name, look (p->pattern)) / (float) f.members.size();
            f.usual = std::max (0.2f, mean);
        }
    }
};

// ------------------------------------------------------------------ the designer
struct Request
{
    std::vector<Vibe> vibes;             // one, or two that share the work
    bool surprise = false;               // each candidate draws its own from `every`
    std::vector<Vibe> every;
    float far = 0.5f;                    // how far from the bank and from the sounds as they are: 0 subtle, 1 wild
    float bpm = 0.0f;                    // 0: the vibe's own tempo; else this one, for all of them
    bool cuts = false;                   // every vibe may use the hits cut out of long recordings, not only those that ask
    uint64_t seed = 1;
};

class Designer
{
public:
    std::vector<Sound> sounds;
    Taste taste;
    Request req;
    std::function<bool (int done, int of)> onProgress;       // false: stop

    // `count` candidates, sorted: the marked ten first, then the rest, best first.
    std::vector<Candidate> design (int count)
    {
        used.assign (sounds.size(), 0); usedAt.assign (sounds.size() * kLanes, 0); parents.clear();
        usable.clear(); for (int i = 0; i < (int) sounds.size(); ++i) if (sounds[(size_t) i].usable()) usable.push_back (i);
        std::vector<Candidate> out;
        for (int i = 0; i < count; ++i)
        {
            if (onProgress && ! onProgress (i, count)) break;
            // four drafts of one idea (its vibe, its family of patterns), and the best of them: a draft takes half a
            // millisecond, and the weakest draws stay out of the row without one family crowding out another
            const uint64_t idea = Rng::mix (req.seed ^ 0x6964656173ull, (uint64_t) i);
            Candidate c = one (Rng::mix (req.seed, (uint64_t) i * 4u + 1u), idea);
            for (uint64_t k = 2; k <= 4; ++k) { Candidate d = one (Rng::mix (req.seed, (uint64_t) i * 4u + k), idea); if (d.score > c.score) c = std::move (d); }
            c.id = i;
            remember (c);
            out.push_back (std::move (c));
        }
        sort (out, 10);
        return out;
    }

    // More like this: the same idea, with some of its sounds, its hits and its settings moved a little.
    std::vector<Candidate> relatives (const Candidate& of, int count, uint64_t seed, int firstId)
    {
        usable.clear(); for (int i = 0; i < (int) sounds.size(); ++i) if (sounds[(size_t) i].usable()) usable.push_back (i);
        if (used.size() != sounds.size()) { used.assign (sounds.size(), 0); usedAt.assign (sounds.size() * kLanes, 0); }
        std::vector<Candidate> out;
        for (int i = 0; i < count; ++i)
        {
            Candidate a = relative (of, Rng::mix (seed, (uint64_t) i * 2u + 1u)), b = relative (of, Rng::mix (seed, (uint64_t) i * 2u + 2u));
            Candidate& c = b.score > a.score ? b : a;
            c.id = firstId + i; c.like = of.id;
            out.push_back (std::move (c));
        }
        std::stable_sort (out.begin(), out.end(), [] (const Candidate& a, const Candidate& b) { return a.score > b.score; });
        return out;
    }

    // ---- how two candidates differ: 0 the same, about 1 nothing in common
    float distance (const Candidate& a, const Candidate& b) const
    {
        // the sounds that are heard, lane by lane
        float kit = 0.0f, lanes = 0.0f;
        for (int l = 0; l < kLanes; ++l)
        {
            const float ha = heard (a, l), hb = heard (b, l), w = std::sqrt (std::max (ha, hb));
            if (w <= 0.0f) continue;
            float d = 1.0f;
            if (ha > 0.0f && hb > 0.0f)
            {
                const int x = a.lanes[(size_t) l].sound, y = b.lanes[(size_t) l].sound;
                if (x == y) d = std::min (0.6f, std::fabs (a.lanes[(size_t) l].v[Tune] - b.lanes[(size_t) l].v[Tune]) / 12.0f);
                else if (x >= 0 && y >= 0) d = std::min (1.0f, 0.35f + nbk::distance (sounds[(size_t) x].x, sounds[(size_t) y].x) / 0.55f);
            }
            kit += w * d; lanes += w;
        }
        kit = lanes > 0.0f ? kit / lanes : 0.0f;
        // where the hits fall, by part (which of four percussion lanes a hit is on says less than that it is there)
        float same = 0.0f, either = 0.0f;
        static const float weight[kParts] = { 2.0f, 1.5f, 1.2f, 0.6f, 1.2f, 1.2f, 0.8f };
        const auto &pa = a.scenes.front(), &pb = b.scenes.front();
        for (int s = 0; s < 32; ++s)
            for (int g = 0; g < kParts; ++g)
            {
                bool x = false, y = false;
                for (int l = 0; l < kLanes; ++l) if (partOf (l) == g) { x = x || pa.steps[(size_t) l][(size_t) (s % pa.length)].vel >= 60; y = y || pb.steps[(size_t) l][(size_t) (s % pb.length)].vel >= 60; }
                same += x && y ? weight[g] : 0.0f; either += x || y ? weight[g] : 0.0f;
            }
        const float hits = either > 0.0f ? 1.0f - same / either : 0.0f;
        std::set<std::string> fa, fb; for (const auto& e : a.effects) fa.insert (e.what); for (const auto& e : b.effects) fb.insert (e.what);
        for (const auto& c : a.chains) for (const auto& e : c.effects) fa.insert (e.first);
        for (const auto& c : b.chains) for (const auto& e : c.effects) fb.insert (e.first);
        int common = 0; for (const auto& x : fa) common += fb.count (x) ? 1 : 0;
        const float all = (float) (fa.size() + fb.size() - (size_t) common), fx = all > 0.0f ? 1.0f - (float) common / all : 0.0f;
        const float feel = clamp01 (std::fabs (a.bpm - b.bpm) / 30.0f) * 0.4f + (a.family == b.family ? 0.0f : 0.35f) + 0.25f * fx;
        return 0.42f * kit + 0.38f * hits + 0.2f * feel;
    }

    // The ten that score well and differ most go first, marked; the others follow, best first.
    void sort (std::vector<Candidate>& v, int marked) const
    {
        for (auto& c : v) c.best = false;
        std::stable_sort (v.begin(), v.end(), [] (const Candidate& a, const Candidate& b) { return a.score > b.score; });
        std::vector<Candidate> first; std::vector<char> taken (v.size(), 0);
        while ((int) first.size() < std::min<int> (marked, (int) v.size()))
        {
            float top = -1.0f; int at = -1;
            for (size_t i = 0; i < v.size(); ++i)
            {
                if (taken[i]) continue;
                float near = 1.0f; for (const auto& f : first) near = std::min (near, distance (v[i], f));
                const float s = v[i].score * (first.empty() ? 1.0f : 0.25f + 0.75f * std::min (1.0f, near / 0.62f));
                if (s > top) { top = s; at = (int) i; }
            }
            if (at < 0) break;
            taken[(size_t) at] = 1; first.push_back (v[(size_t) at]); first.back().best = true;
        }
        for (size_t i = 0; i < v.size(); ++i) if (! taken[i]) first.push_back (std::move (v[i]));
        v = std::move (first);
    }

    // ---- a rating of yours, in the form it is kept in
    Rated rated (const Candidate& c, int stars) const
    {
        Rated r; r.vibe = c.vibe; r.family = c.family; r.stars = stars; r.g = genes (c);
        std::set<std::string> f; for (const auto& e : c.effects) f.insert (e.what); for (const auto& ch : c.chains) for (const auto& e : ch.effects) f.insert (e.first);
        for (auto e : f) { for (auto& ch : e) if (ch == ' ') ch = '-'; r.effects += (r.effects.empty() ? "" : " ") + e; }
        char b[32]; std::snprintf (b, sizeof b, "%016llx", (unsigned long long) c.seed); r.name = b;
        return r;
    }

    // how much of the sequence a lane carries: its hits, each by how hard it is
    static float heard (const Candidate& c, int lane) noexcept
    {
        float h = 0.0f;
        for (const auto& p : c.scenes) for (int s = 0; s < p.length; ++s) h += (float) p.steps[(size_t) lane][(size_t) s].vel / 127.0f;
        return h;
    }

    // ---- the levels again, from the sounds as they are heard: with their settings on, measured by the plugin
    // One lane, struck once at full with its level at 0 dB: how loud it is, its peak, and how that loudness runs.
    struct LaneHeard { float lufs = -120.0f, peakDb = -120.0f; std::vector<float> run; };       // K-weighted power, a value every 10 ms
    static void settle (Candidate& c, const std::array<LaneHeard, kLanes>& h)
    {
        for (int l = 0; l < kLanes; ++l)
            if (h[(size_t) l].lufs > -100.0f)
                c.lanes[(size_t) l].levelDb = std::max (-30.0f, std::min (30.0f, std::min (nbk::kKitLoudness - h[(size_t) l].lufs + seat (c, l), kLanePeak - h[(size_t) l].peakDb)));
        // the sequence, 10 ms at a time: how loud it is (BS.1770: 400 ms at a time, the quiet stretches left out), and its highest peak
        const double step = 1500.0 / (double) c.bpm;                       // a 16th, in slices
        std::vector<double> block; double top = 0.0;
        for (const auto& pat : c.scenes)
        {
            const int n = std::max (60, (int) std::lround (step * pat.length));
            std::vector<double> e ((size_t) n, 0.0);
            for (int s = 0; s < pat.length; ++s)
            {
                double most = 0.0, sum = 0.0;
                for (int l = 0; l < kLanes; ++l)
                {
                    const auto& st = pat.steps[(size_t) l][(size_t) s]; const auto& lane = h[(size_t) l];
                    if (st.vel == 0 || lane.lufs <= -100.0f) continue;
                    const double v = std::pow ((double) st.vel / 127.0, 1.2) * std::pow (10.0, (double) c.lanes[(size_t) l].levelDb / 20.0), pk = v * std::pow (10.0, (double) lane.peakDb / 20.0);
                    most = std::max (most, pk); sum += pk;
                    const int hits = st.roll == 5 ? 3 : std::max (1, (int) st.roll);
                    for (int k = 0; k < hits; ++k)
                    {
                        const int at = (int) std::lround (step * ((double) s + (st.roll == 5 ? 2.0 : 1.0) * k / hits));
                        for (size_t q = 0; q < lane.run.size(); ++q) e[(size_t) ((at + (int) q) % n)] += v * v * (double) lane.run[q];
                    }
                }
                top = std::max (top, most + 0.5 * (sum - most));
            }
            double w = 0.0; for (int i = 0; i < 40; ++i) w += e[(size_t) (i % n)];
            for (int i = 0; i < n; ++i) { if (i % 10 == 0) block.push_back (w / 40.0); w += e[(size_t) ((i + 40) % n)] - e[(size_t) i]; }
        }
        auto mean = [&] (double over) { double e = 0.0; int n = 0; for (double x : block) if (x > over) { e += x; ++n; } return n > 0 ? e / n : 0.0; };
        const double power = mean (0.1 * mean (0.0));
        if (power <= 0.0) return;
        c.loud = (float) (-0.691 + 10.0 * std::log10 (power)); c.peak = (float) (20.0 * std::log10 (std::max (1.0e-6, top)));
        const float by = std::min (kSettled - c.loud, kSettledPeak - c.peak);
        for (auto& p : c.lanes) p.levelDb = std::max (-40.0f, std::min (30.0f, p.levelDb + by));
        c.loud += by; c.peak += by;
    }
    // The sound chain and the output take 8.4 dB off what the lanes add up to (measured, sd 0.3) and about 9.5 dB off their peak:
    // these two bring a candidate to -22 LUFS, and its peaks under -1 dB, so the output limiter has nothing to do.
    static constexpr float kLanePeak = -1.0f, kSettled = -13.6f, kSettledPeak = 9.5f;

private:
    // ================================================================ one candidate, from start to end
    // Which vibe leads which part. Two vibes share the work: the rhythm comes from one of them, tempo and all, because a
    // breakbeat is only a breakbeat at its own speed; every part of the kit then follows one or the other.
    struct Recipe
    {
        const Vibe* rhythm = nullptr; std::array<const Vibe*, kParts> part {}; std::vector<const Vibe*> all;
        std::string name;
    };
    Recipe recipeFor (Rng& rng) const
    {
        Recipe r;
        std::vector<const Vibe*> v; for (const auto& x : req.vibes) v.push_back (&x);
        if (req.surprise && ! req.every.empty())
        {
            v.clear();
            v.push_back (&req.every[(size_t) rng.below ((uint32_t) req.every.size())]);
            if (rng.chance (0.35)) { const auto* o = &req.every[(size_t) rng.below ((uint32_t) req.every.size())]; if (o != v[0]) v.push_back (o); }
        }
        if (v.empty()) v.push_back (&builtInVibes().front());
        if (v.size() > 2) v.resize (2);
        r.all = v;
        r.rhythm = v.size() == 2 && rng.chance (0.42) ? v[1] : v[0];
        // each part from one of the two, and never all of them from the same
        bool a = false, b = false;
        for (auto& p : r.part) { const bool second = v.size() == 2 && rng.chance (0.5); p = second ? v[1] : v[0]; (second ? b : a) = true; }
        if (v.size() == 2 && ! (a && b)) r.part[(size_t) (rng.chance (0.5) ? PSnare : PPerc)] = a ? v[1] : v[0];
        r.name = v[0]->name; if (v.size() == 2) r.name += " + " + v[1]->name;
        return r;
    }

    Candidate one (uint64_t seed, uint64_t idea)
    {
        Rng rng (seed), first (idea);
        Candidate c; c.seed = seed;
        const Recipe r = recipeFor (first);
        c.vibe = r.name; c.own = r.part[PPerc]->own;
        for (const auto* v : r.all) c.jackKey = c.jackKey || v->jackKey;
        chooseFeel (c, r, first);
        dealKit (c, r, rng);
        buildRhythm (c, r, rng);
        setLanes (c, r, rng);
        wire (c, r, rng);
        levels (c);
        makeLevers (c, r);
        score (c, r);
        return c;
    }

    void remember (const Candidate& c)
    {
        parents[c.parent] += 1;
        for (int l = 0; l < kLanes; ++l)
            if (const int s = c.lanes[(size_t) l].sound; s >= 0 && heard (c, l) > 0.0f) { used[(size_t) s] += 1; usedAt[(size_t) s * kLanes + (size_t) l] += 1; }
    }

    // ---------------------------------------------------------------- tempo, swing and the pattern it starts from
    void chooseFeel (Candidate& c, const Recipe& r, Rng& rng)
    {
        const Vibe& v = *r.rhythm;
        // the family: the vibe's weights, moved by what you rated
        std::vector<float> w; float total = 0.0f;
        for (const auto& f : v.families)
        {
            const bool there = Bank::get().find (f.first) != nullptr;
            w.push_back (there ? f.second * std::exp (0.7f * taste.family (c.vibe, f.first)) : 0.0f); total += w.back();
        }
        size_t k = 0;
        if (total > 0.0f) { float x = rng.unif (0.0f, total); while (k + 1 < w.size() && x >= w[k]) { x -= w[k]; ++k; } }
        c.family = Bank::get().find (v.families[k].first) != nullptr ? v.families[k].first : std::string ("Swingbeat");
        if (req.bpm > 0.0f) c.bpm = std::max (60.0f, std::min (200.0f, req.bpm));
        else
        {   // around the one it suggests, the whole range at its wildest
            const float reach = 0.35f + 0.65f * req.far, u = 0.5f * (rng.unif() + rng.unif());
            const float lo = mix (v.suggests, v.tempo.lo, reach), hi = mix (v.suggests, v.tempo.hi, reach);
            c.bpm = std::round (mix (lo, hi, u));
        }
        c.swing = rng.unif (v.swing.lo, v.swing.hi);
        if (c.family == "House" || c.family == "Techno") c.swing = std::min (c.swing, 0.62f);
    }

    // ---------------------------------------------------------------- the kit
    // How much a vibe wants a sound on a part of the kit: -1 .. 1.
    static float suits (const Vibe& v, int part, const Qualities& q) noexcept
    {
        float s = 0.0f, w = 0.0f;
        for (int k = 0; k < kQualities; ++k) { const float x = v.likes[(size_t) part][(size_t) k]; s += x * (2.0f * q[(size_t) k] - 1.0f); w += std::fabs (x); }
        return w > 0.0f ? s / w : 0.0f;
    }
    // how well a sound can stand on a lane. The percussion and tonal lanes are named after NeoBeat's own sounds (a thud, a
    // horn), and any percussion or any tone will do there; the further it may go, the less a sound's usual part matters.
    float fits (const Sound& s, int lane) const noexcept
    {
        float f = std::min (1.0f, s.roles[(size_t) lane] * 3.0f);
        const int part = partOf (lane);
        if (part == PPerc || part == PTonal || part == PFx)
        {
            float kin = 0.0f; for (int l = 7; l < kLanes; ++l) kin = std::max (kin, std::min (1.0f, s.roles[(size_t) l] * 3.0f) * (partOf (l) == part ? 0.9f : 0.6f));
            f = std::max (f, kin);
            if (part == PTonal) f *= 0.35f + 0.65f * std::max (s.is[Tonal], 0.7f * s.is[Ringing]);
            f = std::max (f, 0.4f * req.far);
        }
        else if (part == PClap) f = std::max (f, 0.75f * std::min (1.0f, s.roles[2] * 3.0f));
        else if (part == PHat && lane == 6) f = std::max (f, 0.7f * std::min (1.0f, std::max (s.roles[4], s.roles[5]) * 3.0f));
        else if (lane == 1) f = std::max (f, 0.6f * std::min (1.0f, s.roles[0] * 3.0f));
        return f;
    }
    void dealKit (Candidate& c, const Recipe& r, Rng& rng)
    {
        // what a kit cannot do without first
        static const int order[kLanes] = { 0, 2, 4, 5, 3, 7, 1, 8, 9, 13, 10, 6, 14, 12, 11, 15 };
        const bool enough = (int) usable.size() >= 14;
        for (int lane : order)
        {
            const int part = partOf (lane); const Vibe& v = *r.part[(size_t) part];
            const bool anchor = lane == 0 || lane == 2 || lane == 4;
            std::vector<float> w (usable.size(), 0.0f); float top = 0.0f, bestFit = 0.0f, most = 0.0f;
            if (anchor) for (int i : usable) if (! sounds[(size_t) i].cut || v.cuts || req.cuts) most = std::max (most, fits (sounds[(size_t) i], lane));
            for (size_t i = 0; i < usable.size(); ++i)
            {
                const Sound& s = sounds[(size_t) usable[i]];
                if (s.cut && ! v.cuts && ! req.cuts) continue;
                const float fit = fits (s, lane);
                if (anchor && fit < mix (0.7f, 0.4f, req.far) * most) continue;             // no hat for a snare while there are snares
                float x = std::pow (fit, anchor ? 1.6f : 1.2f) * (0.3f + 0.7f * s.quality) * (0.5f + s.like[(size_t) lane]) * std::exp (1.4f * suits (v, part, s.is));
                // no sound worn out over the sixty
                x *= std::pow (0.8f, (float) used[(size_t) usable[i]]) * std::pow (0.7f, (float) usedAt[(size_t) usable[i] * kLanes + (size_t) lane]);
                // each sound once, and no two alike; a small folder may use one twice, at another pitch
                for (int l = 0; l < kLanes; ++l)
                    if (const int o = c.lanes[(size_t) l].sound; o >= 0)
                        x *= o == usable[i] ? (enough ? 0.0f : 0.05f) : 0.5f + 0.5f * std::min (1.0f, nbk::distance (s.x, sounds[(size_t) o].x) / mix (0.22f, 0.5f, v.widest));
                w[i] = x;
                if (x > top) top = x;
                bestFit = std::max (bestFit, x > 0.0f ? fit : 0.0f);
            }
            auto& pick = c.lanes[(size_t) lane];
            pick.sound = -1;
            // nothing in the folder can be a kick (or a snare, or a hat): NeoBeat's own does it
            if (top <= 0.0f || (anchor && bestFit < 0.22f)) continue;
            // the best nearly always, or any that would do: how far it may go decides
            const float sharp = 1.0f / mix (0.3f, 0.8f, req.far);
            float total = 0.0f; for (auto& x : w) { x = x > 0.0f ? std::pow (x / top, sharp) : 0.0f; total += x; }
            float x = rng.unif (0.0f, total); size_t k = 0;
            while (k + 1 < w.size() && x >= w[k]) { x -= w[k]; ++k; }
            pick.sound = usable[k];
        }
        // the city joins in: one of NeoBeat's own city sounds on the last lane, the plugin chooses which
        if (r.part[PFx]->city > 0.0f && rng.chance (r.part[PFx]->city)) { c.lanes[15].sound = -1; c.city = true; }
    }
    const Sound* soundOn (const Candidate& c, int lane) const noexcept { const int s = c.lanes[(size_t) lane].sound; return s >= 0 ? &sounds[(size_t) s] : nullptr; }

    // ---------------------------------------------------------------- the rhythm
    using P = nb::Pattern;
    static nb::Step& at (P& p, int lane, int step) noexcept { return p.steps[(size_t) lane][(size_t) step]; }
    static bool on (const P& p, int lane, int step) noexcept { return step >= 0 && step < p.length && p.steps[(size_t) lane][(size_t) step].vel > 0; }
    static void put (P& p, int lane, int step, int vel, int roll = 0, int nudge = 0) noexcept
    {
        if (step < 0 || step >= p.length) return;
        auto& s = at (p, lane, step);
        s.vel = (uint8_t) std::max (1, std::min (127, vel)); s.roll = (uint8_t) roll; s.nudge = (int8_t) nudge;
    }
    static void clear (P& p, int lane) noexcept { for (auto& s : p.steps[(size_t) lane]) s = nb::Step(); }
    static int hitsOn (const P& p, int lane) noexcept { int n = 0; for (int s = 0; s < p.length; ++s) n += p.steps[(size_t) lane][(size_t) s].vel > 0 ? 1 : 0; return n; }
    static int nudgeOf (const P& p, int lane) noexcept { for (int s = 0; s < p.length; ++s) if (p.steps[(size_t) lane][(size_t) s].vel > 0) return p.steps[(size_t) lane][(size_t) s].nudge; return 0; }
    // a pattern as long as it is asked for: it goes round, as it does when it plays
    static P stretched (const P& from, int length)
    {
        P p; p.length = std::max (1, std::min (length, P::kMaxSteps));
        for (int t = 0; t < kLanes; ++t) for (int s = 0; s < p.length; ++s) p.steps[(size_t) t][(size_t) s] = from.steps[(size_t) t][(size_t) (s % from.length)];
        return p;
    }
    const nb::Preset* parentFrom (const std::string& family, Rng& rng, const char* starts = nullptr) const
    {
        const auto* f = Bank::get().find (family);
        if (f == nullptr || f->members.empty()) return &nb::presets().front();
        // one that has not been used much yet
        std::vector<float> w; float total = 0.0f;
        for (const auto* m : f->members)
        {
            const auto u = parents.find (m->name);
            const bool ok = starts == nullptr || m->name.rfind (starts, 0) == 0;
            w.push_back (ok ? std::pow (0.45f, u == parents.end() ? 0.0f : (float) u->second) : 0.0f); total += w.back();
        }
        float x = rng.unif (0.0f, total); size_t k = 0;
        while (k + 1 < w.size() && x >= w[k]) { x -= w[k]; ++k; }
        return f->members[k];
    }

    // One line of percussion, before it is known which sound plays it.
    struct Line { std::vector<nb::Step> steps; int hits = 0; bool tune = false; };
    static Line lineOf (const P& p, int lane)
    {
        Line l; l.steps.assign (p.steps[(size_t) lane].begin(), p.steps[(size_t) lane].begin() + p.length);
        for (const auto& s : l.steps) l.hits += s.vel > 0 ? 1 : 0;
        return l;
    }

    void buildRhythm (Candidate& c, const Recipe& r, Rng& rng)
    {
        const Vibe& v = *r.rhythm;
        if (v.worlds && c.family == "Flux") { buildWorlds (c, r, rng); return; }
        const float far = req.far;
        const nb::Preset* first = parentFrom (c.family, rng);
        c.parent = first->name;
        const int length = 16 * std::max (2, v.bars);
        P p = stretched (first->pattern, length);
        const bool floor4 = c.family == "House" || c.family == "Techno";
        // ---- the hats, and sometimes the kick, of another pattern in the family
        if (rng.chance (0.25 + 0.5 * far)) { const auto o = stretched (parentFrom (c.family, rng)->pattern, length); for (int l : { 4, 5, 6 }) p.steps[(size_t) l] = o.steps[(size_t) l]; }
        if (! floor4 && rng.chance (0.1 + 0.4 * far)) { const auto o = stretched (parentFrom (c.family, rng)->pattern, length); for (int l : { 0, 1 }) p.steps[(size_t) l] = o.steps[(size_t) l]; }
        // ---- the percussion: taken off its lanes, some of it swapped for new lines, and dealt to the sounds that suit it
        std::vector<Line> lines;
        for (int l = 7; l < kLanes; ++l) { if (hitsOn (p, l) > 0) lines.push_back (lineOf (p, l)); clear (p, l); }
        if (rng.chance (0.35 + 0.4 * far)) { const auto o = stretched (parentFrom (familyFor (v, rng), rng)->pattern, length); std::vector<int> has; for (int l = 7; l < kLanes; ++l) if (hitsOn (o, l) > 1) has.push_back (l); if (! has.empty()) lines.push_back (lineOf (o, has[(size_t) rng.below ((uint32_t) has.size())])); }
        rng.shuffle (lines);
        const float busy = 0.5f * (v.hits.lo + v.hits.hi);
        const int want = std::max (1, std::min (5, (int) std::lround (rng.unif (0.6f, 1.6f) + busy / 14.0f + far)));
        const size_t keep = (size_t) std::max (1, (int) std::lround ((float) want * (1.0f - 0.45f * far)));
        if (lines.size() > keep) lines.resize (keep);
        while ((int) lines.size() < want) lines.push_back (newLine (p, lines, v, rng));
        for (auto& l : lines) if (rng.chance (0.3 + 0.5 * far)) turnLine (l, rng);
        dealLines (c, p, lines, r, rng);
        // ---- the hits themselves
        const int moves = (int) std::lround (rng.unif (0.6f, 1.4f) * (1.0f + 5.0f * far));
        moveKicks (p, moves, floor4, v, rng);
        addGhosts (p, v, rng);
        dressHats (p, v, rng);
        if (v.stacked) stackClaps (c, p, rng);
        if (v.ratchets) ratchetLane (p, rng);
        if (rng.chance (v.riff) && riffLanes (c, rng)) writeRiff (c, p, v, rng);
        if (rng.chance (v.silence)) cutSilence (p, rng);
        if (rng.chance (v.turns)) turnAround (p, c.family, rng);
        keepAnchors (p, c.family, floor4);
        settleHits (p, v, rng);
        redraw (p, rng);
        c.scenes.clear(); c.scenes.push_back (std::move (p));
        c.chain.clear();
    }
    std::string familyFor (const Vibe& v, Rng& rng) const { return v.families[(size_t) rng.below ((uint32_t) v.families.size())].first; }

    // A new line of percussion, made to answer what is already there: hits spread evenly over the bar, a count that is
    // not four, or a short answer after the snare; of the ways it can be turned, one that fills gaps instead of doubling.
    Line newLine (const P& p, const std::vector<Line>& others, const Vibe& v, Rng& rng) const
    {
        Line l; l.steps.assign ((size_t) p.length, nb::Step());
        std::vector<float> taken ((size_t) p.length, 0.0f);
        for (int s = 0; s < p.length; ++s)
        {
            for (int t : { 0, 1, 2, 3 }) if (on (p, t, s)) taken[(size_t) s] += strong (p.steps[(size_t) t][(size_t) s]) ? 1.0f : 0.4f;
            for (const auto& o : others) if (o.steps[(size_t) s].vel > 0) taken[(size_t) s] += 0.7f;
        }
        const double kind = rng.uni();
        int cycle = 16, hits = 3; std::vector<bool> shape;
        if (kind < (double) (0.45f * v.odds))
        {   // counts three, five or seven against the bar's four
            static const int counts[] = { 3, 5, 6, 7, 9, 11, 12 };
            cycle = counts[rng.below (7)]; hits = cycle >= 9 ? rng.range (2, 3) : (cycle >= 6 ? rng.range (1, 2) : 1);
            shape = gen::euclid (hits, cycle);
        }
        else if (kind < 0.78) { hits = rng.range (2, 7); cycle = rng.chance (0.2) ? 32 : 16; if (cycle == 32) hits += 3; shape = gen::euclid (hits, cycle); }
        else
        {   // an answer: two to four hits close together, once a bar or once in two
            cycle = rng.chance (0.5) ? 32 : 16; shape.assign ((size_t) cycle, false);
            static const int figures[6][4] = { { 0, 3, -1, -1 }, { 0, 2, 3, -1 }, { 0, 1, 3, -1 }, { 0, 3, 5, -1 }, { 0, 2, 5, 6 }, { 0, 3, 4, 6 } };
            const auto& f = figures[rng.below (6)]; for (int x : f) if (x >= 0) shape[(size_t) x] = true;
            hits = 3;
        }
        std::vector<std::pair<float, int>> ways;
        for (int turn = 0; turn < cycle; ++turn)
        {
            float cost = 0.0f; int n = 0;
            for (int s = 0; s < p.length; ++s) if (shape[(size_t) (((s - turn) % cycle + cycle) % cycle)]) { cost += taken[(size_t) s] - (s % 4 == 0 ? 0.0f : 0.15f) - (taken[(size_t) s] <= 0.0f ? 0.25f : 0.0f); ++n; }
            ways.push_back ({ cost / (float) std::max (1, n), turn });
        }
        std::sort (ways.begin(), ways.end());
        const int turn = ways[(size_t) rng.below ((uint32_t) std::max<size_t> (1, std::min<size_t> (4, ways.size() / 3 + 1)))].second;
        const int nudge = rng.range (-3, 5);
        int count = 0;
        for (int s = 0; s < p.length; ++s)
            if (shape[(size_t) (((s - turn) % cycle + cycle) % cycle)])
            {
                auto& st = l.steps[(size_t) s];
                st.vel = (uint8_t) (count % std::max (2, hits) == 0 ? 104 : rng.chance (0.35) ? 58 : 82); st.nudge = (int8_t) nudge; ++count;
            }
        l.hits = count;
        return l;
    }
    // a line changed a little: turned by a step or two, a hit gone, a hit answered
    static void turnLine (Line& l, Rng& rng)
    {
        const int n = (int) l.steps.size();
        switch (rng.below (4))
        {
            case 0: { const int by = rng.range (1, 3) * (rng.chance (0.5) ? 1 : -1); auto o = l.steps; for (int s = 0; s < n; ++s) l.steps[(size_t) (((s + by) % n + n) % n)] = o[(size_t) s]; break; }
            case 1: { for (int k = 0; k < 2 + n / 32; ++k) { const int s = (int) rng.below ((uint32_t) n); if (l.hits > 3 && l.steps[(size_t) s].vel > 0) { l.steps[(size_t) s] = nb::Step(); --l.hits; } } break; }
            case 2:     // the second half answers one step later
                for (int s = n - 1; s > n / 2; --s) l.steps[(size_t) s] = l.steps[(size_t) (s - 1)];
                l.steps[(size_t) (n / 2)] = nb::Step(); break;
            default:
                for (int s = 0; s + 2 < n; ++s) if (l.steps[(size_t) s].vel > 95 && l.steps[(size_t) (s + 2)].vel == 0 && rng.chance (0.3)) { l.steps[(size_t) (s + 2)] = l.steps[(size_t) s]; l.steps[(size_t) (s + 2)].vel = 54; l.steps[(size_t) (s + 2)].roll = 0; ++l.hits; }
        }
        l.hits = 0; for (const auto& s : l.steps) l.hits += s.vel > 0 ? 1 : 0;
    }
    // The busy lines go to short sounds and the sparse ones to long or tonal ones, those the vibe wants most first.
    void dealLines (const Candidate& c, P& p, std::vector<Line>& lines, const Recipe& r, Rng& rng) const
    {
        std::vector<int> free; for (int l = 7; l < kLanes; ++l) free.push_back (l);
        if (c.city)
        {   // the city sound: once or twice in the whole sequence, far away
            const int s = 2 * rng.range (0, 7); put (p, 15, s, 92); if (rng.chance (0.5)) put (p, 15, p.length / 2 + ((s + 6) % 16), 74);
            free.pop_back();
        }
        std::stable_sort (lines.begin(), lines.end(), [] (const Line& a, const Line& b) { return a.hits > b.hits; });
        for (const auto& line : lines)
        {
            if (free.empty()) break;
            const float bars = (float) p.length / 16.0f, busy = clamp01 ((float) line.hits / bars / 6.0f);
            float best = -1.0e9f; size_t k = 0;
            for (size_t i = 0; i < free.size(); ++i)
            {
                const auto* s = soundOn (c, free[i]);
                float w = 0.3f * rng.unif();
                if (s != nullptr) w += 0.9f * suits (*r.part[(size_t) partOf (free[i])], partOf (free[i]), s->is) + 0.8f * (busy * s->is[Short] + (1.0f - busy) * s->is[Long]) - 0.6f * busy * s->is[Long] + 0.5f * s->quality;
                else w -= 0.8f;
                if (partOf (free[i]) == PFx) w -= 0.8f * busy + 0.2f;
                if (w > best) { best = w; k = i; }
            }
            const int lane = free[k]; free.erase (free.begin() + (long) k);
            for (int s = 0; s < p.length; ++s) if (line.steps[(size_t) s].vel > 0) at (p, lane, s) = line.steps[(size_t) s];
        }
    }

    // ---- kicks: added where a swung bar likes one, dropped or moved where it can do without
    static void moveKicks (P& p, int moves, bool floor4, const Vibe& v, Rng& rng)
    {
        // how welcome a kick is on each 16th: just after the middle, and before the next beat
        static const float likes[16] = { 0, 0.1f, 0.5f, 0.6f, 0, 0.15f, 0.9f, 0.5f, 0.7f, 0.3f, 1.0f, 0.7f, 0, 0.35f, 0.7f, 0.4f };
        const int bars = p.length / 16;
        for (int m = 0; m < moves; ++m)
        {
            const int bar = (int) rng.below ((uint32_t) bars), base = bar * 16;
            const bool twice = bars >= 4 && rng.chance (0.6);          // the second half of the sequence hears it too
            auto both = [&] (int s, auto&& fn) { fn (s); if (twice) fn ((s + p.length / 2) % p.length); };
            const double kind = rng.uni();
            if (kind < 0.5)
            {
                float total = 0.0f; for (int s = 0; s < 16; ++s) if (! on (p, 0, base + s) && ! on (p, 1, base + s) && ! (on (p, 2, base + s) && strong (at (p, 2, base + s)))) total += likes[s];
                float x = rng.unif (0.0f, total); int s = 0;
                for (; s < 16; ++s) { if (on (p, 0, base + s) || on (p, 1, base + s) || (on (p, 2, base + s) && strong (at (p, 2, base + s)))) continue; if (x < likes[s]) break; x -= likes[s]; }
                const int vel = floor4 ? rng.range (58, 82) : rng.range (74, 104);
                if (s < 16) both (base + s, [&] (int q) { if (! on (p, 0, q)) put (p, 0, q, vel); });
            }
            else
            {
                std::vector<int> can; for (int s = 1; s < 16; ++s) if (on (p, 0, base + s) && ! (floor4 && s % 4 == 0)) can.push_back (base + s);
                if (can.empty()) continue;
                const int s = can[(size_t) rng.below ((uint32_t) can.size())];
                if (kind < 0.72 && v.hits.hi < 40.0f) { both (s, [&] (int q) { if (q % 16 != 0) at (p, 0, q) = nb::Step(); }); continue; }
                const int to = s + (rng.chance (0.5) ? 1 : -1) * rng.range (1, 2);
                if (to / 16 != bar || to % 16 == 0 || on (p, 0, to) || (on (p, 2, to) && strong (at (p, 2, to)))) continue;
                both (s, [&] (int q) { const int t = q + (to - s); if (t >= 0 && t < p.length && on (p, 0, q) && ! on (p, 0, t)) { at (p, 0, t) = at (p, 0, q); at (p, 0, q) = nb::Step(); } });
            }
        }
    }
    // ---- the quiet snares around the strong ones
    void addGhosts (P& p, const Vibe& v, Rng& rng) const
    {
        static const float likes[16] = { 0, 0.35f, 0.15f, 0.5f, 0, 0.15f, 0.3f, 1.0f, 0.2f, 0.9f, 0.3f, 0.5f, 0, 0.2f, 0.4f, 0.9f };
        const float often = v.ghosts * (0.25f + 0.55f * req.far);
        const int nudge = nudgeOf (p, 2);
        const int half = p.length >= 64 ? p.length / 2 : p.length;
        for (int s = 0; s < half; ++s)
        {
            if (! rng.chance (often * likes[s % 16]) || on (p, 2, s) || on (p, 0, s)) continue;
            const int vel = rng.range (30, 52);
            put (p, 2, s, vel, 0, nudge);
            if (half < p.length && ! on (p, 2, s + half) && ! on (p, 0, s + half)) put (p, 2, s + half, vel, 0, nudge);
        }
    }
    // ---- hats: opened, thinned, and rolled at the ends of phrases
    void dressHats (P& p, const Vibe& v, Rng& rng) const
    {
        int lane = 4; if (hitsOn (p, 4) == 0 && hitsOn (p, 6) > 0) lane = 6;
        const int nudge = nudgeOf (p, lane);
        if (rng.chance (0.2 + 0.35 * req.far))
        {   // the weak ones thinned out, the same ones in every bar
            uint32_t gone = 0; for (int s = 0; s < 16; ++s) if (s % 2 == 1 && rng.chance (0.35)) gone |= 1u << s;
            for (int s = 0; s < p.length; ++s) if (((gone >> (s % 16)) & 1u) != 0 && at (p, lane, s).roll == 0 && ! strong (at (p, lane, s))) at (p, lane, s) = nb::Step();
        }
        if (rng.chance (0.35 + 0.3 * req.far) && hitsOn (p, 5) < p.length / 16)
        {   // an open hat somewhere between the beats, the closed one out of its way
            static const int places[] = { 2, 6, 10, 14, 7, 15 };
            const int s = places[rng.below (6)], every = rng.chance (0.5) ? 32 : 16;
            for (int q = s + (every == 32 && rng.chance (0.5) ? 16 : 0); q < p.length; q += every) { put (p, 5, q, rng.range (82, 104)); at (p, lane, q) = nb::Step(); }
        }
        const int rolls = (int) std::lround (rng.unif (0.0f, 1.6f) * v.rolls * (1.0f + (float) p.length / 32.0f));
        for (int k = 0; k < rolls; ++k)
        {
            static const int places[] = { 14, 6, 10, 15, 2, 12, 7 };
            const int s = places[std::min<uint32_t> (rng.below (7), rng.below (7))] + 16 * (int) rng.below ((uint32_t) (p.length / 16));
            if (on (p, 5, s)) continue;
            const bool triplet = s % 2 == 0 && s + 1 < p.length && rng.chance (0.5);
            put (p, lane, s, rng.range (86, 104), triplet ? 5 : rng.range (2, 4), nudge);
            if (triplet) at (p, lane, s + 1) = nb::Step();
        }
    }
    // ---- two claps on the same beat, the second a hair behind (Neojaque)
    void stackClaps (Candidate& c, P& p, Rng& rng) const
    {
        const int other = 10;                                   // the lane named Junk: a second clap stands there
        int second = -1; float best = -1.0f;
        for (int i : usable)
        {
            const auto& s = sounds[(size_t) i];
            if (i == c.lanes[3].sound || i == c.lanes[2].sound || (s.cut && ! req.cuts)) continue;
            const float w = fits (s, 3) * (0.3f + 0.7f * s.quality) * (0.6f + 0.4f * rng.unif());
            if (w > best && w > 0.2f) { best = w; second = i; }
        }
        for (int s = 0; s < p.length; ++s) if (on (p, 2, s) && strong (at (p, 2, s)) && ! on (p, 3, s)) put (p, 3, s, at (p, 2, s).vel - 14, 0, at (p, 2, s).nudge);
        if (second < 0) return;
        c.lanes[(size_t) other].sound = second; clear (p, other);
        const int behind = rng.range (5, 10);
        for (int s = 0; s < p.length; ++s) if (on (p, 3, s) && strong (at (p, 3, s))) put (p, other, s, at (p, 3, s).vel - 20, 0, std::min (50, at (p, 3, s).nudge + behind));
    }
    // ---- one lane that plays rolls and nothing else (Splinter)
    static void ratchetLane (P& p, Rng& rng)
    {
        int lane = -1, most = 0; for (int l = 7; l < 11; ++l) if (hitsOn (p, l) > most) { most = hitsOn (p, l); lane = l; }
        if (lane < 0) return;
        for (int s = 0; s < p.length; ++s) if (on (p, lane, s)) at (p, lane, s).roll = (uint8_t) rng.range (2, 4);
    }

    // ---- a small tune: one tonal sound on three lanes, each at its own note, playing a figure that comes back
    bool riffLanes (Candidate& c, Rng& rng) const
    {
        int voice = -1; float best = 0.0f;
        for (int l : { 11, 12, 13, 14, 9, 7 })
            if (const auto* s = soundOn (c, l))
            {
                const float w = s->is[Tonal] * (s->f.pitchHz > 60.0f && s->f.pitchStrength > 0.45f ? 1.0f : 0.15f) * (0.4f + 0.6f * s->quality) * (0.7f + 0.3f * rng.unif());
                if (w > best) { best = w; voice = c.lanes[(size_t) l].sound; }
            }
        if (voice < 0 || best < 0.22f) return false;
        for (int l : { 12, 13, 14 }) c.lanes[(size_t) l].sound = voice;
        riff = true;
        return true;
    }
    void writeRiff (const Candidate&, P& p, const Vibe& v, Rng& rng) const
    {
        for (int l : { 12, 13, 14 }) clear (p, l);
        std::vector<bool> shape;
        switch (rng.below (4))
        {
            case 0: shape = gen::euclid (3, 8, (int) rng.below (3)); break;
            case 1: shape = gen::euclid (5, 16, (int) rng.below (4)); break;
            case 2: shape = gen::euclid (rng.range (3, 4), 16, rng.range (0, 6)); break;
            default: shape = gen::euclid (5, 32, rng.range (0, 6)); break;
        }
        const int n = (int) shape.size();
        // the tune: which of the three notes each hit takes, the same every time round, its last note open
        std::vector<int> notes; for (int i = 0; i < 8; ++i) notes.push_back (rng.chance (0.45) ? 12 : rng.chance (0.55) ? 13 : 14);
        int count = 0; const int nudge = rng.range (-2, 4);
        for (int s = 0; s < p.length; ++s)
        {
            if (s % 32 == 0) count = 0;
            if (! shape[(size_t) (s % n)]) continue;
            int lane = notes[(size_t) (count % 8)];
            if (s >= p.length - 6 && rng.chance (0.6)) lane = 14;
            ++count;
            if (v.hits.hi < 24.0f && rng.chance (0.25)) continue;
            put (p, lane, s, s % 8 == 0 ? 104 : rng.range (70, 96), 0, nudge);
        }
    }

    // ---- silence: everything stops for a moment, one sound perhaps goes on, and the bar line brings it all back
    static void cutSilence (P& p, Rng& rng)
    {
        const int bars = p.length / 16, bar = bars - 1 - (int) rng.below ((uint32_t) std::max (1, bars / 2));
        const int from = bar * 16 + (rng.chance (0.6) ? rng.range (10, 13) : rng.range (5, 7)), n = rng.range (2, 5);
        const int stays = rng.chance (0.55) ? (int) (rng.chance (0.5) ? 0 : 4) : -1;
        for (int t = 0; t < kLanes; ++t) if (t != stays) for (int s = from; s < std::min (p.length, from + n); ++s) at (p, t, s) = nb::Step();
        if (from > 0) for (int t = 0; t < kLanes; ++t) if (at (p, t, from - 1).roll == 5) at (p, t, from - 1).roll = 0;
    }
    // ---- the end of the sequence leads back to its start
    void turnAround (P& p, const std::string& family, Rng& rng) const
    {
        const int end = p.length, from = end - (rng.chance (0.6) ? 4 : 2);
        switch (rng.below (family == "House" || family == "Techno" ? 3u : 5u))
        {
            case 0: { const int lane = hitsOn (p, 4) > 0 ? 4 : 6; put (p, lane, end - 2, 98, 5, nudgeOf (p, lane)); at (p, lane, end - 1) = nb::Step(); break; }
            case 1: { int lane = -1, most = -1; for (int l = 7; l < 11; ++l) if (hitsOn (p, l) > most) { most = hitsOn (p, l); lane = l; } for (int s = from; s < end; ++s) if (rng.chance (0.75)) put (p, lane, s, 74 + 12 * (s - from)); break; }
            case 2: put (p, 5, end - 2, 100); break;
            case 3: for (int s = from; s < end; ++s) put (p, 2, s, 58 + 14 * (s - from), s == end - 1 ? rng.range (2, 4) : (rng.chance (0.4) ? 2 : 0), nudgeOf (p, 2)); break;
            default: put (p, 0, end - 2, 92); put (p, 0, end - 1, 104); break;
        }
    }
    // ---- whatever happened above, a sequence starts with its kick and has its snares
    static void keepAnchors (P& p, const std::string& family, bool floor4)
    {
        if (! on (p, 0, 0) && ! on (p, 1, 0)) put (p, 0, 0, 108);
        if (floor4)
        {   // four to the floor; and where the pattern it came from has neither snare nor clap, a clap on two and four
            for (int s = 0; s < p.length; s += 4) if (! on (p, 0, s)) put (p, 0, s, 104);
            if (hitsOn (p, 2) + hitsOn (p, 3) == 0) for (int s = 4; s < p.length; s += 8) put (p, 3, s, 96);
        }
        else for (int b = 0; b * 16 < p.length; ++b)
        {
            bool any = false; for (int s = b * 16; s < std::min (p.length, b * 16 + 16); ++s) any = any || (on (p, 2, s) && strong (at (p, 2, s))) || (on (p, 3, s) && strong (at (p, 3, s)));
            if (! any && family != "Flux") put (p, 2, b * 16 + 4, 118, 0, nudgeOf (p, 2));
        }
        bool hats = false; for (int l : { 4, 5, 6 }) hats = hats || hitsOn (p, l) > 0;       // and hats of some kind
        if (! hats) for (int s = 0; s < p.length; s += 2) put (p, 4, s, s % 4 == 0 ? 96 : 72, 0, -2);
    }
    // ---- as busy as the vibe wants: the weakest hits go, or the hats fill up
    void settleHits (P& p, const Vibe& v, Rng& rng) const
    {
        const float bars = (float) p.length / 16.0f;
        auto count = [&] { int n = 0; for (int t = 0; t < kLanes; ++t) n += hitsOn (p, t); return (float) n / bars; };
        for (int guard = 0; guard < 400 && count() > v.hits.hi; ++guard)
        {   // the quietest hat or percussion hit off the beat, and the same one a phrase later
            int lane = -1, step = -1; float low = 1.0e9f;
            for (int t = 4; t < kLanes; ++t)
                for (int s = 0; s < p.length; ++s)
                    if (on (p, t, s)) { const float w = (float) at (p, t, s).vel + (s % 4 == 0 ? 60.0f : s % 2 == 0 ? 25.0f : 0.0f) + 12.0f * rng.unif() + (hitsOn (p, t) < 3 ? 80.0f : 0.0f); if (w < low) { low = w; lane = t; step = s; } }
            if (lane < 0) break;
            at (p, lane, step) = nb::Step();
            if (p.length > 32) at (p, lane, (step + 32) % p.length) = nb::Step();
        }
        for (int guard = 0; guard < 40 && count() < v.hits.lo; ++guard)
        {
            const int lane = hitsOn (p, 4) > 0 || hitsOn (p, 6) == 0 ? 4 : 6, s = (int) rng.below (16);
            for (int q = s; q < p.length; q += 16) if (! on (p, lane, q) && ! on (p, 5, q) && ! (q > 0 && at (p, lane, q - 1).roll == 5)) put (p, lane, q, s % 2 == 0 ? 84 : 52, 0, nudgeOf (p, lane));
        }
    }
    // ---- the hand: no two hits quite as hard, more so the further it goes
    void redraw (P& p, Rng& rng) const
    {
        const float loose = 0.02f + 0.09f * req.far;
        for (int t = 0; t < kLanes; ++t)
        {
            // a lane keeps the shape it was given: the same steps harder, the same steps softer, in every bar
            std::array<float, 16> shape {}; for (auto& x : shape) x = 1.0f + loose * (rng.unif() + rng.unif() - 1.0f);
            for (int s = 0; s < p.length; ++s)
                if (on (p, t, s)) { auto& st = at (p, t, s); st.vel = (uint8_t) std::max (20, std::min (127, (int) std::lround ((float) st.vel * shape[(size_t) (s % 16)] * (1.0f + 0.4f * loose * (rng.unif() - 0.5f))))); }
        }
    }

    // ---- Flux: order in scene A, chaos in scene B, each on lanes of its own so each can have its own settings
    void buildWorlds (Candidate& c, const Recipe& r, Rng& rng)
    {
        const Vibe& v = *r.rhythm;
        const auto* order = parentFrom ("Flux", rng, "Order"); const auto* chaos = parentFrom ("Flux", rng, "Chaos");
        c.parent = order->name;
        riff = false;
        P a = stretched (order->pattern, nb::presetdata::kFluxSteps), b = stretched (chaos->pattern, nb::presetdata::kFluxSteps);
        // order: tight, dry, exact. Its accents keep to their turns of seven beats, on the lanes of order (7 and 9, and a tone)
        std::vector<Line> la, lb;
        for (int l = 7; l < kLanes; ++l) { if (hitsOn (a, l) > 0) la.push_back (lineOf (a, l)); clear (a, l); if (hitsOn (b, l) > 0) lb.push_back (lineOf (b, l)); clear (b, l); }
        const bool tune = riffLanes (c, rng);
        static const int lanesA[] = { 9, 7, 11 }, lanesB[] = { 8, 10, 15 };
        for (size_t i = 0; i < la.size() && i < 3; ++i) for (int s = 0; s < a.length; ++s) if (la[i].steps[(size_t) s].vel > 0) at (a, lanesA[i], s) = la[i].steps[(size_t) s];
        for (size_t i = 0; i < lb.size() && i < 3; ++i) { if (rng.chance (0.4 + 0.5 * req.far)) turnLine (lb[i], rng); for (int s = 0; s < b.length; ++s) if (lb[i].steps[(size_t) s].vel > 0) at (b, lanesB[i], s) = lb[i].steps[(size_t) s]; }
        // chaos plays the second kick, the second snare and the third hat, which carry the drive, the hollow and the drift
        auto move = [] (P& p, int from, int to) { for (int s = 0; s < p.length; ++s) { if (at (p, from, s).vel > at (p, to, s).vel) at (p, to, s) = at (p, from, s); at (p, from, s) = nb::Step(); } };
        move (b, 0, 1); move (b, 2, 3); move (b, 4, 6);
        // the tonal hit, played as an instrument in both: two notes that hold in order, a wandering one in chaos. How hard
        // it is struck opens it, so the hits are drawn from quiet to loud
        if (tune)
        {
            for (int turn = 0; turn < 4; ++turn)
            {
                put (a, 12, turn * 28 + 2 * rng.range (0, 2), rng.range (70, 118));
                put (a, turn % 2 == 0 ? 13 : 14, turn * 28 + 14 + 2 * rng.range (0, 2), rng.range (52, 110));
            }
            for (int k = 0; k < 9; ++k) put (b, 12 + (int) rng.below (3), (int) rng.below ((uint32_t) b.length), rng.range (44, 120), rng.chance (0.2) ? 3 : 0);
        }
        // more goes wrong in chaos the further it may go
        for (int k = 0; k < (int) std::lround (2.0f + 9.0f * req.far); ++k)
        {
            const int lane = lanesB[rng.below (3)], s = (int) rng.below ((uint32_t) b.length);
            if (rng.chance (0.6)) put (b, lane, s, rng.range (50, 118), rng.chance (0.35) ? rng.range (2, 4) : 0, rng.range (-12, 12)); else at (b, lane, s) = nb::Step();
        }
        if (! on (a, 0, 0)) put (a, 0, 0, 108);
        if (! on (b, 1, 0)) put (b, 1, 0, 108);
        // order is the same every time; chaos never quite
        for (auto* p : { &a, &b })
            for (int t = 0; t < kLanes; ++t) for (int s = 0; s < p->length; ++s)
                if (on (*p, t, s)) { auto& st = at (*p, t, s); st.vel = (uint8_t) std::max (24, std::min (127, (int) st.vel + (p == &a ? rng.range (-2, 2) : rng.range (-16, 12)))); }
        settleHits (b, v, rng);
        c.scenes.clear(); c.scenes.push_back (std::move (a)); c.scenes.push_back (std::move (b));
        c.chain = { { 0, 1 }, { 1, 1 } };
    }

    // ---------------------------------------------------------------- the lanes' settings
    static const gen::Scale* scaleNamed (const std::string& n)
    {
        const auto want = text::lower (n);
        for (const auto& s : gen::scales()) if (text::lower (s.name) == want) return &s;
        return nullptr;
    }
    static float noteOf (float hz) noexcept { return 69.0f + 12.0f * lg (hz / 440.0f); }
    // a setting drawn inside its window: near its middle when it may not go far, all of it and a little over when it may
    float draw (const Span& w, int setting, Rng& rng) const
    {
        const float still = neutral (setting);
        if (! w.set) return still;
        const float half = 0.5f * (w.hi - w.lo) * (0.35f + 0.8f * req.far), u = rng.unif (-1.0f, 1.0f);
        const float x = w.mid() + half * u;
        return still + (x - still) * std::min (1.0f, 0.6f + 0.8f * req.far);
    }
    void setLanes (Candidate& c, const Recipe& r, Rng& rng)
    {
        // the key: the note of the tonal sound that is heard most, or of the kick when it has one
        const Vibe& keyVibe = *r.part[PTonal];
        const auto* scale = scaleNamed (keyVibe.key);
        int root = -1; float loudest = 0.0f;
        for (int l = 0; l < kLanes; ++l)
            if (const auto* s = soundOn (c, l); s != nullptr && s->f.pitchHz > 25.0f && s->f.pitchStrength > 0.5f)
            {
                const float w = (l == 0 ? 6.0f : partOf (l) == PTonal ? 2.0f : 1.0f) * s->is[Tonal] * std::sqrt (heard (c, l));
                if (w > loudest) { loudest = w; root = (((int) std::lround (noteOf (s->f.pitchHz))) % 12 + 12) % 12; }
            }
        c.root = scale != nullptr ? root : -1;
        std::array<int, 3> riffNote { 0, 0, 0 };
        if (riff && scale != nullptr && root >= 0)
        {   // three notes of the key: one low, one a few steps up, one higher
            const int up = rng.range (1, 3);
            riffNote = { 0, up, up + rng.range (1, 3) };
        }
        int side = rng.chance (0.5) ? 1 : -1;
        for (int l = 0; l < kLanes; ++l)
        {
            auto& p = c.lanes[(size_t) l]; const int part = partOf (l);
            const Vibe& v = *r.part[(size_t) part];
            for (int k = 0; k < kSettings; ++k) p.v[(size_t) k] = draw (v.lanes[(size_t) part][(size_t) k], k, rng);
            const auto* s = soundOn (c, l);
            // ---- pitch
            if (v.lanes[(size_t) part][Tune].set) p.v[Tune] = std::round (p.v[Tune]);
            if (s != nullptr && s->f.pitchHz > 25.0f && s->f.pitchStrength > 0.45f && s->is[Tonal] > 0.3f)
            {
                const float note = noteOf (s->f.pitchHz);
                if (scale != nullptr && root >= 0)
                {
                    float target = std::round (note + p.v[Tune]);
                    if (riff && l >= 12 && l <= 14)
                    {   // the tune: around where the sound sits, then up the scale
                        int base = (int) std::lround (note + 0.5f * p.v[Tune]);
                        base = gen::quantize (base, root, *scale);
                        target = (float) gen::degreeNote (riffNote[(size_t) (l - 12)], base, root, *scale);
                    }
                    else if (l == 0) { target = (float) gen::quantize ((int) target, root, gen::Scale { "", (uint16_t) ((1u << 0) | (1u << 7)) }); if (std::fabs (target - note) > 4.0f) target = note; }
                    else target = (float) gen::quantize ((int) target, root, *scale);
                    p.v[Tune] = target - note;
                }
                else if (scale == nullptr) p.v[Tune] += rng.chance (0.6) ? 0.5f : rng.unif (-0.35f, 0.35f);        // between the keys, on purpose
            }
            p.v[Tune] = std::max (-24.0f, std::min (24.0f, p.v[Tune]));
            // ---- how long: the window speaks of the sound itself, the setting of the file, which may end in silence
            if (s != nullptr && s->fileSeconds > 0.0f)
            {
                const float wanted = p.v[Decay] * s->f.seconds, share = wanted / s->fileSeconds;
                p.v[Decay] = p.v[Decay] >= 0.97f && s->fileSeconds < 4.0f ? 1.0f : std::min (1.0f, 2.0f * share / (1.0f + share));     // (the fade starts half way)
            }
            // a sound that plays often is kept short enough to leave room for itself
            const float each = heard (c, l) > 0.0f && s != nullptr ? (float) c.scenes.front().length * 15.0f / c.bpm / std::max (1.0f, heard (c, l)) : 9.0f;
            if (s != nullptr && part != PKick && s->fileSeconds * p.v[Decay] > 2.5f * each) p.v[Decay] = std::max (0.25f, 2.5f * each / s->fileSeconds);
            p.v[Decay] = std::max (0.25f, std::min (4.0f, p.v[Decay]));
            p.v[Tone] = std::max (-1.0f, std::min (1.0f, p.v[Tone]));
            for (int k : { Drive, Hollow, Evolve }) p.v[(size_t) k] = clamp01 (p.v[(size_t) k]);
            if (p.v[Hollow] < 0.03f) p.v[Hollow] = 0.0f;
            if (p.v[Drive] < 0.02f) p.v[Drive] = 0.0f;
            p.v[Width] = part == PKick ? std::min (1.0f, p.v[Width]) : std::max (0.0f, std::min (2.0f, p.v[Width]));
            // ---- where it stands: low things in the middle, the rest left and right in turn
            const bool low = s != nullptr && s->is[Low] > 0.65f;
            if (part == PKick || low) p.v[Pan] = 0.0f;
            else if (part == PSnare) p.v[Pan] = (v.lanes[(size_t) part][Pan].set ? p.v[Pan] : 0.0f) * (float) side;
            else if (part == PHat) p.v[Pan] = std::min (0.4f, std::max (p.v[Pan], 0.08f)) * (l == 6 ? -1.0f : 1.0f);
            else { p.v[Pan] = std::max (p.v[Pan], 0.12f) * (float) side; side = -side; }
            p.v[Pan] = std::max (-1.0f, std::min (1.0f, p.v[Pan]));
            if (l == 4 || l == 5) p.choke = 1;                                             // a closed hat stops the open one
            if (v.chokes && (part == PPerc || part == PTonal)) p.choke = part == PPerc ? 2 : 3;
        }
        if (riff) for (int l : { 13, 14 })
        {   // one instrument: the three notes share everything but their pitch
            const float t = c.lanes[(size_t) l].v[Tune]; c.lanes[(size_t) l].v = c.lanes[12].v; c.lanes[(size_t) l].v[Tune] = t; c.lanes[(size_t) l].choke = c.lanes[12].choke;
        }
        if (c.scenes.size() > 1)
        {   // chaos has settings of its own: driven, hollow, drifting; order is left tight and dry
            for (int l : { 1, 3, 6, 8, 10, 15 })
            {
                auto& p = c.lanes[(size_t) l];
                p.v[Drive] = clamp01 (std::max (p.v[Drive], rng.unif (0.2f, 0.45f + 0.25f * req.far))); if (l != 1) p.v[Hollow] = std::max (p.v[Hollow], rng.unif (0.2f, 0.5f));
                if (l != 1) c.routes.push_back ({ "random", "pad/" + std::to_string (l) + "/tune", rng.unif (0.05f, 0.1f + 0.2f * req.far) });
            }
            for (int l : { 7, 9, 11 }) { auto& p = c.lanes[(size_t) l]; p.v[Decay] = std::max (0.25f, 0.6f * p.v[Decay]); p.v[Hollow] = 0.0f; p.v[Drive] = std::min (0.15f, p.v[Drive]); }
        }
        riff = false;
    }

    // ---------------------------------------------------------------- the effects
    // The lanes an effect can go on: heard, and of the part or the kind it names.
    std::vector<int> lanesFor (const Candidate& c, const std::string& where) const
    {
        std::vector<int> out;
        const int part = partNamed (where), quality = qualityNamed (where);
        for (int l = 0; l < kLanes; ++l) if (heard (c, l) > 0.0f && (quality >= 0 ? l >= 2 : part < 0 || partOf (l) == part)) out.push_back (l);
        if (quality >= 0)
        {   // those that have most of it first, and only if they have some
            auto of = [&] (int l) { const auto* s = soundOn (c, l); return s != nullptr ? s->is[(size_t) quality] : 0.25f; };
            std::stable_sort (out.begin(), out.end(), [&] (int a, int b) { return of (a) > of (b); });
            while (! out.empty() && of (out.back()) < 0.3f) out.pop_back();
            if (out.size() > 3) out.resize (3);
        }
        return out;
    }
    std::map<std::string, float> settings (const Spans& s, Rng& rng) const
    {
        std::map<std::string, float> v;
        for (const auto& [k, w] : s) { const float half = 0.5f * (w.hi - w.lo) * (0.5f + 0.5f * req.far); v[k] = w.mid() + half * rng.unif (-1.0f, 1.0f); }
        return v;
    }
    void wire (Candidate& c, const Recipe& r, Rng& rng)
    {
        std::array<int, kLanes> load {};               // no lane carries everything
        int accents = 0;
        for (const auto* vibe : r.all)
            for (const auto& e : vibe->effects)
            {
                // with two vibes, each brings about two thirds of its effects
                double chance = e.chance * (r.all.size() == 2 ? 0.65 : 1.0) * std::exp (0.5 * taste.effect (c.vibe, e.what));
                chance *= 0.7 + 0.5 * req.far;
                if (e.chance >= 0.99f && r.all.size() == 1) chance = 1.0;
                if (! rng.chance (chance)) continue;
                auto lanes = lanesFor (c, e.on);
                if (lanes.empty()) continue;
                const auto set = settings (e.v, rng);
                auto val = [&] (const char* k, float otherwise) { const auto f = set.find (k); return f == set.end() ? otherwise : f->second; };
                if (e.reach != EffectRule::Each)
                {   // one lane: a light one if there is a choice
                    std::vector<int> best; int least = 99;
                    for (int l : lanes) { if (load[(size_t) l] < least) { least = load[(size_t) l]; best.clear(); } if (load[(size_t) l] == least) best.push_back (l); }
                    lanes = { best[(size_t) rng.below ((uint32_t) std::max<size_t> (1, qualityNamed (e.on) >= 0 ? 1 : best.size()))] };
                }
                for (int l : lanes)
                {
                    auto& p = c.lanes[(size_t) l];
                    static const char* algos[] = { "", "ring", "comb", "crush", "filter", "fold" };
                    int algo = 0; for (int k = 1; k < 6; ++k) if (e.what == algos[k]) algo = k;
                    if (algo > 0) { p.algo = algo; p.algoAmount = clamp01 (val ("amount", 0.5f)); p.algoMix = clamp01 (val ("mix", 0.5f)); }
                    else if (e.what == "bands") { p.bands = clamp01 (val ("send", 0.4f)); c.bandsLength = clamp01 (val ("length", 0.05f)); c.bandsClimb = (int) std::lround (val ("climb", 0.0f)); }
                    else if (e.what == "place") p.place = std::max (0, std::min (7, (int) std::lround (val ("place", 1.0f))));
                    else if (e.what == "space") p.space = clamp01 (val ("amount", 0.6f));
                    else if (e.what == "drift") c.routes.push_back ({ "random", "pad/" + std::to_string (l) + "/tune", val ("depth", 0.2f) });
                    else if (e.what == "swell")
                    {   // struck softly it stays closed, struck hard it opens: the sound itself is set darker, and the hit adds
                        for (int k = 0; k < kLanes; ++k)
                            if (k == l || (p.sound >= 0 && c.lanes[(size_t) k].sound == p.sound))
                            {
                                c.lanes[(size_t) k].v[Tone] = std::min (c.lanes[(size_t) k].v[Tone], -0.45f);
                                c.routes.push_back ({ "velocity", "pad/" + std::to_string (k) + "/tone", val ("depth", 0.9f) });
                            }
                    }
                    else
                    {
                        EffectPick k; k.what = e.what; k.lane = l; k.v = set; k.seed = 1u + rng.below (100000);
                        if (e.reach == EffectRule::Accent)
                        {
                            if (accents >= 4) continue;
                            const auto hit = accentOf (c, l, rng);
                            if (hit.second < 0) continue;
                            k.scene = hit.first; k.step = hit.second; ++accents;
                        }
                        c.effects.push_back (k);
                    }
                    ++load[(size_t) l];
                }
            }
        for (const auto* vibe : r.all)
            for (const auto& rule : vibe->chains)
            {
                if (c.chains.size() >= 3) break;
                double chance = rule.chance * (r.all.size() == 2 ? 0.65 : 1.0) * (0.75 + 0.4 * req.far);
                if (! rule.effects.empty()) chance *= std::exp (0.5 * taste.effect (c.vibe, rule.effects.front().id));
                if (! rng.chance (chance)) continue;
                ChainPick k; k.levelDb = mix (rule.level.lo, rule.level.hi, rng.unif());
                for (const auto& e : rule.effects) k.effects.push_back ({ e.id, settings (e.v, rng) });
                c.chains.push_back (k);
            }
    }
    // the hit to put an effect on: one of a lane's three hardest, away from the bar's first step where there is a choice
    std::pair<int, int> accentOf (const Candidate& c, int lane, Rng& rng) const
    {
        std::vector<std::pair<float, std::pair<int, int>>> hits;
        for (int sc = 0; sc < (int) c.scenes.size(); ++sc)
        {
            const auto& p = c.scenes[(size_t) sc];
            for (int s = 0; s < p.length; ++s)
                if (on (p, lane, s))
                {
                    bool taken = false; for (const auto& e : c.effects) taken = taken || (e.lane == lane && e.scene == sc && e.step == s);
                    if (! taken) hits.push_back ({ (float) p.steps[(size_t) lane][(size_t) s].vel - (s % 16 == 0 ? 25.0f : 0.0f) + 14.0f * rng.unif() + (s >= p.length / 2 ? 6.0f : 0.0f), { sc, s } });
                }
        }
        if (hits.empty()) return { 0, -1 };
        std::sort (hits.begin(), hits.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });
        return hits[(size_t) rng.below ((uint32_t) std::min<size_t> (3, hits.size()))].second;
    }

    // ---------------------------------------------------------------- the levels
    // Every sound is first brought level with NeoBeat's own (matchGainDb), then set where its part usually sits under the
    // kick, a lane at a time; last, the whole is moved so that no candidate is louder than another.
    // how much louder or quieter a lane's settings make its sound, in dB: a shorter decay takes from its tail, tone tilts
    // its spectrum around 900 Hz, drive fills it out
    static float changeOf (const Sound& s, const LanePick& p) noexcept
    {
        float db = 0.0f;
        if (p.v[Decay] < 1.0f)
        {   // the file fades from half of what is left to its end; the sound itself falls 20 dB in decayMs
            const float heardFor = 0.75f * p.v[Decay] * s.fileSeconds, fall = std::max (0.004f, 0.001f * s.f.decayMs);
            db += 10.0f * std::log10 (std::max (0.05f, 1.0f - std::pow (10.0f, -2.0f * heardFor / fall)));
        }
        if (std::fabs (p.v[Tone]) > 0.02f)
        {
            float before = 1.0e-9f, after = 1.0e-9f;
            for (int b = 0; b < nbk::kBands; ++b)
            {
                const float hz = 40.0f * std::pow (400.0f, ((float) b + 0.5f) / (float) nbk::kBands), up = 1.0f / (1.0f + (900.0f / hz) * (900.0f / hz));
                const float ear = hz > 1500.0f ? 2.5f : hz < 60.0f ? 0.5f : 1.0f;                        // roughly the loudness curve
                const float g = std::pow (10.0f, 0.9f * p.v[Tone] * (2.0f * up - 1.0f));
                before += ear * s.f.bands[(size_t) b]; after += ear * g * s.f.bands[(size_t) b];
            }
            db += 10.0f * std::log10 (after / before);
        }
        const float drive = 1.0f + 15.0f * p.v[Drive] * p.v[Drive];
        return db + 0.5f * 8.0f * std::log10 (drive);
    }
    // where a lane sits in the mix, in dB under the kick; one that plays all the time a little lower than one that speaks twice
    static float seat (const Candidate& c, int l) noexcept
    {
        static const float under[kLanes] = { 0.0f, -2.0f, -1.5f, -4.5f, -9.0f, -9.5f, -11.0f, -8.0f, -6.0f, -8.5f, -9.0f, -7.5f, -9.0f, -9.0f, -10.0f, -10.0f };
        const float bars = (float) c.scenes.front().length / 16.0f, often = heard (c, l) / bars / (float) c.scenes.size();
        return under[l] - (partOf (l) >= PPerc ? std::min (3.5f, 0.55f * std::max (0.0f, often - 3.0f)) : 0.0f);
    }
    void levels (Candidate& c) const
    {
        for (int l = 0; l < kLanes; ++l) { const auto* s = soundOn (c, l); c.lanes[(size_t) l].levelDb = (s != nullptr ? s->gainDb : 0.0f) + seat (c, l); }
        // how loud that comes out, the way loudness is measured: stretches of 400 ms, the quiet ones left out (BS.1770)
        std::vector<double> loud;
        for (const auto& pat : c.scenes)
        {
            std::vector<double> each ((size_t) pat.length, 0.0);
            for (int l = 0; l < kLanes; ++l)
            {
                const auto& p = c.lanes[(size_t) l]; const auto* s = soundOn (c, l);
                const double at = std::pow (10.0, ((s != nullptr ? (double) s->lufs + (double) changeOf (*s, p) : -15.0) + (double) p.levelDb) / 10.0);
                for (int k = 0; k < pat.length; ++k)
                    if (const auto& st = pat.steps[(size_t) l][(size_t) k]; st.vel > 0)
                    {
                        const double g = std::pow ((double) st.vel / 127.0, 1.2), n = st.roll == 5 ? 3 : st.roll >= 2 ? st.roll : 1;
                        each[(size_t) k] += n * g * g * at;
                    }
            }
            const int w = std::max (1, (int) std::lround (0.4 * (double) c.bpm / 15.0));
            for (int k = 0; k < pat.length; ++k) { double e = 0.0; for (int q = 0; q < w; ++q) e += each[(size_t) ((k + q) % pat.length)]; loud.push_back (e); }
        }
        auto mean = [&] (double over) { double e = 0.0; int n = 0; for (double x : loud) if (x > over) { e += x; ++n; } return n > 0 ? e / n : 0.0; };
        const double power = mean (0.1 * mean (0.0));
        const double is = power > 0.0 ? 10.0 * std::log10 (power) : kLoudness;
        const float by = (float) std::max (-14.0, std::min (14.0, kLoudness - is));
        for (auto& p : c.lanes) p.levelDb = std::max (-30.0f, std::min (24.0f, p.levelDb + by));
    }
    // What the lanes add up to before the sound chain. Measured through the whole plugin, it brings a candidate to about
    // -24 LUFS, a little over NeoBeat's own patterns (-25.5), whose peaks are 6 dB higher.
    static constexpr double kLoudness = -11.0;

    // ---------------------------------------------------------------- the levers: the vibe's, then NeoBeat's usual ones
    static void makeLevers (Candidate& c, const Recipe& r)
    {
        c.levers.clear();
        auto lanes = [] (const std::string& who) { std::vector<int> v; for (int l = 0; l < kLanes; ++l) if (who == partName (partOf (l))) v.push_back (l); return v; };
        for (const auto* v : r.all)
            for (const auto& rule : v->levers)
            {
                bool there = false; for (const auto& l : c.levers) there = there || l.name == rule.name;
                if (there || c.levers.size() >= 6) continue;
                LeverPick l; l.name = rule.name;
                for (const auto& [t, depth] : rule.targets)
                {
                    const auto slash = t.find ('/');
                    if (slash == std::string::npos) { if (t == "scene" ? c.scenes.size() > 1 : true) l.targets.push_back ({ t, depth }); continue; }
                    const auto who = t.substr (0, slash), what = t.substr (slash + 1);
                    if (who == "all") { l.targets.push_back ({ "pad/*/" + what, depth }); continue; }
                    for (int lane : lanes (who)) l.targets.push_back ({ "pad/" + std::to_string (lane) + "/" + what, depth });
                }
                if (! l.targets.empty()) c.levers.push_back (l);
            }
        static const std::vector<LeverPick> usual { { "Tone", { { "pad/*/tone", 0.5f } } }, { "Decay", { { "pad/*/decay", 0.5f } } }, { "Drive", { { "pad/*/drive", 0.5f } } }, { "Swing", { { "swing", 0.5f } } },
                                                    { "Space", { { "pad/*/space", 1.0f } } }, { "Tune", { { "pad/*/tune", 0.25f } } }, { "Hollow", { { "pad/*/hollow", 0.5f } } }, { "Jack", { { "jack", 0.5f } } } };
        for (const auto& u : usual)
        {
            bool there = false; for (const auto& l : c.levers) there = there || l.name == u.name;
            if (! there && c.levers.size() < 8) c.levers.push_back (u);
        }
    }

    // ---------------------------------------------------------------- the score
    std::array<float, kGenes> genes (const Candidate& c) const
    {
        const auto k = look (c.scenes.front());
        float bright = 0, brief = 0, tune = 0, drive = 0, hollow = 0, w = 0;
        for (int l = 0; l < kLanes; ++l)
        {
            const float h = std::sqrt (heard (c, l)); if (h <= 0.0f) continue;
            const auto* s = soundOn (c, l); const auto& p = c.lanes[(size_t) l];
            bright += h * (s != nullptr ? s->is[Bright] : 0.5f); brief += h * (s != nullptr ? s->is[Short] : 0.5f);
            tune += h * p.v[Tune] / 12.0f; drive += h * p.v[Drive]; hollow += h * p.v[Hollow]; w += h;
        }
        w = std::max (1.0e-6f, w);
        return { c.bpm / 100.0f, 2.0f * c.swing, k.hits / 30.0f, k.kicks / 6.0f, k.percs / 12.0f, k.offbeat, bright / w, brief / w, tune / w, drive / w, hollow / w, (float) (c.effects.size() + c.chains.size()) / 6.0f };
    }
    void score (Candidate& c, const Recipe& r) const
    {
        auto& card = c.card;
        const auto& p = c.scenes.front();
        const Look k = look (p);
        // ---- a kick, a snare (or a clap) and a hat, each with a sound that can be one
        auto anchor = [&] (std::initializer_list<int> lanes)
        {
            float best = 0.0f;
            for (int l : lanes) if (heard (c, l) > 0.0f) { const auto* s = soundOn (c, l); best = std::max (best, s != nullptr ? std::min (1.0f, 0.35f + fits (*s, l)) : 0.85f); }
            return best;
        };
        card.parts = anchor ({ 0, 1 }) * anchor ({ 2, 3 }) * anchor ({ 4, 5, 6 });
        // ---- two sounds alike on the same step hide each other
        float hidden = 0.0f, pairs = 0.0f;
        for (int a = 0; a < kLanes; ++a)
            for (int b = a + 1; b < kLanes; ++b)
            {
                const auto *x = soundOn (c, a), *y = soundOn (c, b);
                if (x == nullptr || y == nullptr) continue;
                int both = 0; for (int s = 0; s < p.length; ++s) both += p.steps[(size_t) a][(size_t) s].vel > 60 && p.steps[(size_t) b][(size_t) s].vel > 60 ? 1 : 0;
                if (both == 0) continue;
                hidden += (float) both * alike (*x, c.lanes[(size_t) a].v[Tune], *y, c.lanes[(size_t) b].v[Tune]); pairs += (float) both;
            }
        card.clash = pairs > 0.0f ? clamp01 (1.25f - 1.6f * hidden / pairs) : 1.0f;
        // ---- as busy as the vibe wants
        const Vibe& v = *r.rhythm;
        const float over = std::max (0.0f, std::max (v.hits.lo - k.hits, k.hits - v.hits.hi));
        card.busy = std::exp (-0.5f * (over / 5.0f) * (over / 5.0f));
        // ---- sounds that suit the vibe, good ones, and each part of the spectrum with something in it
        float suit = 0, good = 0, w = 0; std::array<float, 3> band {};
        for (int l = 0; l < kLanes; ++l)
        {
            const float h = std::sqrt (heard (c, l)); if (h <= 0.0f) continue;
            const auto* s = soundOn (c, l);
            suit += h * (s != nullptr ? suits (*r.part[(size_t) partOf (l)], partOf (l), s->is) : -0.1f);
            good += h * (s != nullptr ? s->quality * (0.5f + s->like[(size_t) l]) : 0.7f); w += h;
            if (s != nullptr) { band[0] += h * s->f.low; band[1] += h * s->f.mid; band[2] += h * s->f.high; } else { band[0] += 0.2f * h; band[1] += 0.5f * h; band[2] += 0.3f * h; }
        }
        w = std::max (1.0e-6f, w);
        card.suits = clamp01 (0.55f + 0.6f * suit / w);
        card.quality = clamp01 (0.15f + good / w);
        const float all = band[0] + band[1] + band[2] + 1.0e-6f;
        card.balance = clamp01 (0.4f + 2.2f * std::min (band[0] / all, 0.12f) + 1.2f * std::min (band[1] / all, 0.2f) + 1.2f * std::min (band[2] / all, 0.15f));
        // ---- a groove that moves like its family, and does not say the same bar over and over
        const float drift = k.same > 0.93f ? 0.82f : k.same < 0.25f ? 0.75f : 1.0f;
        card.groove = (0.35f + 0.65f * Bank::get().alike (c.family, k)) * drift * (0.7f + 0.3f * k.down) * (0.6f + 0.4f * k.back);
        // ---- what you rated before
        card.yours = taste.guess (c.vibe, c.family, genes (c));
        auto pw = [] (float x, float e) { return std::pow (std::max (0.02f, x), e); };
        c.score = pw (card.parts, 0.9f) * pw (card.clash, 0.6f) * pw (card.busy, 0.6f) * pw (card.suits, 0.9f) * pw (card.quality, 0.8f) * pw (card.groove, 0.8f) * pw (card.balance, 0.4f) * pw (0.35f + 1.3f * card.yours, 0.9f);
    }
    // how much two sounds share: their spectra, each moved by its lane's pitch, 0..1
    static float alike (const Sound& a, float ta, const Sound& b, float tb) noexcept
    {
        const float per = 12.0f * lg (16000.0f / 40.0f) / (float) nbk::kBands;       // semitones a band is wide
        const float by = (tb - ta) / per; const int k0 = (int) std::floor (by); const float fr = by - (float) k0;
        auto of = [&] (int i) { auto g = [&] (int j) { return j >= 0 && j < nbk::kBands ? b.f.bands[(size_t) j] : 0.0f; }; return (1.0f - fr) * g (i - k0) + fr * g (i - k0 - 1); };
        float ab = 0, aa = 0, bb = 0;
        for (int i = 0; i < nbk::kBands; ++i) { const float x = a.f.bands[(size_t) i], y = of (i); ab += x * y; aa += x * x; bb += y * y; }
        return aa > 0.0f && bb > 0.0f ? ab / std::sqrt (aa * bb) : 0.0f;
    }

    // ---------------------------------------------------------------- one like another
    Candidate relative (const Candidate& of, uint64_t seed)
    {
        Rng rng (seed);
        Candidate c = of; c.seed = seed; c.best = false; c.stars = 0;
        Recipe r = recipeNamed (of, rng);
        const float far = req.far;
        // some sounds swapped for ones like them; a tune's three lanes go together
        const bool tune = c.lanes[12].sound >= 0 && c.lanes[12].sound == c.lanes[13].sound && c.lanes[13].sound == c.lanes[14].sound;
        int swaps = 0;
        for (int l = 0; l < kLanes; ++l)
        {
            const int now = c.lanes[(size_t) l].sound;
            if (now < 0 || (tune && (l == 13 || l == 14)) || ! rng.chance (heard (c, l) > 0.0f ? 0.3 : 0.15)) continue;
            int pick = -1; float best = 0.0f;
            for (int i : usable)
            {
                bool there = i == now; for (const auto& o : c.lanes) there = there || o.sound == i;
                if (there || (sounds[(size_t) i].cut && ! r.part[(size_t) partOf (l)]->cuts)) continue;
                const float d = nbk::distance (sounds[(size_t) i].x, sounds[(size_t) now].x);
                const float w = std::exp (-(d * d) / (2.0f * 0.22f * 0.22f)) * (0.2f + fits (sounds[(size_t) i], l)) * (0.3f + 0.7f * sounds[(size_t) i].quality) * (0.4f + 0.6f * rng.unif());
                if (w > best) { best = w; pick = i; }
            }
            if (pick < 0) continue;
            c.lanes[(size_t) l].sound = pick; if (tune && l == 12) c.lanes[13].sound = c.lanes[14].sound = pick;
            // a tuned lane keeps the note it was on
            const auto &a = sounds[(size_t) now], &b = sounds[(size_t) pick];
            if (a.f.pitchStrength > 0.45f && b.f.pitchStrength > 0.45f && a.f.pitchHz > 25.0f && b.f.pitchHz > 25.0f && a.is[Tonal] > 0.3f && b.is[Tonal] > 0.3f)
                for (int q : { l, tune && l == 12 ? 13 : l, tune && l == 12 ? 14 : l }) { float t = c.lanes[(size_t) q].v[Tune] + noteOf (a.f.pitchHz) - noteOf (b.f.pitchHz); while (t > 14.0f) t -= 12.0f; while (t < -14.0f) t += 12.0f; c.lanes[(size_t) q].v[Tune] = t; if (q == l && ! (tune && l == 12)) break; }
            ++swaps;
        }
        // a few hits moved
        auto& p = c.scenes.back();
        const bool floor4 = c.family == "House" || c.family == "Techno";
        if (c.scenes.size() == 1)
        {
            moveKicks (p, 1 + (int) rng.below (2 + (uint32_t) (3.0f * far)), floor4, *r.rhythm, rng);
            if (rng.chance (0.5)) addGhosts (p, *r.rhythm, rng);
            for (int l = 7; l < kLanes; ++l)
                if (hitsOn (p, l) > 2 && ! (tune && l >= 12 && l <= 14) && rng.chance (0.35)) { Line line = lineOf (p, l); turnLine (line, rng); for (int s = 0; s < p.length; ++s) at (p, l, s) = line.steps[(size_t) s]; }
            if (rng.chance (0.4)) dressHats (p, *r.rhythm, rng);
            keepAnchors (p, c.family, floor4); settleHits (p, *r.rhythm, rng);
        }
        else for (int k = 0; k < 6; ++k) { static const int lanes[] = { 8, 10, 15 }; const int l = lanes[rng.below (3)], s = (int) rng.below ((uint32_t) p.length); if (rng.chance (0.6)) put (p, l, s, rng.range (50, 118), rng.chance (0.3) ? rng.range (2, 4) : 0); else at (p, l, s) = nb::Step(); }
        // an effect that sat on a hit that has gone moves to another
        for (auto& e : c.effects) if (e.step >= 0 && ! on (c.scenes[(size_t) e.scene], e.lane, e.step)) { const auto hit = accentOf (c, e.lane, rng); e.scene = hit.first; e.step = hit.second; }
        c.effects.erase (std::remove_if (c.effects.begin(), c.effects.end(), [&] (const EffectPick& e) { return (e.step < 0 && heard (c, e.lane) <= 0.0f) || (e.step >= 0 && ! on (c.scenes[(size_t) e.scene], e.lane, e.step)); }), c.effects.end());
        // the settings, a little to one side
        for (int l = 0; l < kLanes; ++l)
        {
            auto& s = c.lanes[(size_t) l].v;
            s[Decay] = std::max (0.25f, std::min (4.0f, s[Decay] * rng.unif (0.85f, 1.18f)));
            s[Tone] = std::max (-1.0f, std::min (1.0f, s[Tone] + rng.unif (-0.12f, 0.12f)));
            if (s[Drive] > 0.0f) s[Drive] = clamp01 (s[Drive] + rng.unif (-0.08f, 0.08f));
            if (s[Hollow] > 0.0f) s[Hollow] = clamp01 (s[Hollow] + rng.unif (-0.08f, 0.08f));
            const auto* snd = soundOn (c, l);
            if (snd != nullptr && snd->is[Tonal] < 0.3f && partOf (l) != PKick && rng.chance (0.3)) s[Tune] = std::max (-24.0f, std::min (24.0f, s[Tune] + (float) rng.range (-2, 2)));
        }
        if (tune) for (int l : { 13, 14 }) { const float t = c.lanes[(size_t) l].v[Tune]; c.lanes[(size_t) l].v = c.lanes[12].v; c.lanes[(size_t) l].v[Tune] = t; }
        for (auto& ch : c.chains) ch.levelDb += rng.unif (-2.0f, 2.0f);
        if (req.bpm <= 0.0f) c.bpm = std::max (60.0f, std::min (200.0f, c.bpm + (float) rng.range (-2, 2)));
        c.swing = std::max (0.5f, std::min (0.75f, c.swing + rng.unif (-0.01f, 0.01f)));
        levels (c);
        score (c, r);
        (void) swaps;
        return c;
    }
    // the vibes a candidate was made with, found again by name
    Recipe recipeNamed (const Candidate& c, Rng& rng) const
    {
        Recipe r; r.name = c.vibe;
        std::vector<const Vibe*> v;
        auto look2 = [&] (const std::vector<Vibe>& from) { for (const auto& x : from) if ((c.vibe == x.name || c.vibe.rfind (x.name + " + ", 0) == 0 || (c.vibe.size() > x.name.size() + 3 && c.vibe.compare (c.vibe.size() - x.name.size() - 3, x.name.size() + 3, " + " + x.name) == 0)) && v.size() < 2 && std::find (v.begin(), v.end(), &x) == v.end()) v.push_back (&x); };
        look2 (req.vibes); if (v.empty()) look2 (req.every); if (v.empty()) look2 (builtInVibes());
        if (v.empty()) v.push_back (&builtInVibes().front());
        r.all = v;
        for (auto& p : r.part) p = v.size() == 2 && rng.chance (0.5) ? v[1] : v[0];
        // the rhythm is the one whose families hold this one's
        r.rhythm = v[0]; for (const auto* x : v) for (const auto& f : x->families) if (f.first == c.family) { r.rhythm = x; }
        return r;
    }

    std::vector<int> usable;
    std::vector<int> used, usedAt;               // how often each sound was heard so far, and where
    std::map<std::string, int> parents;
    mutable bool riff = false;                   // the candidate being made has a tune on lanes 13 to 15
};
} // namespace nsd
