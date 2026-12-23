// NeoBeat 3.0 - tests for the sound engine (build step 2): the sound chain (Source/dsp/MasterChain.h), each
// lane's own effects with their switches (the lane-effect rule, Engine.h) and the band-limited sample reader
// (fix N1, Source/dsp/SincReader.h). Framework-free; each check prints what it measured.
//   test_chain [outdir]     (also writes WAVs to listen to when given)
#include "../Source/engine/Factory.h"
#include "../Source/engine/Workstation.h"
#include <algorithm>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using namespace nb;
static int failures = 0;
#define CHECK(cond, msg) do { const std::string m_ = (msg); if (! (cond)) { std::printf ("  FAIL: %s\n", m_.c_str()); ++failures; } else std::printf ("  ok:   %s\n", m_.c_str()); } while (0)
static const float SR = 48000.0f;
static const int BLOCK = 512;
static const double kPiT = 3.14159265358979323846;     // MSVC has no M_PI without _USE_MATH_DEFINES
static std::string outDir;

static std::string fmt (const char* f, ...)
{
    char buf[512];
    va_list a; va_start (a, f); std::vsnprintf (buf, sizeof buf, f, a); va_end (a);
    return buf;
}

struct Out { std::vector<float> l, r; };

static void writeWav (const std::string& name, const Out& o)
{
    if (outDir.empty()) return;
    std::ofstream f (outDir + "/" + name, std::ios::binary);
    const int n = (int) o.l.size(); const int bytes = n * 4;
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); u32 (36 + bytes); f.write ("WAVEfmt ", 8); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) SR); u32 ((uint32_t) SR * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 (bytes);
    for (int i = 0; i < n; ++i) for (float x : { o.l[(size_t) i], o.r[(size_t) i] }) { const int16_t s = (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, x)) * 32767.0f); f.write ((const char*) &s, 2); }
}

static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-30)); }
static double rmsOf (const Out& o, int a = 0, int b = -1)
{
    if (b < 0 || b > (int) o.l.size()) b = (int) o.l.size();
    double s = 0.0;
    for (int i = a; i < b; ++i) s += 0.5 * ((double) o.l[(size_t) i] * o.l[(size_t) i] + (double) o.r[(size_t) i] * o.r[(size_t) i]);
    return std::sqrt (s / std::max (1, b - a));
}
static double peakOf (const Out& o)
{
    double p = 0.0;
    for (size_t i = 0; i < o.l.size(); ++i) p = std::max (p, (double) std::max (std::fabs (o.l[i]), std::fabs (o.r[i])));
    return p;
}
static double crestDb (const Out& o) { return db (peakOf (o) / std::max (rmsOf (o), 1.0e-20)); }
// how far b is from a, against a's level (dB; -inf when identical)
static double residualDb (const Out& a, const Out& b)
{
    double e = 0.0, s = 0.0; const size_t n = std::min (a.l.size(), b.l.size());
    for (size_t i = 0; i < n; ++i)
    {
        e += (double) (a.l[i] - b.l[i]) * (a.l[i] - b.l[i]) + (double) (a.r[i] - b.r[i]) * (a.r[i] - b.r[i]);
        s += (double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i];
    }
    return e == 0.0 ? -400.0 : 10.0 * std::log10 (e / std::max (s, 1.0e-30));
}
static bool same (const Out& a, const Out& b) { return a.l == b.l && a.r == b.r; }
static bool finite (const Out& o) { for (size_t i = 0; i < o.l.size(); ++i) if (! std::isfinite (o.l[i]) || ! std::isfinite (o.r[i])) return false; return true; }

// the level of a steady sine in x (dB against a sine of amplitude 1)
static double sineLevelDb (const std::vector<float>& x, int a, int b)
{
    double s = 0.0;
    for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return 10.0 * std::log10 (std::max (s / std::max (1, b - a) / 0.5, 1.0e-30));
}
// the amplitude of frequency hz in x (Goertzel), dB against a sine of amplitude 1
static double toneDb (const std::vector<float>& x, int a, int b, double hz, double rate)
{
    const double w = 2.0 * kPiT * hz / rate, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = a; i < b; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * kPiT * (i - a) / (b - a));   // Hann, so leakage stays low
        const double s0 = x[(size_t) i] * win + c * s1 - s2; s2 = s1; s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return db (2.0 * std::sqrt (std::max (power, 0.0)) / (0.5 * (b - a)));
}

// ------------------------------------------------------------------ test sounds
static std::shared_ptr<const SampleData> sineSample (double hz, double rate, float seconds, float amp = 0.3f)
{
    auto s = std::make_shared<SampleData>(); s->sampleRate = (float) rate;
    const int n = (int) (seconds * rate);
    for (int i = 0; i < n; ++i)
    {
        const float fade = (float) std::min ({ 1.0, i / (0.01 * rate), (n - 1 - i) / (0.01 * rate) });
        const float v = amp * fade * (float) std::sin (2.0 * kPiT * hz * i / rate);
        s->left.push_back (v); s->right.push_back (v);
    }
    return s;
}
// a kick with a beater click: a falling sine and 2 ms of noise, stereo (the click a little wider)
static std::shared_ptr<const SampleData> kickSample (double rate)
{
    auto s = std::make_shared<SampleData>(); s->sampleRate = (float) rate;
    const int n = (int) (0.6 * rate);
    uint32_t seed = 12345u;
    double phase = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / rate;
        const double hz = 45.0 + 105.0 * std::exp (-t * 30.0);
        phase += 2.0 * kPiT * hz / rate;
        const double body = 0.6 * std::exp (-t * 7.0) * std::sin (phase);
        seed = seed * 1664525u + 1013904223u;
        const double noise = ((seed >> 8) / 8388608.0 - 1.0);
        const double click = t < 0.002 ? 0.35 * noise * (1.0 - t / 0.002) : 0.0;
        s->left.push_back ((float) (body + click));
        s->right.push_back ((float) (body + 0.8 * click));
    }
    return s;
}
static float rmsOfSample (const SampleData& s)
{
    double e = 0.0; for (float v : s.left) e += (double) v * v;
    return (float) std::sqrt (e / std::max<size_t> (1, s.left.size()));
}
static PadSettings sampleLane (const std::shared_ptr<const SampleData>& s)
{
    PadSettings ps; ps.useSample = true; ps.sample = s; ps.sampleRms = rmsOfSample (*s);
    return ps;
}

// One hit on lane 1 through a fresh engine: the lane's own effects as `lt`, the chain on or off.
static Out hitOnLane (const PadSettings& ps, const LaneTone& lt, bool chainOn, float seconds)
{
    auto e = std::make_unique<Engine>();
    e->prepare (SR);
    e->useLanes = true; e->lanes[0] = lt; e->chainOn = chainOn;
    e->pads[0] = ps;
    Out o; const int n = (int) (seconds * SR);
    o.l.assign ((size_t) n, 0.0f); o.r.assign ((size_t) n, 0.0f);
    e->trigger (0, 1.0f);
    for (int pos = 0; pos < n; pos += BLOCK) e->render (o.l.data() + pos, o.r.data() + pos, std::min (BLOCK, n - pos));
    return o;
}

// ------------------------------------------------------------------ the workstation, as the plugin drives it
static RenderInputs baseInputs (Workstation& w, int preset = 0)
{
    RenderInputs in;
    const Preset p = patternPreset (preset);
    for (auto& sc : in.scenes) sc = p.pattern;
    in.bpm = p.tempo; in.swing = p.swing;
    const auto& lib = w.kit().lib();
    for (int pad = 0; pad < kNumPads; ++pad) in.pads[(size_t) pad] = kitPadSettings (lib, 0, pad);
    return in;
}
static void load (Workstation& w, const RenderInputs& in)
{
    for (int s = 0; s < kNumScenes; ++s) w.setScene (s, in.scenes[(size_t) s]);
    w.publishLive (buildLiveState (in.project));
    w.render().renderNow (in, SR);
}
static Out play (Workstation& w, const RenderInputs& in, double seconds, const std::vector<MidiIn>& midiFirst = {})
{
    Out o; const int total = (int) (seconds * SR);
    o.l.assign ((size_t) total, 0.0f); o.r.assign ((size_t) total, 0.0f);
    std::vector<MidiOut> mo; mo.reserve (256);
    BlockParams bp; bp.swing = in.swing;
    double ppq = 0.0;
    for (int pos = 0; pos < total; pos += BLOCK)
    {
        const int n = std::min (BLOCK, total - pos);
        Transport tr; tr.bpm = in.bpm; tr.hostPlaying = true; tr.hostPpq = ppq; tr.hostHasPpq = true;
        mo.clear();
        for (int p = 0; p < kNumPads; ++p) w.kit().pads[(size_t) p] = in.pads[(size_t) p];
        // MIDI given for the first block arrives there (offsets within it)
        const bool first = pos == 0 && ! midiFirst.empty();
        w.process (o.l.data() + pos, o.r.data() + pos, n, tr, bp, first ? midiFirst.data() : nullptr, first ? (int) midiFirst.size() : 0, mo, nullptr);
        ppq += in.bpm / 60.0 * n / SR;
    }
    return o;
}
// play with the levers where `at` puts them (lever, seconds) -> 0..1, block by block
static Out playLevers (Workstation& w, const RenderInputs& in, double seconds, std::function<float (int, double)> at)
{
    Out o; const int total = (int) (seconds * SR);
    o.l.assign ((size_t) total, 0.0f); o.r.assign ((size_t) total, 0.0f);
    std::vector<MidiOut> mo; mo.reserve (256);
    BlockParams bp; bp.swing = in.swing;
    double ppq = 0.0;
    for (int pos = 0; pos < total; pos += BLOCK)
    {
        const int n = std::min (BLOCK, total - pos);
        for (int l = 0; l < kLevers; ++l) bp.levers[(size_t) l] = at (l, pos / SR);
        Transport tr; tr.bpm = in.bpm; tr.hostPlaying = true; tr.hostPpq = ppq; tr.hostHasPpq = true;
        mo.clear();
        for (int p = 0; p < kNumPads; ++p) w.kit().pads[(size_t) p] = in.pads[(size_t) p];
        w.process (o.l.data() + pos, o.r.data() + pos, n, tr, bp, nullptr, 0, mo, nullptr);
        ppq += in.bpm / 60.0 * n / SR;
    }
    return o;
}
static Out playFresh (const RenderInputs& in, double seconds)
{
    auto w = std::make_unique<Workstation>();
    w->prepare (SR, BLOCK);
    load (*w, in);
    return play (*w, in, seconds);
}

// The chain at its quietest: Colour at 0%, compressor, transient designer and disperser off, the EQ flat.
static ChainSettings neutralChain()
{
    ChainSettings c;
    c.colourAmount = 0.0f; c.compOn = false; c.transientOn = false; c.disperserOn = false;
    c.air = c.fire = c.stone = 0.5f;
    return c;
}

// A mix at the chain's reference level through a fresh chain with settings s; the master volume after the EQ.
// The peak control's look-ahead is taken off the start, so the output lines up with the input.
static Out throughChain (const Out& x, const ChainSettings& s, float master = 1.0f)
{
    MasterChain ch; ch.prepare (SR); ch.reset(); ch.apply (s, true);
    const int lat = ch.latency();
    Out o = x;
    o.l.resize (o.l.size() + (size_t) lat, 0.0f); o.r.resize (o.r.size() + (size_t) lat, 0.0f);
    for (size_t pos = 0; pos < o.l.size(); pos += BLOCK)
    {
        const int n = (int) std::min<size_t> (BLOCK, o.l.size() - pos);
        float* L = o.l.data() + pos; float* R = o.r.data() + pos;
        ch.processTone (L, R, n);
        for (int i = 0; i < n; ++i) { L[i] *= master; R[i] *= master; }
        ch.processOutput (L, R, n);
    }
    o.l.erase (o.l.begin(), o.l.begin() + lat); o.r.erase (o.r.begin(), o.r.begin() + lat);
    return o;
}

// A factory pattern with factory kit 1, as the plugin plays it (each lane's saved Hollow on, every other lane
// effect off), mixed to the chain's reference level with the chain itself set neutral: the input the chain sees.
static Out patternAtReference (int preset, int bars)
{
    auto e = std::make_unique<Engine>();
    e->prepare (SR);
    for (int pad = 0; pad < kNumPads; ++pad) e->pads[(size_t) pad] = kitPadSettings (e->lib(), 0, pad);
    e->useLanes = true;
    for (int pad = 0; pad < kNumPads; ++pad) e->lanes[(size_t) pad].hollowOn = e->pads[(size_t) pad].hollow > 0.0f;
    e->chain.apply (neutralChain());
    const Preset pr = patternPreset (preset);
    Sequencer seq; seq.prepare (SR); seq.setPattern (pr.pattern);
    for (int pad = 0; pad < Engine::kPads; ++pad) seq.setPreroll (pad, e->prerollSeconds (pad));
    const double bpm = pr.tempo, ppqLen = 4.0 * bars;
    const size_t n = (size_t) ((ppqLen * 60.0 / bpm + 1.0) * SR);
    Out o; o.l.assign (n, 0.0f); o.r.assign (n, 0.0f);
    std::vector<SeqEvent> events; events.reserve (2048);
    for (size_t pos = 0; pos < n; pos += 256)
    {
        const int len = (int) std::min<size_t> (256, n - pos);
        const double ppq0 = (double) pos / SR * bpm / 60.0;
        events.clear();
        seq.collect (ppq0, bpm, len, ppq0 < ppqLen, pr.swing, 0.0f, events);
        int done = 0;
        for (const auto& ev : events)
        {
            if (ev.offset > done) { e->render (o.l.data() + pos + done, o.r.data() + pos + done, ev.offset - done); done = ev.offset; }
            e->trigger (ev.pad, ev.velocity);
        }
        if (len > done) e->render (o.l.data() + pos + done, o.r.data() + pos + done, len - done);
    }
    return o;
}

int main (int argc, char** argv)
{
    if (argc > 1) outDir = argv[1];
    const auto t0 = std::chrono::steady_clock::now();

    // ------------------------------------------------------------------------------------------------
    std::printf ("1. a sample at another rate keeps its top end (fix N1: the band-limited reader)\n");
    {
        const auto& rd = SincReader::get();
        const double step = 44100.0 / 48000.0;
        const int table = rd.tableFor (step);
        double worstTo18 = 0.0, at20 = 0.0, linAt16 = 0.0;
        for (double f : { 1000.0, 8000.0, 12000.0, 16000.0, 18000.0, 19000.0, 20000.0 })
        {
            const int n = 44100;
            std::vector<float> x ((size_t) n), lin, snc;
            for (int i = 0; i < n; ++i) x[(size_t) i] = (float) std::sin (2.0 * kPiT * f * i / 44100.0);
            for (double pos = 100.0; pos < n - 100; pos += step)
            {
                const int i0 = (int) pos; const float fr = (float) (pos - i0);
                lin.push_back (x[(size_t) i0] + fr * (x[(size_t) i0 + 1] - x[(size_t) i0]));
                snc.push_back (rd.read (x, pos, table));
            }
            const double l = sineLevelDb (lin, 0, (int) lin.size()), s = sineLevelDb (snc, 0, (int) snc.size());
            std::printf ("     %5.0f Hz: linear %+6.2f dB, the reader %+6.2f dB\n", f, l, s);
            if (f <= 18000.0) worstTo18 = std::min (worstTo18, s);
            if (f == 20000.0) at20 = s;
            if (f == 16000.0) linAt16 = l;
        }
        CHECK (worstTo18 > -0.1, fmt ("a 44.1 kHz sample in a 48 kHz session is flat to 18 kHz: worst %.2f dB (linear lost %.1f dB at 16 kHz)", worstTo18, -linAt16));
        CHECK (at20 > -2.0, fmt ("and at 20 kHz it is %.2f dB", at20));

        // read faster: a 48 kHz sample tuned up 7 semitones. A 20 kHz tone would land at 30 kHz, above the
        // session's Nyquist, and fold back to 18 kHz; the reader's lower cutoff for that speed keeps it out.
        const double up = std::exp2 (7.0 / 12.0);
        const int tUp = rd.tableFor (up);
        auto readTone = [&] (double f, bool linear)
        {
            const int n = 48000;
            std::vector<float> x ((size_t) n), y;
            for (int i = 0; i < n; ++i) x[(size_t) i] = (float) std::sin (2.0 * kPiT * f * i / 48000.0);
            for (double pos = 100.0; pos < n - 100; pos += up)
            {
                const int i0 = (int) pos; const float fr = (float) (pos - i0);
                y.push_back (linear ? x[(size_t) i0] + fr * (x[(size_t) i0 + 1] - x[(size_t) i0]) : rd.read (x, pos, tUp));
            }
            return sineLevelDb (y, 0, (int) y.size());
        };
        const double foldLin = readTone (20000.0, true), fold = readTone (20000.0, false), kept = readTone (5000.0, false);
        CHECK (fold < -40.0, fmt ("tuned up 7 semitones, a 20 kHz tone folds back at %.1f dB (linear: %.1f dB)", fold, foldLin));
        CHECK (kept > -0.1, fmt ("while a 5 kHz tone keeps its level (%.2f dB)", kept));

        // through a lane: a 44.1 kHz sample at 1 kHz and one at 18 kHz, each on a lane with every effect off
        LaneTone off;
        auto levelThroughLane = [&] (double hz)
        {
            const Out o = hitOnLane (sampleLane (sineSample (hz, 44100.0, 0.5f)), off, false, 0.5f);
            return sineLevelDb (o.l, (int) (0.05f * SR), (int) (0.4f * SR));
        };
        const double l1 = levelThroughLane (1000.0), l18 = levelThroughLane (18000.0);
        CHECK (std::fabs (l18 - l1) < 0.2, fmt ("on a lane, 18 kHz against 1 kHz from a 44.1 kHz sample: %+.2f dB", l18 - l1));
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("2. a lane plays its sound as it is until an effect is switched on (the lane-effect rule)\n");
    {
        const auto kick = kickSample (48000.0);
        PadSettings ps = sampleLane (kick);
        LaneTone off;
        const Out raw = hitOnLane (ps, off, false, 1.0f);
        writeWav ("lane_raw_kick.wav", raw);
        // the lane against the sample itself, one gain per channel (the lane's level and pan law)
        Out ref; ref.l.assign (raw.l.size(), 0.0f); ref.r.assign (raw.r.size(), 0.0f);
        for (size_t i = 0; i < kick->left.size() && i < ref.l.size(); ++i) { ref.l[i] = kick->left[i]; ref.r[i] = kick->right[i]; }
        auto fit = [] (const std::vector<float>& y, const std::vector<float>& x)
        {
            double xy = 0.0, xx = 0.0;
            for (size_t i = 0; i < x.size(); ++i) { xy += (double) x[i] * y[i]; xx += (double) x[i] * x[i]; }
            return xy / std::max (xx, 1.0e-30);
        };
        const double gl = fit (raw.l, ref.l), gr = fit (raw.r, ref.r);
        Out scaled = ref;
        for (size_t i = 0; i < scaled.l.size(); ++i) { scaled.l[i] *= (float) gl; scaled.r[i] *= (float) gr; }
        const double res = residualDb (scaled, raw);
        CHECK (res < -90.0, fmt ("a raw kick on a lane with every effect off comes out as the kick: the difference is %.1f dB (gain %.2f dB)", res, db (gl)));
        CHECK (crestDb (raw) > crestDb (ref) - 0.05, fmt ("its attack is kept: crest %.2f dB, the kick itself %.2f dB", crestDb (raw), crestDb (ref)));

        struct Case { const char* name; PadSettings ps; LaneTone on, offWithAmount; };
        std::vector<Case> cases;
        {
            Case c { "Hollow", ps, {}, {} }; c.ps.hollow = 1.0f; c.on.hollowOn = true; cases.push_back (c);
        }
        { Case c { "Body", ps, {}, {} }; c.on.bodyOn = true; c.on.body = 0.5f; c.offWithAmount.body = 0.5f; cases.push_back (c); }
        { Case c { "Fat", ps, {}, {} }; c.on.fatOn = true; c.on.fat = 0.5f; c.offWithAmount.fat = 0.5f; cases.push_back (c); }
        { Case c { "Space", ps, {}, {} }; c.on.spaceOn = true; c.on.space = 0.5f; c.offWithAmount.space = 0.5f; cases.push_back (c); }
        { Case c { "Place (calibrated room)", ps, {}, {} }; c.on.place = 1; cases.push_back (c); }
        for (const auto& c : cases)
        {
            const Out on = hitOnLane (c.ps, c.on, false, 1.0f);
            const Out offAgain = hitOnLane (c.ps, c.offWithAmount, false, 1.0f);
            const double d = residualDb (raw, on);
            CHECK (d > -40.0 && finite (on), fmt ("%s switched on changes the kick (by %.1f dB against it)", c.name, d));
            CHECK (same (offAgain, raw), fmt ("%s switched off, its amount still set: the kick exactly as before", c.name));
        }
        { const Out on = hitOnLane (cases[0].ps, cases[0].on, false, 1.0f); writeWav ("lane_kick_hollow_on.wav", on); }
        const Out legacy = [&] { PadSettings p2 = ps; p2.place = -2; return hitOnLane (p2, off, false, 1.0f); }();
        CHECK (same (legacy, raw), "the old 'the sound's own room' (place -2) now plays dry");
        // a voice that last played a MaterialLab sound in a room, then the sample (before 18 Dec the sample kept
        // that voice's room)
        {
            auto e = std::make_unique<Engine>();
            e->prepare (SR);
            e->useLanes = true; e->chainOn = false;
            PadSettings clank; clank.sound = std::max (0, e->lib().find ("ml/clank"));
            e->pads[0] = clank; e->lanes[0].place = 1;
            std::vector<float> jl (48000), jr (48000);
            e->trigger (0, 1.0f);
            for (int k = 0; k < 8; ++k) e->render (jl.data(), jr.data(), 48000);   // until it and its room have died away
            e->pads[0] = ps; e->lanes[0] = off;
            Out o; o.l.assign (raw.l.size(), 0.0f); o.r.assign (raw.r.size(), 0.0f);
            e->trigger (0, 1.0f);
            for (size_t pos = 0; pos < o.l.size(); pos += BLOCK) e->render (o.l.data() + pos, o.r.data() + pos, (int) std::min<size_t> (BLOCK, o.l.size() - pos));
            CHECK (residualDb (raw, o) < -90.0, fmt ("a sample on a voice that last played a sound in a room comes out dry (%.1f dB from the raw kick)", residualDb (raw, o)));
        }

        // the lane's transient designer: +1 lifts the attack, -1 softens it, 0 leaves it close to as it was
        // (the voices here go straight to the lane's bus; section 3 covers prepared hits and effect units).
        // The lane 12 dB down, so the lifted attack stays clear of the safety knee that stands in for the chain.
        PadSettings quiet = ps; quiet.levelDb = -12.0f;
        const Out rawQuiet = hitOnLane (quiet, off, false, 1.0f);
        auto withTransient = [&] (float amount) { LaneTone t; t.transientOn = true; t.transient = amount; return hitOnLane (quiet, t, false, 1.0f); };
        const Out up = withTransient (1.0f), down = withTransient (-1.0f), mid = withTransient (0.0f);
        writeWav ("lane_kick_transient_up.wav", up);
        writeWav ("lane_kick_transient_down.wav", down);
        CHECK (crestDb (up) > crestDb (rawQuiet) + 3.0 && peakOf (up) <= 2.0 * peakOf (rawQuiet) * 1.001, fmt ("the lane's transient knob at +1 lifts the attack: crest %.2f -> %.2f dB, within its 6 dB ceiling", crestDb (rawQuiet), crestDb (up)));
        CHECK (crestDb (down) < crestDb (rawQuiet) - 0.5, fmt ("at -1 it softens it: crest %.2f -> %.2f dB", crestDb (rawQuiet), crestDb (down)));
        CHECK (residualDb (rawQuiet, mid) < -30.0, fmt ("at 0 it stays close to the kick (%.1f dB)", residualDb (rawQuiet, mid)));
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("3. the lane's transient knob reaches every way a lane is played\n");
    {
        auto w0 = std::make_unique<Workstation>(); w0->prepare (SR, BLOCK);
        RenderInputs base = baseInputs (*w0, 0);
        w0.reset();
        for (auto& sc : base.scenes) { sc = Pattern(); sc.length = 16; for (int s = 0; s < 16; s += 4) sc.steps[role::Snare][(size_t) s].vel = 120; }
        base.pads[role::Snare] = sampleLane (kickSample (48000.0));
        base.project.chain = neutralChain();
        struct Way { const char* name; CellFx fx; };
        const Way ways[] = { { "its own voices", CellFx() }, { "through a live insert (Chorus)", CellFx::library (MatrixFx::Chorus) },
                             { "through Friction Stretch", CellFx::friction (StretchParams()) } };
        for (const auto& way : ways)
        {
            RenderInputs a = base;
            a.project.padFx[role::Snare].inserts[0] = way.fx;
            RenderInputs b = a;
            b.project.lanes[role::Snare].transientOn = true; b.project.lanes[role::Snare].transient = 1.0f;
            const Out oa = playFresh (a, 2.0), ob = playFresh (b, 2.0), oa2 = playFresh (a, 2.0);
            CHECK (same (oa, oa2), fmt ("%s: the same project renders the same twice", way.name));
            CHECK (residualDb (oa, ob) > -40.0 && finite (ob), fmt ("%s: the transient knob changes the sound (%.1f dB), crest %.2f -> %.2f dB", way.name, residualDb (oa, ob), crestDb (oa), crestDb (ob)));
        }
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("4. the sound chain, stage by stage\n");
    {
        // a mix to work on: a factory pattern at the chain's reference level
        const Out mix = patternAtReference (0, 2);
        CHECK (finite (mix) && rmsOf (mix) > 1.0e-3, fmt ("a factory pattern at the reference level: rms %.1f dB, peak %.1f dB", db (rmsOf (mix)), db (peakOf (mix))));
        {
            MasterChain a, b; a.prepare (48000.0); b.prepare (96000.0);
            CHECK (a.latency() == 1 && b.latency() == 2, fmt ("the peak control looks ahead one 44.1 kHz sample: %d sample at 48 kHz, %d at 96 kHz (reported to the host)", a.latency(), b.latency()));
        }
        const Out flat = throughChain (mix, neutralChain());
        CHECK (residualDb (mix, flat) < -100.0, fmt ("Colour at 0%%, the rest off and the EQ flat: the mix passes unchanged (%.1f dB)", residualDb (mix, flat)));

        ChainSettings d;   // the defaults
        struct Stage { const char* name; ChainSettings s; };
        std::vector<Stage> stages;
        { ChainSettings s = neutralChain(); s.colourAmount = d.colourAmount; stages.push_back ({ "Colour at 20%", s }); }
        { ChainSettings s = neutralChain(); s.compOn = true; stages.push_back ({ "the bus compressor", s }); }
        { ChainSettings s = neutralChain(); s.transientOn = true; stages.push_back ({ "the transient designer", s }); }
        { ChainSettings s = neutralChain(); s.disperserOn = true; stages.push_back ({ "the disperser", s }); }
        { ChainSettings s = neutralChain(); s.air = 0.75f; stages.push_back ({ "the EQ's Air at 0.75", s }); }
        for (const auto& st : stages)
        {
            const Out o = throughChain (mix, st.s);
            CHECK (residualDb (mix, o) > -60.0 && finite (o), fmt ("%s alone changes the mix (%.1f dB against it; level %+.2f dB, crest %+.2f dB)", st.name, residualDb (mix, o), db (rmsOf (o) / rmsOf (mix)), crestDb (o) - crestDb (mix)));
        }

        // the eight colours, each different from the others
        std::vector<Out> modes;
        for (int m = 0; m < ChainSettings::kColourModes; ++m) { ChainSettings s = neutralChain(); s.colourAmount = 1.0f; s.colourMode = m; modes.push_back (throughChain (mix, s)); }
        double closest = 0.0; int ca = 0, cb = 1;
        for (int a = 0; a < (int) modes.size(); ++a)
            for (int b = a + 1; b < (int) modes.size(); ++b)
            {
                const double r = residualDb (modes[(size_t) a], modes[(size_t) b]);
                if (a == 0 && b == 1) closest = r;
                if (r < closest) { closest = r; ca = a; cb = b; }
            }
        CHECK (closest > -50.0, fmt ("the eight colours all differ: the closest two, %s and %s, by %.1f dB", colourModeName (ca), colourModeName (cb), closest));

        // 20% colour is the same colour at any master volume: the master comes after the EQ
        const Out full = throughChain (mix, d, 1.0f), half = throughChain (mix, d, 0.5f);
        Out halfUp = half; for (size_t i = 0; i < halfUp.l.size(); ++i) { halfUp.l[i] *= 2.0f; halfUp.r[i] *= 2.0f; }
        CHECK (peakOf (full) < 0.9 && residualDb (full, halfUp) < -100.0, fmt ("the master volume comes after the colour: half the master is the same sound 6 dB down (%.1f dB)", residualDb (full, halfUp)));

        // the transient designer's ceiling: clicks after silence, the designer at its strongest
        {
            Out clicks; clicks.l.assign ((size_t) SR, 0.0f); clicks.r.assign ((size_t) SR, 0.0f);
            for (int k = 0; k < 8; ++k) for (int i = 0; i < 48; ++i) { const float v = 0.2f * std::exp (-i / 8.0f); clicks.l[(size_t) (k * 6000 + i)] = v; clicks.r[(size_t) (k * 6000 + i)] = v; }
            ChainSettings s = neutralChain(); s.transientOn = true; s.transient = 1.0f;
            const Out o = throughChain (clicks, s);
            const double gain = db (peakOf (o) / peakOf (clicks));
            CHECK (gain <= s.transientCeilingDb + 0.01, fmt ("the transient designer never lifts more than its ceiling of %.0f dB: clicks after silence came out %+.2f dB", s.transientCeilingDb, gain));
        }

        // the peak control: a mix 12 dB too hot stays under full scale
        {
            Out hot = mix; for (size_t i = 0; i < hot.l.size(); ++i) { hot.l[i] *= 4.0f * 2.857f; hot.r[i] *= 4.0f * 2.857f; }
            const Out o = throughChain (hot, d);
            CHECK (peakOf (o) <= 1.0, fmt ("a mix pushed 12 dB over full scale comes out with its peak at %.3f", peakOf (o)));
        }

        // the disperser: every frequency keeps its level, the low ones arrive later
        {
            Disperser dsp; dsp.prepare (SR); dsp.set (1.0f, 200.0f, 0.5f);
            double worst = 0.0;
            for (double f : { 40.0, 100.0, 200.0, 400.0, 1000.0, 4000.0, 12000.0 })
            {
                dsp.reset();
                const int n = (int) SR;
                std::vector<float> l ((size_t) n), r ((size_t) n);
                for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.25 * std::sin (2.0 * kPiT * f * i / SR));
                dsp.process (l.data(), r.data(), n);
                worst = std::max (worst, std::fabs (sineLevelDb (l, n / 2, n) - db (0.25)));
            }
            CHECK (worst < 0.01, fmt ("the disperser leaves every level as it was (32 sections at 200 Hz: worst %.4f dB)", worst));
            auto arrival = [&] (double f)
            {
                dsp.reset();
                const int n = (int) (0.4 * SR), c = (int) (0.1 * SR);
                std::vector<float> l ((size_t) n), r ((size_t) n);
                const double width = 6.0 / f;   // six cycles either side
                for (int i = 0; i < n; ++i) { const double t = (i - c) / SR; l[(size_t) i] = r[(size_t) i] = (float) (std::exp (-0.5 * (t / width) * (t / width)) * std::sin (2.0 * kPiT * f * t)); }
                dsp.process (l.data(), r.data(), n);
                // the energy's centre of gravity, against the burst's own
                double m = 0.0, e = 0.0;
                for (int i = 0; i < n; ++i) { const double v = (double) l[(size_t) i] * l[(size_t) i]; m += v * i; e += v; }
                return (m / e - c) / SR * 1000.0;
            };
            const double at200 = arrival (200.0), at5k = arrival (5000.0);
            CHECK (at200 > at5k + 1.0, fmt ("and it holds 200 Hz back: %.1f ms, against %.2f ms at 5 kHz", at200, at5k));
        }

        // the EQ's harmonics: none while a knob is flat, a trace through most of its travel, plain at the top
        {
            Out sine; sine.l.assign ((size_t) SR, 0.0f);
            for (int i = 0; i < (int) SR; ++i) sine.l[(size_t) i] = (float) (0.25 * std::sin (2.0 * kPiT * 100.0 * i / SR));
            sine.r = sine.l;
            auto third = [&] (float stone, bool chain)
            {
                Out o = sine;
                if (chain) { ChainSettings s = neutralChain(); s.stone = stone; o = throughChain (sine, s); }
                else
                {
                    aw::Stonefire eq; eq.prepare (SR); eq.reset (1u, 2u); eq.noise = false; eq.C = stone;
                    // in blocks, as the chain runs it: Stonefire glides to a new setting over its first block
                    for (size_t pos = 0; pos < o.l.size(); pos += BLOCK)
                    {
                        float* io[2] = { o.l.data() + pos, o.r.data() + pos };
                        eq.processReplacing (io, io, (int) std::min<size_t> (BLOCK, o.l.size() - pos));
                    }
                }
                return toneDb (o.l, (int) (0.25 * SR), (int) SR, 300.0, SR) - toneDb (o.l, (int) (0.25 * SR), (int) SR, 100.0, SR);
            };
            std::printf ("     a 100 Hz tone's 3rd harmonic, Stone at 0.5 / 0.75 / 0.9 / 1.0\n");
            double add75 = 0.0, add100 = 0.0, flat = 0.0;
            for (float k : { 0.5f, 0.75f, 0.9f, 1.0f })
            {
                const double alone = third (k, false), withStage = third (k, true);
                std::printf ("       %.2f: Stonefire alone %6.1f dB, with the harmonic stage %6.1f dB\n", k, alone, withStage);
                if (k == 0.5f) flat = withStage;
                if (k == 0.75f) add75 = withStage - alone;
                if (k == 1.0f) add100 = withStage - alone;
            }
            CHECK (flat < -120.0, fmt ("with the knob flat there are none (%.0f dB)", flat));
            CHECK (add75 < 0.5 && add100 > 6.0, fmt ("the harmonic stage adds %.1f dB at 0.75 and %.1f dB at full", add75, add100));
        }

        // the same project gives the same sound, run after run
        {
            const Out a = throughChain (mix, d), b = throughChain (mix, d);
            CHECK (same (a, b), "the chain at its defaults gives the same output twice, dither included");
        }
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("5. the defaults, measured on factory patterns (kit 1)\n");
    {
        const int patterns[] = { 0, 3, 7, 12, 20, 31, 44, 58, 71, 90, 110, 130 };
        ChainSettings d;
        const float tries[] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
        std::vector<double> crestChange (std::size (tries), 0.0), crestMin (std::size (tries), 1.0e9);
        double levelChange = 0.0, crestDefault = 0.0;
        int count = 0;
        for (int pi : patterns)
        {
            if (pi >= numPatterns()) continue;
            const Out mix = patternAtReference (pi, 2);
            if (rmsOf (mix) < 1.0e-4) continue;
            ++count;
            for (size_t k = 0; k < std::size (tries); ++k)
            {
                ChainSettings s = neutralChain(); s.transientOn = true; s.transient = tries[k];
                const double c = crestDb (throughChain (mix, s)) - crestDb (mix);
                crestChange[k] += c; crestMin[k] = std::min (crestMin[k], c);
            }
            const Out all = throughChain (mix, d);
            levelChange += db (rmsOf (all) / rmsOf (mix));
            crestDefault += crestDb (all) - crestDb (mix);
            if (pi == 0) { writeWav ("chain_pattern1_before.wav", mix); writeWav ("chain_pattern1_defaults.wav", all); }
        }
        for (size_t k = 0; k < std::size (tries); ++k)
            std::printf ("     transient designer at %+.2f (Point %+.1f): crest %+.2f dB on average, %+.2f at least\n", tries[k], 2.0 * pointAmount (tries[k]) - 1.0, crestChange[k] / count, crestMin[k]);
        std::printf ("     the whole chain at its defaults: level %+.2f dB, crest %+.2f dB on average (%d patterns)\n", levelChange / count, crestDefault / count, count);
        size_t def = 0; for (size_t k = 0; k < std::size (tries); ++k) if (tries[k] == d.transient) def = k;
        CHECK (count >= 8 && crestChange[def] / count > 0.5 && crestChange[def] / count < 3.0,
               fmt ("the transient designer's default (%+.2f) lifts the attacks moderately: %+.2f dB of crest on average", d.transient, crestChange[def] / count));
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("6. each layer's level, mute and solo (step 3)\n");
    {
        auto w0 = std::make_unique<Workstation>(); w0->prepare (SR, BLOCK);
        RenderInputs base = baseInputs (*w0, 0);
        w0.reset();
        base.project.chain = neutralChain();
        // a Sampler zone: a 1 kHz tone across the keys, played from a key while the pattern runs
        const auto tone = sineSample (1000.0, 48000.0, 1.5f, 0.2f);
        base.files["layer-test-tone.wav"] = tone;
        nb::Zone z; z.name = "tone"; z.src = nb::ZoneSource::Sample; z.file = "layer-test-tone.wav"; z.loKey = 90; z.hiKey = 96; z.root = 90;
        base.project.keymap.zones.push_back (z);
        auto render = [&] (const std::array<LayerMix, kNumLayers>& mix, bool key)
        {
            RenderInputs in = base; in.project.layerMix = mix;
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            if (key) w->auditionNote (90, 0.9f);
            return play (*w, in, 2.0);
        };
        auto tail = [] (const Out& o) { Out t; t.l.assign (o.l.begin() + 4096, o.l.end()); t.r.assign (o.r.begin() + 4096, o.r.end()); return t; };
        std::array<LayerMix, kNumLayers> mix {};
        const Out all = render (mix, false);
        mix[kLayerDrums].levelDb = -6.0206f;
        Out half = render (mix, false);
        for (auto& v : half.l) v *= 2.0f; for (auto& v : half.r) v *= 2.0f;
        CHECK (residualDb (tail (all), tail (half)) < -90.0, fmt ("Drums at -6 dB: the same sound at half the level (%.1f dB once the level has glided there)", residualDb (tail (all), tail (half))));
        mix = {}; mix[kLayerDrums].mute = true;
        const Out muted = render (mix, false);
        CHECK (peakOf (tail (muted)) < 1.0e-6, fmt ("Drums muted: silence (peak %.1f dB)", db (peakOf (tail (muted)))));
        mix = {}; mix[kLayerSampler].solo = true;
        const Out soloOther = render (mix, false);
        CHECK (peakOf (tail (soloOther)) < 1.0e-6, "another layer soloed: Drums silent too");
        // the Sampler's zone against the Drums layer
        mix = {}; mix[kLayerDrums].mute = true;
        const Out keyOnly = render (mix, true);
        CHECK (toneDb (keyOnly.l, 4096, 48000, 1000.0, SR) > -30.0, fmt ("Drums muted, a key still plays the Sampler's tone (%.1f dB)", toneDb (keyOnly.l, 4096, 48000, 1000.0, SR)));
        mix[kLayerSampler].mute = true;
        const Out bothMuted = render (mix, true);
        CHECK (peakOf (tail (bothMuted)) < 1.0e-6, "the Sampler muted as well: silence");
        // a change mid-play glides over one segment instead of jumping
        {
            RenderInputs in = base;
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            Out o = play (*w, in, 1.0);
            in.project.layerMix[kLayerDrums].mute = true;
            w->publishLive (buildLiveState (in.project));
            const Out after = play (*w, in, 0.2);
            const double first = std::fabs (after.l[0]), late = peakOf (tail (after));
            CHECK (late < 1.0e-6 && first <= peakOf (o) + 1.0e-6, fmt ("muting mid-play fades over one segment, then silence (peak %.1f dB after it)", db (late)));
        }
        // Layermax alone (the sequencer silent): a kit row, and a hat row through its live Bounce Delay window.
        // The window is an effect unit, the row a player: both must follow Layermax's switches, not Drums'.
        {
            RenderInputs g = base;
            for (auto& sc : g.scenes) { sc = Pattern(); sc.length = 16; }
            auto& gp = g.project.grid; gp.play = true; gp.useKit = true;
            auto& pat = gp.patterns[0]; pat.length = 16; pat.rate = 1;
            for (int col = 0; col < 16; col += 4) pat.cells[(size_t) (role::Kick * 64 + col)] = GridPattern::pack (220, 128, 128, GridPattern::kOn);
            for (int col = 2; col < 16; col += 4) pat.cells[(size_t) (role::Hat * 64 + col)] = GridPattern::pack (200, 128, 128, GridPattern::kOn | GridPattern::kBd);
            g.project.bd[1].on = true; g.project.bd[1].src = { SourceKind::GridRow, role::Hat }; g.project.bd[1].replace = true;
            auto renderGrid = [&] (const std::array<LayerMix, kNumLayers>& mix)
            {
                RenderInputs in = g; in.project.layerMix = mix;
                auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
                load (*w, in);
                return play (*w, in, 2.0);
            };
            std::array<LayerMix, kNumLayers> gm {};
            const Out gAll = renderGrid (gm);
            gm[kLayerDrums].mute = true;
            const Out gDrumsMuted = renderGrid (gm);
            CHECK (peakOf (gAll) > 0.01 && residualDb (gAll, gDrumsMuted) < -90.0,
                   fmt ("Layermax plays with Drums muted, its window included: unchanged (%.1f dB)", residualDb (gAll, gDrumsMuted)));
            gm = {}; gm[kLayerGrid].mute = true;
            const Out gMuted = renderGrid (gm);
            CHECK (peakOf (tail (gMuted)) < 1.0e-6, fmt ("Layermax muted: silence, its Bounce Delay window too (peak %.1f dB)", db (peakOf (tail (gMuted)))));
        }
        // What a layer hears from outside (step 4): the Sampler's tone zone (keys 90-96) played by MIDI on note 92,
        // with Drums muted so only the Sampler can sound. A range, a velocity window or a channel that leaves the
        // note out must leave it silent; the sequencer's own hits are never filtered.
        {
            auto key = [&] (const std::array<LayerMix, kNumLayers>& mix, int vel127, int channel)
            {
                RenderInputs in = base; in.project.layerMix = mix; in.project.layerMix[kLayerDrums].mute = true;
                auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
                load (*w, in);
                std::vector<MidiIn> m { { 0, 0, 92, vel127 / 127.0f, channel } };
                const Out o = play (*w, in, 1.0, m);
                return toneDb (o.l, 2048, 24000, 1000.0, SR);
            };
            std::array<LayerMix, kNumLayers> km {};
            const double open = key (km, 100, 1);
            CHECK (open > -30.0, fmt ("note 92 on channel 1 plays the Sampler's tone (%.1f dB)", open));
            km[kLayerSampler].keyHi = 91;
            const double below = key (km, 100, 1);
            CHECK (below < -90.0, fmt ("with the Sampler's keys ending at G5 (91), note 92 is silent (%.1f dB)", below));
            km = {}; km[kLayerSampler].velLo = 101;
            const double soft = key (km, 100, 1), hard = key (km, 110, 1);
            CHECK (soft < -90.0 && hard > -30.0, fmt ("softest 101: velocity 100 silent (%.1f dB), 110 heard (%.1f dB)", soft, hard));
            km = {}; km[kLayerSampler].channel = 2;
            const double ch1 = key (km, 100, 1), ch2 = key (km, 100, 2), own = key (km, 100, 0);
            CHECK (ch1 < -90.0 && ch2 > -30.0 && own > -30.0,
                   fmt ("listening on channel 2: channel 1 silent (%.1f dB), channel 2 heard (%.1f dB), NeoBeat's own keys heard (%.1f dB)", ch1, ch2, own));
            // the Drums layer narrowed to one key: the sequencer still plays every lane
            RenderInputs in = base; in.project.layerMix[kLayerDrums].keyLo = in.project.layerMix[kLayerDrums].keyHi = 127;
            const Out seq = playFresh (in, 2.0), seqAll = playFresh (base, 2.0);
            CHECK (residualDb (seq, seqAll) < -90.0, fmt ("Drums' key range does not touch the sequencer's own hits (%.1f dB)", residualDb (seq, seqAll)));
        }
    }

    std::printf ("7. several Drums layers: a second, third and fourth kit, each with its own sequencer (step 4)\n");
    {
        auto w0 = std::make_unique<Workstation>(); w0->prepare (SR, BLOCK);
        RenderInputs base = baseInputs (*w0, 0);
        w0.reset();
        base.project.chain = neutralChain();
        auto tail = [] (const Out& o) { Out t; t.l.assign (o.l.begin() + 4096, o.l.end()); t.r.assign (o.r.begin() + 4096, o.r.end()); return t; };
        // a copy that holds exactly what the first Drums layer holds: the same kit, the same scenes
        auto copyLike = [&] (const RenderInputs& in, Workstation& w, int mode = 0)
        {
            w.ensureCopy (0);                        // as the processor does before it publishes a copy
            auto d = std::make_unique<DrumsLiveState>();
            auto& c = d->copies[0];
            c.on = true; c.pads = in.pads; c.lanes = in.project.lanes; c.mode = mode;
            for (int s = 0; s < kNumScenes; ++s) w.setCopyScene (0, s, in.scenes[(size_t) s]);
            w.publishDrums (std::move (d));
        };
        auto run = [&] (const RenderInputs& in, bool withCopy, double secs, int mode = 0, const std::vector<MidiIn>& midi = {})
        {
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            if (withCopy) copyLike (in, *w, mode);
            return play (*w, in, secs, midi);
        };
        const Out first = run (base, false, 2.0);
        // the first layer muted, the copy alone: the same kit and pattern through the copy's own engine
        RenderInputs m1 = base; m1.project.layerMix[kLayerDrums].mute = true;
        const Out copyAlone = run (m1, true, 2.0);
        CHECK (peakOf (copyAlone) > 0.05 && std::fabs (db (rmsOf (copyAlone)) - db (rmsOf (first))) < 0.5,
               fmt ("a second Drums layer with the same kit and pattern plays them as the first does: %.2f dB against %.2f dB", db (rmsOf (copyAlone)), db (rmsOf (first))));
        // both together: about twice the first (6 dB up where the two line up)
        const Out both = run (base, true, 2.0);
        CHECK (db (rmsOf (both)) - db (rmsOf (first)) > 4.0, fmt ("both layers together: %.1f dB louder than one", db (rmsOf (both)) - db (rmsOf (first))));
        // the copy's own mute, level and solo
        RenderInputs m2 = m1; m2.project.layerMix[kLayerDrums2].mute = true;
        CHECK (peakOf (tail (run (m2, true, 2.0))) < 1.0e-6, "the second Drums layer muted as well: silence");
        RenderInputs m3 = base; m3.project.layerMix[kLayerDrums2].solo = true;
        const Out solo2 = run (m3, true, 2.0);
        CHECK (residualDb (tail (solo2), tail (copyAlone)) < -90.0, fmt ("the second Drums layer soloed: only it plays (%.1f dB from it alone)", residualDb (tail (solo2), tail (copyAlone))));
        RenderInputs m4 = m1; m4.project.layerMix[kLayerDrums2].levelDb = -6.0206f;
        Out half = run (m4, true, 2.0);
        for (auto& v : half.l) v *= 2.0f; for (auto& v : half.r) v *= 2.0f;
        CHECK (residualDb (tail (half), tail (copyAlone)) < -90.0, fmt ("its level at -6 dB: half (%.1f dB)", residualDb (tail (half), tail (copyAlone))));
        // Pads mode: the copy's sequencer stays still; a key plays a lane (C1 = lane 1, as in the first layer)
        RenderInputs m5 = m1;
        const Out padsIdle = run (m5, true, 1.0, 2);
        CHECK (peakOf (padsIdle) < 1.0e-6, "in Pads mode the copy's sequencer stays still");
        const Out padsKey = run (m5, true, 1.0, 2, { { 0, 0, 36, 0.9f, 1 } });
        CHECK (peakOf (padsKey) > 0.01, fmt ("and C1 from MIDI plays its lane 1 (peak %.1f dB)", db (peakOf (padsKey))));
        // its key range moves the lanes: lowest key C3 puts lane 1 on C3
        RenderInputs m6 = m5; m6.project.layerMix[kLayerDrums2].keyLo = 60;
        CHECK (peakOf (run (m6, true, 1.0, 2, { { 0, 0, 36, 0.9f, 1 } })) < 1.0e-6 && peakOf (run (m6, true, 1.0, 2, { { 0, 0, 60, 0.9f, 1 } })) > 0.01,
               "with its lowest key at C3, C1 passes it by and C3 plays lane 1");
        // Key mode: nothing until a key from C3 is held; held, it runs the copy's sequence
        const Out keyIdle = run (m5, true, 1.0, 1);
        const Out keyHeld = run (m5, true, 2.0, 1, { { 0, 0, 60, 0.9f, 1 } });
        CHECK (peakOf (keyIdle) < 1.0e-6 && std::fabs (db (rmsOf (keyHeld)) - db (rmsOf (copyAlone))) < 1.0,
               fmt ("in Key mode it waits for a key; holding C3 runs its sequence (%.2f dB, %.2f dB in Host mode)", db (rmsOf (keyHeld)), db (rmsOf (copyAlone))));
    }

    std::printf ("8. the levers (step 5)\n");
    {
        auto w0 = std::make_unique<Workstation>(); w0->prepare (SR, BLOCK);
        RenderInputs base = baseInputs (*w0, 0);
        w0.reset();
        base.project.chain = neutralChain();
        CHECK (base.project.levers[0].name == "Tone" && base.project.levers[7].name == "Jack" && base.project.levers[5].targets[0].dest == "pad/*/space",
               "a new preset's eight levers: Tone, Decay, Drive, Hollow, Tune, Space, Swing, Jack, each on every lane");
        auto run = [&] (const RenderInputs& in, std::function<float (int, double)> at, double secs = 2.0)
        {
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            return playLevers (*w, in, secs, at);
        };
        auto middle = [] (int, double) { return 0.5f; };
        const Out ref = playFresh (base, 2.0), mid = run (base, middle);
        CHECK (residualDb (ref, mid) < -200.0, fmt ("every lever in the middle: the sound as it was (%.1f dB)", residualDb (ref, mid)));
        // Tone up: brighter (more above 4 kHz, against the whole); down: darker
        auto bright = [] (const Out& o)
        {
            double hi = 0.0, all = 0.0, lp = 0.0;
            for (float x : o.l) { lp += 0.25 * ((double) x - lp); const double h = x - lp; hi += h * h; all += (double) x * x; }
            return 10.0 * std::log10 (std::max (1.0e-30, hi) / std::max (1.0e-30, all));
        };
        const Out up = run (base, [] (int l, double) { return l == 0 ? 1.0f : 0.5f; }), down = run (base, [] (int l, double) { return l == 0 ? 0.0f : 0.5f; });
        CHECK (bright (up) > bright (mid) + 1.0 && bright (down) < bright (mid) - 1.0,
               fmt ("Tone up brightens every lane, down darkens it: high share %.1f / %.1f / %.1f dB", bright (down), bright (mid), bright (up)));
        // Decay up: longer; measured as the level in the second half of each beat
        auto tailOf = [] (const Out& o)
        {
            const int beat = (int) (SR * 60.0 / 120.0);
            double t = 0.0;
            for (size_t i = 0; i < o.l.size(); ++i) if ((int) (i % (size_t) beat) > beat / 2) t += (double) o.l[i] * o.l[i];
            return 10.0 * std::log10 (std::max (1.0e-30, t));
        };
        const Out longer = run (base, [] (int l, double) { return l == 1 ? 1.0f : 0.5f; });
        CHECK (tailOf (longer) > tailOf (mid) + 1.0, fmt ("Decay up: the hits ring longer (late in each beat %+.1f dB)", tailOf (longer) - tailOf (mid)));
        // Space up adds room to lanes whose Space is off: the room spreads the hits, so the side grows
        auto sideShare = [] (const Out& o)
        {
            double sd = 0.0, all = 0.0;
            for (size_t i = 0; i < o.l.size(); ++i) { const double m = 0.5 * (o.l[i] + o.r[i]), d = 0.5 * (o.l[i] - o.r[i]); sd += d * d; all += m * m + d * d; }
            return 10.0 * std::log10 (std::max (1.0e-30, sd) / std::max (1.0e-30, all));
        };
        const Out roomy = run (base, [] (int l, double) { return l == 5 ? 1.0f : 0.5f; });
        CHECK (sideShare (roomy) > sideShare (mid) + 1.0 && tailOf (roomy) > tailOf (mid),
               fmt ("Space up: room on every lane, Space switched off or not (side %+.1f dB, late in each beat %+.1f dB)", sideShare (roomy) - sideShare (mid), tailOf (roomy) - tailOf (mid)));
        // a lever moved while playing glides: the voices' tone, drive, pan and level glide over 32 samples
        const Out swept = run (base, [] (int l, double t) { return l == 2 ? (float) std::fmod (t * 4.0, 1.0) : 0.5f; });
        double worstJump = 0.0;
        for (size_t i = 2; i < swept.l.size(); ++i)
            worstJump = std::max (worstJump, std::fabs ((double) swept.l[i] - 2.0 * swept.l[i - 1] + swept.l[i - 2]));
        CHECK (peakOf (swept) > 0.01 && std::isfinite (worstJump), fmt ("Drive swept up and down four times a second: plays, finite (second difference at most %.3f)", worstJump));
        // a lever on lane 1's level flipped between its ends ten times a second, lane 1 holding one long sine: its level
        // follows, and each change is spread over 32 samples (it jumped in one before step 5). The level is read as the
        // ratio to the same hit with the lever in the middle, where that is loud enough to read.
        RenderInputs lv = base;
        lv.project.levers[0].targets = { { "pad/0/level", 0.5f } };
        lv.pads[0] = sampleLane (sineSample (440.0, SR, 2.5f));
        for (auto& sc : lv.scenes) { sc = Pattern(); sc.length = 16; }
        lv.scenes[0].steps[0][0].vel = 100;
        const Out flipped = run (lv, [] (int l, double t) { return l == 0 ? ((int) (t * 10.0) % 2 == 0 ? 1.0f : 0.0f) : 0.5f; });
        const Out lvMid = run (lv, middle);
        double gLo = 1.0e9, gHi = 0.0, worstStep = 0.0, gPrev = -1.0;
        const double floorAt = 0.05 * peakOf (lvMid);
        for (size_t i = 0; i < flipped.l.size(); ++i)
        {
            const double g = std::fabs (lvMid.l[i]) >= floorAt ? flipped.l[i] / lvMid.l[i] : -1.0;
            if (g <= 0.0) { gPrev = -1.0; continue; }
            gLo = std::min (gLo, g); gHi = std::max (gHi, g);
            if (gPrev > 0.0) worstStep = std::max (worstStep, std::fabs (std::log (g / gPrev)));
            gPrev = g;
        }
        const double swing = gHi > 0.0 ? std::log (gHi / gLo) : 0.0;
        // in one jump a step would be the whole swing; a straight glide over 32 samples moves at most about 14% of it
        // in one sample (its first step from the quiet end, the gain going up in equal steps)
        CHECK (swing > 1.0 && worstStep < 0.25 * swing,
               fmt ("a lever on a lane's level flipped ten times a second: the level swings %.1f dB and moves at most %.1f%% of that from one sample to the next",
                    20.0 * swing / std::log (10.0), 100.0 * worstStep / std::max (swing, 1.0e-9)));
        // Swing up: the off-beats move later; the sound changes and keeps its hits
        const Out swung = run (base, [] (int l, double) { return l == 6 ? 1.0f : 0.5f; });
        CHECK (residualDb (swung, mid) > -40.0 && std::fabs (db (rmsOf (swung)) - db (rmsOf (mid))) < 1.0,
               fmt ("Swing up moves the off-beats (%.1f dB apart) and keeps the level (%+.2f dB)", residualDb (swung, mid), db (rmsOf (swung)) - db (rmsOf (mid))));
        // a lever with nothing on it changes nothing; one put on a lane's level moves only that lane
        RenderInputs none = base; none.project.levers[0].targets.clear();
        const Out noTarget = run (none, [] (int l, double) { return l == 0 ? 1.0f : 0.5f; });
        CHECK (residualDb (noTarget, mid) < -200.0, "a lever with nothing on it changes nothing");
        RenderInputs one = base; one.project.levers[0].targets = { { "pad/0/level", 0.5f } };
        const Out kickDown = run (one, [] (int l, double) { return l == 0 ? 0.0f : 0.5f; });
        CHECK (db (rmsOf (kickDown)) < db (rmsOf (mid)) - 0.5, fmt ("put on lane 1's level and pulled down: quieter (%+.1f dB)", db (rmsOf (kickDown)) - db (rmsOf (mid))));
        // the other Drums layers: a lever on every lane reaches theirs; one put on a lane of theirs reaches only that layer
        auto runCopy = [&] (const RenderInputs& in, std::function<float (int, double)> at)
        {
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            w->ensureCopy (0);
            auto d = std::make_unique<DrumsLiveState>();
            auto& c = d->copies[0];
            c.on = true; c.pads = in.pads; c.lanes = in.project.lanes;
            for (int sc = 0; sc < kNumScenes; ++sc) w->setCopyScene (0, sc, in.scenes[(size_t) sc]);
            w->publishDrums (std::move (d));
            return playLevers (*w, in, 2.0, at);
        };
        RenderInputs alone = base; alone.project.layerMix[kLayerDrums].mute = true;      // Drums 2 alone
        const Out cMid = runCopy (alone, middle), cUp = runCopy (alone, [] (int l, double) { return l == 0 ? 1.0f : 0.5f; });
        CHECK (bright (cUp) > bright (cMid) + 1.0, fmt ("Tone up brightens Drums 2's lanes too: high share %.1f against %.1f dB", bright (cUp), bright (cMid)));
        RenderInputs on2 = alone; on2.project.levers[0].targets = { { "drums2/pad/*/level", 0.5f } };
        const Out c2Down = runCopy (on2, [] (int l, double) { return l == 0 ? 0.0f : 0.5f; });
        RenderInputs on2first = base; on2first.project.levers[0].targets = on2.project.levers[0].targets;
        const Out firstOnly = run (on2first, [] (int l, double) { return l == 0 ? 0.0f : 0.5f; });
        CHECK (db (rmsOf (c2Down)) < db (rmsOf (cMid)) - 0.5 && residualDb (firstOnly, mid) < -200.0,
               fmt ("a lever put on Drums 2's lanes moves only them: Drums 2 %+.1f dB, the first layer unchanged", db (rmsOf (c2Down)) - db (rmsOf (cMid))));
        // a lane that has an effect: the hit that goes into it is the one the lever has shaped (it was the plain one until
        // 22 December 2026), and a lever on one of a window's knobs turns that knob
        RenderInputs fxd = base; for (auto& sc : fxd.scenes) { sc = Pattern(); sc.length = 16; }
        fxd.scenes[0].steps[0][0].vel = 100; fxd.project.padFx[0].inserts[0] = CellFx::library (MatrixFx::Averaging);
        auto late = [] (const Out& o) { double a = 0.0, b = 0.0; for (size_t i = 0; i < o.l.size(); ++i) (i > (size_t) (0.2f * SR) ? b : a) += (double) o.l[i] * o.l[i]; return 10.0 * std::log10 (std::max (1.0e-30, b) / std::max (1.0e-30, a)); };
        const double lateUp = late (run (fxd, [] (int l, double) { return l == 1 ? 1.0f : 0.5f; })), lateDown = late (run (fxd, [] (int l, double) { return l == 1 ? 0.0f : 0.5f; }));
        CHECK (lateUp > lateDown + 3.0, fmt ("Decay reaches a lane that goes through an effect: %.1f dB of it after 0.2 s with the lever up, %.1f dB with it down", lateUp, lateDown));
        RenderInputs win = fxd; win.project.padFx[0].inserts[0] = {}; win.project.bd[0].on = true; win.project.bd[0].src = { SourceKind::Pad, 0 }; win.project.bd[0].p = BounceParams();
        win.project.bd[0].p.wet = 0.5f; win.project.levers[0].targets = { { "bd/0/wet", 0.5f } };
        const double wetUp = late (run (win, [] (int l, double) { return l == 0 ? 1.0f : 0.5f; })), wetDown = late (run (win, [] (int l, double) { return l == 0 ? 0.0f : 0.5f; }));
        CHECK (wetUp > wetDown + 6.0, fmt ("a lever on a Bounce Delay window's level: its bounces %.1f dB against the hit with the lever up, %.1f dB with it down", wetUp, wetDown));
    }

    // ------------------------------------------------------------------------------------------------
    std::printf ("9. the Stereoroom (step 6)\n");
    {
        auto w0 = std::make_unique<Workstation>(); w0->prepare (SR, BLOCK);
        RenderInputs base = baseInputs (*w0, 0);
        w0.reset();
        base.project.chain = neutralChain();
        // lane 1 holding one long tone, hit once; nothing else plays. Stereo: the right a quarter-cycle late,
        // so there is side content for width to work on. 300 Hz: a 10 ms window holds whole cycles
        auto tone = std::make_shared<SampleData>(); tone->sampleRate = (float) SR;
        for (int i = 0; i < (int) (2.5 * SR); ++i)
        {
            const float fade = (float) std::min ({ 1.0, i / (0.01 * SR), ((int) (2.5 * SR) - 1 - i) / (0.01 * SR) });
            tone->left.push_back (0.25f * fade * (float) std::sin (2.0 * kPiT * 300.0 * i / SR));
            tone->right.push_back (0.25f * fade * (float) std::cos (2.0 * kPiT * 300.0 * i / SR));
        }
        RenderInputs one = base;
        one.pads[0] = sampleLane (tone);
        for (auto& sc : one.scenes) { sc = Pattern(); sc.length = 16; }
        one.scenes[0].steps[0][0].vel = 100;
        one.project.stereo.stage.on = false; one.project.stereo.stage.monoBelowHz = 0.0f;     // the room and the net off unless a check wants them
        auto run = [&] (const RenderInputs& in, double secs = 2.0) { return playFresh (in, secs); };
        auto bright = [] (const Out& o)
        {
            double hi = 0.0, all = 0.0, lp = 0.0;
            for (float x : o.l) { lp += 0.25 * ((double) x - lp); const double h = x - lp; hi += h * h; all += (double) x * x; }
            return 10.0 * std::log10 (std::max (1.0e-30, hi) / std::max (1.0e-30, all));
        };
        auto place = [] (RenderInputs& in, int node) -> StagePlace& { auto& p = in.project.stereo.places[(size_t) node]; p.on = true; p.locked = false; return p; };
        const Out dry = run (one);
        // windows of 10 ms over the tone's middle: power and balance
        auto windows = [] (const Out& o, const Out& ref, double& worstPower, double& balLo, double& balHi)
        {
            worstPower = 0.0; balLo = 1.0e9; balHi = -1.0e9;
            for (int a = (int) (0.1 * SR); a + 480 < (int) (1.9 * SR); a += 480)
            {
                double l = 0, r = 0, lr = 0, rr = 0;
                for (int i = a; i < a + 480; ++i) { l += o.l[(size_t) i] * o.l[(size_t) i]; r += o.r[(size_t) i] * o.r[(size_t) i]; lr += ref.l[(size_t) i] * ref.l[(size_t) i]; rr += ref.r[(size_t) i] * ref.r[(size_t) i]; }
                worstPower = std::max (worstPower, std::fabs (10.0 * std::log10 ((l + r) / (lr + rr))));
                const double b = 10.0 * std::log10 ((l + 1e-30) / (r + 1e-30));
                balLo = std::min (balLo, b); balHi = std::max (balHi, b);
            }
        };
        // nothing placed: the stage is not there at all
        {
            RenderInputs in = one; in.project.stereo.stage.on = true; in.project.stereo.stage.monoBelowHz = 120.0f;
            CHECK (residualDb (run (in), dry) < -300.0, "with nothing on the stage, the room and Mono below change nothing");
        }
        // put on the stage and left where it lands: untouched
        {
            RenderInputs in = one; place (in, stageNodeOfLane (0, 0));
            const double r = residualDb (run (in), dry);
            CHECK (r < -120.0, fmt ("lane 1 put on the stage and left at the front, in the middle, as wide as recorded: the same sound (%.0f dB)", r));
        }
        // hard left, and travelling: the power stays where it was
        {
            RenderInputs in = one; place (in, stageNodeOfLane (0, 0)).x = -1.0f;
            const Out left = run (in);
            double lp = 0, rp = 0; for (size_t i = 0; i < left.l.size(); ++i) { lp += left.l[i] * left.l[i]; rp += left.r[i] * left.r[i]; }
            double wp, b0, b1; windows (left, dry, wp, b0, b1);
            CHECK (10.0 * std::log10 (lp / std::max (rp, 1e-30)) > 60.0 && wp < 0.05, fmt ("hard left: the right is %.0f dB down and the power is within %.2f dB of where it was", 10.0 * std::log10 (lp / std::max (rp, 1e-30)), wp));
            RenderInputs tv = one; auto& p = place (tv, stageNodeOfLane (0, 0));
            p.travel = nsr::Travel::Sway; p.bars = 0.25f; p.depth = 1.0f;        // ear to ear once a beat
            const Out sway = run (tv);
            windows (sway, dry, wp, b0, b1);
            CHECK (b1 - b0 > 30.0 && wp < 0.25, fmt ("swaying ear to ear once a beat: the balance moves %.0f dB and the power stays within %.2f dB", b1 - b0, wp));
            RenderInputs dw = one; auto& q = place (dw, stageNodeOfLane (0, 0));
            q.bars = 0.5f; q.path = { -1.0f, 0.0f, 1.0f, 0.0f };      // a drawn path: left to right and back, once in two beats
            const Out drawn = run (dw);
            auto bal = [&] (const Out& o, double t) { double l = 0, r = 0; const int a = (int) (t * SR); for (int i = a; i < a + 480; ++i) { l += o.l[(size_t) i] * o.l[(size_t) i]; r += o.r[(size_t) i] * o.r[(size_t) i]; } return 10.0 * std::log10 (l / r); };
            CHECK (bal (drawn, 0.01) > 20.0 && bal (drawn, 0.49) < -20.0 && bal (drawn, 0.99) > 20.0,
                   fmt ("a drawn path left to right and back in two beats: %.0f dB at the start, %.0f dB halfway, %.0f dB at the end", bal (drawn, 0.01), bal (drawn, 0.49), bal (drawn, 0.99)));
        }
        // width is mid/side: a mono listener hears the same; locked is mono
        {
            RenderInputs in = one; place (in, stageNodeOfLane (0, 0)).width = 1.0f;
            const Out wide = run (in);
            Out monoW = wide, monoD = dry;
            for (size_t i = 0; i < wide.l.size(); ++i) { monoW.l[i] = monoW.r[i] = 0.5f * (wide.l[i] + wide.r[i]); monoD.l[i] = monoD.r[i] = 0.5f * (dry.l[i] + dry.r[i]); }
            double sw = 0, sd = 0; for (size_t i = 0; i < wide.l.size(); ++i) { sw += std::pow (wide.l[i] - wide.r[i], 2.0); sd += std::pow (dry.l[i] - dry.r[i], 2.0); }
            CHECK (residualDb (monoW, monoD) < -100.0 && 10.0 * std::log10 (sw / sd) > 5.0,
                   fmt ("as wide as it goes: the side %.1f dB up, the mono sum the same (%.0f dB)", 10.0 * std::log10 (sw / sd), residualDb (monoW, monoD)));
            RenderInputs lk = one; auto& p = place (lk, stageNodeOfLane (0, 0)); p.locked = true; p.x = -0.8f; p.travel = nsr::Travel::Circle; p.depth = 1.0f;
            const Out locked = run (lk);
            double diff = 0; for (size_t i = 0; i < locked.l.size(); ++i) diff = std::max (diff, (double) std::fabs (locked.l[i] - locked.r[i]));
            CHECK (diff < 1.0e-6 && rmsOf (locked) > 0.5 * rmsOf (dry), "locked: in the middle and mono, its place and path ignored");
        }
        // far away: duller, quieter only a little, and the room heard around it. A 40 ms burst of noise on lane 2,
        // hit once with the room on: its top end while it sounds, and what comes back after it has stopped
        {
            auto burst = std::make_shared<SampleData>(); burst->sampleRate = (float) SR;
            uint32_t seed = 12345u;
            for (int i = 0; i < (int) (0.04 * SR); ++i)
            {
                seed = seed * 1664525u + 1013904223u;
                const float v = 0.3f * ((float) (seed >> 8) / 8388608.0f - 1.0f) * (float) std::min (1.0, ((int) (0.04 * SR) - i) / (0.005 * SR));
                burst->left.push_back (v); burst->right.push_back (v);
            }
            RenderInputs near_ = one; near_.pads[1] = sampleLane (burst); near_.scenes[0].steps[0][0].vel = 0; near_.scenes[0].steps[1][0].vel = 100;
            near_.project.stereo.stage.on = true;
            place (near_, stageNodeOfLane (0, 1));
            RenderInputs far_ = near_; far_.project.stereo.places[(size_t) stageNodeOfLane (0, 1)].y = 1.0f;
            const Out n = run (near_, 1.2), f = run (far_, 1.2);
            auto part = [] (const Out& o, double a, double b) { Out p; p.l.assign (o.l.begin() + (long) (a * SR), o.l.begin() + (long) (b * SR)); p.r.assign (o.r.begin() + (long) (a * SR), o.r.begin() + (long) (b * SR)); return p; };
            const Out nb0 = part (n, 0.0, 0.04), fb0 = part (f, 0.0, 0.04);
            const double hi = bright (fb0) - bright (nb0), lv = db (rmsOf (fb0)) - db (rmsOf (nb0));
            const double tail = db (rmsOf (part (f, 0.1, 1.0))) - db (rmsOf (part (n, 0.1, 1.0)));
            (void) lv;
            CHECK (hi < -1.0 && tail > 10.0, fmt ("a burst of noise at the back of the stage: high share %+.1f dB, and %+.1f dB more room after it", hi, tail));
            // the level only a few decibels lower: the 300 Hz tone, below where the back of the stage dulls. The law
            // gives -4.2 dB of level and narrows the side to 55% (far things arrive from one direction); this tone is
            // half side, so -6.1 dB in all
            RenderInputs tb = one; place (tb, stageNodeOfLane (0, 0)).y = 1.0f;
            const double dl = db (rmsOf (run (tb))) - db (rmsOf (dry));
            CHECK (dl < -5.5 && dl > -6.7, fmt ("a tone that is half side, at the back of the stage, the room off: %.1f dB (-4.2 dB level, the side narrowed)", dl));
        }
        // Mono below: the stage's low side goes to the middle; above it nothing changes
        {
            auto low = std::make_shared<SampleData>(); low->sampleRate = (float) SR;
            for (int i = 0; i < (int) (2.5 * SR); ++i)
            {
                const float fade = (float) std::min ({ 1.0, i / (0.01 * SR), ((int) (2.5 * SR) - 1 - i) / (0.01 * SR) });
                const float v = 0.25f * fade * (float) std::sin (2.0 * kPiT * 30.0 * i / SR);
                low->left.push_back (v); low->right.push_back (-v);        // all side
            }
            RenderInputs in = one; in.pads[0] = sampleLane (low); place (in, stageNodeOfLane (0, 0));
            const Out off = run (in);
            in.project.stereo.stage.monoBelowHz = 120.0f;
            const Out on = run (in);
            const auto side = [] (const Out& o) { double e = 0; for (size_t i = (size_t) (0.2 * SR); i < (size_t) (1.8 * SR); ++i) e += std::pow (o.l[i] - o.r[i], 2.0); return e; };
            CHECK (10.0 * std::log10 (side (on) / side (off)) < -10.0, fmt ("Mono below 120 Hz: a 30 Hz tone that is all side loses %.0f dB of it", -10.0 * std::log10 (side (on) / side (off))));
        }
        // the other layers: a lane of Drums 2, and a Sampler, each placed hard left
        {
            RenderInputs in = one; in.project.layerMix[kLayerDrums].mute = true;
            place (in, stageNodeOfLane (1, 0)).x = -1.0f;      // (a kick lane starts locked: unlocked here)
            auto w = std::make_unique<Workstation>(); w->prepare (SR, BLOCK);
            load (*w, in);
            w->ensureCopy (0);
            auto d = std::make_unique<DrumsLiveState>();
            d->copies[0].on = true; d->copies[0].pads = in.pads; d->copies[0].lanes = in.project.lanes;
            for (int sc = 0; sc < kNumScenes; ++sc) w->setCopyScene (0, sc, in.scenes[(size_t) sc]);
            w->publishDrums (std::move (d));
            in.project.drums.resize (1);
            w->publishLive (buildLiveState (in.project));
            const Out o = play (*w, in, 1.0);
            double l = 0, r = 0; for (size_t i = 0; i < o.l.size(); ++i) { l += o.l[i] * o.l[i]; r += o.r[i] * o.r[i]; }
            CHECK (l > 1e-6 && 10.0 * std::log10 (l / std::max (r, 1e-30)) > 60.0, fmt ("Drums 2's lane 1 hard left: the right %.0f dB down", 10.0 * std::log10 (l / std::max (r, 1e-30))));
            RenderInputs sp = base; sp.project.layerMix[kLayerDrums].mute = true; sp.project.stereo.stage.on = false; sp.project.stereo.stage.monoBelowHz = 0.0f;
            sp.files["stage-test-tone.wav"] = sineSample (1000.0, 48000.0, 1.5f, 0.2f);
            nb::Zone z; z.name = "tone"; z.src = nb::ZoneSource::Sample; z.file = "stage-test-tone.wav"; z.loKey = 90; z.hiKey = 96; z.root = 90;
            sp.project.keymap.zones.push_back (z);
            sp.project.stereo.places[(size_t) kStageSampler].on = true; sp.project.stereo.places[(size_t) kStageSampler].x = -1.0f;
            auto w2 = std::make_unique<Workstation>(); w2->prepare (SR, BLOCK);
            load (*w2, sp);
            w2->auditionNote (90, 0.9f);
            const Out so = play (*w2, sp, 1.0);
            const double sl = toneDb (so.l, 4096, 40000, 1000.0, SR), sr = toneDb (so.r, 4096, 40000, 1000.0, SR);
            CHECK (sl > -40.0 && sl - sr > 60.0, fmt ("the Sampler hard left: its tone %.0f dB on the left, %.0f dB lower on the right", sl, sl - sr));
            // Mono below's crossover is the shared engine's single pole, so it reaches up into the mids a little:
            // measured here so it is known
            sp.project.stereo.stage.monoBelowHz = 120.0f;
            auto w3 = std::make_unique<Workstation>(); w3->prepare (SR, BLOCK);
            load (*w3, sp); w3->auditionNote (90, 0.9f);
            const Out so2 = play (*w3, sp, 1.0);
            const double sl2 = toneDb (so2.l, 4096, 40000, 1000.0, SR), sr2 = toneDb (so2.r, 4096, 40000, 1000.0, SR);
            CHECK (sl2 - sr2 > 20.0, fmt ("with Mono below at 120 Hz, the same 1 kHz tone is still %.0f dB louder on the left than on the right", sl2 - sr2));
        }
        // everything on the stage and travelling, the room on: it plays, every sample finite
        {
            RenderInputs in = base; in.project.stereo.stage.on = true;
            for (int k = 0; k < kStageNodes; ++k)
            {
                auto& p = in.project.stereo.places[(size_t) k];
                p.on = true; p.x = -0.9f + 1.8f * (float) (k % 7) / 6.0f; p.y = (float) (k % 5) / 4.0f; p.width = (float) (k % 3) / 2.0f;
                p.travel = (nsr::Travel) (k % (int) nsr::Travel::Count); p.bars = 0.25f + (float) (k % 4); p.depth = 0.8f; p.phase = (float) (k % 9) / 9.0f;
            }
            const Out o = run (in, 3.0);
            bool fin = true; for (size_t i = 0; i < o.l.size(); ++i) fin = fin && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
            CHECK (fin && peakOf (o) < 1.0 && rmsOf (o) > 1e-4, fmt ("all 70 nodes placed and travelling, the room on: it plays (peak %.2f), every sample finite", peakOf (o)));
        }
    }

    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    if (failures == 0) std::printf ("PASS: 0 failure(s), %.1f s\n", secs);
    else std::printf ("FAIL: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
