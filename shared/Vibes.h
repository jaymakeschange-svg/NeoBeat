// Shared by NeoBeat (and ready for Batchcut) — the vibes of Preset Design: what each one looks for in a folder of
// sounds, how it plays them, and what it sends them through. Framework-free.
//
// A vibe is a short text, one statement a line, so it can be changed in any editor without building NeoBeat again:
// the plugin reads a file with the vibe's name from its Vibes folder first, and falls back to the text below.
//
//   name, about      what it is called, and one line on what it does
//   tempo            slowest, fastest, and the one it suggests, in BPM
//   swing            in percent: 50 is straight, 66 a triplet feel
//   patterns         the families of patterns it starts from, each with a weight
//   bars             how long a sequence is; hits: how many hits a bar, every lane together
//   ghosts, rolls, silence, turns, riff     0..1, how often: quiet snares, rolls, gaps, a fill at the end, a small tune
//   likes [part]     what it looks for in a sound (see Quality), for the whole kit or one part of it
//   kick, snare, clap, hat, perc, tonal, fx, all     each part's settings, from .. to
//   effect           what, on which sound, and its settings; chain: reverbs and delays over the whole sequence
//   lever            a name, and what it moves
#pragma once

#include "PlainText.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace nsd
{
// ------------------------------------------------------------------ the words a vibe is written in
// The parts of a kit. A part is one or more of the sequencer's lanes.
enum Part : int { PKick, PSnare, PClap, PHat, PPerc, PTonal, PFx, kParts };
inline const char* partName (int p)
{
    static const char* n[] = { "kick", "snare", "clap", "hat", "perc", "tonal", "fx" };
    return n[p < 0 || p >= kParts ? 0 : p];
}
inline int partOf (int lane) noexcept
{
    static const int p[16] = { PKick, PKick, PSnare, PClap, PHat, PHat, PHat, PPerc, PPerc, PPerc, PPerc, PTonal, PTonal, PTonal, PTonal, PFx };
    return p[lane < 0 || lane > 15 ? 0 : lane];
}

// What a sound is like, 0 (not at all) to 1 (very).
enum Quality : int { Bright, Low, Short, Long, Sharp, Soft, Tonal, Ringing, Noisy, Falling, Odd, kQualities };
inline const char* qualityName (int q)
{
    static const char* n[] = { "bright", "low", "short", "long", "sharp", "soft", "tonal", "ringing", "noisy", "falling", "odd" };
    return n[q < 0 || q >= kQualities ? 0 : q];
}
using Qualities = std::array<float, kQualities>;

// The settings of a lane a vibe can speak of.
enum Setting : int { Tune, Decay, Tone, Drive, Hollow, Evolve, Width, Pan, kSettings };
inline const char* settingName (int s)
{
    static const char* n[] = { "tune", "decay", "tone", "drive", "hollow", "evolve", "width", "pan" };
    return n[s < 0 || s >= kSettings ? 0 : s];
}
// where each one leaves a sound as it is
inline float neutral (int s) noexcept { static const float n[] = { 0, 1, 0, 0, 0, 0.4f, 1, 0 }; return n[s < 0 || s >= kSettings ? 0 : s]; }

struct Span
{
    float lo = 0.0f, hi = 0.0f; bool set = false;
    float mid() const noexcept { return 0.5f * (lo + hi); }
};
using Spans = std::map<std::string, Span>;

struct EffectRule
{
    std::string what;                 // bounce, friction, ring, comb, crush, filter, fold, bands, place, space, drift, or one of the Matrixxxer's effects
    enum Reach { Each, One, Accent } reach = Each;     // every hit of each lane, every hit of one lane, or the strongest hits of one lane
    std::string on = "all";           // a part, a quality ("ringing": the lane that rings most), or "all"
    float chance = 1.0f;
    Spans v;                          // its settings
};
struct ChainEffect { std::string id; Spans v; };
struct ChainRule { std::vector<ChainEffect> effects; Span level; float chance = 1.0f; };
struct LeverRule { std::string name; std::vector<std::pair<std::string, float>> targets; };

struct Vibe
{
    std::string id, name, about;
    Span tempo, swing, hits;
    float suggests = 120.0f;
    int bars = 2;
    std::vector<std::pair<std::string, float>> families;
    float ghosts = 0.3f, rolls = 0.3f, silence = 0.0f, turns = 0.5f, riff = 0.0f, odds = 0.0f;   // odds: lines that count threes, fives and sevens
    std::string key = "Minor pentatonic";       // the scale its tonal sounds are tuned to; "none": left where they fall
    std::array<std::array<float, kQualities>, kParts> likes {};
    std::array<std::array<Span, kSettings>, kParts> lanes {};
    std::vector<EffectRule> effects;
    std::vector<ChainRule> chains;
    std::vector<LeverRule> levers;
    int own = 0;                      // which of NeoBeat's kits fills in what the folder lacks
    bool worlds = false;              // two worlds: order in scene A, chaos in scene B (Flux)
    bool cuts = false;                // long recordings are cut into hits (City)
    bool chokes = false;              // the percussion cuts itself off (Latex)
    bool stacked = false;             // two claps together (Neojaque)
    bool ratchets = false;            // one lane that plays rolls and nothing else (Splinter)
    bool jackKey = false;             // IDM Jack is held by a key (Splinter)
    float city = 0.0f;                // how often one of NeoBeat's city sounds joins (City)
    float widest = 0.0f;              // how much it wants the sounds of a kit to differ (Eclectic)
};

// ------------------------------------------------------------------ reading one
namespace text
{
inline std::string trim (const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char) s[a] <= ' ') ++a;
    while (b > a && (unsigned char) s[b - 1] <= ' ') --b;
    return s.substr (a, b - a);
}
inline std::string lower (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }
inline std::vector<std::string> split (const std::string& s, char at)
{   // on `at`, but not inside brackets
    std::vector<std::string> out; std::string cur; int deep = 0;
    for (char c : s)
    {
        if (c == '(') ++deep;
        if (c == ')') deep = std::max (0, deep - 1);
        if (c == at && deep == 0) { out.push_back (trim (cur)); cur.clear(); } else cur += c;
    }
    out.push_back (trim (cur));
    return out;
}
inline std::vector<std::string> words (const std::string& s)
{
    std::vector<std::string> out; std::string cur;
    for (char c : s) { if ((unsigned char) c <= ' ') { if (! cur.empty()) out.push_back (cur); cur.clear(); } else cur += c; }
    if (! cur.empty()) out.push_back (cur);
    return out;
}
// a number, or a note value written as a fraction of a bar ("3/16")
inline bool number (const std::string& s, float& v)
{
    const char* e = nullptr;
    const float a = (float) nsr::plainNumber (s.c_str(), &e);
    if (e == s.c_str() || ! std::isfinite (a)) return false;
    if (*e == '/') { const char* e2 = nullptr; const float b = (float) nsr::plainNumber (e + 1, &e2); if (e2 == e + 1 || b == 0.0f || ! std::isfinite (b)) return false; v = a / b; return *e2 == 0; }
    v = a; return *e == 0;
}
// "tune 0 3" -> the name, and from .. to (one number: both)
inline bool span (const std::string& s, std::string& name, Span& out)
{
    const auto w = words (s);
    if (w.size() < 2) return false;
    float a = 0, b = 0;
    size_t first = w.size();
    for (size_t i = 1; i < w.size(); ++i) { float x; if (number (w[i], x)) { first = i; break; } }
    if (first >= w.size() || ! number (w[first], a)) return false;
    b = a;
    if (first + 1 < w.size() && ! number (w[first + 1], b)) return false;
    name.clear(); for (size_t i = 0; i < first; ++i) name += (i ? " " : "") + lower (w[i]);
    out.lo = std::min (a, b); out.hi = std::max (a, b); out.set = true;
    return true;
}
}

inline int partNamed (const std::string& s) { for (int i = 0; i < kParts; ++i) if (s == partName (i)) return i; return -1; }
inline int qualityNamed (const std::string& s) { for (int i = 0; i < kQualities; ++i) if (s == qualityName (i)) return i; return -1; }
inline int settingNamed (const std::string& s) { for (int i = 0; i < kSettings; ++i) if (s == settingName (i)) return i; return -1; }

// Reads a vibe's text. A line it cannot read is skipped and named in `trouble`, so a slip while editing a file costs
// that line and nothing else. False when it is not a vibe at all (no name, or no patterns).
inline bool readVibe (const std::string& source, Vibe& v, std::string& trouble)
{
    using namespace text;
    v = Vibe();
    trouble.clear();
    size_t at = 0; int lineNo = 0;
    auto bad = [&] (const std::string& l) { if (trouble.size() < 400) trouble += (trouble.empty() ? "line " : ", line ") + std::to_string (lineNo) + " (" + l + ")"; };
    while (at <= source.size())
    {
        const size_t end = source.find ('\n', at);
        std::string line = source.substr (at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? source.size() + 1 : end + 1;
        ++lineNo;
        if (const auto h = line.find ('#'); h != std::string::npos) line = line.substr (0, h);
        line = trim (line);
        if (line.empty()) continue;
        const auto colon = line.find (':');
        if (colon == std::string::npos) { bad (line); continue; }
        const std::string key = lower (trim (line.substr (0, colon))), rest = trim (line.substr (colon + 1));
        const auto parts = split (rest, ',');
        std::string n; Span s;
        auto one = [&] (float& into) { float x; if (number (rest, x)) into = x; else bad (line); };
        auto yes = [&] { return lower (rest) == "yes"; };
        if (key == "name") { v.name = rest; v.id = lower (rest); }
        else if (key == "about") v.about = rest;
        else if (key == "tempo")
        {
            if (! span ("tempo " + parts[0], n, s)) { bad (line); continue; }
            v.tempo = s; v.suggests = s.mid();
            for (size_t i = 1; i < parts.size(); ++i) { Span x; if (span (parts[i], n, x) && n == "suggests") v.suggests = x.lo; else bad (line); }
        }
        else if (key == "swing") { if (span ("swing " + rest, n, s)) { v.swing = s; v.swing.lo *= 0.01f; v.swing.hi *= 0.01f; } else bad (line); }
        else if (key == "hits") { if (span ("hits " + rest, n, s)) v.hits = s; else bad (line); }
        else if (key == "bars") { float x = 2; if (number (rest, x)) v.bars = std::max (1, std::min (8, (int) x)); else bad (line); }
        else if (key == "patterns")
        {
            for (const auto& p : parts)
            {   // the family's name may have spaces in it; its weight is the last word
                const auto w = words (p); float x = 1.0f;
                if (w.empty()) continue;
                const bool weighted = w.size() > 1 && number (w.back(), x);
                std::string f; for (size_t i = 0; i < w.size() - (weighted ? 1u : 0u); ++i) f += (i ? " " : "") + w[i];
                v.families.push_back ({ f, weighted ? x : 1.0f });
            }
        }
        else if (key == "ghosts") one (v.ghosts);
        else if (key == "rolls") one (v.rolls);
        else if (key == "silence") one (v.silence);
        else if (key == "turns") one (v.turns);
        else if (key == "riff") one (v.riff);
        else if (key == "odd counts") one (v.odds);
        else if (key == "key") v.key = rest;
        else if (key == "own kit") { float x = 0; if (number (rest, x)) v.own = std::max (0, std::min (3, (int) x - 1)); else bad (line); }
        else if (key == "two worlds") v.worlds = yes();
        else if (key == "cut long sounds") v.cuts = yes();
        else if (key == "percussion chokes") v.chokes = yes();
        else if (key == "stacked claps") v.stacked = yes();
        else if (key == "a lane of rolls") v.ratchets = yes();
        else if (key == "jack on a key") v.jackKey = yes();
        else if (key == "city sound") one (v.city);
        else if (key == "sounds that differ") one (v.widest);
        else if (key == "likes" || key.rfind ("likes ", 0) == 0)
        {
            const std::string who = key == "likes" ? "" : trim (key.substr (6));
            const int part = who.empty() ? -1 : partNamed (who);
            if (! who.empty() && part < 0) { bad (line); continue; }
            for (const auto& p : parts)
            {
                if (! span (p, n, s) || qualityNamed (n) < 0) { bad (p); continue; }
                for (int k = 0; k < kParts; ++k) if (part < 0 || k == part) v.likes[(size_t) k][(size_t) qualityNamed (n)] = s.lo;
            }
        }
        else if (key == "all" || partNamed (key) >= 0)
        {
            for (const auto& p : parts)
            {
                if (! span (p, n, s) || settingNamed (n) < 0) { bad (p); continue; }
                for (int k = 0; k < kParts; ++k) if (key == "all" || k == partNamed (key)) v.lanes[(size_t) k][(size_t) settingNamed (n)] = s;
            }
        }
        else if (key == "effect")
        {
            EffectRule e;
            auto w = words (parts[0]);
            size_t on = 0; while (on < w.size() && lower (w[on]) != "on") ++on;
            for (size_t i = 0; i < on; ++i) e.what += (i ? " " : "") + lower (w[i]);
            size_t k = on + 1;
            if (k < w.size() && lower (w[k]) == "one") { e.reach = EffectRule::One; ++k; }
            else if (k < w.size() && (lower (w[k]) == "accent" || lower (w[k]) == "accents")) { e.reach = EffectRule::Accent; ++k; }
            else if (k < w.size() && lower (w[k]) == "each") ++k;
            if (k < w.size()) e.on = lower (w[k]);
            if (e.what.empty() || (e.on != "all" && partNamed (e.on) < 0 && qualityNamed (e.on) < 0)) { bad (line); continue; }
            for (size_t i = 1; i < parts.size(); ++i)
            {
                if (! span (parts[i], n, s)) { bad (parts[i]); continue; }
                if (n == "chance") e.chance = s.lo; else e.v[n] = s;
            }
            v.effects.push_back (e);
        }
        else if (key == "chain")
        {
            ChainRule c; c.level.lo = -16.0f; c.level.hi = -10.0f; c.level.set = true;
            for (const auto& piece : split (parts[0], '>'))
            {
                ChainEffect ce;
                const auto open = piece.find ('('), close = piece.rfind (')');
                ce.id = trim (piece.substr (0, open));
                if (open != std::string::npos && close != std::string::npos && close > open)
                    for (const auto& p : split (piece.substr (open + 1, close - open - 1), ',')) { if (span (p, n, s)) ce.v[n] = s; else bad (p); }
                if (! ce.id.empty()) c.effects.push_back (ce);
            }
            for (size_t i = 1; i < parts.size(); ++i)
            {
                if (! span (parts[i], n, s)) { bad (parts[i]); continue; }
                if (n == "chance") c.chance = s.lo; else if (n == "level") c.level = s; else bad (parts[i]);
            }
            if (! c.effects.empty()) v.chains.push_back (c); else bad (line);
        }
        else if (key == "lever")
        {
            LeverRule l;
            const auto eq = rest.find ('=');
            if (eq == std::string::npos) { bad (line); continue; }
            l.name = trim (rest.substr (0, eq));
            for (const auto& p : split (rest.substr (eq + 1), ','))
            {
                const auto w = words (p); float x = 0.5f;
                if (w.empty()) continue;
                if (w.size() > 1 && ! number (w[1], x)) { bad (p); continue; }
                l.targets.push_back ({ lower (w[0]), std::max (-1.0f, std::min (1.0f, x)) });
            }
            if (! l.name.empty() && ! l.targets.empty() && v.levers.size() < 8) v.levers.push_back (l); else bad (line);
        }
        else bad (line);
    }
    if (! v.tempo.set) { v.tempo.lo = 100.0f; v.tempo.hi = 126.0f; v.tempo.set = true; v.suggests = 118.0f; }
    if (! v.swing.set) { v.swing.lo = 0.56f; v.swing.hi = 0.64f; v.swing.set = true; }
    if (! v.hits.set) { v.hits.lo = 16.0f; v.hits.hi = 30.0f; v.hits.set = true; }
    return ! v.name.empty() && ! v.families.empty();
}

// ------------------------------------------------------------------ the fourteen
inline const std::vector<std::string>& vibeTexts()
{
    static const std::vector<std::string> t = {
R"(name: Jungle
about: Breakbeats at 160 to 175 BPM: bright snares, short hats, sharp attacks.
tempo: 160 175, suggests 168
swing: 50 57
patterns: Breakbeat 1
bars: 4
hits: 18 36
ghosts: 0.7
rolls: 0.4
turns: 0.8
likes: bright 0.5, short 0.4, sharp 0.8
likes snare: bright 1, short 0.4, sharp 0.8
likes hat: short 1, bright 0.5
likes kick: low 0.6, short 0.5, sharp 0.7
kick: tune 0 3, decay 0.45 0.9, tone -0.1 0.2, drive 0 0.2
snare: tune 0 5, decay 0.4 0.85, tone 0.1 0.4, drive 0 0.25
clap: tune 0 4, decay 0.4 0.8, tone 0 0.35
hat: tune 0 4, decay 0.3 0.75, tone 0 0.25
perc: tune 0 5, decay 0.4 0.9, tone 0 0.3, pan 0.3 0.6
tonal: tune 0 5, decay 0.5 1, pan 0.2 0.5
effect: bounce on one perc, chance 0.8, first 1/8 1/4, grid 1/16, bouncy 0.5 0.72, level 0.3 0.5, speed 0.1 0.3
effect: friction on accent snare, chance 0.4, stretch 3 6, gate 1/8 1/4
chain: ClearCoat (space 0.1 0.35), level -16 -11, chance 0.6
chain: TapeDelay (time 3/16, repeats 0.35 0.5, tone 0.5 0.7), level -20 -15, chance 0.4
lever: Snares = snare/tone 0.5, snare/decay -0.4
lever: Hats = hat/tone 0.5, hat/decay 0.4
lever: Weight = kick/drive 0.6, kick/tone -0.3
lever: Pitch = perc/tune 0.3, tonal/tune 0.3
)",
R"(name: Eclectic
about: The most different sounds in the folder, a different effect on each lane, any pattern.
tempo: 96 134, suggests 118
swing: 50 68
patterns: Swingbeat 1, Hard Swing 1, Go-Go Bounce 1, Triplet Roll 1, Metal Silk 1, House 0.8, Techno 0.8, Breakbeat 0.6
hits: 14 38
ghosts: 0.4
rolls: 0.5
silence: 0.3
turns: 0.6
riff: 0.35
odd counts: 0.4
sounds that differ: 1
likes: odd 0.6
all: tune -7 7, decay 0.35 1, tone -0.5 0.5, drive 0 0.45, hollow 0 0.5, evolve 0.2 1, width 0.6 1.6, pan 0.2 0.8
kick: tune -4 3, decay 0.5 1, tone -0.3 0.2, drive 0 0.4, hollow 0 0.2, width 1 1
effect: bounce on one perc, chance 0.7, first 1/8 1/4, grid 1/16, bouncy 0.45 0.85, level 0.3 0.6, speed 0.1 0.5
effect: ring on one tonal, chance 0.5, amount 0.2 0.8, mix 0.3 0.6
effect: comb on one perc, chance 0.5, amount 0.2 0.8, mix 0.3 0.6
effect: crush on one hat, chance 0.4, amount 0.3 0.6, mix 0.3 0.6
effect: friction on accent clap, chance 0.4, stretch 3 9, gate 1/8 1/2
effect: shuffle on accent perc, chance 0.4, height 0.3 0.7
effect: bands on one fx, chance 0.4, send 0.3 0.7
effect: space on one snare, chance 0.4, amount 0.4 0.9
chain: any, level -17 -11, chance 0.7
chain: any, level -22 -16, chance 0.35
)",
R"(name: Dark
about: Low, long sounds pitched down, in a far and large place.
tempo: 84 108, suggests 96
swing: 54 64
patterns: Swingbeat 1, Hard Swing 1
bars: 4
hits: 9 20
ghosts: 0.25
rolls: 0.15
silence: 0.5
turns: 0.4
riff: 0.25
key: Phrygian
likes: low 0.8, long 0.7, bright -0.6
likes hat: bright -0.4, soft 0.4
all: tune -12 -2, decay 0.8 1, tone -0.6 -0.1, evolve 0.4 0.8
kick: tune -5 0, decay 0.8 1, tone -0.4 0, drive 0 0.3
hat: tune -7 -1, decay 0.4 0.9, tone -0.6 -0.2, pan 0.1 0.3
perc: tune -12 -2, pan 0.3 0.7
tonal: tune -12 -2, pan 0.2 0.6, hollow 0 0.35
effect: place on one tonal, chance 0.7, place 5
effect: place on one perc, chance 0.5, place 3
effect: bands on one perc, chance 0.5, send 0.2 0.5, length 0 0.15
chain: Cathedral (length 0.3 0.6, bright 0.1 0.35), level -15 -10, chance 0.6
chain: Galactic (fade 0.6 0.8, bright 0.2 0.45), level -19 -14, chance 0.45
lever: Dark = all/tone -0.6
lever: Depth = all/space 0.8
lever: Fall = perc/tune -0.5, tonal/tune -0.5
)",
R"(name: Industrial
about: Noisy sounds with hard attacks, driven, dense, in a small room.
tempo: 110 134, suggests 122
swing: 50 60
patterns: Hard Swing 1, Techno 0.9
hits: 22 40
ghosts: 0.2
rolls: 0.6
turns: 0.7
odd counts: 0.4
likes: noisy 0.8, sharp 0.9, soft -0.6
likes perc: ringing 0.6, noisy 0.6, sharp 0.8
all: tune -5 3, decay 0.4 0.9, tone -0.1 0.4, drive 0.25 0.65, hollow 0.15 0.5
kick: tune -3 2, decay 0.5 1, tone -0.2 0.2, drive 0.3 0.7, hollow 0 0.2
hat: tune -3 5, decay 0.3 0.7, drive 0.1 0.4, hollow 0 0.3, tone -0.1 0.3
perc: tune -7 5, drive 0.3 0.7, hollow 0.2 0.55, pan 0.3 0.7
effect: friction on accent snare, chance 0.6, stretch 3 8, gate 1/8 1/4
effect: friction on accent perc, chance 0.4, stretch 4 12, gate 1/8 1/2
effect: bounce on one ringing, chance 0.8, first 1/8 1/4, grid 1/16, bouncy 0.5 0.8, level 0.3 0.55, speed 0.1 0.35
chain: Plate (length 0.1 0.3, grit 0.2 0.6), level -15 -10, chance 0.6
chain: CrunchCoat (space 0.1 0.4, sustain 0.2 0.4, grit 0.3 0.7), level -15 -10, chance 0.6
lever: Force = all/drive 0.6
lever: Metal = perc/hollow 0.6, perc/tone 0.3
lever: Tight = all/decay -0.5
)",
R"(name: Metallic
about: Ringing sounds, brighter and hollow, close by.
tempo: 112 126, suggests 119
swing: 58 66
patterns: Metal Silk 1
hits: 16 32
ghosts: 0.35
rolls: 0.35
riff: 0.45
key: Hirajoshi
own kit: 2
likes: ringing 1, bright 0.5, tonal 0.3
likes kick: low 0.6, sharp 0.4
all: tune -3 7, decay 0.5 1, tone 0.1 0.5, hollow 0.35 0.75, evolve 0.4 0.8, width 1 1.4
kick: tune -2 3, decay 0.5 1, tone -0.1 0.2, hollow 0 0.3, width 1 1
hat: tune -2 7, decay 0.35 0.9, tone 0 0.4, hollow 0.2 0.6, pan 0.1 0.4
perc: pan 0.3 0.7
tonal: pan 0.2 0.6
effect: bounce on one ringing, chance 0.85, first 1/8 1/4, grid 1/16, bouncy 0.55 0.8, level 0.35 0.6, speed 0.3 0.6
effect: place on one ringing, chance 0.5, place 1
effect: place on one perc, chance 0.4, place 2
chain: Verbity (size 0.2 0.45, sustain 0.3 0.5, dark 0.1 0.35), level -17 -12, chance 0.45
chain: PurestEcho (time 3/16, 1st 0.3 0.5, 2nd 0.2 0.35, 3rd 0.1 0.2), level -17 -13, chance 0.4
lever: Metal = all/hollow 0.6
lever: Shine = hat/tone 0.5, perc/tone 0.5, tonal/tone 0.5
lever: Ring = perc/decay 0.5, tonal/decay 0.5
)",
R"(name: Alien
about: Falling pitches and odd spectra, detuned and wide, accents where they are not expected.
tempo: 96 136, suggests 114
swing: 55 67
patterns: Triplet Roll 1
bars: 4
hits: 14 32
ghosts: 0.3
rolls: 0.7
silence: 0.25
odd counts: 0.7
riff: 0.3
key: none
own kit: 3
likes: falling 0.9, odd 0.9, tonal 0.2
likes kick: low 0.6, falling 0.6
all: tune -9 9, decay 0.5 1, tone -0.4 0.4, hollow 0 0.4, evolve 0.7 1, width 1.2 1.9, pan 0.3 0.8
kick: tune -4 3, decay 0.6 1, tone -0.2 0.2, hollow 0 0.2, width 1 1, pan 0 0
snare: tune -6 6, width 1 1.4, pan 0 0.2
effect: bands on one tonal, chance 0.8, send 0.4 0.8, length 0.1 0.6, climb -6 6
effect: blurring on accent tonal, chance 0.5, height 0.3 0.6
effect: freezing on accent perc, chance 0.5, height 0.4 0.8
effect: binshift on accent clap, chance 0.4, height 0.1 0.5
effect: drift on one perc, chance 0.6, depth 0.1 0.35
chain: PitchDelay (time 3/16, repeats 0.35 0.55, pitch 0.35 0.65), level -17 -12, chance 0.6
chain: Infinity (length 0.2 0.45, bright 0.4 0.8), level -21 -15, chance 0.45
lever: Orbit = perc/tune 0.6, tonal/tune -0.6
lever: Grow = all/evolve 0.6
lever: Wide = perc/pan 0.6, tonal/pan -0.6
)",
R"(name: Neojaque
about: Tight kicks, gated snares, two claps together, metal percussion, hard swing.
tempo: 118 128, suggests 122
swing: 62 70
patterns: Swingbeat 1, Techno 0.45
hits: 20 36
ghosts: 0.4
rolls: 0.45
stacked claps: yes
riff: 0.3
key: Dorian
likes: sharp 0.7, short 0.5
likes kick: low 0.7, short 0.7, sharp 0.8
likes snare: short 0.7, bright 0.5, noisy 0.4
likes clap: short 0.5, noisy 0.6
likes perc: ringing 0.8, short 0.3
kick: tune -1 2, decay 0.4 0.75, tone -0.1 0.2, drive 0 0.25
snare: tune 0 4, decay 0.35 0.65, tone 0.1 0.4, drive 0.1 0.3
clap: tune -1 3, decay 0.5 0.9, tone 0 0.3
hat: tune -1 3, decay 0.35 0.8, tone 0 0.25, hollow 0.05 0.25, drive 0.05 0.25, pan 0.05 0.2
perc: tune -3 5, decay 0.4 0.9, tone 0 0.3, hollow 0 0.35, pan 0.25 0.6
tonal: tune -5 5, decay 0.4 0.9, pan 0.2 0.5
effect: bounce on each clap, chance 0.8, first 1/8 1/8, grid 1/16, bouncy 0.4 0.65, level 0.25 0.45, speed 0.05 0.25
effect: space on each snare, chance 0.6, amount 0.4 0.9
chain: ClearCoat (space 0.05 0.3), level -15 -10, chance 0.7
chain: GameRoom (room 0.1 0.5, size 0.3 0.5, decay 0.3 0.5), level -18 -13, chance 0.35
lever: Snap = snare/decay -0.4, clap/decay -0.4, snare/tone 0.3
lever: Metal = perc/hollow 0.6
lever: Hats = hat/tone 0.5, hat/decay 0.5
)",
R"(name: Detroit
about: Punchy kicks, short claps, ringing hats, percussion tuned to one key.
tempo: 125 135, suggests 130
swing: 53 59
patterns: Techno 1
hits: 20 36
ghosts: 0.1
rolls: 0.2
turns: 0.4
odd counts: 0.6
riff: 0.8
key: Minor
likes: sharp 0.5
likes kick: low 0.9, sharp 0.8
likes clap: short 0.8, noisy 0.4
likes hat: ringing 0.7, bright 0.4
likes perc: tonal 0.8, short 0.3
likes tonal: tonal 1, short 0.3
kick: tune -2 2, decay 0.6 1, tone -0.1 0.15, drive 0.05 0.2
snare: decay 0.4 0.8, drive 0 0.15
clap: decay 0.35 0.7, tone 0 0.25
hat: tune -2 3, decay 0.4 1, hollow 0.2 0.45, tone 0 0.2, pan 0.05 0.25
perc: tune -7 7, decay 0.4 0.9, tone -0.1 0.2, drive 0 0.15, pan 0.25 0.6
tonal: tune -7 7, decay 0.35 0.8, tone -0.2 0.2, pan 0.1 0.4
effect: bounce on one perc, chance 0.7, first 3/16 1/4, grid 1/16, bouncy 0.7 0.88, level 0.3 0.5, speed 0 0.1
effect: bands on one hat, chance 0.4, send 0.15 0.4, length 0 0.1
chain: TapeDelay (time 3/16, repeats 0.5 0.65, tone 0.4 0.6), level -18 -13, chance 0.6
chain: Plate (length 0.15 0.35), level -20 -14, chance 0.4
lever: Dub = perc/decay 0.6, tonal/decay 0.6
lever: Hats = hat/tone 0.5, hat/decay 0.5
lever: Weight = kick/drive 0.6, kick/tone -0.3
)",
R"(name: Latex
about: Short clean hits and falling tones, hollow, cut off hard, with silences.
tempo: 110 130, suggests 118
swing: 60 68
patterns: Swingbeat 1
hits: 9 20
ghosts: 0.5
rolls: 0.25
silence: 0.8
turns: 0.4
percussion chokes: yes
own kit: 3
likes: short 0.8, sharp 0.6, noisy -0.5
likes perc: falling 0.7, tonal 0.5, short 0.5
likes tonal: falling 1, tonal 0.6
kick: tune -2 3, decay 0.4 0.8, tone -0.2 0.1, hollow 0 0.25
snare: tune -2 5, decay 0.3 0.6, tone -0.1 0.3, hollow 0.15 0.45
clap: tune -2 5, decay 0.3 0.6, hollow 0.15 0.45
hat: tune 0 5, decay 0.3 0.6, tone 0 0.25, hollow 0 0.3, pan 0.05 0.25
perc: tune -5 9, decay 0.3 0.7, hollow 0.4 0.75, pan 0.25 0.6
tonal: tune -5 9, decay 0.35 0.75, hollow 0.4 0.75, pan 0.2 0.5
effect: bounce on one falling, chance 0.9, first 1/8 3/16, grid 1/32, bouncy 0.78 0.92, level 0.45 0.7, speed 0 0.15
effect: place on one perc, chance 0.6, place 2
effect: friction on accent perc, chance 0.6, stretch 3 8, gate 1/8 1/4
chain: WoodRoom (length 0.1 0.3, bright 0.3 0.6), level -20 -14, chance 0.5
lever: Stretch = perc/decay 0.6, perc/tune -0.4
lever: Rubber = all/hollow 0.6
lever: Snap = snare/decay -0.5, clap/decay -0.5, kick/decay -0.3
)",
R"(name: Liquid
about: Soft attacks and falling tones, like drips settling, far away.
tempo: 95 115, suggests 104
swing: 58 67
patterns: Triplet Roll 1, Swingbeat 0.8
bars: 4
hits: 12 26
ghosts: 0.4
rolls: 0.55
silence: 0.15
riff: 0.5
key: Major pentatonic
own kit: 3
likes: soft 0.7, falling 0.8, tonal 0.5, noisy -0.4
likes kick: low 0.7, soft 0.4
likes hat: soft 0.4, short 0.4
all: evolve 0.7 1
kick: tune -3 2, decay 0.6 1, tone -0.4 0
snare: tune -3 4, decay 0.4 0.9, tone -0.3 0.1
hat: tune -2 4, decay 0.35 0.8, tone -0.3 0.1, pan 0.1 0.35
perc: tune -5 9, decay 0.5 1, tone -0.3 0.2, width 1 1.6, pan 0.3 0.7
tonal: tune -7 7, decay 0.5 1, tone -0.3 0.2, width 1 1.6, pan 0.2 0.6
effect: bounce on one falling, chance 0.9, first 1/8 3/16, grid 1/16, bouncy 0.35 0.55, level 0.4 0.65, speed 0.35 0.7
effect: bands on one tonal, chance 0.7, send 0.3 0.6, length 0.05 0.4, climb 1 4
effect: place on one tonal, chance 0.5, place 3
chain: Galactic (fade 0.6 0.8, bright 0.4 0.7, drift 0.4 0.7), level -18 -12, chance 0.6
chain: PitchDelay (time 1/8, repeats 0.3 0.45, pitch 0.52 0.62), level -21 -15, chance 0.35
lever: Drip = perc/tune 0.6, tonal/tune 0.4
lever: Depth = all/space 0.8
lever: Flow = all/evolve 0.5, all/decay 0.4
)",
R"(name: City
about: Noises from outside cut into hits, tuned to one key, and one of NeoBeat's city sounds far off.
tempo: 100 120, suggests 110
swing: 57 66
patterns: Hard Swing 1, Go-Go Bounce 1
hits: 16 32
ghosts: 0.35
rolls: 0.3
riff: 0.4
key: Minor pentatonic
cut long sounds: yes
city sound: 1
likes: noisy 0.7, long 0.4, soft 0.3
likes kick: low 0.8
likes perc: noisy 0.5, odd 0.5
kick: tune -3 2, decay 0.5 1, drive 0 0.25
snare: tune -3 3, decay 0.4 0.9, drive 0 0.25
hat: tune -3 5, decay 0.3 0.8, pan 0.1 0.35
perc: tune -5 5, decay 0.3 0.8, tone -0.2 0.3, pan 0.3 0.8, width 1 1.4
tonal: tune -7 7, decay 0.4 1, pan 0.3 0.7
fx: decay 0.4 1, pan 0.4 0.8
effect: place on each fx, chance 1, place 3
effect: bounce on one noisy, chance 0.8, first 1/8 1/4, grid 1/16, bouncy 0.5 0.75, level 0.3 0.5, speed 0.35 0.7, pan 0.8 1
chain: GameRoom (room 0.4 1, size 0.4 0.7, decay 0.3 0.55), level -16 -11, chance 0.6
chain: GameEcho (time 3/16, repeats 0.25 0.45, duller 0.5 0.8), level -20 -14, chance 0.4
lever: Street = fx/level 0.4, perc/level 0.2
lever: Distance = all/space 0.8
lever: Traffic = perc/tune -0.4, fx/tune -0.4
)",
R"(name: Splinter
about: Clicks and glitches, a new pitch on every hit, one lane of rolls, IDM Jack on a key.
tempo: 140 170, suggests 155
swing: 50 58
patterns: Triplet Roll 1, Breakbeat 0.4
bars: 4
hits: 20 42
ghosts: 0.4
rolls: 0.9
silence: 0.3
odd counts: 0.5
a lane of rolls: yes
jack on a key: yes
likes: short 1, sharp 0.7, bright 0.5, odd 0.3
likes kick: short 0.6, low 0.6, sharp 0.6
all: tune -7 9, decay 0.3 0.6, tone 0 0.4, drive 0 0.35, pan 0.3 0.8
kick: tune -2 4, decay 0.35 0.7, tone -0.1 0.2, drive 0 0.3, pan 0 0
snare: tune -3 7, decay 0.3 0.6, pan 0 0.15
effect: drift on each perc, chance 1, depth 0.15 0.45
effect: drift on one hat, chance 0.6, depth 0.1 0.3
effect: ring on one perc, chance 0.8, amount 0.2 0.9, mix 0.4 0.8
effect: bands on one snare, chance 0.5, send 0.2 0.5, length 0 0.1
effect: bands on one perc, chance 0.5, send 0.3 0.6, length 0 0.15
chain: BounceDelay (first 1/8, lands on 0 0.5, bounce 0.6 0.8), level -20 -14, chance 0.4
chain: ClearCoat (space 0 0.2), level -18 -12, chance 0.5
lever: Shatter = jack 0.8
lever: Pitch = perc/tune 0.6, hat/tune 0.4
lever: Tiny = all/decay -0.6
)",
R"(name: Floppy
about: Anything with body, crushed lightly, a little darker, heavy swing, a small room.
tempo: 100 118, suggests 108
swing: 64 72
patterns: Swingbeat 1, Hard Swing 1
hits: 14 28
ghosts: 0.5
rolls: 0.25
riff: 0.25
key: Minor pentatonic
likes: low 0.3, sharp 0.3, bright -0.2
kick: tune -2 2, decay 0.4 0.8, tone -0.25 0, drive 0.05 0.3
snare: tune -3 2, decay 0.35 0.7, tone -0.25 0.05, drive 0.05 0.3
clap: tune -3 2, decay 0.35 0.7, tone -0.25 0.05
hat: tune -4 1, decay 0.3 0.6, tone -0.35 -0.05, pan 0.05 0.2
perc: tune -5 3, decay 0.35 0.7, tone -0.3 0, pan 0.2 0.5
tonal: tune -5 5, decay 0.35 0.7, tone -0.3 0, pan 0.1 0.4
effect: crush on each all, chance 1, amount 0.25 0.45, mix 0.35 0.6
effect: combfilterbank on accent perc, chance 0.7, height 0.4 0.7
chain: GameRoom (room 0 0.3, size 0.2 0.45, decay 0.25 0.45), level -15 -10, chance 0.8
lever: Worn = all/tone -0.5
lever: Crush = all/drive 0.5
lever: Short = all/decay -0.5
)",
R"(name: Flux
about: Two worlds that take turns: order, tight and dry, and chaos, found sounds in a box canyon.
tempo: 90 120, suggests 104
swing: 50 56
patterns: Flux 1
bars: 7
hits: 10 30
ghosts: 0.15
rolls: 0.3
riff: 1
key: Phrygian dominant
two worlds: yes
own kit: 2
likes: noisy 0.5, odd 0.7
likes kick: low 0.8, sharp 0.4
likes snare: sharp 0.6
likes hat: short 0.8, ringing 0.3
likes tonal: tonal 1, long 0.3
kick: tune -3 1, decay 0.5 0.9, drive 0 0.2
snare: tune -2 3, decay 0.35 0.65, tone 0 0.3
clap: tune -7 3, decay 0.5 1, drive 0.25 0.6, hollow 0.2 0.5
hat: tune -2 4, decay 0.3 0.6, pan 0.05 0.25
perc: tune -7 7, decay 0.4 1, pan 0.3 0.8
tonal: tune -7 5, decay 0.6 1, pan 0.1 0.4
fx: tune -9 3, decay 0.5 1, drive 0.1 0.5, hollow 0.2 0.5, pan 0.3 0.7
effect: canyon on accent perc, chance 1, first 1/4 3/8, grid 1/16, bouncy 0.7 0.86, level 0.6 0.9, speed 0.1 0.3
effect: ring on one noisy, chance 1, amount 0.2 0.7, mix 0.4 0.7
effect: swell on one tonal, chance 1, depth 0.75 1
effect: warble on one tonal, chance 0.9, depth 20 60, level 0.35 0.6
chain: GameRoom (room 0.6 1, size 0.5 0.8, decay 0.4 0.6), level -19 -14, chance 0.5
chain: Cathedral (length 0.25 0.45, bright 0.3 0.6), level -21 -15, chance 0.4
lever: World = scene 1
lever: Drift = perc/tune 0.5, fx/tune -0.5
lever: Swell = tonal/tone 0.6, tonal/decay 0.4
)",
    };
    return t;
}

inline const std::vector<Vibe>& builtInVibes()
{
    static const std::vector<Vibe> v = []
    {
        std::vector<Vibe> out;
        for (const auto& t : vibeTexts()) { Vibe x; std::string trouble; if (readVibe (t, x, trouble)) out.push_back (x); }
        return out;
    }();
    return v;
}
} // namespace nsd
