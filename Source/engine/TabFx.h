// A whole tab through reverbs and delays (the user, 22 December 2026): right-click a layer's tab, choose an effect,
// and it goes over everything that tab plays, or over the whole mix. Each tab has up to four chains side by side,
// each up to three effects in a row with a level of its own, and a level for the sound as it was.
//
// The effects are Airwindows' own (Source/dsp/airwindows: the original code, MIT), NeoBeat's game rooms and game echo
// (Source/dsp/GameSpace.h), and the Bounce Delay as a line of echoes that keeps the song's swing (TabFx.cpp).
//
// Threads. The editor says what each tab should have (TabFxRack::update). Whatever is new is built there, off the
// audio thread, because one effect can hold several seconds of sound; what stays the same is handed on as it is, so
// it keeps ringing while its knobs move. The audio thread only runs what it is given. An effect that is replaced
// stays in the published state long enough to be faded out.
//
// With no effect on any tab nothing here runs, and NeoBeat sounds exactly as it did before.
#pragma once

#include "Project.h"
#include "Rt.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <string>

namespace nb
{
// The order is the menus' order; a preset keeps the id, not the number, so new ones can go anywhere.
enum class TabKind : int
{
    None = 0,
    CloudCoat, ClearCoat, CrunchCoat, Galactic, Verbity, Infinity, Cathedral, Plate, WoodRoom, GameRoom,
    TapeDelay, PitchDelay, PurestEcho, Echojam, GameEcho, BounceDelay,
    Count
};
constexpr int kNumTabKinds = (int) TabKind::Count;

// how a knob's 0..1 is shown and set
enum class TabShow : uint8_t { None, Percent, Pick17, Room, Time, Grid, Pitch };
struct TabKnob { const char* name = ""; float start = 0.5f; TabShow show = TabShow::None; const char* tip = ""; };
struct TabKindInfo
{
    const char* id = ""; const char* name = "";
    bool delay = false, airwindows = false;
    float trimDb = 0.0f;                         // so that every effect, as it starts, gives back about as much as goes in
    const char* line = "";                       // in a few words, beside its name in the menu
    const char* tip = "";
    std::array<TabKnob, kTabKnobs - 1> knobs {};
};
const std::array<TabKindInfo, kNumTabKinds>& tabKinds();
int tabKindOf (const std::string& id);                                          // 0 when there is none by that name
TabEffect newTabEffect (int kind, int place);                                   // as the menu puts it in, first or further along a chain
float newTabLevel (int kind);                                                   // and the level a new chain starts at, dB
std::string tabKnobText (const TabEffect&, int knob, double bpm);               // "1/8 dotted", "Hangar", "45%"

// The note values a delay's time can take, in quarter notes, and which of them a knob stands at.
constexpr int kTabTimes = 16;
struct TabTime { const char* name; float beats; };
const std::array<TabTime, kTabTimes>& tabTimes();
inline int tabTimeIndex (float v) noexcept { return std::max (0, std::min (kTabTimes - 1, (int) std::lround (v * (kTabTimes - 1)))); }
inline float tabTimeKnob (int index) noexcept { return (float) index / (float) (kTabTimes - 1); }
inline float tabFreeSeconds (float v) noexcept { return 0.02f * std::pow (100.0f, std::max (0.0f, std::min (1.0f, v))); }     // 20 ms to 2 s
inline double tabSeconds (const TabEffect& e, double bpm) noexcept
{
    return e.free ? (double) tabFreeSeconds (e.p[0]) : (double) tabTimes()[(size_t) tabTimeIndex (e.p[0])].beats * 60.0 / std::max (20.0, bpm);
}

// where the song is, for the effects that keep time with it
struct TabClock { double bpm = 120.0, ppq = 0.0, ppqPerSample = 0.0; float swing = 0.5f; bool running = false; };

// One effect. process(): the sound in, only what the effect makes of it out.
class TabFx
{
public:
    virtual ~TabFx() = default;
    virtual void process (float* l, float* r, int n, const TabEffect& s, const TabClock& c) noexcept = 0;
    virtual void reset() noexcept = 0;
};
std::shared_ptr<TabFx> makeTabFx (int kind, double sampleRate);

// ------------------------------------------------------------------ what the audio thread is handed
struct TabFxLive
{
    struct Slot { std::shared_ptr<TabFx> fx, old; TabEffect s, oldS; float trim = 1.0f, oldTrim = 1.0f; };       // old: what was here before, until it has faded
    struct Chain { float gain = 0.0f; bool any = false; std::array<Slot, kTabSlots> slots {}; };
    struct Tab { bool on = false; float dry = 1.0f; std::array<Chain, kTabChains> chains {}; };
    std::array<Tab, kNumTabs> tabs {};
    bool any = false;
};

class TabFxRack
{
public:
    static constexpr int kMax = 1024;                      // the most samples process() is given at once

    // ---------------------------------------------------- off the audio thread
    // Nothing plays while this runs (a host's prepare): everything is built again for the new sample rate.
    void prepare (double sampleRate)
    {
        std::lock_guard<std::mutex> lock (mutex);
        sr = sampleRate;
        for (auto& t : held) t = {};
        for (auto& r : runs) r = {};
        for (auto* v : { &inL, &inR, &xL, &xR, &tL, &tR, &oL, &oR }) v->assign ((size_t) kMax, 0.0f);
        publish();
    }
    void update (const std::array<TabChains, kNumTabs>& now)
    {
        std::lock_guard<std::mutex> lock (mutex);
        if (now == want && ! leaving) return;
        want = now;
        if (sr > 0.0) publish();
    }

    // ---------------------------------------------------- the audio thread, once a block
    void beginBlock() noexcept { live = publisher.beginBlock(); }
    void endBlock() noexcept { publisher.endBlock(); live = nullptr; }
    // whether this tab goes through here: it has effects, or the last of them is still fading
    bool on (int tab) const noexcept
    {
        if (live == nullptr || ! live->any) return false;
        return live->tabs[(size_t) tab].on;
    }
    bool any() const noexcept { return live != nullptr && live->any; }

    // The chains side by side: every one hears `in`, and what they make of it goes to wet (replaced, not added).
    void process (int tab, const float* l, const float* r, float* wetL, float* wetR, int n, const TabClock& clock) noexcept
    {
        std::fill (wetL, wetL + n, 0.0f); std::fill (wetR, wetR + n, 0.0f);
        const auto& T = live->tabs[(size_t) tab];
        auto& R = runs[(size_t) tab];
        R.dry0 = R.primed ? R.dry1 : T.dry; R.dry1 = T.dry; R.primed = true;
        const bool sound = peak (l, r, n) > kSilent, woke = R.asleep;
        if (! sound && R.asleep) return;
        if (sound) { R.asleep = false; R.quiet = 0; }
        for (int i = 0; i < n; ++i) { inL[(size_t) i] = l[i]; inR[(size_t) i] = r[i]; }
        for (int c = 0; c < kTabChains; ++c)
        {
            const auto& C = T.chains[(size_t) c];
            auto& rc = R.chains[(size_t) c];
            const float g1 = C.any ? C.gain : 0.0f;
            // Out of silence everything is in place at once, so the first hit keeps its attack. A chain that starts in
            // the middle of a sound comes up over this segment, and has nothing to fade from.
            if (woke) { begin (rc, C, kOpen); rc.gain = g1; }
            const float g0 = rc.gain;
            rc.gain = g1;
            if (! C.any || (g0 <= 0.0f && g1 <= 0.0f)) { rc.running = false; continue; }
            if (! rc.running) begin (rc, C, 0);
            std::copy (inL.begin(), inL.begin() + n, xL.begin()); std::copy (inR.begin(), inR.begin() + n, xR.begin());
            for (int s = 0; s < kTabSlots; ++s) slot (C.slots[(size_t) s], rc.slots[(size_t) s], n, clock);
            const float dg = (g1 - g0) / (float) n;
            for (int i = 0; i < n; ++i) { const float g = g0 + dg * (float) (i + 1); wetL[i] += xL[(size_t) i] * g; wetR[i] += xR[(size_t) i] * g; }
        }
        // A delay can be quiet for two seconds between its echoes: asleep only once longer than that has passed.
        if (! sound) { if (peak (wetL, wetR, n) > kSilent) R.quiet = 0; else if ((R.quiet += n) > (int) (6.0 * sr)) R.asleep = true; }
    }
    // the tab's own sound at the level it has beside its chains (after process: it glides over the same samples)
    void dry (int tab, float* l, float* r, int n) const noexcept
    {
        const auto& R = runs[(size_t) tab];
        if (R.dry0 == 1.0f && R.dry1 == 1.0f) return;
        const float d = (R.dry1 - R.dry0) / (float) n;
        for (int i = 0; i < n; ++i) { const float g = R.dry0 + d * (float) (i + 1); l[i] *= g; r[i] *= g; }
    }

    // the tests
    std::array<TabChains, kNumTabs> settings() { std::lock_guard<std::mutex> lock (mutex); return want; }
    const TabFx* effectAt (int tab, int chain, int slot) { std::lock_guard<std::mutex> lock (mutex); return held[(size_t) tab][(size_t) chain].slots[(size_t) slot].fx.get(); }

private:
    static constexpr float kSilent = 1.0e-6f;             // -120 dB
    static constexpr int kFade = 2048, kOpen = 480;
    static float gainOf (float db) noexcept { return db <= -59.9f ? 0.0f : std::pow (10.0f, std::min (12.0f, db) / 20.0f); }
    static float peak (const float* l, const float* r, int n) noexcept
    {
        float p = 0.0f; for (int i = 0; i < n; ++i) p = std::max (p, std::max (std::fabs (l[i]), std::fabs (r[i]))); return p;
    }

    // ---------------------------------------------------- building and publishing
    struct Held
    {
        struct Place { int kind = 0; std::shared_ptr<TabFx> fx, old; TabEffect s, oldS; };
        bool used = false; double left = -1.0; float levelDb = 0.0f;
        std::array<Place, kTabSlots> slots {};
    };
    void publish()
    {
        using clock = std::chrono::steady_clock;
        const double now = std::chrono::duration<double> (clock::now().time_since_epoch()).count();
        auto next = std::make_unique<TabFxLive>();
        leaving = false;
        for (int t = 0; t < kNumTabs; ++t)
        {
            auto& N = next->tabs[(size_t) t];
            bool wanted = false;
            for (int c = 0; c < kTabChains; ++c)
            {
                const auto& W = want[(size_t) t].chains[(size_t) c];
                auto& H = held[(size_t) t][(size_t) c];
                auto kindAt = [&] (int s) { const auto& e = W.slots[(size_t) s]; return W.on && e.on && e.kind > 0 && e.kind < kNumTabKinds ? e.kind : 0; };
                bool use = false; for (int s = 0; s < kTabSlots; ++s) use = use || kindAt (s) != 0;
                if (use)
                {
                    H.used = true; H.left = -1.0;
                    for (int s = 0; s < kTabSlots; ++s)
                    {
                        auto& P = H.slots[(size_t) s];
                        if (const int k = kindAt (s); k != P.kind) { P.old = std::move (P.fx); P.oldS = P.s; P.fx = k != 0 ? makeTabFx (k, sr) : nullptr; P.kind = k; }
                        P.s = W.slots[(size_t) s];
                    }
                    wanted = true;
                }
                else if (H.used)         // taken off: it fades where it is, and goes with the next change after that
                {
                    if (H.left < 0.0) H.left = now;
                    else if (now - H.left > 1.0) H = Held();
                    if (H.used) leaving = true;
                }
                auto& C = N.chains[(size_t) c];
                C.any = H.used; C.gain = use ? gainOf (W.levelDb) : 0.0f;
                for (int s = 0; s < kTabSlots; ++s)
                {
                    const auto& P = H.slots[(size_t) s];
                    const auto trim = [] (int kind) { return std::pow (10.0f, tabKinds()[(size_t) std::max (0, std::min (kNumTabKinds - 1, kind))].trimDb / 20.0f); };
                    C.slots[(size_t) s] = { P.fx, P.old, P.s, P.oldS, trim (P.kind), trim (P.oldS.kind) };
                }
                N.on = N.on || H.used;
            }
            N.dry = wanted ? gainOf (want[(size_t) t].dryDb) : 1.0f;
            next->any = next->any || N.on;
        }
        publisher.publish (std::move (next));
    }

    // ---------------------------------------------------- running one place in a chain: xL/xR in, xL/xR out
    struct SlotRun { const TabFx* now = nullptr; const TabFx* before = nullptr; int fade = 0, heard = 0; float dry = 1.0f, wet = 0.0f; bool primed = false; };
    struct ChainRun { float gain = 0.0f; bool running = false; std::array<SlotRun, kTabSlots> slots {}; };
    struct Run { bool primed = false, asleep = true; int quiet = 0; float dry0 = 1.0f, dry1 = 1.0f; std::array<ChainRun, kTabChains> chains {}; };

    static void begin (ChainRun& rc, const TabFxLive::Chain& C, int heard) noexcept
    {
        rc.running = true;
        for (int s = 0; s < kTabSlots; ++s) { auto& p = rc.slots[(size_t) s]; p = {}; p.now = C.slots[(size_t) s].fx.get(); p.heard = heard; }
    }
    void slot (const TabFxLive::Slot& S, SlotRun& r, int n, const TabClock& clock) noexcept
    {
        if (S.fx.get() != r.now) { r.before = r.now; r.now = S.fx.get(); r.fade = kFade; r.heard = 0; r.primed = r.primed && r.now != nullptr; }
        const bool old = r.fade > 0 && r.before != nullptr && S.old.get() == r.before;
        if (S.fx == nullptr && ! old) { r.fade = std::max (0, r.fade - n); return; }                 // an empty place lets the sound through
        // half and half is both at full level, so turning an effect up never takes away from what goes into it
        const float m = std::max (0.0f, std::min (1.0f, S.s.p[kTabKnobs - 1]));
        const float d1 = std::min (1.0f, 2.0f - 2.0f * m), w1 = std::min (1.0f, 2.0f * m);
        if (! r.primed) { r.dry = d1; r.wet = w1; r.primed = true; }
        const float d0 = r.dry, w0 = r.wet; r.dry = d1; r.wet = w1;
        if (old)
        {
            std::copy (xL.begin(), xL.begin() + n, oL.begin()); std::copy (xR.begin(), xR.begin() + n, oR.begin());
            run (*S.old, S.oldS, S.oldTrim, kOpen, d0, d1, w0, w1, oL.data(), oR.data(), n, clock);
        }
        else if (r.fade > 0) { std::copy (xL.begin(), xL.begin() + n, oL.begin()); std::copy (xR.begin(), xR.begin() + n, oR.begin()); }
        if (S.fx != nullptr) { run (*S.fx, S.s, S.trim, r.heard, d0, d1, w0, w1, xL.data(), xR.data(), n, clock); r.heard = std::min (kOpen, r.heard + n); }
        for (int i = 0; i < n && r.fade > 0; ++i, --r.fade)
        {
            const float a = (float) r.fade / (float) kFade;
            xL[(size_t) i] += (oL[(size_t) i] - xL[(size_t) i]) * a; xR[(size_t) i] += (oR[(size_t) i] - xR[(size_t) i]) * a;
        }
    }
    // heard: how many samples it has been given so far. What it hears first comes up over 10 ms: put in the middle of a
    // sound, it would otherwise hear that sound begin with a click, and repeat the click.
    void run (TabFx& fx, const TabEffect& s, float trim, int heard, float d0, float d1, float w0, float w1, float* l, float* r, int n, const TabClock& clock) noexcept
    {
        std::copy (l, l + n, tL.begin()); std::copy (r, r + n, tR.begin());
        for (int i = 0; heard + i < kOpen && i < n; ++i) { const float g = (float) (heard + i) / (float) kOpen; l[i] *= g; r[i] *= g; }
        fx.process (l, r, n, s, clock);
        const float pk = peak (l, r, n);
        if (! (pk < 1.0e6f)) { fx.reset(); std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); }     // never let a runaway effect out
        const float dd = (d1 - d0) / (float) n, dw = (w1 - w0) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float d = d0 + dd * (float) (i + 1), w = (w0 + dw * (float) (i + 1)) * trim;
            l[i] = tL[(size_t) i] * d + knee (l[i] * w); r[i] = tR[(size_t) i] * d + knee (r[i] * w);
        }
    }
    // untouched up to +6 dB; above that it bends, and never passes +12: a delay that feeds itself stays in hand
    static float knee (float x) noexcept { const float a = std::fabs (x); return a <= 2.0f ? x : std::copysign (2.0f + 2.0f * std::tanh ((a - 2.0f) * 0.5f), x); }

    std::mutex mutex;
    double sr = 0.0;
    bool leaving = false;
    std::array<TabChains, kNumTabs> want {};
    std::array<std::array<Held, kTabChains>, kNumTabs> held {};
    RtPublisher<TabFxLive> publisher;
    const TabFxLive* live = nullptr;
    std::array<Run, kNumTabs> runs {};
    std::vector<float> inL, inR, xL, xR, tL, tR, oL, oR;
};
} // namespace nb
