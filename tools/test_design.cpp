// NeoBeat 3.1 - tests for Preset Design (Source/neobeat/shared/PresetDesign.h, Vibes.h): a folder of sounds and a vibe
// in, sixty candidates out. Framework-free, on sounds made here, so it hears the same folder every time. Each check
// prints what it measured.
//   test_design [first seed]
#include "../Source/neobeat/shared/PresetDesign.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <random>
#include <string>

using namespace nsd;
static int failures = 0;
#define CHECK(cond, msg) do { const std::string m_ = (msg); if (! (cond)) { std::printf ("  FAIL: %s\n", m_.c_str()); ++failures; } else std::printf ("  ok:   %s\n", m_.c_str()); } while (0)
static std::string fmt (const char* f, ...) { char b[512]; va_list a; va_start (a, f); std::vsnprintf (b, sizeof b, f, a); va_end (a); return b; }
static constexpr double kRate = 44100.0;
static double now() { return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

// ------------------------------------------------------------------ sounds
using Audio = std::vector<float>;
struct Made { std::string name; Audio a; };
static Audio tone (double seconds, double from, double to, double fall, double decay, double noise, double noiseDecay, double bright, uint32_t seed, double level = 0.8)
{   // a sine that glides from one pitch to another while it dies away, and noise on top with a brightness of its own
    std::mt19937 rng (seed); std::uniform_real_distribution<double> u (-1.0, 1.0);
    Audio x ((size_t) (seconds * kRate)); double phase = 0.0, low = 0.0, top = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / kRate, hz = to + (from - to) * std::exp (-t / std::max (1.0e-4, fall));
        phase += 6.283185307 * hz / kRate;
        const double w = u (rng), k = 1.0 - std::exp (-6.283185307 * bright / kRate); low += k * (w - low); top = w - low;
        x[i] = (float) ((1.0 - noise) * std::sin (phase) * std::exp (-t / decay) + noise * (bright > 3000.0 ? 2.0 * top : 1.4 * low + 0.2 * w) * std::exp (-t / noiseDecay));
    }
    float pk = 1.0e-6f; for (float v : x) pk = std::max (pk, std::fabs (v)); for (float& v : x) v *= (float) level / pk;
    return x;
}
static Made kick (uint32_t s)  { return { "kick " + std::to_string (s), tone (0.4, 160.0 + 20.0 * (s % 5), 46.0 + 4.0 * (s % 6), 0.03, 0.12 + 0.02 * (s % 4), 0.06, 0.004, 2000.0, s) }; }
static Made snare (uint32_t s) { return { "snare " + std::to_string (s), tone (0.3, 240.0 + 15.0 * (s % 4), 185.0 + 10.0 * (s % 5), 0.02, 0.07, 0.6, 0.08 + 0.02 * (s % 3), 1800.0 + 400.0 * (s % 4), s) }; }
static Made hat (uint32_t s)   { return { "hat " + std::to_string (s), tone (0.09 + 0.02 * (s % 3), 9000.0, 9000.0, 0.01, 0.02, 0.9, 0.015 + 0.006 * (s % 4), 7000.0 + 500.0 * (s % 3), s) }; }
static Made open (uint32_t s)  { return { "open hat " + std::to_string (s), tone (0.5, 8000.0, 8000.0, 0.01, 0.1, 0.9, 0.16 + 0.03 * (s % 3), 6500.0, s) }; }
static Made bell (uint32_t s)  { return { "ting " + std::to_string (s), tone (0.8, 900.0 + 170.0 * (s % 9), 900.0 + 170.0 * (s % 9), 0.01, 0.25 + 0.05 * (s % 3), 0.03, 0.01, 5000.0, s) }; }
static Made drop (uint32_t s)  { return { "drip " + std::to_string (s), tone (0.3, 1400.0 + 200.0 * (s % 5), 320.0 + 40.0 * (s % 4), 0.05, 0.09, 0.04, 0.01, 3000.0, s) }; }
static Made thud (uint32_t s)  { return { "thud " + std::to_string (s), tone (0.35, 260.0, 130.0 + 14.0 * (s % 7), 0.04, 0.08, 0.2, 0.03, 900.0, s) }; }
static Made hiss (uint32_t s)  { return { "hiss " + std::to_string (s), tone (1.2, 300.0, 300.0, 0.1, 0.1, 0.95, 0.5, 2500.0 + 700.0 * (s % 3), s) }; }
static Audio recording (uint32_t seed, int hits, double apart)
{   // a long take: different hits, one after another, over a quiet room
    std::mt19937 rng (seed); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    Audio x ((size_t) ((0.3 + hits * apart) * kRate)); for (auto& v : x) v = 0.0008f * u (rng);
    for (int i = 0; i < hits; ++i)
    {
        const auto h = i % 3 == 0 ? thud (seed + (uint32_t) i).a : i % 3 == 1 ? bell (seed + (uint32_t) i).a : snare (seed + (uint32_t) i).a;
        const auto at = (size_t) ((0.2 + i * apart) * kRate); for (size_t k = 0; k < h.size() && at + k < x.size(); ++k) x[at + k] += 0.7f * h[k];
    }
    return x;
}
static nbk::Learner& learner() { static nbk::Learner l; return l; }
static Sound heardAs (const Made& m) { return listen (m.name, "/" + m.name + ".wav", m.a, {}, kRate, learner()); }
static std::vector<Sound> folderOf (const std::vector<Made>& all) { std::vector<Sound> s; for (const auto& m : all) s.push_back (heardAs (m)); return s; }
static std::vector<Made> pack (int each) { std::vector<Made> v; for (int i = 0; i < each; ++i) { const auto s = (uint32_t) (11 + 7 * i); for (auto f : { kick, snare, hat, open, bell, drop, thud, hiss }) v.push_back (f (s)); } return v; }
static std::vector<Sound> withCuts (std::vector<Sound> s, const Audio& take)
{
    for (const auto& h : hitsInside (take, {}, kRate, 12))
    {
        Audio a (take.begin() + (long) (h.from * kRate), take.begin() + (long) std::min<double> ((double) take.size(), h.to * kRate));
        auto c = listen ("take cut", "cut:/take.wav", a, {}, kRate, learner()); c.cut = true; if (c.aside.empty()) s.push_back (c);
    }
    return s;
}

// ------------------------------------------------------------------ a candidate, looked at from every side
static const Vibe& vibeNamed (const std::string& n) { for (const auto& v : builtInVibes()) if (v.name == n) return v; std::printf ("no vibe called %s\n", n.c_str()); std::exit (2); }
static Designer designer (const std::vector<Sound>& s, std::vector<std::string> names, uint64_t seed, float far = 0.5f)
{
    Designer d; d.sounds = s; d.req.every = builtInVibes(); d.req.seed = seed; d.req.far = far;
    for (const auto& n : names) if (n == "surprise") d.req.surprise = true; else d.req.vibes.push_back (vibeNamed (n));
    return d;
}
// what is wrong with a candidate, in words; empty: nothing
static std::string wrong (const Designer& d, const Candidate& c, bool mayCut, float swingMore = 0.0f)
{
    char b[200];
    auto say = [&] (const char* f, auto... x) { std::snprintf (b, sizeof b, f, x...); return std::string (b); };
    // the tempo and the swing are the ones of a vibe it was made with
    bool tempo = d.req.bpm > 0.0f && std::fabs (c.bpm - d.req.bpm) < 0.01f, swing = false;
    for (const auto& v : d.req.surprise ? d.req.every : d.req.vibes)
    {
        tempo = tempo || (d.req.bpm <= 0.0f && c.bpm >= v.tempo.lo - 0.5f && c.bpm <= v.tempo.hi + 0.5f);
        swing = swing || (c.swing >= std::min (0.62f, v.swing.lo) - 0.001f - swingMore && c.swing <= v.swing.hi + 0.001f + swingMore);
    }
    if (! tempo) return say ("%.0f BPM is no tempo of its vibe", (double) c.bpm);
    if (! swing) return say ("a swing of %.2f", (double) c.swing);
    if (c.scenes.empty() || c.scenes.size() > 4) return say ("%d scenes", (int) c.scenes.size());
    std::array<bool, kParts> part {};
    for (const auto& p : c.scenes)
    {
        if (p.length < 16 || p.length > nb::Pattern::kMaxSteps) return say ("a pattern of %d steps", p.length);
        for (int l = 0; l < kLanes; ++l) for (int s = 0; s < p.length; ++s)
        {
            const auto& st = p.steps[(size_t) l][(size_t) s];
            if (st.vel > 127 || st.roll > 5 || st.nudge > 50 || st.nudge < -50) return say ("a step out of range on lane %d", l + 1);
            if (st.vel > 0) part[(size_t) partOf (l)] = true;
        }
    }
    if (! part[PKick] || ! (part[PSnare] || part[PClap]) || ! part[PHat]) return "no kick, no snare or no hat";
    for (int l = 0; l < kLanes; ++l)
    {
        const auto& p = c.lanes[(size_t) l];
        if (p.sound >= (int) d.sounds.size()) return say ("lane %d has a sound that does not exist", l + 1);
        if (p.sound >= 0 && ! d.sounds[(size_t) p.sound].usable()) return "a sound that was set aside is used";
        if (p.sound >= 0 && d.sounds[(size_t) p.sound].cut && ! mayCut) return "a cut hit is used where none may be";
        if (! std::isfinite (p.levelDb) || p.levelDb < -40.0f || p.levelDb > 30.0f) return say ("lane %d at %.1f dB", l + 1, (double) p.levelDb);
        static const float lo[] = { -24, 0.25f, -1, 0, 0, 0, 0, -1 }, hi[] = { 24, 4, 1, 1, 1, 1, 2, 1 };
        for (int k = 0; k < kSettings; ++k) if (! (p.v[(size_t) k] >= lo[k] - 1.0e-4f && p.v[(size_t) k] <= hi[k] + 1.0e-4f)) return say ("lane %d: %s at %.2f", l + 1, settingName (k), (double) p.v[(size_t) k]);
        if (p.algo < 0 || p.algo > 5 || p.place < -1 || p.place > 7) return say ("lane %d: an effect that does not exist", l + 1);
    }
    int accents = 0;
    for (const auto& e : c.effects)
    {
        if (e.lane < 0 || e.lane >= kLanes || e.scene < 0 || e.scene >= (int) c.scenes.size()) return "an effect on a lane that does not exist";
        if (Designer::heard (c, e.lane) <= 0.0f) return "an effect on a lane that rests";
        if (e.step >= 0) { ++accents; if (c.scenes[(size_t) e.scene].steps[(size_t) e.lane][(size_t) e.step].vel == 0) return "an effect on a step where nothing plays"; }
    }
    if (accents > 4) return say ("%d effects on single hits", accents);
    if (c.chains.size() > 4 || c.levers.size() > 8) return "too many chains or levers";
    for (const auto& k : c.chain) if ((int) k.scene >= (int) c.scenes.size() || k.repeats < 1) return "the chain names a scene that is not there";
    if (! (c.score > 0.0f && c.score <= 1.0f)) return say ("a score of %.2f", (double) c.score);
    return {};
}
static bool same (const Candidate& a, const Candidate& b)
{
    if (a.scenes.size() != b.scenes.size() || a.bpm != b.bpm || a.vibe != b.vibe || a.effects.size() != b.effects.size() || a.seed != b.seed) return false;
    for (int l = 0; l < kLanes; ++l) if (a.lanes[(size_t) l].sound != b.lanes[(size_t) l].sound || a.lanes[(size_t) l].v != b.lanes[(size_t) l].v) return false;
    for (size_t s = 0; s < a.scenes.size(); ++s) for (int l = 0; l < kLanes; ++l) for (int k = 0; k < a.scenes[s].length; ++k) if (a.scenes[s].steps[(size_t) l][(size_t) k].vel != b.scenes[s].steps[(size_t) l][(size_t) k].vel) return false;
    return true;
}

int main (int argc, char** argv)
{
    const uint64_t first = argc > 1 ? std::strtoull (argv[1], nullptr, 10) : 1;
    const double start = now();

    std::printf ("1. the vibes and the patterns they start from\n");
    {
        int bad = 0; std::set<std::string> names; std::string lost;
        for (const auto& t : vibeTexts()) { Vibe v; std::string trouble; if (! readVibe (t, v, trouble) || ! trouble.empty()) { ++bad; std::printf ("     %s\n", trouble.c_str()); } names.insert (v.name); for (const auto& f : v.families) if (Bank::get().find (f.first) == nullptr) lost += " " + f.first; }
        CHECK (bad == 0 && names.size() == 14, fmt ("%d vibes read, %d of them with trouble", (int) names.size(), bad));
        CHECK (lost.empty(), "every family of patterns they name is in the bank" + lost);
        CHECK (nb::numPatterns() == 166, fmt ("%d patterns in the bank: the 144 there were, 16 breakbeats, 6 of Flux", nb::numPatterns()));
        Vibe v; std::string trouble;
        const bool read = readVibe ("name: Mine\npatterns: Swingbeat 2, Techno\ntempo: 100 110, suggests 104\nkick: drive 0.2 0.4\nhats please\neffect: bounce on nothing\n", v, trouble);
        CHECK (read && v.families.size() == 2 && v.suggests == 104.0f && trouble.find ("hats please") != std::string::npos && trouble.find ("bounce on nothing") != std::string::npos, "a vibe of your own is read, and what could not be understood is named: " + trouble);
        CHECK (! readVibe ("tempo: 100 110\n", v, trouble), "a text without a name and patterns is not a vibe");
    }

    std::printf ("2. listening: what a sound is, and why a file is set aside\n");
    {
        int right = 0, all = 0; std::string off;
        struct Want { Made (*make) (uint32_t); int a, b, c; const char* what; };
        for (const auto& w : { Want { kick, PKick, PKick, PKick, "kick" }, Want { snare, PSnare, PClap, PSnare, "snare" }, Want { hat, PHat, PHat, PHat, "hat" }, Want { open, PHat, PHat, PHat, "open hat" } })
            for (uint32_t s = 3; s < 9; ++s)
            {
                auto m = w.make (s); m.name = "sound"; const auto x = heardAs (m);               // by ear alone: the name says nothing
                const int p = partOf ((int) (std::max_element (x.roles.begin(), x.roles.end()) - x.roles.begin()));
                ++all; if (p == w.a || p == w.b || p == w.c) ++right; else off += std::string (" ") + w.what + " as " + partName (p);
            }
        CHECK (right >= all * 3 / 4, fmt ("%d of %d made-up kicks, snares and hats land on their own part by ear alone", right, all) + off);
        const auto named = heardAs ({ "OpenHat dusty 04", snare (4).a });
        CHECK (named.roles[5] > heardAs ({ "x", snare (4).a }).roles[5], "a name that says open hat counts for one");
        Audio silent (4410, 0.0f), clipped = kick (5).a, loop = recording (9, 8, 0.35), longOne = tone (6.0, 200, 200, 0.1, 5.0, 0.1, 3.0, 2000, 4), buried = kick (6).a;
        for (auto& x : clipped) x = std::max (-1.0f, std::min (1.0f, 9.0f * x));
        std::mt19937 rng (4); std::uniform_real_distribution<float> u (-1.0f, 1.0f); buried.resize (30000, 0.0f); for (auto& x : buried) x = 0.3f * x + 0.25f * u (rng);
        for (const auto& [n, a, want] : std::vector<std::tuple<const char*, Audio, const char*>> { { "nothing", silent, "silent" }, { "loud", clipped, "clipped" }, { "beat", loop, "loop" }, { "drone", longOne, "too long" }, { "in noise", buried, "noise" } })
        {
            const auto s = heardAs ({ n, a });
            CHECK (s.aside.find (want) != std::string::npos && ! s.usable(), std::string (n) + " is set aside: " + (s.aside.empty() ? "no reason given" : s.aside));
        }
        const auto take = recording (21, 9, 0.6); const auto hits = hitsInside (take, {}, kRate, 12);
        int found = 0; double worst = 0.0;
        for (int i = 0; i < 9; ++i) for (const auto& h : hits) if (std::fabs (h.from - (0.2 + 0.6 * i)) < 0.012) { ++found; worst = std::max (worst, std::fabs (h.from - (0.2 + 0.6 * i))); break; }
        CHECK (found == 9 && hits.size() == 9, fmt ("%d of the 9 hits in a long take are found, %d in all, each within %.0f ms of its start", found, (int) hits.size(), 1000.0 * worst));
        bool apart = true; for (const auto& a : hits) for (const auto& b : hits) if (&a != &b && a.from < b.to - 0.0005 && b.from < a.to - 0.0005) apart = false;
        CHECK (apart, "no two cuts overlap");
    }

    const auto forty = folderOf (pack (5)); const auto cutToo = withCuts (forty, recording (33, 10, 0.6));
    std::printf ("3. every vibe, every pair of them, and surprises: sixty candidates each, nothing out of place\n");
    {
        int made = 0; double slowest = 0.0; std::string trouble;
        std::vector<std::vector<std::string>> asks; const auto& v = builtInVibes();
        for (size_t i = 0; i < v.size(); ++i) { asks.push_back ({ v[i].name }); for (size_t j = i + 1; j < v.size(); ++j) asks.push_back ({ v[i].name, v[j].name }); }
        asks.push_back ({ "surprise" });
        uint64_t seed = first * 1000;
        for (const auto& a : asks)
        {
            const float far = (float) ((seed * 7) % 11) / 10.0f; const bool cuts = seed % 3 == 0;
            auto d = designer (cutToo, a, ++seed, far); d.req.cuts = cuts;
            if (seed % 5 == 0) d.req.bpm = 90.0f + (float) (seed % 80);
            const double t = now(); const auto c = d.design (60); slowest = std::max (slowest, now() - t);
            bool city = false; for (const auto& n : a) city = city || n == "surprise" || vibeNamed (n).cuts;
            if (c.size() != 60) trouble = a[0] + ": not sixty";
            std::set<int> ids; for (const auto& x : c) { ids.insert (x.id); if (const auto w = wrong (d, x, cuts || city); ! w.empty()) trouble = x.vibe + ", seed " + std::to_string (seed) + ": " + w; ++made; }
            if (ids.size() != 60) trouble = a[0] + ": two candidates share a number";
            int best = 0; for (size_t i = 0; i < c.size(); ++i) best += c[i].best ? 1 : 0;
            for (size_t i = 0; i < 10; ++i) if (! c[i].best) trouble = a[0] + ": the best are not the first ten";
            if (best != 10) trouble = a[0] + fmt (": %d marked", best);
            for (size_t i = 11; i < c.size(); ++i) if (c[i].score > c[i - 1].score + 1.0e-6f) trouble = a[0] + ": the rest are not in order of their score";
        }
        CHECK (trouble.empty(), fmt ("%d candidates from %d choices of vibes, none out of place ", made, (int) asks.size()) + trouble);
        CHECK (slowest < 2500.0, fmt ("the slowest sixty took %.0f ms", slowest));
    }

    std::printf ("4. the ten that come first differ, and the folder is used\n");
    for (const char* n : { "Jungle", "Detroit", "Latex", "Eclectic" })
    {
        auto d = designer (forty, { n }, first + 3); const auto c = d.design (60);
        auto spread = [&] (size_t from) { double s = 0.0; int k = 0; for (size_t i = from; i < from + 10; ++i) for (size_t j = i + 1; j < from + 10; ++j) { s += d.distance (c[i], c[j]); ++k; } return s / k; };
        double nearest = 1.0; for (size_t i = 0; i < 10; ++i) for (size_t j = i + 1; j < 10; ++j) nearest = std::min (nearest, (double) d.distance (c[i], c[j]));
        std::set<int> used; for (const auto& x : c) for (int l = 0; l < kLanes; ++l) if (Designer::heard (x, l) > 0.0f && x.lanes[(size_t) l].sound >= 0) used.insert (x.lanes[(size_t) l].sound);
        CHECK (spread (0) > 0.92 * spread (10) && nearest > 0.4, fmt ("%s: the ten differ by %.2f on average (the next ten by %.2f), the two most alike by %.2f", n, spread (0), spread (10), nearest));
        CHECK (used.size() >= forty.size() * 7 / 10, fmt ("%s: %d of the folder's %d sounds are heard somewhere in the sixty", n, (int) used.size(), (int) forty.size()));
    }

    std::printf ("5. the same again, more like this, and what you rated\n");
    {
        auto a = designer (forty, { "Dark" }, 77), b = designer (forty, { "Dark" }, 77), e = designer (forty, { "Dark" }, 78);
        const auto x = a.design (60), y = b.design (60), z = e.design (60);
        bool all = true, any = false; for (size_t i = 0; i < 60; ++i) { all = all && same (x[i], y[i]); any = any || same (x[i], z[i]); }
        CHECK (all && ! any, "the same seed gives the same sixty, another seed none of them");
        int nearer = 0, tries = 0; double near = 0.0, far = 0.0;
        for (const char* n : { "Dark", "Jungle", "Flux", "Splinter" })
        {
            auto d = designer (forty, { n }, 5); const auto c = d.design (60);
            const auto r = d.relatives (c[4], 6, 9, 100);
            double m = 0.0, o = 0.0; for (const auto& k : r) m += d.distance (k, c[4]) / 6.0; for (size_t i = 0; i < 60; ++i) if (i != 4) o += d.distance (c[i], c[4]) / 59.0;
            near += m / 4.0; far += o / 4.0; ++tries; nearer += m < 0.7 * o ? 1 : 0;
            for (const auto& k : r) if (const auto w = wrong (d, k, true, 0.011f); ! w.empty() || k.like != c[4].id || k.id < 100) { CHECK (false, std::string (n) + ", more like this: " + (w.empty() ? "it does not say what it is like" : w)); }
            CHECK (r.size() == 6 && ! same (r[0], c[4]), std::string (n) + ": six more, none of them the same one again");
        }
        CHECK (nearer == tries, fmt ("they stand %.2f from the one they are like; the others %.2f", near, far));
        // Industrial draws from two families: rating one of them well and the other badly moves the next sixty
        const Vibe v = vibeNamed ("Industrial"); const std::string liked = v.families.back().first;
        auto share = [&] (const std::vector<Candidate>& c) { int n = 0; for (const auto& k : c) n += k.family == liked ? 1 : 0; return n; };
        auto d = designer (forty, { "Industrial" }, 40); const auto before = d.design (60);
        for (const auto& k : before) d.taste.rate (d.rated (k, k.family == liked ? 5 : 1));
        d.req.seed = 41; const auto after = d.design (60);
        CHECK (share (after) > share (before), fmt ("%s, the family rated well, makes %d of the next sixty instead of %d", liked.c_str(), share (after), share (before)));
        const std::string file = "test_design_ratings.txt"; Taste t; const bool kept = d.taste.save (file) && t.load (file) && t.all.size() == d.taste.all.size(); std::remove (file.c_str());
        CHECK (kept, fmt ("%d ratings are written and read again", (int) t.all.size()));
        t = Taste(); t.rate (d.rated (before[0], 4)); t.rate (d.rated (before[0], 2)); const size_t one = t.all.size(); t.rate (d.rated (before[0], 0));
        CHECK (one == 1 && t.all.empty(), "a rating changed counts once, a rating taken back not at all");
    }

    std::printf ("6. folders that have little to give\n");
    {
        std::vector<Made> kicks, metal, few = { kick (3), snare (4), hat (5), bell (6), thud (7) }, one = { bell (8) };
        for (uint32_t s = 1; s <= 12; ++s) { kicks.push_back (kick (s)); metal.push_back (bell (s)); }
        for (const auto& [what, list] : std::vector<std::pair<const char*, std::vector<Made>>> { { "five sounds", few }, { "one sound", one }, { "only kicks", kicks }, { "only metal", metal } })
        {
            std::string trouble; int own = 0, mine = 0, snaresOwn = 0;
            for (const char* n : { "Jungle", "Metallic", "Flux", "Neojaque" })
            {
                auto d = designer (folderOf (list), { n }, first + 11);
                const auto c = d.design (60); if (c.size() != 60) trouble = "not sixty";
                for (const auto& x : c)
                {
                    if (const auto w = wrong (d, x, true); ! w.empty()) trouble = x.vibe + ": " + w;
                    for (int l = 0; l < kLanes; ++l) if (Designer::heard (x, l) > 0.0f) (x.lanes[(size_t) l].sound >= 0 ? mine : own) += 1;
                    snaresOwn += x.lanes[2].sound < 0 ? 1 : 0;
                }
            }
            CHECK (trouble.empty(), fmt ("%s: 240 candidates, %d lanes on them and %d on NeoBeat's own sounds ", what, mine, own) + trouble);
            if (std::string (what) == "only kicks") CHECK (snaresOwn > 200, fmt ("a folder of kicks gets NeoBeat's own snare (%d of 240)", snaresOwn));
        }
        auto none = designer ({}, { "Dark" }, 1); const auto c = none.design (60); bool fine = c.size() == 60; for (const auto& x : c) fine = fine && wrong (none, x, false).empty();
        CHECK (fine, "an empty folder still gives sixty, all on NeoBeat's own sounds");
        auto cut = withCuts ({}, recording (55, 12, 0.6)); auto off = designer (cut, { "Detroit" }, 2), on = off; on.req.cuts = true;
        auto uses = [] (const std::vector<Candidate>& v) { int n = 0; for (const auto& x : v) for (int l = 0; l < kLanes; ++l) n += x.lanes[(size_t) l].sound >= 0 && Designer::heard (x, l) > 0.0f ? 1 : 0; return n; };
        const int without = uses (off.design (60)), with = uses (on.design (60));
        CHECK (without == 0 && with > 120, fmt ("a folder of long takes: %d lanes on its cut hits when they are allowed, %d when they are not", with, without));
    }

    std::printf ("7. the levels, from what each lane is heard to do\n");
    {
        std::mt19937 rng ((uint32_t) first); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double worst = 0.0, highest = -99.0; int held = 0, all = 0;
        for (const char* n : { "Detroit", "Jungle", "Latex", "Flux" })
        {
            auto d = designer (forty, { n }, 8);
            for (auto& c : d.design (60))
            {
                std::array<Designer::LaneHeard, kLanes> h;
                for (auto& x : h)
                {   // a made-up lane: as loud as it likes, dying away as it likes
                    const float lufs = -36.0f + 26.0f * u (rng), fall = 0.02f + 0.3f * u (rng); double sum = 0.0;
                    for (int k = 0; k < 100; ++k) { x.run.push_back (std::exp (-0.01f * (float) k / fall)); if (k < 40) sum += x.run.back() / 40.0; }
                    const float g = (float) (std::pow (10.0, (lufs + 0.691) / 10.0) / sum); for (auto& e : x.run) e *= g;
                    x.lufs = lufs; x.peakDb = std::min (0.0f, lufs + 10.0f + 12.0f * u (rng));
                }
                Designer::settle (c, h);
                ++all; highest = std::max (highest, (double) c.peak);
                if (c.peak > Designer::kSettledPeak - 0.05f) { ++held; continue; }                          // its peaks decide: it may end quieter
                worst = std::max (worst, (double) std::fabs (c.loud - Designer::kSettled));
            }
        }
        CHECK (worst < 0.05 && highest < Designer::kSettledPeak + 0.05, fmt ("%d candidates end equally loud to %.2f dB; %d of them a little quieter, held back by their peaks", all, worst, held));
    }

    std::printf ("8. how long it takes\n");
    {
        double t = now(); const auto big = folderOf (pack (25)); const double each = (now() - t) / (double) big.size();
        auto d = designer (big, { "Detroit", "Dark" }, 3); t = now(); d.design (60); const double sixty = now() - t;
        std::vector<Sound> huge; for (int k = 0; k < 15; ++k) huge.insert (huge.end(), big.begin(), big.end());
        auto e = designer (huge, { "Detroit", "Dark" }, 3); t = now(); e.design (60); const double most = now() - t;
        CHECK (each < 60.0 && sixty < 1500.0 && most < 15000.0, fmt ("%.1f ms to listen to a sound; sixty candidates from %d sounds in %.0f ms, from %d in %.0f ms", each, (int) big.size(), sixty, (int) huge.size(), most));
    }

    std::printf ("%s: %d failure(s), %.0f s\n", failures == 0 ? "PASS" : "FAIL", failures, (now() - start) / 1000.0);
    return failures == 0 ? 0 : 1;
}
