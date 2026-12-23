// NeoBeat 3.1 — Friction Stretch: the hit pulled off like duct tape off a roll, live.
//
//   The hand     pulls in yanks that land on the swung grid. A yank begins with a jerk (everything the strip has stored is
//                let go at once) and runs out; between two yanks the tape sticks and creeps, and the strip tightens.
//   The playhead is where the tape comes off: it stands while the tape sticks and moves on with every yank, so the hit
//                lasts Stretch times as long.
//   The edge     where the glue lets go moves in two sizes of stick and slip at once, as real tape does: lumps, some tens
//                a second (Tear), and inside them the tiny slips of the glue, hundreds to thousands a second (Screech).
//   One slip     is heard as four things: a grain of the hit, taken at the playhead; the glue's own dry snap (Adhesive);
//                a knock on the roll's hollow core (Roll); a pluck of the loose strip between hand and roll (Strip).
//   Underneath   Freeze keeps the hit's spectrum sounding where the playhead stands, Tape lets the pitch follow the
//                playhead like a tape that is dragged.
//   Around it    Rush splits the hand's steps in two and in four as the tape runs out, Pan random throws every yank to another
//                place, Drive pushes all of it into saturation, Low cut leaves the bass to the hit. A dull hit gets more of the
//                glue and a sharper edge on every slip, so a kick still rips.
//   Lines        cut a band out of the tape and pull it by its own hand: later or earlier (Offset), swept from the bottom
//                of the band to its top (Tilt), torn all over (Spray), at its own level and place. What no line holds
//                stays with the first hand.
//
// It never needs the hit ahead of time, so it runs like any other live effect: knobs are heard at once.
//
// Real-time rules: prepare() allocates everything; start(), update() and process() never allocate, lock or wait.
#pragma once

#include "HitView.h"
#include "LiveFft.h"
#include "RollBody.h"
#include "SwingGrid.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <vector>

namespace nb
{
struct StretchLine
{
    bool on = true;
    float fLo = 20.0f, fHi = 20000.0f;   // the frequencies it holds
    float edge = 0.3f;                    // octaves of soft edge
    float offset = 0.0f;                  // seconds its hand is late
    float tilt = 0.0f;                    // seconds the top of the band comes later (+) or earlier (-) than its bottom
    float spray = 0.0f;                   // 0..1 of a step: every slip at a moment of its own
    float level = 1.0f, pan = 0.0f;
    bool operator== (const StretchLine& o) const noexcept
    { return on == o.on && fLo == o.fLo && fHi == o.fHi && edge == o.edge && offset == o.offset && tilt == o.tilt && spray == o.spray && level == o.level && pan == o.pan; }
};

// Up to six lines, without memory of their own to manage: the audio thread copies them.
class StretchLines
{
public:
    static constexpr size_t kMost = 6;
    StretchLines() = default;
    StretchLines (std::initializer_list<StretchLine> l) { for (const auto& x : l) push_back (x); }
    template <class List> void take (const List& l) { clear(); for (const auto& x : l) push_back (x); }
    size_t size() const noexcept { return (size_t) n; }
    bool empty() const noexcept { return n == 0; }
    void clear() noexcept { n = 0; }
    void push_back (const StretchLine& l) noexcept { if (size() < kMost) a[(size_t) n++] = l; }
    StretchLine* erase (StretchLine* at) noexcept { for (auto* p = at; p + 1 < end(); ++p) *p = *(p + 1); --n; return at; }
    StretchLine& operator[] (size_t i) noexcept { return a[i]; }
    const StretchLine& operator[] (size_t i) const noexcept { return a[i]; }
    StretchLine* begin() noexcept { return a.data(); }
    StretchLine* end() noexcept { return a.data() + n; }
    const StretchLine* begin() const noexcept { return a.data(); }
    const StretchLine* end() const noexcept { return a.data() + n; }
    bool operator== (const StretchLines& o) const noexcept { return n == o.n && std::equal (begin(), end(), o.begin()); }
private:
    std::array<StretchLine, kMost> a {}; int n = 0;
};

struct StretchParams
{
    RateSpec rate { true, 0.25, 125.0, 0.62f };   // a yank every 1/16 (or every 125 ms), swing bias 62%
    float stretch = 4.0f;      // the hit lasts this many times longer
    float creep = 0.15f;       // 0: stuck still between yanks .. 1: creeping (more crackle, slow-motion freeze)
    float holdFade = 0.0f;     // 0: a stuck sound holds .. 1: it dies away before the next yank
    float snap = 0.0f;         // every yank begins with an accent
    float slipMs = 70.0f;      // how long a yank takes: 40-150 ms tears the tape off; 1-3 ms is a cut
    float grit = 0.25f;        // a rough surface: the yanks wander off the grid and differ, the rip crackles unevenly
    float tear = 0.4f;         // 0: it comes off in one smooth zip .. 1: in lumps
    float tape = 0.0f;         // the hit's pitch following the playhead, like dragged tape
    float attackMs = 15.0f;    // the hit plays as it is this long before it first sticks
    StretchLines lines;
    float wet = 1.0f;
    uint32_t seed = 1;
    float peel = 1.0f;         // the rip: grains of the hit, the glue, the roll and the strip together
    float freeze = 0.25f;      // the hit's spectrum held where the playhead stands
    float screechHz = 900.0f;  // slips a second at full speed: the pitch of the rip
    float adhesive = 0.4f;     // the glue's own dry snap on each slip
    float grainMs = 8.0f;      // grain length: longer keeps more of the hit's tone in the rip
    float rasp = 0.3f;         // 0: every grain from the same spot (a pitched screech) .. 1: scattered (a noisy rasp)
    float roll = 0.5f;         // the roll's hollow core, knocked by every yank
    int rollBody = 5;          // which body is the roll (RollBody, below)
    float rollSize = 1.0f;     // > 1: a bigger, lower roll
    float strip = 0.35f;       // the loose strip: it tightens while the tape sticks and slackens on the yank
    float width = 0.6f;        // how far the slips spread across the field
    double gateBeats = 0.0, gateMs = 0.0;   // how long it plays (follows the Tempo/ms switch); 0 = all of it
    float decayMs = 400.0f;    // how fast it falls away once the gate closes (to -60 dB)
    float rush = 0.0f;         // > 0: the yanks come faster and faster as the tape runs out; < 0: slower and slower
    float panRandom = 0.0f;    // every yank at another place, left to right: 0 all in the middle .. 1 anywhere
    float drive = 0.0f;        // all of it pushed into saturation
    float lowCut = 20.0f;      // Hz: what is below is left to the hit itself (20: nothing)
    // A new Friction Stretch: its yanks are thrown about a little, it is pushed a little, and it keeps out of the bass. One
    // that was saved before there was any of this stays as it was.
    static StretchParams fresh() { StretchParams p; p.panRandom = 0.3f; p.drive = 0.2f; p.lowCut = 45.0f; return p; }

    void tidy() noexcept
    {
        rate.tidy(); keepWithin (stretch, 1, 64, 4); keepWithin (slipMs, 1, 1000, 70); keepWithin (attackMs, 0, 1000, 15); keepWithin (screechHz, 60, 6000, 900); keepWithin (grainMs, 1, 100, 8); keepWithin (rollBody, 0, 99, 5);
        keepWithin (rollSize, 0.25, 4, 1); keepWithin (gateBeats, 0, 256, 0); keepWithin (gateMs, 0, 60000, 0); keepWithin (decayMs, 5, 20000, 400); keepWithin (rush, -1, 1, 0); keepWithin (lowCut, 20, 2000, 20);
        for (float* x : { &creep, &holdFade, &snap, &grit, &tear, &tape, &wet, &peel, &freeze, &adhesive, &rasp, &roll, &strip, &width, &panRandom, &drive }) keepWithin (*x, 0, 1, 0);
        for (auto& q : lines)
        {
            keepWithin (q.fLo, 10, 24000, 20); keepWithin (q.fHi, 10, 24000, 20000); keepWithin (q.edge, 0, 4, 0.3); keepWithin (q.offset, -2, 2, 0); keepWithin (q.tilt, -2, 2, 0);
            keepWithin (q.spray, 0, 1, 0); keepWithin (q.level, 0, 4, 1); keepWithin (q.pan, -1, 1, 0);
        }
    }
    bool operator== (const StretchParams& o) const noexcept
    {
        return rate.tempo == o.rate.tempo && rate.beats == o.rate.beats && rate.ms == o.rate.ms && rate.swing == o.rate.swing && stretch == o.stretch && creep == o.creep && holdFade == o.holdFade
            && snap == o.snap && slipMs == o.slipMs && grit == o.grit && tear == o.tear && tape == o.tape && attackMs == o.attackMs && lines == o.lines && wet == o.wet && seed == o.seed && peel == o.peel
            && freeze == o.freeze && screechHz == o.screechHz && adhesive == o.adhesive && grainMs == o.grainMs && rasp == o.rasp && roll == o.roll && rollBody == o.rollBody && rollSize == o.rollSize
            && strip == o.strip && width == o.width && gateBeats == o.gateBeats && gateMs == o.gateMs && decayMs == o.decayMs && rush == o.rush && panRandom == o.panRandom && drive == o.drive && lowCut == o.lowCut;
    }
    bool operator!= (const StretchParams& o) const noexcept { return ! (*this == o); }
    // longest it may last: the hand gives up after 24 seconds
    static constexpr double kLongest = 24.0;
};

// When the hand yanks: the swung grid. With Rush its steps are split in two and then in four as the tape runs out (the other
// way round: in four at first, then in two, then not at all). Every yank of the plain grid is still there.
struct YankGrid
{
    SwingGrid grid; int64_t a = 0, b = 0; std::array<int, 3> parts { 1, 1, 1 };      // the steps before a, from a to b, from b on: how many yanks each

    // lasts: how long there is tape, in seconds from the hit
    static YankGrid make (const StretchParams& p, double bpm, double hitTime, double lasts) noexcept
    {
        YankGrid y; y.grid = SwingGrid::make (p.rate, bpm, hitTime, 0.0);
        const double r = std::min (1.0, (double) std::fabs (p.rush)); if (r < 0.02) return y;
        // the more of it, the sooner: all the way, after a quarter of the tape and again after half of it
        const double one = p.rush > 0.0f ? 1.0 - 0.75 * r : 0.5 * r, two = p.rush > 0.0f ? 1.0 - 0.5 * r : 0.75 * r;
        y.a = y.grid.atOrAfter (hitTime + one * lasts); y.b = std::max (y.a, y.grid.atOrAfter (hitTime + two * lasts));
        if (p.rush > 0.0f) y.parts = { 1, 2, 4 }; else y.parts = { 4, 2, 1 };
        return y;
    }
    double timeOf (int64_t k) const noexcept { int sub, n; const int64_t j = stepOf (k, sub, n); const double t = grid.timeOf (j); return sub == 0 ? t : t + (grid.timeOf (j + 1) - t) * sub / n; }
    int64_t atOrAfter (double t) const noexcept { int64_t k = numberOf (grid.atOrAfter (t) - 1); while (timeOf (k) < t - 1.0e-9) ++k; return k; }
    // how hard: the second of a swung pair a little less than the first, and what Rush puts between them less still
    float force (int64_t k) const noexcept { int sub, n; const int64_t j = stepOf (k, sub, n); return sub != 0 ? 0.78f : (j & 1) == 0 ? 1.0f : 0.86f; }

private:
    int64_t numberOf (int64_t step) const noexcept { const int64_t ka = a * parts[0]; return step < a ? step * parts[0] : step < b ? ka + (step - a) * parts[1] : ka + (b - a) * parts[1] + (step - b) * parts[2]; }
    int64_t stepOf (int64_t k, int& sub, int& n) const noexcept
    {
        const int64_t ka = a * parts[0], kb = ka + (b - a) * parts[1], first = k < ka ? 0 : k < kb ? ka : kb, from = k < ka ? 0 : k < kb ? a : b;
        n = parts[k < ka ? 0 : k < kb ? 1 : 2]; const int64_t d = k - first, q = d >= 0 ? d / n : -((n - 1 - d) / n);
        sub = (int) (d - q * n); return from + q;
    }
};

class LiveFriction
{
public:
    static constexpr int kBlock = 64, kStep = 16;                  // it works in blocks of 64 samples, and looks at the hand every 16
    static constexpr int kStrips = 1 + (int) StretchLines::kMost;  // the tape itself, and what each line cuts out of it

    void prepare (float sampleRate, const RollBody* rollBodies, int numRollBodies)
    {
        sr = sampleRate; rolls = rollBodies; numRolls = numRollBodies;
        (void) tables(); (void) LiveFft::tables();
        for (int b = 0; b < kBins; ++b) octave[(size_t) b] = std::log2 (std::max (1.0f, (float) b * sr / kN));
    }
    // Freeze needs memory for the frames it has read (frameMemory() floats, from whoever hosts this). Without any it is left out.
    static constexpr int kFrames = 64;
    static constexpr size_t frameMemory() noexcept { return (size_t) kBins * (size_t) (4 * kFrames + 3 * kStrips); }

    // how long there is tape, in seconds from the hit, for a hit this long
    static double tapeFor (const StretchParams& s, double bpm, double hitSeconds) noexcept
    {
        const double first = std::max (0.0f, s.attackMs) / 1000.0, g = s.rate.tempo ? s.gateBeats * 60.0 / std::max (bpm, 1.0) : s.gateMs / 1000.0;
        return std::min (first + std::max (0.0, hitSeconds - first) * s.stretch, g > 0.0 ? std::min (g, StretchParams::kLongest) : StretchParams::kLongest);
    }
    // bpm and hitSeconds (the hit's place in the song) put the yanks on the swung grid. knownGain: how much the rip had to
    // be raised the last time (0: not known yet); exact: nothing was changed since.
    void start (const StretchParams& settings, double bpmNow, double hitSeconds, float knownGain, bool exact, float* memory) noexcept
    {
        p = settings; bpm = bpmNow; hitTime = hitSeconds; frames = memory;
        // the same place in the song always rips the same way, another place another way
        rng = (p.seed * 4099u + 11u) ^ ((uint32_t) std::llround (hitSeconds * 1000.0) * 2654435761u); if (rng == 0) rng = 1;
        now = 0; given = kBlock; ended = false; envelope = 1.0f; quiet = 0;
        made = 0; over = false; lastDue = lastEnd = headThere = attack(); lasts = 1.0; yankAt = makeGrid(); nextStep = yankAt.atOrAfter (hitTime + attack() + 0.02);
        numGrains = nextSnap = 0; for (auto& s : snaps) s = {};
        core = {}; jerkLeft = 0;
        heardTo = -1; loudSum = slowSum = sharpSum = 0.0; slowWave = sharpWave = 0.0f; dull = 0.0f; together = 1.0f; hitLoud = hitPeak = nearLoud = 0.0f;
        wentIn = cameOut = 0.0; outPeak = 0.0f; measured = 0.0f; fixed = exact && knownGain > 0.0f; prior = knownGain; gain = 0.0f;
        for (auto& s : strips) s = {};
        frameHave = -1; ola[0].fill (0.0f); ola[1].fill (0.0f);
        setLines (true); setBodies();
        levels[Peel] = p.peel; levels[Freeze] = p.freeze; levels[Tape] = p.tape; levels[Wet] = p.wet; levels[Drive] = p.drive;
        thrown = throwTo = 0.0f; cutLow = {}; cutAt = p.lowCut;
    }
    void update (const StretchParams& s) noexcept
    {
        if (s == p) return;
        const bool hand = s.rate.tempo != p.rate.tempo || s.rate.beats != p.rate.beats || s.rate.ms != p.rate.ms || s.rate.swing != p.rate.swing || s.stretch != p.stretch || s.slipMs != p.slipMs || s.grit != p.grit || s.rush != p.rush;
        const bool lines = ! (s.lines == p.lines), body = s.rollBody != p.rollBody || s.rollSize != p.rollSize || s.screechHz != p.screechHz || s.width != p.width;
        p = s;
        if (hand) pullAgain();
        if (lines) setLines (false);
        if (body) setBodies();
    }
    bool finished() const noexcept { return ended; }
    float measuredGain() const noexcept { return measured; }
    double playhead() const noexcept { return strips[0].seen.head; }      // where in the hit it is now, in seconds

    // n samples of the effect alone (the hit itself comes in as the view)
    void process (float* outL, float* outR, int n, const HitView& hit) noexcept
    {
        for (int i = 0; i < n;)
        {
            if (given >= kBlock) { block (hit); given = 0; }
            const int m = std::min (n - i, kBlock - given);
            std::copy_n (doneL.begin() + given, m, outL + i); std::copy_n (doneR.begin() + given, m, outR + i);
            i += m; given += m;
        }
    }

private:
    static float clip (float x) noexcept { return std::min (1.0f, std::max (0.0f, x)); }
    float uni() noexcept { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
    float bell() noexcept { return (uni() + uni() + uni() + uni() - 2.0f) * 1.732f; }               // near a normal one, never beyond 3.5

    // ================================================================= the hand
    struct Yank { double due = 0.0, on = 0.0, len = 0.07, from = 0.0, by = 0.0; float force = 1.0f, side = 0.0f; };      // seconds from the hit; the playhead before it, and how far it goes; and where it is thrown (-1 .. 1)
    struct Seen { double head = 0.0; float speed = 0.0f, tight = 0.25f, force = 1.0f, into = 0.0f, stuck = 0.0f; bool pulling = false, begun = false; int64_t yank = -1; };
    static constexpr int kYanks = 256;                                                             // remembered: a line may be a second late

    double attack() const noexcept { return (double) std::max (0.0f, p.attackMs) / 1000.0; }
    double gate() const noexcept { return p.rate.tempo ? p.gateBeats * 60.0 / std::max (bpm, 1.0) : p.gateMs / 1000.0; }
    double limit() const noexcept { const double g = gate(); return std::min (StretchParams::kLongest, g > 0.0 ? g + p.decayMs / 1000.0 + 0.05 : 1.0e9); }
    YankGrid makeGrid() const noexcept { return YankGrid::make (p, bpm, hitTime, lasts); }
    // Every yank has dice of its own: laid again, because a knob has moved, it falls as it did.
    struct Dice
    {
        uint32_t x;
        float uni() noexcept { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (x >> 8) * (1.0f / 16777216.0f); }
        float bell() noexcept { return (uni() + uni() + uni() + uni() - 2.0f) * 1.732f; }
    };
    Dice diceOf (int64_t k) const noexcept { uint32_t x = (p.seed * 4099u + 11u) ^ (uint32_t) (k * 2654435761ll); x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 13; return { x == 0 ? 1u : x }; }
    Yank& yank (int64_t k) noexcept { return yanks[(size_t) (k & (kYanks - 1))]; }
    const Yank& yank (int64_t k) const noexcept { return yanks[(size_t) (k & (kYanks - 1))]; }

    // the yanks up to this moment (seconds from the hit)
    void pullUntil (double t, const HitView& hit) noexcept
    {
        const double whole = hit.final ? (double) hit.len / sr : 1.0e9, stop = limit(), stretch = std::min (64.0, std::max (1.0, (double) p.stretch)), grit = clip (p.grit);
        while (! over && lastDue <= t)
        {
            const double due = yankAt.timeOf (nextStep) - hitTime, after = yankAt.timeOf (nextStep + 1) - hitTime, gap = after - due;
            if (headThere >= whole || due > stop) { over = true; break; }
            Yank y; Dice d = diceOf (nextStep); y.due = due;
            y.on = std::max (lastEnd + 0.002, due + 0.035 * grit * gap * std::max (-2.0f, std::min (2.0f, d.bell())));
            y.len = std::max (0.0008, std::min ((double) p.slipMs / 1000.0 * (1.0 + 0.18 * grit * d.bell()), 0.92 * (after - y.on)));
            y.force = std::max (0.45f, std::min (1.35f, yankAt.force (nextStep) * (float) (1.0 + 0.22 * grit * d.bell()))); y.side = 2.0f * d.uni() - 1.0f;
            y.from = headThere; y.by = std::max (0.0, due - lastDue) / stretch;
            headThere += y.by; lastDue = due; lastEnd = y.on + y.len; ++nextStep;
            yank (made++) = y;
        }
    }
    // the hand changes its mind: what is under way is finished, what was still to come is laid again
    void pullAgain() noexcept
    {
        const double t = (double) now / sr;
        yankAt = makeGrid();
        while (made > 0 && yank (made - 1).on > t && yank (made - 1).due > t) --made;
        lastEnd = made > 0 ? yank (made - 1).on + yank (made - 1).len : attack(); headThere = made > 0 ? yank (made - 1).from + yank (made - 1).by : attack();
        lastDue = made > 0 ? yank (made - 1).due : attack(); over = false;
        nextStep = yankAt.atOrAfter (hitTime + std::max (t, lastDue + 0.012));                   // (never two for one)
        for (auto& s : strips) { s.at = std::min (s.at, made); s.ahead = std::min (s.ahead, made); }
    }
    // The tape at t, for a reader that only moves forward (at: its first yank that is not over). longer: how much longer than
    // the hand's a yank takes here (a tilted line).
    Seen look (double t, int64_t& at, double longer = 0.0) const noexcept
    {
        Seen s; const double first = attack();
        if (t < first || made == 0) { s.head = std::max (0.0, std::min (t, first)); s.begun = t >= first; return s; }
        s.begun = true;
        at = std::max (at, made - kYanks + 2);
        auto length = [&] (int64_t k) { const Yank& y = yank (k); return longer <= 0.0 ? y.len : std::min (y.len + longer, 0.96 * ((k + 1 < made ? yank (k + 1).on : y.on + y.len + longer) - y.on)); };
        while (at < made && t >= yank (at).on + length (at)) ++at;
        const double freed = at > 0 ? yank (at - 1).on + length (at - 1) : first;
        s.stuck = (float) std::max (0.0, t - freed);
        if (at >= made) { s.head = yank (made - 1).from + yank (made - 1).by; return s; }
        const Yank& y = yank (at); const double c = clip (p.creep);
        s.yank = at; s.force = y.force;
        if (t < y.on)
        {
            const double u = (t - freed) / std::max (1.0e-4, y.on - freed);
            s.head = y.from + y.by * c * u; s.tight = (float) (0.25 + 0.75 * u);
            return s;
        }
        const auto& T = tables(); s.into = (float) ((t - y.on) / length (at));
        const float x = std::min (0.9999f, s.into) * kShape; const size_t i = (size_t) x; const float f = x - (float) i;
        s.pulling = true; s.stuck = 0.0f; s.tight = 1.0f - 0.75f * s.into;
        s.speed = T.speed[i] + f * (T.speed[i + 1] - T.speed[i]);
        s.head = y.from + y.by * (c + (1.0 - c) * (double) (T.gone[i] + f * (T.gone[i + 1] - T.gone[i])));
        return s;
    }
    // A yank's speed. Tape has next to no weight: it is off at once, on the beat, and slows down as the strip slackens.
    static constexpr int kShape = 256;
    struct Tables
    {
        std::array<float, kShape + 1> speed {}, gone {};
        Tables()
        {
            double most = 0.0, sum = 0.0;
            for (int i = 0; i <= kShape; ++i) { const double u = (double) i / kShape, v = (1.0 - std::exp (-u / 0.045)) * std::pow (1.0 - u, 0.85); speed[(size_t) i] = (float) v; most = std::max (most, v); }
            for (int i = 0; i <= kShape; ++i) { speed[(size_t) i] /= (float) most; gone[(size_t) i] = (float) sum; sum += speed[(size_t) i]; }
            for (auto& g : gone) g /= gone[kShape];
        }
    };
    static const Tables& tables() { static const Tables t; return t; }

    // ================================================================= the tape, and what the lines cut out of it
    struct Filter           // second order, two channels, low- and high-pass at once; its corner may move while it runs
    {
        float a[2] {}, b[2] {};
        // x: what goes in; low and high: where the two halves go (either may be nullptr, or x itself)
        void run (int c, const float* x, float* low, float* high, int n, float g) noexcept
        {
            const float k = 1.41421356f, d = 1.0f / (1.0f + g * (g + k)); float s1 = a[c], s2 = b[c];
            for (int i = 0; i < n; ++i)
            {
                const float h = (x[i] - (g + k) * s1 - s2) * d, m = g * h + s1, l = g * m + s2;
                s1 = g * h + m; s2 = g * m + l; if (low != nullptr) low[i] = l; if (high != nullptr) high[i] = h;
            }
            a[c] = s1; b[c] = s2;
        }
        void run (float* l, float* r, int n, float g, bool high) noexcept { run (0, l, high ? nullptr : l, high ? l : nullptr, n, g); run (1, r, high ? nullptr : r, high ? r : nullptr, n, g); }
    };
    struct Split            // a sound cut in two at a corner: 24 dB an octave, and the halves add up to the whole again
    {
        Filter first, low, high;
        void run (int c, const float* x, float* below, float* above, int n, float g) noexcept { first.run (c, x, below, above, n, g); low.run (c, below, below, nullptr, n, g); high.run (c, above, nullptr, above, n, g); }
    };
    struct Strip
    {
        bool on = false;
        double late = 0.0;                                                  // seconds behind the hand
        int64_t at = 0, ahead = 0, lastYank = -1;                             // its place among the yanks, for its slips and (looking ahead) for Freeze
        double phase = 0.0, lump = 0.0; float next = 1.0f, lumpLong = 1.0f, lumpSize = 1.0f;
        Seen seen;                                                          // how it was at the end of the last step
        float level[2] {}, to[2] {}, hold = 0.0f, toHold = 0.0f, own = 0.0f, toOwn = 0.0f, in = 0.0f;   // gliding: its loudness left and right, how much of its band it takes out of the tape,
                                                                            // and whether it is pulled by a hand of its own or only sets that band's level and place
        float cutLow = 0.0f, cutHigh = 0.0f, low[kBlock / kStep] {}, high[kBlock / kStep] {};      // the line's edges, and those of its own rip through this block (tilted, they move), as filter corners
        Split bottom, top; Filter own4[4];                                   // its band cut out of the tape, and its own rip held to that band
        float dc[2] {}, glue = 0.0f; Filter hissHigh, hissLow;                // the glue's hiss: how much of it now
        int runs = 0;                                                        // its share of the spectrum, for Freeze
        std::array<float, kBlock> l {}, r {}, part {};
    };
    void setLines (bool jump) noexcept
    {
        double first = 0.0; for (const auto& l : p.lines) if (l.on) first = std::min (first, (double) l.offset);
        numStrips = 1;
        for (int i = 0; i < kStrips; ++i)
        {
            Strip& s = strips[(size_t) i]; const bool has = i == 0 || ((size_t) i <= p.lines.size() && p.lines[(size_t) i - 1].on);
            if (has && ! s.on) { s = {}; s.on = true; }
            if (has)
            {
                const StretchLine l = i > 0 ? p.lines[(size_t) i - 1] : StretchLine {};
                const double late = l.offset - first;
                if (late > s.late) { s.at = std::max<int64_t> (0, std::min (s.at, made) - 100); s.ahead = std::max<int64_t> (0, std::min (s.ahead, made) - 100); }      // dragged later: it looks back
                s.late = late;
                s.to[0] = l.level * std::sqrt (std::max (0.0f, 1.0f - l.pan)); s.to[1] = l.level * std::sqrt (std::max (0.0f, 1.0f + l.pan)); s.toHold = 1.0f;
                s.toOwn = i == 0 || std::fabs (late + first) > 0.0005 || std::fabs (l.tilt) > 0.002f || l.spray > 0.0f ? 1.0f : 0.0f;
            }
            else s.to[0] = s.to[1] = s.toHold = 0.0f;
            if (jump) { s.level[0] = s.to[0]; s.level[1] = s.to[1]; s.hold = s.in = s.toHold; s.own = s.toOwn; }
            if (s.on) numStrips = i + 1;
        }
        weigh();
    }
    float cornerOf (float hz) const noexcept { return std::tan (3.14159265f * std::min (0.45f, std::max (15.0f, hz) / sr)); }

    // ================================================================= one slip of the glue
    struct Grain { int wait = 0, left = 0, n = 0, src = 0; float c[4] {}, per = 0.0f, shift = 0.0f, l = 0.0f, r = 0.0f; int strip = 0; };
    struct Snap { int wait = 0, left = 0; float y1 = 0.0f, y2 = 0.0f, c1 = 0.0f, c2 = 0.0f, in = 0.0f, burst = 0.0f, l = 0.0f, r = 0.0f; int strip = 0; };
    static constexpr int kGrains = 160, kSnaps = 14;

    // when: samples into this block, and a fraction. The rip's pitch is only clean if a slip can fall between two samples.
    void slip (int si, float when, const Seen& s, float speed, float rate, float loud, const HitView& hit) noexcept
    {
        if (si > 0 && p.lines[(size_t) si - 1].spray > 0.0f) when += clip (p.lines[(size_t) si - 1].spray) * (float) (yankAt.grid.step * sr) * uni();
        const float v = std::min (1.0f, speed), A = (0.12f + 0.88f * std::sqrt (v)) * (0.6f + 0.65f * uni()) * loud * s.force;
        const int at = (int) when; const float frac = when - (float) at;
        if (numGrains < kGrains)
        {   // a grain of the hit, from where the playhead is
            const float seconds = std::min (std::max (0.0015f, p.grainMs * 0.001f * (0.25f + 0.75f * v)), 20.0f / rate);
            const double pos = std::max (1.0, (s.head + (double) ((uni() - 0.5f) * (0.002f + 0.004f * p.rasp) * p.rasp)) * sr);
            const int i = (int) pos; const float f = (float) (pos - i);
            const int n = std::min ((int) (seconds * sr), hit.final ? hit.len - i - 3 : (int) (seconds * sr));
            if (n > 8)
            {
                Grain& g = grains[(size_t) numGrains++];
                // it starts a fraction of a sample after `at`: read that much earlier
                float x = f - frac; g.src = i; if (x < 0.0f) { x += 1.0f; --g.src; }
                g.c[0] = ((-0.5f * x + 1.0f) * x - 0.5f) * x; g.c[1] = (1.5f * x - 2.5f) * x * x + 1.0f; g.c[2] = ((-1.5f * x + 2.0f) * x + 0.5f) * x; g.c[3] = (0.5f * x - 0.5f) * x * x;
                g.wait = at; g.left = n; g.n = 0; g.per = 1.0f / (float) n; g.shift = 1.0f - frac; g.strip = si;
                const float pan = place (1.5f * p.width), a = 1.25f * lift * A / std::sqrt (std::max (1.0f, rate * seconds));
                g.l = a * std::sqrt (1.0f - pan); g.r = a * std::sqrt (1.0f + pan);
            }
        }
        if (p.adhesive > 0.0f)
        {   // the glue: a burst of hiss from the threads that part, and now and then one that snaps, the big ones lower and longer
            if (at < kBlock) strips[(size_t) si].part[(size_t) at] += A;
            if (uni() < 0.45f)
            {
                Snap& q = snaps[(size_t) nextSnap]; nextSnap = (nextSnap + 1) % kSnaps;
                const float size = std::max (-0.9f, std::min (0.5f, 0.35f * bell())), hz = std::min (0.44f * sr, std::max (1300.0f, 3200.0f * bright * std::exp (0.6f * (v - 0.4f) - 0.5f * size + 0.4f * bell()))), w = 6.2831853f * hz / sr;
                const float die = (0.00034f + 0.00022f * std::exp (0.5f * size)) * std::sqrt (3000.0f / hz), r = std::exp (-1.0f / (die * sr)), pan = place (1.3f * p.width);
                q.c1 = 2.0f * r * std::cos (w); q.c2 = -r * r; q.in = std::sin (w);
                q.burst = 0.42f * clip (p.adhesive) * snapLevel * A * std::exp (size); q.l = std::sqrt (1.0f - pan); q.r = std::sqrt (1.0f + pan);
                q.wait = at; q.left = (int) (9.0f * die * sr) + 32; q.strip = si;
            }
        }
        if (at < kBlock) knock[(size_t) at] += A;           // and a knock on the roll and the loose strip
    }
    float place (float width) noexcept { return std::min (1.0f, std::max (-1.0f, (uni() * 2.0f - 1.0f) * width)); }

    // ================================================================= sixteen samples of the hand
    void step (int s, const HitView& hit) noexcept
    {
        const double t = (double) (now + s + kStep) / sr; const float dt = (float) kStep / sr, tear = clip (p.tear), grit = clip (p.grit), rasp = clip (p.rasp);
        for (int i = 0; i < numStrips; ++i)
        {
            Strip& S = strips[(size_t) i]; if (! S.on) continue;
            const StretchLine* line = i > 0 && (size_t) i <= p.lines.size() ? &p.lines[(size_t) i - 1] : nullptr;
            const double tilt = line != nullptr ? line->tilt : 0.0;
            const Seen e = look (t - S.late, S.at, std::fabs (tilt));
            if (line != nullptr) band (S, *line, e, s / kStep);
            if (S.own <= 0.0f && S.toOwn <= 0.0f) { S.seen = e; S.lastYank = e.yank; continue; }
            const float v = 0.5f * (S.seen.speed + e.speed); const bool pulling = e.pulling || S.seen.pulling, jerk = e.pulling && e.yank != S.lastYank;
            if (levels[Tape] > 0.0f && e.begun) drag (S, e, s, hit);
            if (jerk)
            {
                S.lastYank = e.yank; S.lump = 0.0; S.lumpSize = 1.15f; S.lumpLong = 1.0f;       // it begins with a crack
                if (i == 0) { throwTo = p.panRandom * yank (e.yank).side; jerkLeft = jerkLong = (int) (0.0013f * sr); jerkForce = e.force; }
            }
            // ---- lumps: the front sticks as a whole, gives, and runs until the strip is slack again
            float lumpLoud = 1.0f, lumpFast = 1.0f;
            if (pulling && tear > 0.0f)
            {
                S.lump += 150.0f * std::pow (0.34f, tear) * (0.45f + 0.55f * v) * dt / S.lumpLong;
                if (S.lump >= 1.0) { S.lump -= std::floor (S.lump); S.lumpLong = std::exp (0.32f * (0.4f + grit) * bell()); S.lumpSize = std::max (0.35f, 1.0f + 0.35f * (0.3f + grit) * bell()); }
                const float u = (float) S.lump, deep = std::pow (tear, 0.6f);
                lumpLoud = (1.0f - deep) + deep * 2.4f * std::exp (-4.0f * u) * S.lumpSize; lumpFast = 1.0f + deep * (0.8f * std::exp (-3.0f * u) - 0.3f);
            }
            // ---- the slips in these sixteen samples
            const bool idle = ! e.begun || (S.at >= made && ! pulling);         // not stuck yet, or all of it is off
            const float speed = std::max (pulling ? v : 0.0f, 0.006f + 0.05f * clip (p.creep));
            const float rate = std::min (6000.0f, p.screechHz * speed * lumpFast), inc = rate * dt;
            if (! idle)
            {
                const float loud = (pulling ? lumpLoud * (1.0f + 1.6f * p.snap * std::exp (-6.0f * e.into)) : 1.0f);
                S.phase += inc;
                while (S.phase >= S.next)
                {
                    const double past = S.phase - S.next; S.phase = past;
                    const float slow = 1.0f - std::min (1.0f, speed), uneven = 0.006f + 0.34f * rasp * rasp + 0.1f * rasp + 0.16f * grit * grit + 0.7f * slow * slow * (0.15f + 0.5f * rasp + grit);
                    S.next = std::min (2.5f, std::max (0.25f, 1.0f + uneven * bell()));
                    slip (i, (float) s + (float) kStep * std::max (0.0f, 1.0f - (float) past / inc), e, speed, rate, loud, hit);
                }
            }
            S.seen = e;
        }
    }
    // The edges of a line's band. Tilted, it is a narrower band that runs from one end to the other with every yank.
    void band (Strip& S, const StretchLine& l, const Seen& e, int k) noexcept
    {
        float lo = std::min (l.fLo, l.fHi), hi = std::max (l.fLo, l.fHi); S.cutLow = cornerOf (lo); S.cutHigh = cornerOf (hi);
        if (std::fabs (l.tilt) > 0.002f)
        {
            const float part = std::max (0.25f, p.slipMs / (p.slipMs + 1000.0f * std::fabs (l.tilt))), u = e.pulling ? e.into : 1.0f, c = (l.tilt > 0.0f ? u : 1.0f - u) * (1.0f - part), oct = std::log2 (std::max (1.01f, hi / lo));
            lo *= std::exp2 (oct * c); hi = lo * std::exp2 (oct * part);
        }
        S.low[k] = cornerOf (lo); S.high[k] = cornerOf (hi);
    }
    // Tape: the hit read at the playhead, its pitch following the speed; no motion, no sound
    void drag (Strip& S, const Seen& e, int s, const HitView& hit) noexcept
    {
        const double d = (e.head - S.seen.head) / kStep; if (d <= 0.0 && ! e.pulling) return;
        const float a = levels[Tape] * std::sqrt (std::max (0.0f, std::min (1.5f, (float) (d * sr)))) * stillness (e);
        for (int j = 0; j < kStep; ++j)
        {
            const double q = (S.seen.head + d * (j + 1)) * sr;
            const float x = a * cubicAt (hit.l, hit.len, q), y = a * cubicAt (hit.r, hit.len, q);
            S.dc[0] += 0.0026f * (x - S.dc[0]); S.dc[1] += 0.0026f * (y - S.dc[1]);          // ~20 Hz: no thump from a tape that stops
            S.l[(size_t) (s + j)] += x - S.dc[0]; S.r[(size_t) (s + j)] += y - S.dc[1];
        }
    }
    // how loud a held sound still is: Hold fade lets it die away while the tape sticks, Snap kicks it back up
    float stillness (const Seen& e) const noexcept
    {
        const float fade = clip (p.holdFade);
        if (e.pulling) return 1.0f + 1.6f * p.snap * std::exp (-6.0f * e.into);
        return fade <= 0.0f ? 1.0f : std::exp (-e.stuck / (float) (yankAt.grid.step * (0.04 + 3.0 * (1.0 - fade) * (1.0 - fade))));
    }

    // ================================================================= sixty-four samples of everything
    void block (const HitView& hit) noexcept
    {
        doneL.fill (0.0f); doneR.fill (0.0f);
        if (ended) return;
        const double t = (double) now / sr;
        hear (hit);
        if (p.rush != 0.0f)
        {   // Rush needs to know how much tape there is
            const double all = tapeFor (p, bpm, (double) hit.len / sr);
            if (std::fabs (all - lasts) > 0.05 * all) { lasts = all; pullAgain(); }
        }
        pullUntil ((double) (now + kN / 2 + 2 * kBlock) / sr, hit);
        knock.fill (0.0f);
        for (int i = 0; i < numStrips; ++i) { strips[(size_t) i].l.fill (0.0f); strips[(size_t) i].r.fill (0.0f); strips[(size_t) i].part.fill (0.0f); }
        for (int s = 0; s < kBlock; s += kStep) step (s, hit);
        playGrains (hit); playGlue();
        gather();
        ringBody();
        // ---- the rip is as loud, on the whole, as the hit was where the playhead is
        double e = 0.0; float pk = 0.0f;
        for (size_t j = 0; j < kBlock; ++j) { e += (double) doneL[j] * doneL[j] + (double) doneR[j] * doneR[j]; pk = std::max (pk, std::max (std::fabs (doneL[j]), std::fabs (doneR[j]))); }
        const bool begun = t >= attack();
        if (begun && ! over && strips[0].seen.head < attack() + 0.3) { cameOut += 0.5 * e; wentIn += (double) nearLoud * nearLoud * kBlock; }
        outPeak = std::max (outPeak, pk);
        if (gain <= 0.0f) { raise (t, pk); gain = gainTo; } else raise (t, pk);
        const float from = gain, to = gainTo, peel0 = levels[Peel], peel1 = glide (Peel, p.peel);
        for (int j = 0; j < kBlock; ++j) { const float u = (float) (j + 1) / kBlock, g = (from + (to - from) * u) * (peel0 + (peel1 - peel0) * u); doneL[(size_t) j] *= g; doneR[(size_t) j] *= g; }
        gain = to;
        // ---- thrown to where this yank belongs
        if (thrown != 0.0f || throwTo != 0.0f)
        {
            const float was = thrown; thrown = std::fabs (throwTo - thrown) < 1.0e-3f ? throwTo : thrown + 0.55f * (throwTo - thrown);
            const float l0 = std::sqrt (1.0f - was), r0 = std::sqrt (1.0f + was), l1 = std::sqrt (1.0f - thrown), r1 = std::sqrt (1.0f + thrown);
            for (int j = 0; j < kBlock; ++j) { const float u = (float) (j + 1) / kBlock; doneL[(size_t) j] *= l0 + (l1 - l0) * u; doneR[(size_t) j] *= r0 + (r1 - r0) * u; }
        }
        // ---- under it, what is held; before it, the hit's own attack
        const float hold0 = levels[Freeze], hold1 = glide (Freeze, p.freeze);
        if (frames != nullptr && (hold0 > 0.0f || hold1 > 0.0f))
        {
            if ((now & (kHop - 1)) == 0) freezeFrame (hit);
            for (int j = 0; j < kBlock; ++j) { const size_t o = (size_t) ((now + j) & (2 * kN - 1)); const float g = hold0 + (hold1 - hold0) * (float) (j + 1) / kBlock; doneL[(size_t) j] += g * ola[0][o]; doneR[(size_t) j] += g * ola[1][o]; ola[0][o] = ola[1][o] = 0.0f; }
        }
        glide (Tape, p.tape);
        push();
        if (p.lowCut > 20.5f || cutAt > 20.5f) { cutAt += 0.12f * (p.lowCut - cutAt); if (std::fabs (cutAt - p.lowCut) < 0.05f) cutAt = p.lowCut; cutLow.run (doneL.data(), doneR.data(), kBlock, cornerOf (cutAt), true); }
        const int fade = std::max (1, (int) (0.004f * sr)), last = std::min (hit.len, (int) (attack() * sr) + fade);
        for (int j = 0; j < kBlock && now + j < last; ++j) { const float w = std::min (1.0f, (float) (last - (now + j)) / (float) fade); doneL[(size_t) j] += w * hit.l[now + j]; doneR[(size_t) j] += w * hit.r[now + j]; }
        // ---- the gate, the decay, the level
        const double closes = gate() > 0.0 ? std::min (gate(), StretchParams::kLongest) : StretchParams::kLongest;
        const float env0 = envelope; envelope = t > closes ? envelope * std::exp (-(float) kBlock / sr * 6.9f / std::max (0.02f, p.decayMs / 1000.0f)) : envelope + 0.2f * (1.0f - envelope);
        const float wet0 = levels[Wet], wet1 = glide (Wet, p.wet), g0 = env0 * wet0, g1 = envelope * wet1; pk = 0.0f;
        for (int j = 0; j < kBlock; ++j) { const float g = g0 + (g1 - g0) * (float) (j + 1) / kBlock; doneL[(size_t) j] *= g; doneR[(size_t) j] *= g; pk = std::max (pk, std::max (std::fabs (doneL[(size_t) j]), std::fabs (doneR[(size_t) j]))); }
        now += kBlock;
        // ---- all of it is off, and it has rung out
        const bool off = over && t > lastEnd + strips[0].late + 0.6;
        quiet = pk < 2.0e-5f ? quiet + 1 : 0;
        if ((off && quiet * kBlock > (int) (0.05f * sr)) || envelope < 1.0e-4f || t > limit() + 4.0) ended = true;
    }
    enum Level : size_t { Peel, Freeze, Tape, Wet, Drive, kLevels };
    float glide (Level k, float to) noexcept { levels[k] += 0.25f * (to - levels[k]); if (std::fabs (to - levels[k]) < 1.0e-4f) levels[k] = to; return levels[k]; }

    // Drive: soft at first, then flat on top, and a little more on one side than on the other. As loud as before, or nearly.
    void push() noexcept
    {
        const float was = levels[Drive], is = glide (Drive, p.drive); if (was <= 0.0f && is <= 0.0f) { lean[0] = lean[1] = 0.0f; return; }
        const float ref = std::max (1.0e-5f, 0.8f * hitPeak); float g[2], out[2];
        for (int e = 0; e < 2; ++e) { const float d = e == 0 ? was : is; g[e] = (1.0f + 15.0f * d * d + 3.0f * d) / ref; out[e] = ref / (1.0f + 1.7f * d + 2.5f * d * d); }
        for (int c = 0; c < 2; ++c)
        {
            float* x = c == 0 ? doneL.data() : doneR.data(); float low = lean[c];
            for (int j = 0; j < kBlock; ++j)
            {
                const float u = (float) (j + 1) / kBlock, mix = std::min (1.0f, 6.0f * (was + (is - was) * u)), v = x[j] * (g[0] + (g[1] - g[0]) * u), w = v + 0.18f * v * v / (1.0f + std::fabs (v));
                const float y = (out[0] + (out[1] - out[0]) * u) * (w / std::sqrt (1.0f + w * w)); low += 0.0033f * (y - low);          // (the lean leaves a slow offset: taken out)
                x[j] += mix * (y - low - x[j]);
            }
            lean[c] = low;
        }
    }

    // how loud the hit is on the whole (its first 0.3 s after the attack), and where the playhead is
    void hear (const HitView& hit) noexcept
    {
        const int from = (int) (attack() * sr), upTo = std::min (hit.len, from + (int) (0.3f * sr));
        if (heardTo < upTo)
        {
            if (heardTo < 0) heardTo = std::min (from, std::max (0, hit.len - 64));
            const float c = 1.0f - std::exp (-6.2831853f * 0.22f * std::max (100.0f, p.screechHz) / sr), c2 = 1.0f - std::exp (-6.2831853f * 1500.0f / sr);
            for (; heardTo < upTo; ++heardTo)
            {
                const float x = hit.l[heardTo], y = hit.r[heardTo]; loudSum += 0.5 * ((double) x * x + (double) y * y); hitPeak = std::max (hitPeak, std::max (std::fabs (x), std::fabs (y)));
                slowWave += c * (0.5f * (x + y) - slowWave); slowSum += (double) slowWave * slowWave;
                sharpWave += c2 * (0.5f * (x + y) - sharpWave); const float s = 0.5f * (x + y) - sharpWave; sharpSum += (double) s * s;
            }
            // 0: a quarter of it or more is above 1.5 kHz (a snare, a hat); 1: next to nothing is (a kick)
            dull = clip ((float) ((-10.0 * std::log10 (std::max (1.0e-6, sharpSum / std::max (1.0e-12, loudSum))) - 7.0) / 14.0));
            // Grains that follow each other faster than a wave swings add up; how much of the hit is that slow says how loud the rip will be.
            const float many = std::max (1.0f, std::min (20.0f, 0.66f * p.screechHz * p.grainMs * 0.0007f)), slow = (float) std::min (1.0, slowSum / std::max (1.0e-12, loudSum));
            together = std::sqrt (1.0f - slow + slow * many);
            hitLoud = (float) std::sqrt (loudSum / std::max (1, upTo - std::min (from, std::max (0, hit.len - 64)))) + 1.0e-9f;
        }
        const int c = (int) (strips[0].seen.head * sr), a = std::max (0, c - (int) (0.004f * sr)), b = std::min (hit.len, c + (int) (0.012f * sr));
        double e = 0.0; int n = 0; for (int i = a; i < b; i += 4, ++n) e += 0.5 * ((double) hit.l[i] * hit.l[i] + (double) hit.r[i] * hit.r[i]);
        nearLoud = n > 0 ? (float) std::sqrt (e / n) : 0.0f;
        const float left = std::min (2.0f, nearLoud / hitLoud), gone = std::min (1.25f, 0.38f + 0.62f * std::sqrt (left));      // the hit fades; the tape is still being pulled
        lift = std::min (2.8f, std::pow (std::max (0.02f, std::min (1.0f, left)), -0.3f));                                      // ... and its last part is brought forward a little
        snapLevel = 5.2f * (1.0f + 2.4f * dull) * hitLoud * gone * std::sqrt (900.0f / std::max (100.0f, p.screechHz)); bodyLevel = hitLoud * gone;
    }
    // The rip's level: as it was the last time, or worked out as it plays; and never much above the hit's own loudest moment.
    void raise (double t, float peakNow) noexcept
    {
        const float duty = std::min (6.0f, std::max (1.0f, (float) yankAt.grid.step * 1000.0f / std::max (5.0f, p.slipMs)));
        const float guess = prior > 0.0f ? prior : 1.5f * std::sqrt (duty) / together, top = 1.35f * hitPeak;
        gainTo = guess;
        if (cameOut > 1.0e-12 && outPeak > 1.0e-6f)
        {
            const float target = std::min ({ 12.0f, (float) std::sqrt (wentIn / cameOut), top / outPeak }), trust = std::min (1.0f, (float) (t - attack()) / 0.5f);
            if (trust > 0.2f) measured = target;
            if (! fixed) gainTo = guess * std::pow (std::max (0.05f, target) / guess, std::max (0.0f, trust));
        }
        gainTo = gain <= 0.0f ? gainTo : gain + 0.12f * (gainTo - gain);
        if (! fixed && peakNow * gainTo > top) { gainTo = top / peakNow; if (gain > gainTo) gain = gainTo; }
    }

    void playGrains (const HitView& hit) noexcept
    {
        const float bite = 0.8f * dull;                       // a dull hit is cut with a sharper edge: the slips of a kick are heard too
        for (int k = 0; k < numGrains;)
        {
            Grain& g = grains[(size_t) k];
            if (g.wait >= kBlock) { g.wait -= kBlock; ++k; continue; }
            const int j0 = g.wait, m = std::min (kBlock - j0, g.left), at = g.src + g.n;
            const int can = std::min (m, hit.len - at - 3);                      // (a hit still coming in may not be there yet)
            if (can > 0 && at >= 1)
            {
                Strip& S = strips[(size_t) g.strip];
                const float* __restrict pl = hit.l + at; const float* __restrict pr = hit.r + at;
                float* __restrict ol = S.l.data() + j0; float* __restrict or_ = S.r.data() + j0;
                const float c0 = g.c[0], c1 = g.c[1], c2 = g.c[2], c3 = g.c[3], u0 = ((float) g.n + g.shift) * g.per, per = g.per, gl = g.l, gr = g.r;
                for (int j = 0; j < can; ++j)
                {   // a smooth hump with a little bite at the front; the sharper one is there at once
                    const float u = u0 + per * (float) j, d = 1.0f - u, h = 4.0f * u * d, d2 = d * d, d6 = d2 * d2 * d2, w = (1.0f - bite) * h * h * (1.0f + 1.5f * d2) + bite * 2.3f * d2 * (1.0f - d6 * d6 * d6);
                    ol[j] += gl * w * (c0 * pl[j - 1] + c1 * pl[j] + c2 * pl[j + 1] + c3 * pl[j + 2]);
                    or_[j] += gr * w * (c0 * pr[j - 1] + c1 * pr[j] + c2 * pr[j + 1] + c3 * pr[j + 2]);
                }
            }
            g.wait = 0; g.n += m; g.left -= m;
            if (g.left <= 0) grains[(size_t) k] = grains[(size_t) --numGrains]; else ++k;
        }
    }
    void playGlue() noexcept
    {
        // ---- the hiss: noise that every slip lets through for a moment, brighter the faster the tape comes off
        const float die = std::exp (-1.0f / (0.0007f * sr)), level = clip (p.adhesive) * snapLevel * (0.72f + 0.9f * clip (p.rasp)), side = p.width;
        for (int i = 0; i < numStrips; ++i)
        {
            Strip& S = strips[(size_t) i]; bool any = S.glue > 1.0e-4f; for (const float x : S.part) any = any || x > 0.0f;
            if (! any || level <= 0.0f) { S.glue = 0.0f; continue; }
            float l[kBlock], r[kBlock];
            for (int j = 0; j < kBlock; ++j)
            {
                S.glue = S.glue * die + S.part[(size_t) j]; const float a = level * S.glue, m = 2.0f * uni() - 1.0f, s = side * (2.0f * uni() - 1.0f);
                l[j] = a * (m + s); r[j] = a * (m - s);
            }
            const float v = std::min (1.0f, S.seen.speed); S.hissHigh.run (l, r, kBlock, cornerOf (bright * (1500.0f + 1300.0f * v)), true); S.hissLow.run (l, r, kBlock, cornerOf (bright * (4200.0f + 5200.0f * v)), false);
            for (int j = 0; j < kBlock; ++j) { S.l[(size_t) j] += l[j]; S.r[(size_t) j] += r[j]; }
        }
        // ---- the snaps
        bool any = false; for (const auto& q : snaps) any = any || q.left > 0;
        if (! any) return;
        float noise[kBlock * 2]; for (auto& h : noise) h = 2.0f * uni() - 1.0f;
        const float keep = std::exp (-1.0f / (0.0001f * sr));
        for (int k = 0; k < kSnaps; ++k)
        {
            Snap& q = snaps[(size_t) k]; if (q.left <= 0) continue;
            if (q.wait >= kBlock) { q.wait -= kBlock; continue; }
            Strip& S = strips[(size_t) q.strip]; const int j0 = q.wait, m = std::min (kBlock - j0, q.left);
            for (int j = 0; j < m; ++j)
            {
                const float y = q.c1 * q.y1 + q.c2 * q.y2 + q.in * q.burst * (0.45f + 1.4f * noise[j + 4 * k]);
                q.y2 = q.y1; q.y1 = y; q.burst *= keep;
                S.l[(size_t) (j0 + j)] += q.l * y; S.r[(size_t) (j0 + j)] += q.r * y;
            }
            q.wait = 0; q.left -= m;
        }
    }
    // The strips together: every line cuts its band out of the tape and puts its own in its place.
    void gather() noexcept
    {
        Strip& main = strips[0];
        for (int i = 1; i < numStrips; ++i)
        {
            Strip& S = strips[(size_t) i]; if (! S.on) continue;
            auto towards = [] (float& x, float to, float k) { const float was = x; x += k * (to - x); if (std::fabs (to - x) < 1.0e-3f) x = to; return was; };
            const float own = towards (S.own, S.toOwn, 0.15f), hold = towards (S.hold, S.toHold, 0.2f), in = towards (S.in, S.toHold > 0.0f || S.hold > 0.02f ? 1.0f : 0.0f, 0.2f);
            for (int c = 0; c < 2; ++c)
            {
                auto& tape = c == 0 ? main.l : main.r; auto& rip = c == 0 ? S.l : S.r; auto& out = c == 0 ? doneL : doneR;
                const float level = towards (S.level[c], S.to[c], 0.2f);
                float below[kBlock], band[kBlock], above[kBlock];
                for (int k = 0; k < kBlock / kStep; ++k)
                {
                    const int o = k * kStep; const float lo = S.low[k], hi = S.high[k];
                    S.bottom.run (c, tape.data() + o, below + o, above + o, kStep, S.cutLow); S.top.run (c, above + o, band + o, above + o, kStep, S.cutHigh);
                    float* x = rip.data() + o;
                    S.own4[0].run (c, x, nullptr, x, kStep, lo); S.own4[1].run (c, x, nullptr, x, kStep, lo); S.own4[2].run (c, x, x, nullptr, kStep, hi); S.own4[3].run (c, x, x, nullptr, kStep, hi);
                }
                for (int j = 0; j < kBlock; ++j)
                {
                    const size_t n = (size_t) j; const float u = (float) (j + 1) / kBlock, o = own + (S.own - own) * u, h = hold + (S.hold - hold) * u, w = in + (S.in - in) * u, a = level + (S.level[c] - level) * u;
                    tape[n] += w * (below[j] + above[j] + (1.0f - h) * band[j] - tape[n]);
                    out[n] += w * a * (o * rip[n] + (1.0f - o) * band[j]);
                }
            }
            if (S.toHold == 0.0f && S.in <= 0.0f) S.on = false;
        }
        for (size_t j = 0; j < kBlock; ++j) { doneL[j] += main.l[j]; doneR[j] += main.r[j]; }
        while (numStrips > 1 && ! strips[(size_t) numStrips - 1].on) --numStrips;
    }

    // ================================================================= the roll and the loose strip
    static constexpr int kRoll = RollBody::kMost, kStrings = 4;
    struct Core { std::array<float, kRoll> y1 {}, y2 {}; std::array<float, kStrings> s1 {}, s2 {}, c {}; };
    void setBodies() noexcept
    {
        static const RollBody cardboard; const RollBody& b = rolls != nullptr && numRolls > 0 ? rolls[std::max (0, std::min (numRolls - 1, p.rollBody))] : cardboard;
        const float size = std::max (0.25f, p.rollSize); double power = 0.0;
        for (size_t k = 0; k < (size_t) kRoll; ++k)
        {
            const float hz = (int) k < b.count ? b.hz[k] / size : 0.0f; const bool heard = hz > 45.0f && hz < 0.45f * sr;
            const float fall = std::max (1.0f / (0.030f + 0.075f * std::min (1.0f, hz / 1200.0f)), b.fall[k]), r = std::exp (-fall / sr), w = 6.2831853f * hz / sr, side = (k & 1 ? 0.45f : -0.45f) * clip (p.width);
            const float a = heard ? b.level[k] * hz / (hz + 500.0f) : 0.0f;                   // held in a hand: its lows are short and weak
            rollC1[k] = heard ? 2.0f * r * std::cos (w) : 0.0f; rollC2[k] = heard ? -r * r : 0.0f; rollIn[k] = heard ? std::sin (w) : 0.0f;
            rollL[k] = a * (1.0f - side); rollR[k] = a * (1.0f + side); power += (double) a * a * sr / (4.0 * fall);
        }
        // as loud beside the grains for every body: worked out for slips at two thirds of the screech
        slipPower = 0.66f * std::max (60.0f, p.screechHz) / sr; bright = std::pow (std::max (60.0f, p.screechHz) / 900.0f, 0.35f);
        rollGain = power > 0.0 ? (float) (1.0 / std::sqrt (power * slipPower)) : 0.0f;
    }
    void ringBody() noexcept
    {
        std::array<float, kBlock> x;
        for (int j = 0; j < kBlock; ++j)
        {   // every slip knocks on it, and the jerk a yank begins with pushes it
            x[(size_t) j] = 0.62f * knock[(size_t) j];
            if (jerkLeft > 0) { const float s = std::sin (3.14159265f * (float) jerkLeft / (float) jerkLong); x[(size_t) j] += jerkForce * 0.46f * s * s; --jerkLeft; }
        }
        if (p.roll > 0.0f || rolling > 0)
        {
            rolling = p.roll > 0.0f ? (int) (0.5f * sr) : rolling - kBlock;
            const float g = 0.36f * p.roll * rollGain * bodyLevel;
            auto& C = core;
            for (int j = 0; j < kBlock; ++j)
            {
                const float in = g * x[(size_t) j]; float l = 0.0f, r = 0.0f;
                for (size_t k = 0; k < (size_t) kRoll; ++k)
                {
                    const float y = rollC1[k] * C.y1[k] + rollC2[k] * C.y2[k] + rollIn[k] * in;
                    C.y2[k] = C.y1[k]; C.y1[k] = y; l += rollL[k] * y; r += rollR[k] * y;
                }
                doneL[(size_t) j] += l; doneR[(size_t) j] += r;
            }
        }
        if (p.strip > 0.0f)
        {   // a ribbon, not a string: broad, a little out of tune with itself, higher as it tightens
            static constexpr float part[kStrings] = { 1.0f, 2.07f, 3.21f, 4.42f };
            const float g = 0.32f * p.strip * bodyLevel / std::sqrt (slipPower * sr / 200.0f);
            for (size_t k = 0; k < (size_t) kStrings; ++k)
            {
                const float hz = 170.0f * (1.0f + 2.4f * strips[0].seen.tight) * part[k], w = 6.2831853f * std::min (hz, 0.45f * sr) / sr, r = std::exp (-(60.0f + 34.0f * (float) k) / sr);
                const float to = 2.0f * r * std::cos (w), from = core.c[k] == 0.0f ? to : core.c[k], c2 = -r * r, in = std::sin (w) / (float) (k + 1); core.c[k] = to;
                float y1 = core.s1[k], y2 = core.s2[k];
                for (int j = 0; j < kBlock; ++j)
                {
                    const float y = (from + (to - from) * (float) (j + 1) / kBlock) * y1 + c2 * y2 + in * g * x[(size_t) j];
                    y2 = y1; y1 = y; doneL[(size_t) j] += y; doneR[(size_t) j] += y;
                }
                core.s1[k] = y1; core.s2[k] = y2;
            }
        }
    }

    // ================================================================= Freeze: the hit's spectrum where the playhead stands
    // A frame is read from the hit every 256 samples of it, as the playhead gets there, and kept. A frame of sound is made
    // every 256 samples of time from the one at the playhead, each partial turned on by as much as it turns in that time.
    // How much that is, two neighbouring frames of the hit tell without any trigonometry: it is the angle between them.
    static constexpr int kN = LiveFft::kN, kBins = kN / 2 + 1, kHop = 256;
    struct Run { int from = 1, to = 1; int64_t shown = -1; float late = 0.0f; };                                  // bins from .. to, the frame they show, and how late they are
    static constexpr int kRuns = 260;
    Run& run (int strip, int k) noexcept { return spectrum[(size_t) (strip * kRuns + k)]; }
    float* frame (int64_t i) noexcept { return frames + (size_t) (i & (kFrames - 1)) * 4 * kBins; }                // left re, left im, right re, right im
    float* turnRe (int strip) noexcept { return frames + (size_t) (kFrames * 4 + strip) * kBins; }                  // how far each partial has been turned
    float* turnIm (int strip) noexcept { return turnRe (kStrips + strip); }
    float* weight (int strip) noexcept { return turnRe (2 * kStrips + strip); }                                    // how much of each frequency a strip holds

    // Which strip holds how much of each frequency, and how late it comes there: in runs of neighbouring bins that are late alike.
    void weigh() noexcept
    {
        if (frames == nullptr) return;
        std::fill_n (weight (0), kBins, 1.0f); strips[0].runs = 1; run (0, 0) = { 1, kBins - 1, -1, 0.0f };
        uint32_t dice = p.seed * 31u + 7u;
        for (int i = 1; i < kStrips; ++i)
        {
            Strip& S = strips[(size_t) i]; S.runs = 0;
            if ((size_t) i > p.lines.size() || ! p.lines[(size_t) i - 1].on) continue;
            const auto& l = p.lines[(size_t) i - 1]; float* w = weight (i); float* rest = weight (0);
            const float lo = std::log2 (std::max (1.0f, std::min (l.fLo, l.fHi))), hi = std::max (lo + 0.01f, std::log2 (std::max (2.0f, std::max (l.fLo, l.fHi)))), e = 1.0f / std::max (0.05f, l.edge);
            const float spray = clip (l.spray) * (float) yankAt.grid.step, tilt = std::fabs (l.tilt);
            int from = kBins, to = 0;
            for (int b = 1; b < kBins - 1; ++b)
            {
                const float f = octave[(size_t) b], x = std::min (clip ((f - lo) * e + 0.5f), clip ((hi - f) * e + 0.5f));
                w[b] = std::min (x, rest[b]); rest[b] -= w[b];
                if (w[b] > 0.0f) { from = std::min (from, b); to = b + 1; }
            }
            // one run for the whole band; sprayed, a partial or so each (four bins); tilted, sixteen steps an octave
            for (int b = from; b < to && S.runs < kRuns;)
            {
                int end = to;
                if (spray > 0.0f) end = std::min (to, b + std::max (4, (to - from) / (kRuns - 2) + 1));
                else if (tilt > 0.0f) end = std::min (to, std::max (b + 4, (int) ((float) b * 1.0443f)));
                const float u = clip ((octave[(size_t) ((b + end) / 2)] - lo) / (hi - lo));
                dice = dice * 1664525u + 1013904223u;
                run (i, S.runs++) = { b, end, -1, tilt * (l.tilt > 0.0f ? u : 1.0f - u) + spray * (float) (dice >> 8) * (1.0f / 16777216.0f) };
                b = end;
            }
        }
    }
    void readFrame (int64_t i, const HitView& hit) noexcept
    {
        const auto& T = LiveFft::tables(); const int64_t from = i * kHop - kN / 2;
        for (int n = 0; n < kN; ++n)
        {
            const int64_t s = from + n; const bool in = s >= 0 && s < hit.len;
            re[(size_t) n] = in ? hit.l[s] * T.win[(size_t) n] : 0.0f; im[(size_t) n] = in ? hit.r[s] * T.win[(size_t) n] : 0.0f;
        }
        LiveFft::run (re.data(), im.data(), false);
        float* X = frame (i);
        for (int b = 0; b < kBins; ++b)
        {   // two real sounds in one transform
            const size_t k = (size_t) b, m = (size_t) ((kN - b) & (kN - 1));
            X[b] = 0.5f * (re[k] + re[m]); X[kBins + b] = 0.5f * (im[k] - im[m]); X[2 * kBins + b] = 0.5f * (im[k] + im[m]); X[3 * kBins + b] = 0.5f * (re[m] - re[k]);
        }
    }
    void freezeFrame (const HitView& hit) noexcept
    {
        const double centre = (double) (now + kN / 2) / sr; const int64_t last = hit.len / kHop;
        std::fill (re.begin(), re.end(), 0.0f); std::fill (im.begin(), im.end(), 0.0f);
        for (int i = 0; i < numStrips; ++i)
        {
            Strip& S = strips[(size_t) i]; if (! S.on) continue;
            float most = 0.0f; for (int k = 0; k < S.runs; ++k) most = std::max (most, run (i, k).late);
            (void) look (centre - S.late - most, S.ahead);                        // the earliest moment any of it is at: the readers start there
            for (int k = 0; k < S.runs; ++k)
            {
                Run& R = run (i, k); int64_t at = S.ahead; const Seen e = look (centre - S.late - R.late, at);
                const int64_t f = e.begun ? (int64_t) std::llround (e.head * sr / kHop) : -1;
                if (f < 0 || f > last) { R.shown = -1; continue; }
                for (int64_t n = std::max (frameHave + 1, f + 2 - kFrames); n <= f + 1; ++n) { readFrame (n, hit); frameHave = n; }
                if (f <= frameHave - kFrames + 1) { R.shown = -1; continue; }      // too far behind the others: its frame is gone
                turn (R, f, turnRe (i), turnIm (i));
                const float g = stillness (e); add (R, frame (f), turnRe (i), turnIm (i), weight (i), g * (i == 0 ? 1.0f : S.to[0]), g * (i == 0 ? 1.0f : S.to[1]));
            }
        }
        LiveFft::run (re.data(), im.data(), true);
        const auto& T = LiveFft::tables();
        const size_t o = (size_t) (now & (2 * kN - 1)), before = std::min ((size_t) kN, 2 * (size_t) kN - o);
        for (int c = 0; c < 2; ++c)
        {
            const float* y = c == 0 ? re.data() : im.data(); const float* w = T.win.data(); float* out = ola[(size_t) c].data();
            for (size_t n = 0; n < before; ++n) out[o + n] += (1.0f / 3.0f) * w[n] * y[n];
            for (size_t n = before; n < (size_t) kN; ++n) out[n - before] += (1.0f / 3.0f) * w[n] * y[n];
        }
    }
    // Every partial of a run turned on: by the angle from its frame to the next one, less the angle the playhead has moved over
    void turn (Run& R, int64_t f, float* tr, float* ti) noexcept
    {
        const float* X = frame (f);
        if (R.shown < 0 || R.shown <= frameHave - kFrames || std::abs ((int) (f - R.shown)) > 3)        // a start, a jump: the partials as they were there
        { std::fill (tr + R.from, tr + R.to, 1.0f); std::fill (ti + R.from, ti + R.to, 0.0f); }
        else
        {
            const float* N = frame (f + 1); const float* O = frame (R.shown);
            const float* x0 = X; const float* x1 = X + kBins; const float* x2 = X + 2 * kBins; const float* x3 = X + 3 * kBins;
            const float* n0 = N; const float* n1 = N + kBins; const float* n2 = N + 2 * kBins; const float* n3 = N + 3 * kBins;
            const float* o0 = O; const float* o1 = O + kBins; const float* o2 = O + 2 * kBins; const float* o3 = O + 3 * kBins;
            for (int b = R.from; b < R.to; ++b)
            {
                const float nx = n0[b] * x0[b] + n1[b] * x1[b] + n2[b] * x2[b] + n3[b] * x3[b], ny = n1[b] * x0[b] - n0[b] * x1[b] + n3[b] * x2[b] - n2[b] * x3[b];
                const float ox = o0[b] * x0[b] + o1[b] * x1[b] + o2[b] * x2[b] + o3[b] * x3[b], oy = o1[b] * x0[b] - o0[b] * x1[b] + o3[b] * x2[b] - o2[b] * x3[b];
                const float cx = nx * ox - ny * oy, cy = nx * oy + ny * ox, x = tr[b] * cx - ti[b] * cy, y = tr[b] * cy + ti[b] * cx;
                const float k = 1.0f / std::sqrt (x * x + y * y + 1.0e-36f); tr[b] = x * k; ti[b] = y * k;
            }
            for (int b = R.from; b < R.to; ++b) if (tr[b] * tr[b] + ti[b] * ti[b] < 0.5f) { tr[b] = 1.0f; ti[b] = 0.0f; }       // (nothing sounded there)
        }
        R.shown = f;
        if (R.to - R.from > 12) lockPartials (X, tr, ti, R.from, R.to);
    }
    // ... and added to the frame of sound: the left channel in its real part, the right one in the other
    void add (const Run& R, const float* X, const float* tr, const float* ti, const float* w, float gl, float gr) noexcept
    {
        const float* x0 = X; const float* x1 = X + kBins; const float* x2 = X + 2 * kBins; const float* x3 = X + 3 * kBins; float* a = re.data(); float* b = im.data();
        std::array<float, kBins> ur, ui;
        for (int k = R.from; k < R.to; ++k)
        {
            const float lr = gl * w[k] * (x0[k] * tr[k] - x1[k] * ti[k]), li = gl * w[k] * (x0[k] * ti[k] + x1[k] * tr[k]);
            const float rr = gr * w[k] * (x2[k] * tr[k] - x3[k] * ti[k]), ri = gr * w[k] * (x2[k] * ti[k] + x3[k] * tr[k]);
            a[k] += lr - ri; b[k] += li + rr; ur[(size_t) k] = lr + ri; ui[(size_t) k] = rr - li;
        }
        for (int k = R.from; k < R.to; ++k) { a[kN - k] += ur[(size_t) k]; b[kN - k] += ui[(size_t) k]; }
    }
    // The bins around a partial turn together with it: the sound stays solid instead of dissolving into a chorus.
    void lockPartials (const float* X, float* tr, float* ti, int first, int end) noexcept
    {
        std::array<float, kBins> m; const float* x0 = X; const float* x1 = X + kBins; const float* x2 = X + 2 * kBins; const float* x3 = X + 3 * kBins;
        for (int b = first; b < end; ++b) m[(size_t) b] = x0[b] * x0[b] + x1[b] * x1[b] + x2[b] * x2[b] + x3[b] * x3[b];
        int peak = -1, from = first;
        for (int b = first + 2; b < end - 2; ++b)
        {
            const float x = m[(size_t) b];
            if (! (x > m[(size_t) b - 1] && x >= m[(size_t) b + 1] && x > m[(size_t) b - 2] && x >= m[(size_t) b + 2])) continue;
            const int upTo = peak < 0 ? first : (peak + b) / 2 + 1;
            for (int k = from; k < upTo; ++k) { tr[k] = tr[peak]; ti[k] = ti[peak]; }
            from = upTo; peak = b;
        }
        if (peak > 0) for (int k = from; k < end; ++k) { tr[k] = tr[peak]; ti[k] = ti[peak]; }
    }

    // ================================================================= state
    float sr = 48000.0f; const RollBody* rolls = nullptr; int numRolls = 0; float* frames = nullptr;
    StretchParams p; double bpm = 120.0, hitTime = 0.0; uint32_t rng = 1;
    int64_t now = 0; int given = kBlock, quiet = 0; bool ended = true; float envelope = 1.0f;
    std::array<float, kLevels> levels {};
    std::array<float, kBlock> doneL {}, doneR {}, knock {};
    // the hand
    std::array<Yank, kYanks> yanks {}; int64_t made = 0, nextStep = 0; bool over = false; double lastDue = 0.0, lastEnd = 0.0, headThere = 0.0, lasts = 1.0; YankGrid yankAt;
    std::array<Strip, kStrips> strips {}; int numStrips = 1;
    std::array<Grain, kGrains> grains {}; int numGrains = 0;
    std::array<Snap, kSnaps> snaps {}; int nextSnap = 0;
    // the roll and the loose strip
    Core core; std::array<float, kRoll> rollC1 {}, rollC2 {}, rollIn {}, rollL {}, rollR {}; float rollGain = 0.0f, slipPower = 0.01f, bright = 1.0f, jerkForce = 1.0f; int jerkLeft = 0, jerkLong = 1, rolling = 0;
    // how loud
    int heardTo = -1; float slowWave = 0.0f, sharpWave = 0.0f, dull = 0.0f, together = 1.0f; double loudSum = 0.0, slowSum = 0.0, sharpSum = 0.0, wentIn = 0.0, cameOut = 0.0; float hitLoud = 0.0f, hitPeak = 0.0f, nearLoud = 0.0f, lift = 1.0f, snapLevel = 0.0f, bodyLevel = 0.0f, outPeak = 0.0f;
    float thrown = 0.0f, throwTo = 0.0f, cutAt = 20.0f; Filter cutLow; std::array<float, 2> lean {};             // Pan random, Low cut, Drive
    float gain = 1.0f, gainTo = 1.0f, prior = 0.0f, measured = 0.0f; bool fixed = false;
    // Freeze
    int64_t frameHave = -1; std::array<Run, (size_t) (kStrips * kRuns)> spectrum {}; std::array<float, kN> re {}, im {}; std::array<std::array<float, 2 * kN>, 2> ola {}; std::array<float, kBins> octave {};
};

// The same effect, made ahead of time into a buffer: for a box of the Sample view, a picture, the effect as a plug-in of
// its own. It is played through twice, so its level is right from the first moment.
class FrictionStretch
{
public:
    void render (const StretchParams& settings, double bpm, double hitTime, double barStart, const float* inL, const float* inR, int inLen, float fs,
                 std::vector<float>& outL, std::vector<float>& outR, const RollBody* rolls = nullptr, int numRolls = 0, double seconds = StretchParams::kLongest + 1.0)
    {
        outL.clear(); outR.clear(); heads.clear();
        if (inLen < 16) return;
        auto live = std::make_unique<LiveFriction>(); live->prepare (fs, rolls, numRolls);
        std::vector<float> memory (LiveFriction::frameMemory());
        const HitView hit { inL, inR, inLen, true };
        std::array<float, LiveFriction::kBlock> l, r; float level = 0.0f;
        for (int pass = 0; pass < 2; ++pass)
        {
            live->start (settings, bpm, hitTime - barStart, level, pass == 1, memory.data());
            const size_t most = (size_t) (seconds * fs);
            for (size_t n = 0; ! live->finished() && n < most; n += l.size())
            {
                live->process (l.data(), r.data(), (int) l.size(), hit);
                if (pass == 0) { if (n > (size_t) (2.0f * fs)) break; continue; }
                outL.insert (outL.end(), l.begin(), l.end()); outR.insert (outR.end(), r.begin(), r.end()); heads.push_back ((float) live->playhead());
            }
            level = live->measuredGain();
        }
    }
    // where the playhead was in the hit, in seconds, every 64 samples
    const std::vector<float>& playhead() const noexcept { return heads; }
private:
    std::vector<float> heads;
};
} // namespace nb
