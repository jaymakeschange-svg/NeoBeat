// NeoBeat 3.1 - tests for a tab's effects (Source/engine/TabFx.h): right-click a layer's tab, send everything it plays
// to a reverb or a delay, in up to four chains side by side. Framework-free; each check prints what it measured.
//   test_tabfx [outdir]     (also writes a WAV of every effect on a beat when given)
#include "../Source/engine/Export.h"
#include "../Source/engine/Factory.h"
#include "../Source/engine/Workstation.h"
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <thread>
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

using namespace nb;
static int failures = 0;
#define CHECK(cond, msg) do { const std::string m_ = (msg); if (! (cond)) { std::printf ("  FAIL: %s\n", m_.c_str()); ++failures; } else std::printf ("  ok:   %s\n", m_.c_str()); } while (0)
static const float SR = 48000.0f;
static std::string outDir;
static std::string fmt (const char* f, ...) { char b[512]; va_list a; va_start (a, f); std::vsnprintf (b, sizeof b, f, a); va_end (a); return b; }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-30)); }

struct Out { std::vector<float> l, r; explicit Out (size_t n = 0) : l (n, 0.0f), r (n, 0.0f) {} int size() const { return (int) l.size(); } };
static double rmsOf (const Out& o, int a = 0, int b = -1)
{
    if (b < 0 || b > o.size()) b = o.size();
    double s = 0.0; for (int i = a; i < b; ++i) s += 0.5 * ((double) o.l[(size_t) i] * o.l[(size_t) i] + (double) o.r[(size_t) i] * o.r[(size_t) i]);
    return std::sqrt (s / std::max (1, b - a));
}
static double peakOf (const Out& o, int a = 0, int b = -1)
{
    if (b < 0) b = o.size();
    double p = 0.0; for (int i = a; i < b; ++i) p = std::max (p, (double) std::max (std::fabs (o.l[(size_t) i]), std::fabs (o.r[(size_t) i]))); return p;
}
static bool finite (const Out& o) { for (size_t i = 0; i < o.l.size(); ++i) if (! std::isfinite (o.l[i]) || ! std::isfinite (o.r[i])) return false; return true; }
static double worstDifference (const Out& a, const Out& b)
{
    double w = 0.0; for (size_t i = 0; i < std::min (a.l.size(), b.l.size()); ++i) w = std::max (w, (double) std::max (std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i]))); return w;
}
static void writeWav (const std::string& name, const Out& o)
{
    if (outDir.empty()) return;
    std::ofstream f (outDir + "/" + name, std::ios::binary);
    const int bytes = o.size() * 4;
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); }; auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); u32 ((uint32_t) (36 + bytes)); f.write ("WAVEfmt ", 8); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) SR); u32 ((uint32_t) SR * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 ((uint32_t) bytes);
    for (int i = 0; i < o.size(); ++i) for (float x : { o.l[(size_t) i], o.r[(size_t) i] }) { const int16_t s = (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, x)) * 32767.0f); f.write ((const char*) &s, 2); }
}

static TabChains chainsOf (std::initializer_list<std::vector<TabKind>> rows, float level = 0.0f)
{
    TabChains t; int c = 0;
    for (const auto& row : rows) { auto& C = t.chains[(size_t) c++]; C.levelDb = level; int s = 0; for (auto k : row) { C.slots[(size_t) s] = newTabEffect ((int) k, s); ++s; } }
    return t;
}
static std::array<TabChains, kNumTabs> onTab (int tab, const TabChains& t) { std::array<TabChains, kNumTabs> a {}; a[(size_t) tab] = t; return a; }

// ------------------------------------------------------------------ a rack on its own
static Out through (TabFxRack& rack, const Out& in, int tab, double bpm = 120.0, int block = 512, const std::function<void (int)>& at = {}, float swing = 0.5f, bool dryToo = false)
{
    Out o ((size_t) in.size()); std::vector<float> wl (1024), wr (1024), dl (1024), dr (1024);
    TabClock c; c.bpm = bpm; c.swing = swing; c.running = true; c.ppqPerSample = bpm / 60.0 / SR;
    for (int pos = 0; pos < in.size(); pos += block)
    {
        if (at) at (pos);
        const int n = std::min (block, in.size() - pos);
        rack.beginBlock();
        c.ppq = pos * c.ppqPerSample;
        if (rack.on (tab))
        {
            std::copy (in.l.begin() + pos, in.l.begin() + pos + n, dl.begin()); std::copy (in.r.begin() + pos, in.r.begin() + pos + n, dr.begin());
            rack.process (tab, dl.data(), dr.data(), wl.data(), wr.data(), n, c);
            rack.dry (tab, dl.data(), dr.data(), n);
            for (int i = 0; i < n; ++i) { o.l[(size_t) (pos + i)] = wl[(size_t) i] + (dryToo ? dl[(size_t) i] : 0.0f); o.r[(size_t) (pos + i)] = wr[(size_t) i] + (dryToo ? dr[(size_t) i] : 0.0f); }
        }
        else if (dryToo) for (int i = 0; i < n; ++i) { o.l[(size_t) (pos + i)] = in.l[(size_t) (pos + i)]; o.r[(size_t) (pos + i)] = in.r[(size_t) (pos + i)]; }
        rack.endBlock();
    }
    return o;
}
static Out noiseHits (double seconds, std::initializer_list<double> at, double soundFor = 0.02)
{
    Out o ((size_t) (seconds * SR)); std::mt19937 rng (9u); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    for (double t : at) for (int i = 0; i < (int) (soundFor * SR); ++i) { const size_t k = (size_t) (t * SR) + (size_t) i; if (k < o.l.size()) { const float e = 0.5f * (float) std::exp (-i / (0.004 * SR)); o.l[k] += e * u (rng); o.r[k] += e * u (rng); } }
    return o;
}
// where the sound comes back: the starts of what stands out after `from`
static std::vector<double> onsets (const Out& o, double from, double floorRatio = 0.12, double gap = 0.03)
{
    std::vector<double> at; const int w = 48; double pk = 0.0; std::vector<double> e;
    for (int i = (int) (from * SR); i + w < o.size(); i += w) { double s = 0.0; for (int k = 0; k < w; ++k) s += std::fabs (o.l[(size_t) (i + k)]) + std::fabs (o.r[(size_t) (i + k)]); e.push_back (s); pk = std::max (pk, s); }
    double last = -1.0;
    for (size_t i = 0; i < e.size(); ++i) { const double t = from + (double) (i * (size_t) w) / SR; if (e[i] > floorRatio * pk && (last < 0.0 || t - last > gap)) at.push_back (t); if (e[i] > floorRatio * pk) last = t; }
    return at;
}

// ------------------------------------------------------------------ the workstation, as the plugin drives it
static RenderInputs inputs (int preset = 0)
{
    static auto lib = std::make_unique<Workstation>();
    RenderInputs in; const Preset p = patternPreset (preset);
    for (auto& sc : in.scenes) sc = p.pattern;
    in.bpm = p.tempo; in.swing = p.swing;
    for (int pad = 0; pad < kNumPads; ++pad) in.pads[(size_t) pad] = kitPadSettings (lib->kit().lib(), 0, pad);
    return in;
}
static Out play (const RenderInputs& in, double seconds, double stopAt = 1.0e9, const std::function<void (Workstation&, int)>& at = {}, const std::function<void (Workstation&)>& setup = {}, float sr = SR)
{
    auto w = std::make_unique<Workstation>();
    w->prepare (sr, 512);
    for (int s = 0; s < kNumScenes; ++s) w->setScene (s, in.scenes[(size_t) s]);
    w->publishLive (buildLiveState (in.project)); w->setTabFx (in.project.tabFx);
    if (setup) setup (*w);
    w->render().renderNow (in, sr);
    Out o ((size_t) (seconds * sr)); std::vector<MidiOut> mo; mo.reserve (256);
    BlockParams bp; bp.swing = in.swing; double ppq = 0.0;
    for (int pos = 0; pos < o.size(); pos += 512)
    {
        const int n = std::min (512, o.size() - pos);
        if (at) at (*w, pos);
        Transport tr; tr.bpm = in.bpm; tr.hostPlaying = pos < stopAt * sr; tr.hostPpq = ppq; tr.hostHasPpq = true;
        mo.clear();
        for (int p = 0; p < kNumPads; ++p) w->kit().pads[(size_t) p] = in.pads[(size_t) p];
        w->process (o.l.data() + pos, o.r.data() + pos, n, tr, bp, nullptr, 0, mo, nullptr);
        if (tr.hostPlaying) ppq += in.bpm / 60.0 * n / sr;
    }
    return o;
}
// what an effect added: one render less another
static Out less (const Out& a, const Out& b) { Out o ((size_t) a.size()); for (size_t i = 0; i < o.l.size(); ++i) { o.l[i] = a.l[i] - b.l[i]; o.r[i] = a.r[i] - b.r[i]; } return o; }
// the chain at its quietest, so what goes in and what comes out can be compared by adding and taking away
static ChainSettings bare() { ChainSettings c; c.colourAmount = 0.0f; c.compOn = false; c.transientOn = false; c.disperserOn = false; c.air = c.fire = c.stone = 0.5f; return c; }

int main (int argc, char** argv)
{
    if (argc > 1) outDir = argv[1];
#if defined(__SSE2__) || defined(_M_X64)
    _mm_setcsr (_mm_getcsr() | 0x8040);          // as a host's audio thread runs the plugin: no denormals
#endif
    const auto t0 = std::chrono::steady_clock::now();

    std::printf ("\n1. every effect by itself\n");
    {
        const Out beat = noiseHits (6.0, { 0.0, 0.25, 0.5, 0.875, 1.0, 1.5, 1.75, 2.0, 2.25, 2.5, 3.0 }, 0.05);
        int fine = 0; std::string wrong; double quietest = 1.0e9, loudest = -1.0e9, dearest = 0.0; std::string dear;
        for (int k = 1; k < kNumTabKinds; ++k)
        {
            TabFxRack rack; rack.prepare (SR); rack.update (onTab (0, chainsOf ({ { (TabKind) k } })));
            const auto a = std::chrono::steady_clock::now();
            const Out o = through (rack, beat, 0);
            const double cost = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() / 6.0;
            const double level = db (rmsOf (o, 0, (int) (3.5 * SR)) / rmsOf (beat, 0, (int) (3.5 * SR)));
            const bool good = finite (o) && level > -25.0 && level < 12.0 && peakOf (o) < 4.1;
            if (good) ++fine; else wrong += std::string (" ") + tabKinds()[(size_t) k].id + fmt (" (%.1f dB)", level);
            quietest = std::min (quietest, level); loudest = std::max (loudest, level); if (cost > dearest) { dearest = cost; dear = tabKinds()[(size_t) k].name; }
            Out both ((size_t) beat.size()); for (size_t i = 0; i < both.l.size(); ++i) { both.l[i] = 0.7f * (beat.l[i] + 0.5f * o.l[i]); both.r[i] = 0.7f * (beat.r[i] + 0.5f * o.r[i]); }
            writeWav (std::string (tabKinds()[(size_t) k].id) + ".wav", both);
        }
        CHECK (fine == kNumTabKinds - 1, fmt ("%d of %d effects give back sound that is finite and in hand (%.1f to %.1f dB against what went in)%s", fine, kNumTabKinds - 1, quietest, loudest, wrong.empty() ? "" : (";" + wrong).c_str()));
        CHECK (dearest < 15.0, fmt ("the heaviest, %s, takes %.1f%% of one core here", dear.c_str(), dearest));
        int ids = 0; for (int k = 1; k < kNumTabKinds; ++k) ids += tabKindOf (tabKinds()[(size_t) k].id) == k;
        CHECK (ids == kNumTabKinds - 1, fmt ("all %d are found again by the name a preset keeps", ids));
    }

    std::printf ("\n2. knobs at their ends, and turned while it plays\n");
    {
        std::mt19937 rng (31u); int runs = 0, bad = 0; std::string which;
        const Out beat = noiseHits (2.0, { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 }, 0.1);
        for (int k = 1; k < kNumTabKinds; ++k)
            for (int v = 0; v < 5; ++v)
            {
                auto t = chainsOf ({ { (TabKind) k } });
                auto& e = t.chains[0].slots[0];
                for (auto& p : e.p) p = v == 0 ? 0.0f : v == 1 ? 1.0f : (float) (rng() % 1001u) / 1000.0f;
                e.p[kTabKnobs - 1] = 1.0f; e.free = v == 3;
                TabFxRack rack; rack.prepare (SR); rack.update (onTab (0, t));
                const Out o = through (rack, beat, 0, 70.0 + 30.0 * v, 64 + 97 * v, [&] (int pos) { if (v == 4 && pos % 3000 < 452) { for (auto& p : e.p) p = (float) (rng() % 1001u) / 1000.0f; rack.update (onTab (0, t)); } }, 0.66f);
                ++runs; if (! finite (o) || peakOf (o) > 4.1) { ++bad; which = tabKinds()[(size_t) k].name; }
            }
        CHECK (bad == 0, fmt ("%d runs at the ends, at random and turning: none runs away%s%s", runs, bad ? ", but " : "", which.c_str()));
    }

    std::printf ("\n3. the delays keep the time asked for\n");
    {
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            double worst = 0.0; std::string who; int tried = 0;
            for (TabKind k : { TabKind::TapeDelay, TabKind::PurestEcho, TabKind::GameEcho, TabKind::BounceDelay })
                for (int time : { 2, 5, 7, 8 })
                    for (double bpm : { 92.0, 121.0, 160.0 })
                    {
                        auto e = newTabEffect ((int) k, 0); e.p[0] = tabTimeKnob (time); e.p[4] = 0.0f;
                        if (k == TabKind::PurestEcho) { e.p[1] = 1.0f; e.p[2] = e.p[3] = e.p[4] = 0.0f; }
                        if (k == TabKind::TapeDelay) { e.p[1] = 0.2f; e.p[2] = 1.0f; e.p[3] = 0.0f; }
                        if (k == TabKind::BounceDelay) { e.p[1] = 0.5f; e.p[3] = 0.0f; e.p[4] = 0.0f; }
                        auto fx = makeTabFx ((int) k, rate); TabClock c; c.bpm = bpm;
                        const int n = (int) (1.6 * rate); std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
                        for (int i = 0; i < 24; ++i) l[(size_t) i] = r[(size_t) i] = 1.0f - (float) i / 24.0f;
                        for (int pos = 0; pos < n; pos += 512) fx->process (l.data() + pos, r.data() + pos, std::min (512, n - pos), e, c);
                        float pk = 0.0f; for (float x : r) pk = std::max (pk, std::fabs (x));
                        int first = 0; while (first < n && std::fabs (r[(size_t) first]) < 0.4f * pk) ++first;
                        const double asked = tabSeconds (e, bpm), off = std::fabs (first / rate - asked) * 1000.0; ++tried;
                        if (off > worst) { worst = off; who = std::string (tabKinds()[(size_t) k].name) + " at " + tabTimes()[(size_t) time].name; }
                    }
            CHECK (worst < 2.5, fmt ("at %.1f kHz the first echo of %d settings comes within %.2f ms of its note value (the furthest: %s)", rate / 1000.0, tried, worst, who.c_str()));
        }
    }

    std::printf ("\n4. the Bounce Delay lands on the swung grid\n");
    {
        const double bpm = 118.0, beat = 60.0 / bpm; const float swing = 0.66f;
        auto grid = [&] (int k) { return ((k >> 1) * 0.5 + ((k & 1) ? 0.5 * swing : 0.0)) * beat; };
        double worst = 0.0; int landed = 0;
        for (int start : { 0, 1, 3 })
        {
            auto t = chainsOf ({ { TabKind::BounceDelay } }); auto& e = t.chains[0].slots[0];
            e.p[0] = tabTimeKnob (5); e.p[1] = 0.5f; e.p[2] = 0.8f; e.p[3] = 0.0f; e.p[4] = 0.0f;
            TabFxRack rack; rack.prepare (SR); rack.update (onTab (0, t));
            Out in ((size_t) (4.0 * SR)); const int s0 = (int) (grid (start + 8) * SR); for (int i = 0; i < 40; ++i) in.l[(size_t) (s0 + i)] = in.r[(size_t) (s0 + i)] = 1.0f - (float) i / 40.0f;
            const Out o = through (rack, in, 0, bpm, 512, {}, swing);
            for (double at : onsets (o, grid (start + 8) + 0.02, 0.2))
            {
                if (std::getenv ("SHOW")) { double best = 1.0e9; int kk = 0; for (int k = 0; k < 80; ++k) if (std::fabs (grid (k) - at) < std::fabs (best)) { best = at - grid (k); kk = k; } std::printf ("      hit on 16th %d: a landing %d later, %+.2f ms\n", start + 8, kk - start - 8, best * 1000.0); }
                double near = 1.0e9; for (int k = 0; k < 80; ++k) near = std::min (near, std::fabs (grid (k) - at)); worst = std::max (worst, near * 1000.0); ++landed;
            }
        }
        CHECK (landed >= 9 && worst < 2.5, fmt ("from hits on and off the beat, %d landings, the furthest %.2f ms off the swung grid", landed, worst));
    }

    std::printf ("\n5. chains side by side, and effects in a row\n");
    {
        const Out in = noiseHits (3.0, { 0.05, 0.5, 1.0 }, 0.04);
        auto one = [&] (const TabChains& t) { TabFxRack rack; rack.prepare (SR); rack.update (onTab (3, t)); return through (rack, in, 3); };
        const Out a = one (chainsOf ({ { TabKind::TapeDelay } })), b = one (chainsOf ({ { TabKind::CloudCoat } })), c = one (chainsOf ({ { TabKind::GameRoom } })), d = one (chainsOf ({ { TabKind::PurestEcho } }));
        const Out all = one (chainsOf ({ { TabKind::TapeDelay }, { TabKind::CloudCoat }, { TabKind::GameRoom }, { TabKind::PurestEcho } }));
        Out sum ((size_t) in.size()); for (size_t i = 0; i < sum.l.size(); ++i) { sum.l[i] = a.l[i] + b.l[i] + c.l[i] + d.l[i]; sum.r[i] = a.r[i] + b.r[i] + c.r[i] + d.r[i]; }
        CHECK (worstDifference (all, sum) < 1.0e-5, fmt ("four chains together are the four of them added up (furthest apart: %.2g)", worstDifference (all, sum)));
        auto row = chainsOf ({ { TabKind::PurestEcho, TabKind::CloudCoat } });
        for (int i = 1; i < 5; ++i) row.chains[0].slots[0].p[(size_t) i] = i == 1 ? 1.0f : 0.0f;
        row.chains[0].slots[0].p[0] = tabTimeKnob (5);
        row.chains[0].slots[1].p[kTabKnobs - 1] = 1.0f;
        const Out r1 = one (row); const int echo = (int) (0.3 * SR);
        CHECK (peakOf (r1, 0, echo - 48) < 1.0e-4 && peakOf (r1, echo, echo + 4800) > 0.01, fmt ("a reverb after an echo hears only the echo: %.0f dB before it, %.0f dB after", db (peakOf (r1, 0, echo - 48)), db (peakOf (r1, echo, echo + 4800))));
        auto quiet = chainsOf ({ { TabKind::TapeDelay } }); quiet.chains[0].levelDb = -6.0206f;
        const Out h = one (quiet); CHECK (std::fabs (db (rmsOf (h) / rmsOf (a)) + 6.02) < 0.05, fmt ("a chain's level is its level: %.2f dB for -6.02", db (rmsOf (h) / rmsOf (a))));
        auto mid = chainsOf ({ { TabKind::TapeDelay } }); mid.chains[0].slots[0].p[kTabKnobs - 1] = 0.5f;
        const Out m = one (mid); Out want ((size_t) in.size()); for (size_t i = 0; i < want.l.size(); ++i) { want.l[i] = in.l[i] + a.l[i]; want.r[i] = in.r[i] + a.r[i]; }
        CHECK (worstDifference (m, want) < 1.0e-5, "an effect half in gives what went in and the effect, both at full level");
    }

    std::printf ("\n6. on, off and changed while it plays\n");
    {
        // a steady tone, so that any jump would show: the largest step between two samples against the tone's own
        Out tone ((size_t) (4.0 * SR)); for (int i = 0; i < tone.size(); ++i) tone.l[(size_t) i] = tone.r[(size_t) i] = 0.5f * (float) std::sin (6.283185307 * 220.0 * i / SR);
        const double own = 0.5 * 2.0 * 3.14159265 * 220.0 / SR;
        auto steps = [&] (const Out& o) { double s = 0.0; for (size_t i = 4801; i < o.l.size(); ++i) s = std::max (s, (double) std::fabs (o.l[i] - o.l[i - 1])); return s; };
        TabFxRack rack; rack.prepare (SR); const TabFx* first = nullptr; const TabFx* same = nullptr;
        const Out o = through (rack, tone, 2, 120.0, 512, [&] (int pos)
        {
            if (pos == 512 * 40) rack.update (onTab (2, chainsOf ({ { TabKind::Plate } })));
            if (pos == 512 * 80) first = rack.effectAt (2, 0, 0);
            if (pos == 512 * 81) { auto t = chainsOf ({ { TabKind::Plate } }); t.chains[0].slots[0].p[0] = 0.8f; rack.update (onTab (2, t)); same = rack.effectAt (2, 0, 0); }
            if (pos == 512 * 140) rack.update (onTab (2, chainsOf ({ { TabKind::WoodRoom } })));
            if (pos == 512 * 200) rack.update (onTab (2, chainsOf ({ { TabKind::WoodRoom }, { TabKind::ClearCoat } })));
            if (pos == 512 * 260) rack.update ({});
        }, 0.5f, true);
        CHECK (first != nullptr && first == same, "turning a knob keeps the effect that is ringing");
        if (std::getenv ("SHOW")) for (int b = 9; b < 370; ++b) { double m = 0.0; for (int i = b * 512; i < b * 512 + 512; ++i) m = std::max (m, (double) std::fabs (o.l[(size_t) i] - o.l[(size_t) i - 1])); if (m > own * 3.0) std::printf ("      block %d: %.1f\n", b, m / own); }
        CHECK (finite (o) && steps (o) < own * 5.0, fmt ("put in, turned, swapped, doubled and taken off: the largest step is %.1f times the tone's own", steps (o) / own));
        CHECK (std::fabs (db (rmsOf (o, (int) (3.5 * SR)) / rmsOf (tone, (int) (3.5 * SR)))) < 0.01, "taken off, the tab is as it was");
    }

    std::printf ("\n7. in NeoBeat: the tab it is on, and only that one\n");
    {
        RenderInputs in = inputs (2); in.project.chain = bare();
        const Out dry = play (in, 6.0, 4.0);
        { RenderInputs same = in; same.project.tabFx = {}; CHECK (worstDifference (play (same, 6.0, 4.0), dry) == 0.0, "with no effects every sample is the same as without the feature"); }
        RenderInputs grid = in; grid.project.tabFx = onTab (kLayerGrid, chainsOf ({ { TabKind::Cathedral } }, -6.0f));
        CHECK (db (rmsOf (less (play (grid, 6.0, 4.0), dry))) < -100.0, fmt ("Layermax's tab sent to a cathedral leaves the drums alone (%.0f dB of difference)", db (rmsOf (less (play (grid, 6.0, 4.0), dry)))));
        RenderInputs drums = in; drums.project.tabFx = onTab (kLayerDrums, chainsOf ({ { TabKind::Cathedral } }, -12.0f));
        const Out wet = play (drums, 6.0, 4.0), added = less (wet, dry);
        CHECK (db (rmsOf (added, 0, (int) (4.0 * SR)) / rmsOf (dry, 0, (int) (4.0 * SR))) > -30.0, fmt ("the Drums tab sent to it has it: %.1f dB under the drums", db (rmsOf (added, 0, (int) (4.0 * SR)) / rmsOf (dry, 0, (int) (4.0 * SR)))));
        CHECK (db (rmsOf (wet, (int) (4.5 * SR), (int) (5.0 * SR))) > db (rmsOf (dry, (int) (4.5 * SR), (int) (5.0 * SR))) + 15.0, fmt ("and rings on after the stop: %.0f dB half a second later, against %.0f dB", db (rmsOf (wet, (int) (4.5 * SR), (int) (5.0 * SR))), db (rmsOf (dry, (int) (4.5 * SR), (int) (5.0 * SR)))));
        RenderInputs whole = in; whole.project.tabFx = onTab (kTabWhole, chainsOf ({ { TabKind::Cathedral } }, -12.0f));
        const Out all = play (whole, 6.0, 4.0);
        CHECK (worstDifference (all, wet) < 2.0e-3, fmt ("with only Drums playing, the whole mix sent to it is the same thing (furthest apart: %.2g)", worstDifference (all, wet)));
        auto off = chainsOf ({ { TabKind::Cathedral } }, -12.0f); off.dryDb = -60.0f;
        RenderInputs only = in; only.project.tabFx = onTab (kLayerDrums, off); const Out alone = play (only, 6.0, 4.0);
        CHECK (worstDifference (alone, added) < 2.0e-3, fmt ("with the tab's own sound all the way down, only the effect is left (furthest apart: %.2g)", worstDifference (alone, added)));
    }

    std::printf ("\n8. lanes with their own bus, the stage, BANDS and the other Drums layers\n");
    {
        RenderInputs in = inputs (2); in.project.chain = bare();
        for (auto& l : in.project.lanes) { l.transientOn = true; l.transient = 0.3f; }
        for (int p = 0; p < 4; ++p) { auto& pl = in.project.stereo.places[(size_t) stageNodeOfLane (0, p)]; pl.on = true; pl.x = p % 2 ? 0.7f : -0.7f; pl.y = 0.4f; }
        const Out dry = play (in, 4.0);
        auto t = chainsOf ({ { TabKind::PurestEcho } }); auto& e = t.chains[0].slots[0]; e.p[0] = tabTimeKnob (0); for (int i = 1; i < 5; ++i) e.p[(size_t) i] = i == 1 ? 1.0f : 0.0f; t.chains[0].slots[0].free = true; e.p[0] = 0.2f;
        in.project.tabFx = onTab (kLayerDrums, t);
        const Out wet = play (in, 4.0); const Out echo = less (wet, dry);
        // one clean echo of the whole tab is the tab itself, that much later: everything the tab plays has to be in it
        const int late = (int) std::lround (tabFreeSeconds (0.2f) * SR); double num = 0.0, aa = 0.0, bb = 0.0;
        for (int i = late + 4800; i < dry.size(); ++i) { const double x = dry.l[(size_t) (i - late)], y = echo.l[(size_t) i]; num += x * y; aa += x * x; bb += y * y; }
        const double like = num / std::sqrt (std::max (1.0e-30, aa * bb));
        CHECK (like > 0.93, fmt ("an echo of a tab whose lanes have transient designers and places on the stage is %.1f%% the tab itself: nothing is missing", like * 100.0));
        RenderInputs two = inputs (2); two.project.chain = bare(); two.project.drums.resize (1);
        auto withCopy = [&] (const RenderInputs& p) { return play (p, 4.0, 1.0e9, {}, [&] (Workstation& w)
        {
            w.ensureCopy (0); for (int s = 0; s < kNumScenes; ++s) w.setCopyScene (0, s, patternPreset (3).pattern);
            auto d = std::make_unique<DrumsLiveState>(); d->copies[0].on = true; d->copies[0].pads = p.pads; w.publishDrums (std::move (d));
        }); };
        const Out d0 = withCopy (two);
        two.project.tabFx = onTab (kLayerDrums2, t); const Out d2 = less (withCopy (two), d0);
        two.project.tabFx = onTab (kLayerDrums, t); const Out d1 = less (withCopy (two), d0);
        CHECK (rmsOf (d2) > 1.0e-3 && rmsOf (d1) > 1.0e-3 && worstDifference (d1, d2) > 1.0e-3, fmt ("the second Drums tab has effects of its own: %.0f dB from it, %.0f dB from the first, and they differ", db (rmsOf (d2)), db (rmsOf (d1))));
        RenderInputs fx = inputs (2); fx.project.tabFx = onTab (kLayerDrums, t);
        ExportRange r; const Rendered file = renderSong (fx, SR, r); Out a ((size_t) file.size()); a.l = file.l; a.r = file.r;
        fx.project.tabFx = {}; const Rendered plain = renderSong (fx, SR, r);
        CHECK (rmsOf (a) > 0.0 && file.size() >= plain.size(), fmt ("an exported file has them, and lasts %.2f s against %.2f s", file.size() / SR, plain.size() / SR));
    }

    std::printf ("\n9. changed from the editor's thread while the audio runs\n");
    {
        TabFxRack rack; rack.prepare (SR); std::atomic<bool> stop { false }; std::atomic<int> changes { 0 };
        std::thread editor ([&] { std::mt19937 rng (4u); while (! stop.load()) { std::array<TabChains, kNumTabs> a {}; for (int t : { 0, 2, kTabWhole }) { const int k = 1 + (int) (rng() % (unsigned) (kNumTabKinds - 1)), j = 1 + (int) (rng() % (unsigned) (kNumTabKinds - 1)); if (rng() % 5u) a[(size_t) t] = chainsOf ({ { (TabKind) k }, { (TabKind) j, (TabKind) k } }); } rack.update (a); ++changes; std::this_thread::sleep_for (std::chrono::milliseconds (3)); } });
        const Out in = noiseHits (8.0, { 0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 6.0 }, 0.2); bool good = true; double worst = 0.0;
        std::vector<float> wl (1024), wr (1024); TabClock c;
        for (int pos = 0; pos + 256 <= in.size(); pos += 256)
        {
            const auto a = std::chrono::steady_clock::now();
            rack.beginBlock();
            for (int t : { 0, 2, kTabWhole }) if (rack.on (t)) { rack.process (t, in.l.data() + pos, in.r.data() + pos, wl.data(), wr.data(), 256, c); for (int i = 0; i < 256; ++i) good = good && std::isfinite (wl[(size_t) i]) && std::isfinite (wr[(size_t) i]); }
            rack.endBlock();
            worst = std::max (worst, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - a).count());
            std::this_thread::sleep_for (std::chrono::microseconds (400));
        }
        stop.store (true); editor.join();
        CHECK (good && changes.load() > 50, fmt ("%d whole changes of three tabs during 8 s of sound: always sound, never an error", changes.load()));
    }

    std::printf ("\n%s: %d failure(s), %.0f s\n", failures == 0 ? "PASS" : "FAIL", failures, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    return failures == 0 ? 0 : 1;
}
