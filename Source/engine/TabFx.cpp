// The effects a tab can be sent to: what each is called, what its knobs do, and how a knob's 0..1 reaches it.
// In a file of its own because the Airwindows code is large: it is compiled once, for every program that uses it.
#define _USE_MATH_DEFINES
#include "TabFx.h"
#include "../dsp/GameSpace.h"
#include "../dsp/airwindows/ClearCoat.h"
#include "../dsp/airwindows/CloudCoat.h"
#include "../dsp/airwindows/CrunchCoat.h"
#include "../dsp/airwindows/Echojam.h"
#include "../dsp/airwindows/Galactic3.h"
#include "../dsp/airwindows/Infinity2.h"
#include "../dsp/airwindows/PitchDelay.h"
#include "../dsp/airwindows/PurestEcho.h"
#include "../dsp/airwindows/TapeDelay2.h"
#include "../dsp/airwindows/Verbity2.h"
#include "../dsp/airwindows/kCathedral5.h"
#include "../dsp/airwindows/kPlate140.h"
#include "../dsp/airwindows/kWoodRoom.h"
#include <cstdio>
#include <random>

namespace nb
{
// ------------------------------------------------------------------ names, knobs, starting values
const std::array<TabTime, kTabTimes>& tabTimes()
{
    static const std::array<TabTime, kTabTimes> t { {
        { "1/32", 0.125f }, { "1/16 triplet", 1.0f / 6.0f }, { "1/16", 0.25f }, { "1/8 triplet", 1.0f / 3.0f }, { "1/16 dotted", 0.375f },
        { "1/8", 0.5f }, { "1/4 triplet", 2.0f / 3.0f }, { "1/8 dotted", 0.75f }, { "1/4", 1.0f }, { "5/16", 1.25f }, { "1/2 triplet", 4.0f / 3.0f },
        { "1/4 dotted", 1.5f }, { "7/16", 1.75f }, { "1/2", 2.0f }, { "1/2 dotted", 3.0f }, { "1 bar", 4.0f } } };
    return t;
}

const std::array<TabKindInfo, kNumTabKinds>& tabKinds()
{
    using S = TabShow;
    using K = TabKnob;
    static const auto knobs = [] (K a = {}, K b = {}, K c = {}, K d = {}, K e = {}) { return std::array<K, kTabKnobs - 1> { a, b, c, d, e }; };
    static const TabKnob space { "SPACE", 0.5f, S::Pick17, "Which of its seventeen spaces, from the smallest to the largest." };
    static const TabKnob time8 { "TIME", 7.0f / 15.0f, S::Time, "How long until the sound comes back: a note value in time with the song, or milliseconds." };
    static const std::array<TabKindInfo, kNumTabKinds> k { {
        {},
        { "CloudCoat", "CloudCoat", false, true, -8.0f, "a soft, misty room", "A soft, blurred room that hangs behind the sound like mist.",
          knobs (space, K { "SUSTAIN", 0.5f, S::Percent, "How long the cloud hangs in the air." }) },
        { "ClearCoat", "ClearCoat", false, true, -6.0f, "a short, clean room", "A short, clean room: closeness and shine rather than a long tail.", knobs (space) },
        { "CrunchCoat", "CrunchCoat", false, true, 0.0f, "a short, gritty room", "The clean room run at a low rate, so its tail is gritty.",
          knobs (space, K { "SUSTAIN", 0.35f, S::Percent, "How long the room rings." }, K { "GRIT", 0.3f, S::Percent, "How low a rate the room runs at: higher is rougher and darker." }) },
        { "Galactic", "Galactic", false, true, -2.5f, "a huge, drifting space", "A very large, slowly drifting space. The older sound is gently pushed out by the new.",
          knobs (K { "FADE", 0.75f, S::Percent, "How quickly new sound pushes the old out." }, K { "BRIGHT", 0.6f, S::Percent, "How much of the top is kept." }, K { "DRIFT", 0.4f, S::Percent, "How far the space wanders out of tune." }, K { "GRIT", 0.0f, S::Percent, "How low a rate it runs at." }, K { "SIZE", 0.45f, S::Percent, "How large the space is." }) },
        { "Verbity", "Verbity", false, true, -4.5f, "a deep, dark hall", "A deep hall with a dark, dense tail.",
          knobs (K { "SIZE", 0.4f, S::Percent, "How large the hall is." }, K { "SUSTAIN", 0.45f, S::Percent, "How long it rings." }, K { "DARK", 0.4f, S::Percent, "How much of the top it swallows." }) },
        { "Infinity", "Infinity", false, true, 2.0f, "a tail that need not end", "A tail that can go on for as long as you like: turn LENGTH right up and it barely fades.",
          knobs (K { "BRIGHT", 0.7f, S::Percent, "How much of the top it takes in." }, K { "SIZE", 0.5f, S::Percent, "How large it is." }, K { "DAMPING", 0.3f, S::Percent, "How much duller the tail gets as it goes." }, K { "SMEAR", 0.7f, S::Percent, "How far each hit is smeared before it reaches the tail." }, K { "LENGTH", 0.5f, S::Percent, "How long the tail is; at the top it hardly ends." }) },
        { "Cathedral", "kCathedral", false, true, 4.0f, "a stone cathedral", "A stone cathedral, with its early echoes and its long tail.",
          knobs (K { "LENGTH", 0.35f, S::Percent, "How long it rings." }, K { "GRIT", 0.0f, S::Percent, "How low a rate it runs at." }, K { "BRIGHT", 0.5f, S::Percent, "How bright the tail is." }, K { "EARLY", 0.5f, S::Percent, "How loud its first echoes are." }, K { "PLACE", 0.5f, S::Percent, "Where you stand in it, from the front to the far end." }) },
        { "Plate", "kPlate", false, true, 3.5f, "a big steel plate", "A big steel plate: dense at once, bright, and smooth.",
          knobs (K { "LENGTH", 0.3f, S::Percent, "How long the plate rings." }, K { "GRIT", 0.0f, S::Percent, "How low a rate it runs at." }, K { "BEFORE", 0.0f, S::Percent, "The gap between the hit and the plate." }) },
        { "WoodRoom", "kWoodRoom", false, true, -6.5f, "a warm wooden room", "A warm wooden room, close around the sound.",
          knobs (K { "LENGTH", 0.5f, S::Percent, "How long it rings." }, K { "GRIT", 0.0f, S::Percent, "How low a rate it runs at." }, K { "BRIGHT", 0.5f, S::Percent, "How bright the tail is." }, K { "EARLY", 0.5f, S::Percent, "How loud its first echoes are." }, K { "PLACE", 0.5f, S::Percent, "Where you stand in it, from the front to the back." }) },
        { "GameRoom", "Game room", false, false, 3.5f, "a room from an old game", "The rough, wobbling rooms of late-nineties games: two short delays feeding themselves at a low rate.",
          knobs (K { "ROOM", 0.33f, S::Room, "Which of the sixteen rooms." }, K { "SIZE", 0.5f, S::Percent, "How large it is against how it was made." }, K { "DECAY", 0.5f, S::Percent, "How long it rings." }, K { "WOBBLE", 0.5f, S::Percent, "How far its walls move." }, K { "GRAIN", 0.7f, S::Percent, "How rough the low rate is left." }) },

        { "TapeDelay", "TapeDelay", true, true, 0.0f, "rounds off as it repeats", "A tape echo that rounds the sound off each time it comes back.",
          knobs (time8, K { "REPEATS", 0.55f, S::Percent, "How many times it comes back." }, K { "TONE", 0.55f, S::Percent, "The pitch the echoes are centred on." }, K { "FOCUS", 0.1f, S::Percent, "How narrow the echoes are around that pitch." }, K { "FLUTTER", 0.25f, S::Percent, "How unsteady the tape is." }) },
        { "PitchDelay", "PitchDelay", true, true, 6.0f, "climbs or falls as it repeats", "An echo that climbs or falls each time it comes back.",
          knobs (time8, K { "REPEATS", 0.4f, S::Percent, "How many times it comes back; from two thirds up it feeds itself." }, K { "TONE", 0.6f, S::Percent, "The pitch the echoes are centred on." }, K { "FOCUS", 0.1f, S::Percent, "How narrow the echoes are around that pitch." }, K { "PITCH", 0.68f, S::Pitch, "How far each echo moves from the last." }) },
        { "PurestEcho", "PurestEcho", true, true, 0.0f, "four clean echoes", "Four clean echoes, each with its own level, and nothing after them.",
          knobs (K { "TIME", 2.0f / 15.0f, S::Time, "The gap between one echo and the next: a note value, or milliseconds." }, K { "1ST", 0.0f, S::Percent, "How loud the first echo is." }, K { "2ND", 0.0f, S::Percent, "How loud the second echo is." }, K { "3RD", 0.8f, S::Percent, "How loud the third echo is." }, K { "4TH", 0.45f, S::Percent, "How loud the fourth echo is." }) },
        { "Echojam", "Echojam", true, true, 6.0f, "seventeen tangles of echoes", "Tangles of overlapping echoes, seventeen of them, that never line up twice.",
          knobs (K { "TANGLE", 0.5f, S::Pick17, "Which of the seventeen." }, K { "REPEATS", 0.4f, S::Percent, "How long it keeps going." }, K { "SPEED", 0.75f, S::Percent, "How quickly the echoes follow each other; slower is also rougher." }) },
        { "GameEcho", "Game echo", true, false, -2.0f, "one rough echo, duller each time", "One rough echo that grows duller each time, with its left side a little late.",
          knobs (time8, K { "REPEATS", 0.45f, S::Percent, "How many times it comes back." }, K { "DULLER", 0.5f, S::Percent, "How much duller each echo is than the last." }, K { "GRAIN", 0.7f, S::Percent, "How low a rate it runs at." }, K { "LATE", 0.3f, S::Percent, "How far the left side is behind the right." }) },
        { "BounceDelay", "Bounce Delay", true, false, -3.0f, "a ball's bounces, on the swung grid", "NeoBeat's bouncing ball over the whole tab: the echoes come closer together, land on the swung grid, and move away.",
          knobs (K { "FIRST", 8.0f / 15.0f, S::Time, "The first bounce: a note value, or milliseconds." }, K { "LANDS ON", 0.5f, S::Grid, "The grid the bounces land on." }, K { "BOUNCE", 0.75f, S::Percent, "How much of its height the ball keeps: higher means more bounces." }, K { "DISTANCE", 0.4f, S::Percent, "How far away it ends up: further is quieter and duller." }, K { "SPREAD", 0.6f, S::Percent, "How far to the sides it lands." }) },
    } };
    return k;
}

int tabKindOf (const std::string& id)
{
    for (int k = 1; k < kNumTabKinds; ++k) if (id == tabKinds()[(size_t) k].id) return k;
    return 0;
}

float newTabLevel (int kind) { return kind > 0 && kind < kNumTabKinds && tabKinds()[(size_t) kind].delay ? -4.0f : -5.0f; }

TabEffect newTabEffect (int kind, int place)
{
    TabEffect e;
    if (kind <= 0 || kind >= kNumTabKinds) return e;
    e.kind = kind;
    for (int i = 0; i < kTabKnobs - 1; ++i) e.p[(size_t) i] = tabKinds()[(size_t) kind].knobs[(size_t) i].start;
    // the first in a chain gives back only itself, because the tab's own sound is already beside it; one further
    // along keeps what the effect before it made
    e.p[kTabKnobs - 1] = place == 0 ? 1.0f : 0.5f;
    return e;
}

namespace
{
constexpr std::array<const char*, 5> kGridNames { "1/32", "1/16 triplet", "1/16", "1/8 triplet", "1/8" };
constexpr std::array<float, 5> kGridBeats { 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.5f };
int gridIndex (float v) noexcept { return std::max (0, std::min (4, (int) std::lround (v * 4.0f))); }
int pick (float v, int count) noexcept { return std::max (0, std::min (count - 1, (int) std::lround (v * (float) (count - 1)))); }
float gritRate (float v) noexcept { return 1.0f / (1.0f + 7.0f * std::max (0.0f, std::min (1.0f, v))); }          // the full rate down to an eighth of it
// PitchDelay moves its tape by 0.002 of the square of (Pitch - 0.5) x 61.8 for every step it plays
float pitchRatio (float v) noexcept { const float x = (v - 0.5f) * 61.8f; return 1.0f + 0.002f * x * std::fabs (x); }
}

std::string tabKnobText (const TabEffect& e, int knob, double bpm)
{
    char b[48];
    const float v = e.p[(size_t) std::max (0, std::min (kTabKnobs - 1, knob))];
    const auto show = knob >= kTabKnobs - 1 ? TabShow::Percent : tabKinds()[(size_t) std::max (0, std::min (kNumTabKinds - 1, e.kind))].knobs[(size_t) std::max (0, knob)].show;
    switch (show)
    {
        case TabShow::Pick17: std::snprintf (b, sizeof b, "%d", pick (v, 17) + 1); return b;
        case TabShow::Room: return gameRooms()[(size_t) pick (v, GameRoom::kRooms)].name;
        case TabShow::Grid: return kGridNames[(size_t) gridIndex (v)];
        case TabShow::Time:
            if (! e.free) return tabTimes()[(size_t) tabTimeIndex (v)].name;
            std::snprintf (b, sizeof b, "%d ms", (int) std::lround (1000.0 * tabSeconds (e, bpm))); return b;
        case TabShow::Pitch:
        {
            const float r = pitchRatio (v);
            if (r <= 0.06f) return "backwards";
            std::snprintf (b, sizeof b, "%+.1f st", 12.0f * std::log2 (r)); return b;
        }
        case TabShow::None: return {};
        case TabShow::Percent: break;
    }
    std::snprintf (b, sizeof b, "%d%%", (int) std::lround (v * 100.0f));
    return b;
}

// ------------------------------------------------------------------ the adapters
namespace
{
// a time an effect can hold: too long or too short a one is halved or doubled until it fits, so it stays in time
double fit (double t, double lo, double hi) noexcept { while (t > hi) t *= 0.5; while (t < lo && t * 2.0 <= hi) t *= 2.0; return std::max (lo, std::min (hi, t)); }
int cycles (double sr) noexcept { return std::max (1, std::min (4, (int) std::floor (sr / 44100.0))); }        // the originals' own rule for high sample rates
// the two tape effects run a two-second loop faster or slower: speed = Time^4 x top + 1
float tapeTime (double seconds, double sr, double top) noexcept
{
    const double loop = 88200.0 * cycles (sr) / sr, speed = loop / fit (seconds, loop / (top + 1.0), loop);
    return (float) std::pow (std::max (0.0, std::min (1.0, (speed - 1.0) / top)), 0.25);
}

// Three of the originals ring for ever from about halfway up their length knob; here the same knob is spread out, so
// that its middle is a few seconds and only its end goes on and on.
using Values = std::array<float, kTabKnobs>;
struct Song { double seconds = 0.5, sr = 48000.0; };        // the time asked for
void give (aw::CloudCoat& f, const Values& v, const Song&) noexcept { f.A = ((float) pick (v[0], 17) + 0.5f) / 17.0f; f.B = v[1]; f.C = 1.0f; }
void give (aw::ClearCoat& f, const Values& v, const Song&) noexcept { f.A = ((float) pick (v[0], 17) + 0.5f) / 17.0f; f.B = 1.0f; }
void give (aw::CrunchCoat& f, const Values& v, const Song&) noexcept { f.A = ((float) pick (v[0], 17) + 0.5f) / 17.0f; f.B = 0.8f * v[1] * v[1]; f.C = gritRate (v[2]); f.D = 1.0f; }
void give (aw::Galactic3& f, const Values& v, const Song&) noexcept { f.A = v[0]; f.B = v[1]; f.C = v[2]; f.D = gritRate (v[3]); f.E = v[4]; f.F = 1.0f; }
void give (aw::Verbity2& f, const Values& v, const Song&) noexcept { f.A = v[0]; f.B = v[1]; f.C = v[2]; f.D = 1.0f; }
void give (aw::Infinity2& f, const Values& v, const Song&) noexcept { f.A = v[0]; f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = 0.95f * std::pow (v[4], 1.2f); f.F = 1.0f; }
void give (aw::kCathedral5& f, const Values& v, const Song&) noexcept { f.A = v[0]; f.B = 0.5f * gritRate (v[1]); f.C = 0.05f + 0.45f * v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }
void give (aw::kWoodRoom& f, const Values& v, const Song&) noexcept { f.A = v[0]; f.B = 0.5f * gritRate (v[1]); f.C = 0.05f + 0.45f * v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }
void give (aw::kPlate140& f, const Values& v, const Song&) noexcept { f.A = 1.0f; f.B = v[0]; f.C = gritRate (v[1]); f.D = v[2]; f.E = 1.0f; }
void give (aw::TapeDelay2& f, const Values& v, const Song& s) noexcept { f.A = tapeTime (s.seconds, s.sr, 25.0); f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }
void give (aw::PitchDelay& f, const Values& v, const Song& s) noexcept { f.A = tapeTime (s.seconds, s.sr, 20.0); f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }
void give (aw::PurestEcho& f, const Values& v, const Song& s) noexcept
{
    const double most = std::floor (AW_PURESTECHO_SAMPLES * 0.499) * 0.999 / s.sr;        // the fourth echo's furthest
    f.A = (float) std::sqrt (std::min (1.0, 4.0 * fit (s.seconds, 0.001, most / 4.0) / most));
    f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = v[4];
}
void give (aw::Echojam& f, const Values& v, const Song&) noexcept { f.A = ((float) pick (v[0], 17) + 0.5f) / 17.0f; f.B = 0.65f * v[1] * v[1]; f.C = gritRate (1.0f - v[2]); f.D = 1.0f; }
void give (GameRoom& f, const Values& v, const Song&) noexcept { f.A = ((float) pick (v[0], GameRoom::kRooms) + 0.5f) / (float) GameRoom::kRooms; f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }
void give (GameEcho& f, const Values& v, const Song& s) noexcept { f.A = GameEcho::timeFor ((float) fit (s.seconds, 0.02, 1.2)); f.B = v[1]; f.C = v[2]; f.D = v[3]; f.E = v[4]; f.F = 1.0f; }

template <class T> struct Seeds { static void reset (T& f) noexcept { f.reset (0x9E3779B9u, 0x7F4A7C15u); f.noise = false; } };      // NeoBeat dithers once, at the very end
template <> struct Seeds<GameRoom> { static void reset (GameRoom& f) noexcept { f.reset(); } };
template <> struct Seeds<GameEcho> { static void reset (GameEcho& f) noexcept { f.reset(); } };

template <class T> class Adapter final : public TabFx
{
public:
    explicit Adapter (double sampleRate) : f (std::make_unique<T>()), sr (sampleRate) { f->prepare (sr); Seeds<T>::reset (*f); }
    void reset() noexcept override { Seeds<T>::reset (*f); }
    void process (float* l, float* r, int n, const TabEffect& s, const TabClock& c) noexcept override
    {
        // knobs glide over about 20 ms, so turning one does not step; a choice from a list changes at once
        const float k = first ? 1.0f : 1.0f - std::exp (-(float) n / (0.02f * (float) sr));
        first = false;
        for (int i = 0; i < kTabKnobs; ++i)
        {
            const auto show = i < kTabKnobs - 1 ? tabKinds()[(size_t) s.kind].knobs[(size_t) i].show : TabShow::Percent;
            if (show == TabShow::Percent || show == TabShow::Pitch) v[(size_t) i] += (s.p[(size_t) i] - v[(size_t) i]) * k; else v[(size_t) i] = s.p[(size_t) i];
        }
        give (*f, v, Song { tabSeconds (s, c.bpm), sr });
        float* io[2] = { l, r };
        // PurestEcho puts the sound itself in its output and turns everything down as more echoes are turned up;
        // here only the echoes come back, each as loud as its knob says
        if constexpr (std::is_same_v<T, aw::PurestEcho>)
        {
            const float sum = 1.0f + f->B + f->C + f->D + f->E, trim = 1.0f / sum;
            for (int done = 0; done < n;)
            {
                const int m = std::min (n - done, (int) dl.size());
                std::copy (l + done, l + done + m, dl.begin()); std::copy (r + done, r + done + m, dr.begin());
                float* part[2] = { l + done, r + done };
                f->processReplacing (part, part, m);
                for (int i = 0; i < m; ++i) { l[done + i] = (l[done + i] - dl[(size_t) i] * trim) * sum; r[done + i] = (r[done + i] - dr[(size_t) i] * trim) * sum; }
                done += m;
            }
        }
        else f->processReplacing (io, io, n);
    }

private:
    std::unique_ptr<T> f;            // some hold seconds of sound
    double sr;
    Values v {};
    bool first = true;
    std::array<float, 256> dl {}, dr {};
};

// ------------------------------------------------------------------ the Bounce Delay over a whole tab
// NeoBeat's Bounce Delay plays each hit again as a ball would bounce: the gaps shrink, each landing on the grid and a
// little further away. A whole tab has no single hit to follow, so here the landings are echoes of everything, at
// the same places from the sound they answer.
//
// The swing. In a swung song the off-beat 16ths come late, so an echo an odd number of 16ths after its hit has to be
// longer when the hit is on the beat and shorter when it is off it, or it falls beside the groove. So every hit is
// marked as it comes in, by the 16th it starts in, and is read back at the delay that goes with its mark; the mark
// changes only where a new hit begins, so a long sound is never cut in two. The echoes are always later than it
// takes to notice a hit, so the mark can be put on from the hit's very first sample.
class BounceLine final : public TabFx
{
public:
    explicit BounceLine (double sampleRate) : sr (sampleRate)
    {
        size = 1; while (size < (int) (5.0 * sr)) size <<= 1;
        lineL.assign ((size_t) size, 0.0f); lineR.assign ((size_t) size, 0.0f); onBeat.assign ((size_t) size, 1.0f);
        wL.assign (kBlock, 0.0f); wR.assign (kBlock, 0.0f);
        slow = 1.0f - (float) std::exp (-(double) kLook / (0.025 * sr));
    }
    void reset() noexcept override { std::fill (lineL.begin(), lineL.end(), 0.0f); std::fill (lineR.begin(), lineR.end(), 0.0f); for (auto& t : now.taps) t.lpL = t.lpR = 0.0f; }

    void process (float* l, float* r, int n, const TabEffect& s, const TabClock& c) noexcept override
    {
        const Plan want { tabSeconds (s, c.bpm), c.bpm, s.p[1], s.p[2], s.p[3], s.p[4], c.swing };
        if (cross <= 0 && ! (want == plan)) { plan = want; before = now; lay (now, want); cross = now.first ? 0 : kCross; now.first = false; }       // (a knob on the move: one step after the other, each faded in whole)
        for (int done = 0; done < n;)
        {
            const int m = std::min (n - done, kBlock);
            block (l + done, r + done, m, c, done);
            done += m;
        }
    }

private:
    static constexpr int kTaps = 32, kBlock = 512, kCross = 1440, kLook = 32, kEdge = 64;
    struct Plan
    {
        double seconds = -1.0, bpm = 120.0; float grid = 0, bounce = 0, distance = 0, spread = 0, swing = 0.5f;
        bool operator== (const Plan& o) const noexcept
        {
            return seconds == o.seconds && bpm == o.bpm && grid == o.grid && bounce == o.bounce && distance == o.distance && spread == o.spread && swing == o.swing;
        }
    };
    struct Tap { int on = 1, off = 1; float l = 0, r = 0, side = 1, a = 1, lpL = 0, lpR = 0; };       // on, off: the delay for a hit on the beat and for one off it
    struct Taps { std::array<Tap, kTaps> taps {}; int count = 0; bool first = true; };

    void lay (Taps& T, const Plan& p) noexcept
    {
        const int g = gridIndex (p.grid);
        const double beat = 60.0 / std::max (20.0, p.bpm), step = kGridBeats[(size_t) g] * beat;
        const double keep = std::min (0.97, 0.3 + 0.67 * (double) p.bounce), far = 1.5 + 28.0 * p.distance * p.distance;
        const double late = std::max (0.0, (double) (p.swing - 0.5f)) * 0.5 * beat;       // how far the off-beat 16ths are behind
        std::minstd_rand rng (77u);
        double gap = std::max (step, p.seconds), at = 0.0, amp = 1.0; long last = 0;
        T.count = 0;
        std::array<double, kTaps> when {}, loud {};
        for (int k = 0; k < kTaps; ++k)
        {
            at += gap; amp *= std::pow (keep, 0.6);
            long i = std::lround (at / step); if (i <= last) i = last + 1;
            last = i;
            const double t0 = (double) i * step;
            if ((t0 + late) * sr + 4.0 >= (double) (size - 2 * kBlock)) break;
            when[(size_t) T.count] = t0; loud[(size_t) T.count] = amp;
            const double sixteenths = t0 / (0.25 * beat); const long w16 = std::lround (sixteenths);
            const bool odd = std::fabs (sixteenths - (double) w16) < 0.01 && (w16 & 1) != 0;
            auto& t = T.taps[(size_t) T.count];
            t = {};
            t.on = std::max (1, (int) std::lround ((t0 + (odd ? late : 0.0)) * sr)); t.off = std::max (1, (int) std::lround ((t0 - (odd ? late : 0.0)) * sr));
            ++T.count;
            gap *= keep;
            if (amp < 0.01 || gap < 0.12 * step) break;                       // it has all but stopped
        }
        const double span = T.count > 0 ? when[(size_t) T.count - 1] : 1.0;
        for (int k = 0; k < T.count; ++k)
        {
            auto& t = T.taps[(size_t) k];
            const double dist = 1.5 + (far - 1.5) * when[(size_t) k] / span, u = (double) (rng() % 20001u) / 10000.0 - 1.0;
            const double pan = std::max (-1.0, std::min (1.0, (double) p.spread * u)), gain = loud[(size_t) k] * std::pow (1.5 / dist, 0.7);
            t.l = (float) (gain * std::sqrt (1.0 - pan)); t.r = (float) (gain * std::sqrt (1.0 + pan));
            t.side = (float) std::min (1.0, std::sqrt (1.5 / dist));
            t.a = (float) (1.0 - std::exp (-6.283185307 * std::min (0.45 * sr, 20000.0 / (1.0 + (dist - 1.5) / 3.0)) / sr));
        }
    }

    void render (Taps& T, int m, float* outL, float* outR) noexcept
    {
        const int mask = size - 1;
        for (int k = 0; k < T.count; ++k)
        {
            auto& t = T.taps[(size_t) k];
            float zl = t.lpL, zr = t.lpR; const float a = t.a, gl = t.l, gr = t.r, sd = t.side;
            const int qa = w - t.on, qb = w - t.off; const bool two = t.on != t.off;
            for (int i = 0; i < m; ++i)
            {
                const size_t p = (size_t) ((qa + i) & mask);
                float x = lineL[p], y = lineR[p];
                if (two)
                {
                    const size_t o = (size_t) ((qb + i) & mask); const float e = onBeat[p], f = 1.0f - onBeat[o];
                    x = x * e + lineL[o] * f; y = y * e + lineR[o] * f;
                }
                const float mid = 0.5f * (x + y), side = 0.5f * (x - y) * sd;
                zl += a * (mid + side - zl); zr += a * (mid - side - zr);
                outL[i] += zl * gl; outR[i] += zr * gr;
            }
            t.lpL = zl; t.lpR = zr;
        }
    }

    // a hit begins where the sound is suddenly well above what it has just been: from there on its mark is its own
    void listen (const float* l, const float* r, int m, const TabClock& c, int at) noexcept
    {
        const int mask = size - 1;
        for (int i = 0; i < m; ++i)
        {
            onBeat[(size_t) ((w + i) & mask)] = mark;
            now32 += std::fabs (l[i]) + std::fabs (r[i]);
            if (++fill < kLook) continue;
            const float e = now32; now32 = 0.0f; fill = 0;
            const bool hit = e > 3.0f * level + 2.0e-4f * (float) kLook && since > (int) (0.012 * sr);
            level += (e - level) * (e > level ? 0.5f : slow); since = hit ? 0 : since + kLook;
            if (! hit) continue;
            float is = 1.0f;
            if (c.running && c.swing > 0.501f)
            {
                const double q = c.ppq + (at + i - kLook) * c.ppqPerSample + 0.004 * c.bpm / 60.0, in = q - std::floor (q * 2.0) * 0.5;
                is = in >= 0.5 * (double) c.swing ? 0.0f : 1.0f;
            }
            if (is == mark) continue;
            // back to just before it began, with a short slope into it
            for (int b = 0; b < kLook + 2 * kEdge; ++b)
            {
                const float f = std::min (1.0f, (float) (kLook + 2 * kEdge - b) / (float) kEdge);
                float& v = onBeat[(size_t) ((w + i - b) & mask)]; v += (is - v) * f;
            }
            mark = is;
        }
    }

    void block (float* l, float* r, int m, const TabClock& c, int at) noexcept
    {
        const int mask = size - 1;
        for (int i = 0; i < m; ++i) { lineL[(size_t) ((w + i) & mask)] = l[i]; lineR[(size_t) ((w + i) & mask)] = r[i]; }
        listen (l, r, m, c, at);
        std::fill (l, l + m, 0.0f); std::fill (r, r + m, 0.0f);
        render (now, m, l, r);
        if (cross > 0)                                        // new settings: the old landings go as the new ones come
        {
            std::fill (wL.begin(), wL.begin() + m, 0.0f); std::fill (wR.begin(), wR.begin() + m, 0.0f);
            render (before, m, wL.data(), wR.data());
            for (int i = 0; i < m; ++i)
            {
                const float f = (float) std::max (0, cross - i) / (float) kCross;
                l[i] += (wL[(size_t) i] - l[i]) * f; r[i] += (wR[(size_t) i] - r[i]) * f;
            }
            cross = std::max (0, cross - m);
        }
        w = (w + m) & mask;
    }

    double sr;
    int size = 1 << 18, w = 0, cross = 0;
    std::vector<float> lineL, lineR, onBeat, wL, wR;        // onBeat: 1 where the hit started on the beat, 0 where it started off it
    float mark = 1.0f, now32 = 0.0f, level = 0.0f, slow = 0.03f;
    int fill = 0, since = 1 << 20;
    Plan plan;
    Taps now, before;
};
} // namespace

std::shared_ptr<TabFx> makeTabFx (int kind, double sr)
{
    switch ((TabKind) kind)
    {
        case TabKind::CloudCoat:   return std::make_shared<Adapter<aw::CloudCoat>> (sr);
        case TabKind::ClearCoat:   return std::make_shared<Adapter<aw::ClearCoat>> (sr);
        case TabKind::CrunchCoat:  return std::make_shared<Adapter<aw::CrunchCoat>> (sr);
        case TabKind::Galactic:    return std::make_shared<Adapter<aw::Galactic3>> (sr);
        case TabKind::Verbity:     return std::make_shared<Adapter<aw::Verbity2>> (sr);
        case TabKind::Infinity:    return std::make_shared<Adapter<aw::Infinity2>> (sr);
        case TabKind::Cathedral:   return std::make_shared<Adapter<aw::kCathedral5>> (sr);
        case TabKind::Plate:       return std::make_shared<Adapter<aw::kPlate140>> (sr);
        case TabKind::WoodRoom:    return std::make_shared<Adapter<aw::kWoodRoom>> (sr);
        case TabKind::GameRoom:    return std::make_shared<Adapter<GameRoom>> (sr);
        case TabKind::TapeDelay:   return std::make_shared<Adapter<aw::TapeDelay2>> (sr);
        case TabKind::PitchDelay:  return std::make_shared<Adapter<aw::PitchDelay>> (sr);
        case TabKind::PurestEcho:  return std::make_shared<Adapter<aw::PurestEcho>> (sr);
        case TabKind::Echojam:     return std::make_shared<Adapter<aw::Echojam>> (sr);
        case TabKind::GameEcho:    return std::make_shared<Adapter<GameEcho>> (sr);
        case TabKind::BounceDelay: return std::make_shared<BounceLine> (sr);
        case TabKind::None: case TabKind::Count: break;
    }
    return nullptr;
}
} // namespace nb
