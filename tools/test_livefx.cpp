#include "../Source/neobeat/dsp/NoTinyNumbers.h"
#include "../Source/neobeat/dsp/LiveFx.h"
#include "../Source/neobeat/dsp/MatrixFx.h"
#include "../Source/neobeat/engine/Sequencer.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
using namespace nb;
static double rmsOf (const std::vector<float>& v, size_t a, size_t b) { double s = 0; b = std::min (b, v.size()); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return b > a ? std::sqrt (s / (double) (b - a)) : 0.0; }

// ================================================================== Bounce Delay
// One hit through the live Bounce Delay. move: called before every block with the time in seconds; what it changes in the
// settings is heard from that block on.
struct Played { std::vector<float> l, r; bool finished = false; double ms = 0.0; };
template <typename Move> static Played bounceHit (LiveFx& fx, LiveSpec s, const std::vector<float>& hl, const std::vector<float>& hr, float sr, Move move, int B = 128, double most = 20.0)
{
    Played out; const int n = (int) hl.size();
    std::vector<float> il ((size_t) B), ir ((size_t) B), bl ((size_t) B), br ((size_t) B);
    fx.start (s, 120.0, 0.0);
    const auto t0 = std::chrono::steady_clock::now();
    for (int64_t pos = 0; ! fx.finished() && pos < (int64_t) (most * sr); pos += B)
    {
        if (move (s, (double) pos / sr)) { ++s.version; fx.update (s); }
        for (int i = 0; i < B; ++i) { const int64_t q = pos + i; il[(size_t) i] = q < n ? hl[(size_t) q] : 0.0f; ir[(size_t) i] = q < n ? hr[(size_t) q] : 0.0f; }
        fx.process (il.data(), ir.data(), bl.data(), br.data(), B, HitView { hl.data(), hr.data(), n, true }, pos >= n);
        out.l.insert (out.l.end(), bl.begin(), bl.end()); out.r.insert (out.r.end(), br.begin(), br.end());
    }
    out.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    out.finished = fx.finished();
    return out;
}
static Played bounceHit (LiveFx& fx, const LiveSpec& s, const std::vector<float>& hl, const std::vector<float>& hr, float sr) { return bounceHit (fx, s, hl, hr, sr, [] (LiveSpec&, double) { return false; }); }
// the sharpest corner in a sound: on a smooth tone a click stands out by far
static double corner (const Played& p, float sr, double from = 0.0, double to = 100.0)
{
    double most = 0.0;
    for (const auto* v : { &p.l, &p.r })
        for (size_t i = std::max<size_t> (2, (size_t) (from * sr)); i < std::min (v->size(), (size_t) (to * sr)); ++i) most = std::max (most, (double) std::fabs ((*v)[i] - 2.0f * (*v)[i - 1] + (*v)[i - 2]));
    return most;
}

static int bounceTests (LiveFx& fx, const std::vector<float>& hl, const std::vector<float>& hr, float sr)
{
    int bad = 0; const int n = (int) hl.size();
    auto check = [&bad] (bool ok, const char* what, const std::string& how) { std::printf ("%s %s: %s\n", ok ? "ok  " : "BAD ", what, how.c_str()); if (! ok) ++bad; };
    auto num = [] (double v, int digits = 1) { char b[40]; std::snprintf (b, sizeof b, "%.*f", digits, v); return std::string (b); };
    LiveSpec s; s.kind = 2; s.version = 1;

    // ---- it plays what the rendered effect plays
    {
        double worst = -200.0; bool finite = true, ended = true; float pk = 0.0f;
        for (const float speed : { 0.0f, 0.3f, 0.6f, 1.0f })
        {
            LiveSpec q = s; q.bounce.speed = speed; q.bounce.panRandom = 1.0f;
            const Played o = bounceHit (fx, q, hl, hr, sr);
            BounceDelay b; const auto plan = b.plan (q.bounce, 120.0, 0.0, 0.0);
            const int len = std::max ((int) o.l.size(), n + (int) ((plan.back().t + q.bounce.tail + 0.2) * sr));
            std::vector<float> rl ((size_t) len, 0.0f), rr ((size_t) len, 0.0f); std::copy (hl.begin(), hl.end(), rl.begin()); std::copy (hr.begin(), hr.end(), rr.begin());
            b.render (q.bounce, plan, 0.0, hl.data(), hr.data(), n, sr, rl.data(), rr.data(), nullptr, len);
            double diff = 0, ref = 0;
            for (size_t i = 0; i < o.l.size(); ++i)
            {
                finite = finite && std::isfinite (o.l[i]) && std::isfinite (o.r[i]); pk = std::max ({ pk, std::fabs (o.l[i]), std::fabs (o.r[i]) });
                diff += (double) (o.l[i] - rl[i]) * (o.l[i] - rl[i]) + (double) (o.r[i] - rr[i]) * (o.r[i] - rr[i]); ref += (double) rl[i] * rl[i] + (double) rr[i] * rr[i];
            }
            worst = std::max (worst, 10.0 * std::log10 (diff / ref + 1.0e-20)); ended = ended && o.finished;
        }
        check (worst < -35.0, "Bounce Delay plays what the rendered one plays", "they differ by " + num (worst) + " dB at the most, at four speeds");
        check (finite && ended && pk < 1.6f, "it stays in range and ends by itself", "peak " + num (pk, 2));
    }

    // a long, smooth tone: any click is plain to see
    std::vector<float> tl ((size_t) (0.8f * sr)), tr (tl.size());
    for (size_t i = 0; i < tl.size(); ++i) { const float t = (float) i / sr, v = 0.5f * std::sin (6.2831853f * 220.0f * t) * std::min (1.0f, t * 40.0f) * std::min (1.0f, (0.8f - t) * 20.0f); tl[i] = v; tr[i] = 0.8f * v; }
    LiveSpec tone = s; tone.bounce.tail = 0.6f; tone.bounce.maxBounces = 24; tone.bounce.bounciness = 0.85f;

    // ---- every knob, turned back and forth while it plays
    {
        struct Turn { const char* name; std::function<void (BounceParams&, float)> set; };
        const std::vector<Turn> turns {
            { "First gap", [] (BounceParams& p, float x) { p.rate.beats = x < 0.33f ? 0.5 : x < 0.66f ? 0.25 : 1.0; } }, { "Division", [] (BounceParams& p, float x) { p.gridBeats = x < 0.5f ? 0.25 : 0.125; } },
            { "Swing", [] (BounceParams& p, float x) { p.rate.swing = 0.5f + 0.25f * x; } }, { "Bounciness", [] (BounceParams& p, float x) { p.bounciness = 0.5f + 0.45f * x; } },
            { "Bounces", [] (BounceParams& p, float x) { p.maxBounces = 1 + (int) (x * 30.0f); } }, { "Speed", [] (BounceParams& p, float x) { p.speed = x; } },
            { "Tail", [] (BounceParams& p, float x) { p.tail = 0.1f + 0.7f * x; } }, { "Near", [] (BounceParams& p, float x) { p.distStart = 0.5f + 20.0f * x; } },
            { "Far", [] (BounceParams& p, float x) { p.distEnd = 1.0f + 30.0f * x; } }, { "Pan random", [] (BounceParams& p, float x) { p.panRandom = x; } },
            { "Pan centre", [] (BounceParams& p, float x) { p.panCenter = 2.0f * x - 1.0f; } }, { "Width", [] (BounceParams& p, float x) { p.width = x; } },
            { "3D", [] (BounceParams& p, float x) { p.around = x; } }, { "Room", [] (BounceParams& p, float x) { p.space = x; } }, { "Wet", [] (BounceParams& p, float x) { p.wet = x; } },
            { "Seed", [] (BounceParams& p, float x) { p.seed = 1u + (uint32_t) (x * 8.0f); } }, { "one bounce dragged", [] (BounceParams& p, float x) { p.placePan (2, 2.0f * x - 1.0f); p.placeDist (2, 1.0f + 20.0f * x); p.placePan (5, 1.0f - 2.0f * x); } } };
        const double still = corner (bounceHit (fx, tone, tl, tr, sr), sr);
        double worst = 0.0; std::string who;
        for (const auto& t : turns)
        {
            int last = -1;
            const Played o = bounceHit (fx, tone, tl, tr, sr, [&] (LiveSpec& q, double at)
            {
                const int k = (int) (at * 60.0); if (k == last || at < 0.3 || at > 3.0) return false;      // as a hand turns it: 60 steps a second
                last = k; t.set (q.bounce, (float) (0.5 - 0.5 * std::cos (6.2831853 * 1.3 * at))); return true;
            });
            const double c = corner (o, sr) / still;
            if (c > worst) { worst = c; who = t.name; }
            if (c > 4.0) check (false, t.name, "clicks while it is turned: a corner " + num (c) + " times as sharp as with the knob still");
        }
        check (worst <= 4.0, "every knob turns without a click", num ((double) turns.size(), 0) + " of them; the sharpest corner is " + num (worst) + " times that of a knob left alone (" + who + ")");
        const Played o = bounceHit (fx, tone, tl, tr, sr, [] (LiveSpec& q, double at) { if (at < 0.6 || q.wetOnly) return false; q.wetOnly = true; return true; });
        check (corner (o, sr) <= 4.0 * still, "Adds and Replaces change over without a click", num (corner (o, sr) / still) + " times");
    }

    // ---- how soon a pan is heard on a bounce that already sounds
    {
        LiveSpec q = tone; q.bounce.panRandom = 0.0f; q.bounce.panCenter = -0.9f; q.wetOnly = true;
        const double turn = 0.75;
        const Played o = bounceHit (fx, q, tl, tr, sr, [turn] (LiveSpec& v, double at) { if (at < turn || v.bounce.panCenter > 0.0f) return false; v.bounce.panCenter = 0.9f; return true; });
        double heard = -1.0; const int w = (int) (0.005f * sr);
        for (size_t i = (size_t) (turn * sr); i + (size_t) w < o.l.size() && heard < 0.0; i += 48)
        { double a = 1e-9, b = 1e-9; for (int k = 0; k < w; ++k) { a += o.l[i + (size_t) k] * o.l[i + (size_t) k]; b += o.r[i + (size_t) k] * o.r[i + (size_t) k]; } if (b > 4.0 * a) heard = 1000.0 * ((double) i / sr - turn); }
        check (heard >= 0.0 && heard < 20.0, "a pan is heard on the bounce that is sounding", "it has crossed from left to right " + num (heard, 0) + " ms after the knob");
    }

    // ---- a first gap made much shorter brings no burst: a landing in the past stays in the past
    {
        std::vector<float> cl (256, 0.0f), cr (256, 0.0f); cl[8] = cr[8] = 1.0f;                       // a single tick: every landing can be counted
        LiveSpec q = s; q.bounce.rate.beats = 2.0; q.bounce.gridBeats = 0.0625; q.bounce.speed = 0.0f; q.wetOnly = true; q.bounce.maxBounces = 40; q.bounce.bounciness = 0.9f;
        const Played o = bounceHit (fx, q, cl, cr, sr, [] (LiveSpec& v, double at) { if (at < 0.3 || v.bounce.rate.beats < 1.0) return false; v.bounce.rate.beats = 0.125; return true; });
        int most = 0; std::vector<size_t> hits; for (size_t i = 0; i < o.l.size(); ++i) if (std::fabs (o.l[i]) + std::fabs (o.r[i]) > 0.02f && (hits.empty() || i - hits.back() > 64)) hits.push_back (i);
        for (size_t i = 0; i < hits.size(); ++i) { int k = 0; for (size_t j = i; j < hits.size() && hits[j] - hits[i] < (size_t) (0.012f * sr); ++j) ++k; most = std::max (most, k); }
        check (most == 1 && hits.size() > 4, "a shorter first gap brings no burst", num ((double) hits.size(), 0) + " landings, never two within 12 ms");
    }

    // ---- placed by hand
    {
        BounceParams p; p.placePan (1, -1.0f); p.placeDist (1, 25.0f);
        BounceDelay b; const auto free = b.plan (BounceParams(), 120.0, 0.0), put = b.plan (p, 120.0, 0.0);
        bool others = free.size() == put.size(); for (size_t k = 0; k < put.size() && others; ++k) others = put[k].t == free[k].t && (k == 1 || (put[k].pan == free[k].pan && put[k].dist == free[k].dist));
        check (others && put[1].pan < -0.99f && std::fabs (put[1].dist - 25.0f) < 0.6f, "a bounce placed by hand goes there, and only that one", "bounce 2 at " + num (put[1].dist) + " m, " + num (put[1].pan, 2));
        p.letGo (1); check (p == BounceParams(), "put back, it is the ball's again", "the same settings as before");
    }

    // ---- 3D and the room, on a mono kick
    {
        std::vector<float> k ((size_t) (0.35f * sr)); for (size_t i = 0; i < k.size(); ++i) { const float t = (float) i / sr; k[i] = 0.8f * std::sin (6.2831853f * (48.0f * t + 7.0f * (1.0f - std::exp (-t * 26.0f)))) * std::exp (-t * 9.0f) + 0.2f * std::exp (-t * 700.0f); }
        LiveSpec q = s; q.wetOnly = true; q.bounce.panRandom = 0.0f; q.bounce.distStart = 1.0f; q.bounce.speed = 0.0f;
        auto apart = [] (const Played& o) { double a = 1e-12, b = 1e-12; for (size_t i = 0; i < o.l.size(); ++i) { const double m = o.l[i] + o.r[i], d = o.l[i] - o.r[i]; a += m * m; b += d * d; } return 10.0 * std::log10 (b / a); };
        auto sum = [] (const Played& o) { double a = 1e-12; for (size_t i = 0; i < o.l.size(); ++i) { const double m = o.l[i] + o.r[i]; a += m * m; } return 10.0 * std::log10 (a); };
        const Played flat = bounceHit (fx, q, k, k, sr); q.bounce.around = 1.0f; const Played wide = bounceHit (fx, q, k, k, sr);
        check (apart (flat) < -60.0 && apart (wide) > -24.0, "3D opens out a mono kick in the middle", "the sides are " + num (-apart (wide)) + " dB below the middle; without it there are none");
        check (std::fabs (sum (wide) - sum (flat)) < 0.2, "and added up to mono it is the same kick", num (sum (wide) - sum (flat), 2) + " dB");
        q.bounce.around = 0.0f; q.bounce.space = 1.0f; const Played room = bounceHit (fx, q, k, k, sr);
        const double more = 10.0 * std::log10 (std::pow (10.0, 0.1 * sum (room)) / std::pow (10.0, 0.1 * sum (flat)));
        check (room.finished && room.l.size() > flat.l.size() + (size_t) (0.3f * sr), "Room is heard, and dies away", num ((double) (room.l.size() - flat.l.size()) / sr, 1) + " s longer, " + num (more) + " dB louder");
        const double end = rmsOf (room.l, room.l.size() - (size_t) (0.05f * sr), room.l.size()); check (end < 1.0e-3, "its end is silent", num (20.0 * std::log10 (end + 1e-9), 0) + " dB");
    }

    // ---- what it lands on: every surface answers, about as loud as the others, and goes quiet again
    {
        double least = 1.0e9, most = -1.0e9; bool fine = true; std::string low, high;
        std::vector<double> t; { BounceDelay b; for (const auto& q : b.plan (s.bounce, 120.0, 0.0)) t.push_back (q.t); }
        for (int k = 1; k < BounceSurface::kKinds; ++k)
        {
            LiveSpec q = s; q.wetOnly = true; q.bounce.speed = 0.0f; q.bounce.ring = 0.0f; q.bounce.surface = k; const Played bare = bounceHit (fx, q, hl, hr, sr); q.bounce.ring = 1.0f; const Played rung = bounceHit (fx, q, hl, hr, sr);
            double e = 1.0e-12, last = 0.0; for (size_t i = 0; i < rung.l.size(); ++i) { const double d = rung.l[i] - (i < bare.l.size() ? bare.l[i] : 0.0f); fine = fine && std::isfinite (rung.l[i]) && std::isfinite (rung.r[i]); if (i < (size_t) (t[0] * sr) - 32) fine = fine && std::fabs (d) < 1.0e-4; else e += d * d; if (i + (size_t) (0.02f * sr) > rung.l.size()) last = std::max (last, std::fabs (d)); }
            const double dB = 10.0 * std::log10 (e); fine = fine && rung.finished && last < 4.0e-3; if (dB < least) { least = dB; low = BounceSurface::nameOf (k); } if (dB > most) { most = dB; high = BounceSurface::nameOf (k); }
        }
        check (fine && most - least < 12.0 && least > -25.0, "every surface answers a landing, and goes quiet again", num (BounceSurface::kKinds - 1.0, 0) + " of them, from " + low + " to " + high + " " + num (most - least) + " dB apart");
    }
    // ---- Climb: every bounce that many semitones on
    {
        LiveSpec q = s; q.wetOnly = true; q.bounce.speed = 0.0f; q.bounce.climb = 3.0f; q.bounce.tail = 0.2f; q.bounce.maxBounces = 6; const Played o = bounceHit (fx, q, tl, tr, sr);
        BounceDelay b; double worst = 0.0; const auto plan = b.plan (q.bounce, 120.0, 0.0);
        for (size_t k = 0; k < plan.size(); ++k)
        {
            const size_t a = (size_t) ((plan[k].t + 0.05) * sr), z = (size_t) ((plan[k].t + 0.13) * sr); int turns = 0; double first = 0.0, last = 0.0;
            for (size_t i = a; i < z && i < o.l.size(); ++i) if (o.l[i - 1] < 0.0f && o.l[i] >= 0.0f) { const double at = (double) i - (double) o.l[i] / ((double) o.l[i] - o.l[i - 1]); if (turns++ == 0) first = at; last = at; }
            worst = std::max (worst, std::fabs (12.0 * std::log2 ((turns - 1) * sr / (last - first) / 220.0) - 3.0 * (double) (k + 1)));
        }
        check (worst < 0.5, "Climb takes every bounce as many semitones on", "six bounces, " + num (worst, 2) + " semitones off at the most (the ball itself still flies past)");
    }
    // ---- Low cut leaves the bass to the hit; Duck makes room for the next one
    {
        std::vector<float> k ((size_t) (0.3f * sr)); for (size_t i = 0; i < k.size(); ++i) { const float at = (float) i / sr; k[i] = 0.8f * std::sin (6.2831853f * 55.0f * at) * std::exp (-at * 9.0f); }
        LiveSpec q = s; q.bounce.speed = 0.0f; const Played full = bounceHit (fx, q, k, k, sr); q.bounce.lowCut = 200.0f; const Played cut = bounceHit (fx, q, k, k, sr);
        const size_t first = (size_t) (0.4 * sr); const double hit = 20.0 * std::log10 (rmsOf (cut.l, 0, (size_t) (0.3f * sr)) / rmsOf (full.l, 0, (size_t) (0.3f * sr))), rest = 20.0 * std::log10 (rmsOf (cut.l, first, cut.l.size()) / rmsOf (full.l, first, full.l.size()));
        check (std::fabs (hit) < 0.01 && rest < -15.0, "Low cut takes the bass from the bounces, not from the hit", num (rest) + " dB at 55 Hz with the corner at 200 Hz; the hit " + num (hit, 2) + " dB");
        LiveSpec d = tone; d.wetOnly = true; d.bounce.panRandom = 0.0f; d.bounce.duck = 1.0f; d.bounce.gridBeats = 0.25; const Played free = bounceHit (fx, d, tl, tr, sr);
        const double at = 1.6; const Played held = bounceHit (fx, d, tl, tr, sr, [&, done = false] (LiveSpec&, double now) mutable { if (! done && now >= at) { done = true; fx.nextHit(); } return false; });
        auto depth = [&] (double from) { return 20.0 * std::log10 ((rmsOf (held.l, (size_t) (from * sr), (size_t) ((from + 0.02) * sr)) + 1e-9) / (rmsOf (free.l, (size_t) (from * sr), (size_t) ((from + 0.02) * sr)) + 1e-9)); };
        check (depth (at + 0.025) < -18.0 && depth (at + 0.9) > -1.5 && corner (held, sr) < 1.5 * corner (free, sr), "Duck: the bounces step back for the next hit, and come back", num (depth (at + 0.025)) + " dB right after it, " + num (depth (at + 0.9)) + " dB 0.9 s on");
    }
    // ---- and these turn without a click too, with a surface ringing
    {
        LiveSpec q = tone; q.bounce.surface = BounceSurface::Rubber; q.bounce.ring = 0.6f; q.bounce.maxBounces = 12; const double still = corner (bounceHit (fx, q, tl, tr, sr), sr); double worst = 0.0; std::string who;
        struct Turn { const char* name; std::function<void (BounceParams&, float)> set; };
        for (const Turn& t : std::vector<Turn> { { "Ring", [] (BounceParams& p, float x) { p.ring = x; } }, { "Size", [] (BounceParams& p, float x) { p.size = 0.8f + x; } }, { "Climb", [] (BounceParams& p, float x) { p.climb = 0.6f * x - 0.3f; } }, { "Low cut", [] (BounceParams& p, float x) { p.lowCut = 20.0f + 400.0f * x; } } })
        {
            int last = -1; const double c = corner (bounceHit (fx, q, tl, tr, sr, [&] (LiveSpec& v, double at) { const int j = (int) (at * 60.0); if (j == last || at < 0.3 || at > 3.0) return false; last = j; t.set (v.bounce, (float) (0.5 - 0.5 * std::cos (8.2 * at))); return true; }), sr) / still;
            if (c > worst) { worst = c; who = t.name; }
        }
        check (worst < 4.0, "Ring, Size, Climb and Low cut turn without a click", "the sharpest corner is " + num (worst) + " times that of a knob left alone (" + who + ")");
    }

    // ---- the work it takes
    {
        LiveSpec q = s; q.bounce = BounceParams::fresh(); q.bounce.surface = BounceSurface::Metal; q.bounce.maxBounces = 40; q.bounce.bounciness = 0.95f; q.bounce.rate.beats = 0.5; q.bounce.gridBeats = 0.125;
        const Played o = bounceHit (fx, q, hl, hr, sr);
        std::printf ("     a full Bounce Delay (3D, room, a surface, 40 bounces) takes %.2f %% of a core\n", 100.0 * o.ms / (1000.0 * (double) o.l.size() / sr));
    }
    return bad;
}

// ================================================================== Friction Stretch
static int frictionTests (LiveFx& fx, const std::vector<float>& hl, const std::vector<float>& hr, float sr)
{
    int bad = 0; const int n = (int) hl.size();
    auto check = [&bad] (bool ok, const char* what, const std::string& how) { std::printf ("%s %s: %s\n", ok ? "ok  " : "BAD ", what, how.c_str()); if (! ok) ++bad; };
    auto num = [] (double v, int digits = 1) { char b[40]; std::snprintf (b, sizeof b, "%.*f", digits, v); return std::string (b); };
    LiveSpec s; s.kind = 3; s.version = 1;
    // what it plays, block by block; the hit's place in the song in seconds; the level it found the last time
    auto play = [&] (LiveSpec q, auto move, double at = 0.0, float known = 0.0f, double most = 40.0, const std::vector<float>* al = nullptr)
    {
        const auto& L = al != nullptr ? *al : hl; const auto& R = al != nullptr ? *al : hr; const int len = (int) L.size();
        Played out; std::vector<float> none (128, 0.0f), bl (128), br (128);
        fx.start (q, 120.0, at, known, known > 0.0f);
        const auto t0 = std::chrono::steady_clock::now();
        for (int64_t pos = 0; ! fx.finished() && pos < (int64_t) (most * sr); pos += 128)
        {
            if (move (q, (double) pos / sr)) { ++q.version; fx.update (q); }
            fx.process (none.data(), none.data(), bl.data(), br.data(), 128, HitView { L.data(), R.data(), len, true }, pos >= len);
            out.l.insert (out.l.end(), bl.begin(), bl.end()); out.r.insert (out.r.end(), br.begin(), br.end());
        }
        out.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); out.finished = fx.finished();
        return out;
    };
    auto still = [] (LiveSpec&, double) { return false; };
    auto alike = [] (const Played& a, const Played& b, double sr_, double from, double to)
    { double d = 0, r = 1e-20; for (size_t i = (size_t) (from * sr_); i < (size_t) (to * sr_) && i < a.l.size() && i < b.l.size(); ++i) { d += std::pow (a.l[i] - b.l[i], 2) + std::pow (a.r[i] - b.r[i], 2); r += a.l[i] * a.l[i] + a.r[i] * a.r[i]; } return 10.0 * std::log10 (d / r + 1e-20); };

    // ---- the yanks are on the swung grid
    {
        LiveSpec q = s; q.stretch.grit = 0.0f; q.stretch.freeze = 0.0f; q.stretch.stretch = 6.0f; q.stretch.creep = 0.0f; q.stretch.tear = 0.0f;
        const Played o = play (q, still); const SwingGrid g = SwingGrid::make (q.stretch.rate, 120.0, 0.0, 0.0);
        double worst = 0.0; int count = 0;
        for (int k = 2; k < 12; ++k)
        {   // the moment a yank begins: where the sound is suddenly three times what it was
            const double due = g.timeOf (k); const size_t a = (size_t) ((due - 0.02) * sr), b = (size_t) ((due + 0.03) * sr); const int w = (int) (0.0015f * sr); if (b + (size_t) w >= o.l.size()) break;
            const double before = rmsOf (o.l, a - (size_t) w * 4, a) + 1e-5; double at = -1.0;
            for (size_t i = a; i < b && at < 0.0; i += 8) if (rmsOf (o.l, i, i + (size_t) w) > 3.0 * before) at = (double) (i + (size_t) w) / sr;
            if (at > 0.0) { worst = std::max (worst, std::fabs (at - due)); ++count; }
        }
        check (count >= 8 && worst < 0.005, "every yank begins on the swung grid", num ((double) count, 0) + " of them, " + num (1000.0 * worst) + " ms off at the most");
    }
    // ---- Rush: the steps split in two and in four, and every step of the plain grid is still there
    {
        bool fine = true; std::string how;
        for (const float rush : { 1.0f, -1.0f, 0.5f })
        {
            StretchParams p; p.rush = rush; const double lasts = 4.0, hit = 3.1; const auto y = YankGrid::make (p, 120.0, hit, lasts); const auto g = SwingGrid::make (p.rate, 120.0, hit, 0.0);
            int64_t k = y.atOrAfter (hit); double before = y.timeOf (k); int steps[3] {}, yanks[3] {};
            for (int64_t j = g.atOrAfter (hit); g.timeOf (j) < hit + lasts; ++j)
            {
                while (y.timeOf (k) < g.timeOf (j) - 1.0e-9) ++k;
                fine = fine && std::fabs (y.timeOf (k) - g.timeOf (j)) < 1.0e-9 && y.atOrAfter (g.timeOf (j)) == k;
                const int third = std::min (2, (int) (3.0 * (g.timeOf (j) - hit) / lasts)); ++steps[third]; for (int64_t q = k; y.timeOf (q) < g.timeOf (j + 1) - 1.0e-9; ++q) { ++yanks[third]; if (q > k) fine = fine && y.timeOf (q) > y.timeOf (q - 1) + 0.004; }
            }
            (void) before; const double a = (double) yanks[0] / steps[0], b = (double) yanks[2] / steps[2]; how += (how.empty() ? "" : "; ") + num (100.0 * rush, 0) + " %: " + num (a) + " yanks a step at first, " + num (b) + " at the end";
            fine = fine && (rush > 0.0f ? b >= 2.0 && b > 1.6 * a : a >= 2.0 && a > 1.6 * b);
        }
        check (fine, "Rush splits the steps and keeps the grid", how);
    }
    // ---- a knob that keeps moving loses no yank
    {
        LiveSpec q = s; q.stretch.grit = 0.3f; q.stretch.freeze = 0.0f; q.stretch.creep = 0.0f; q.stretch.stretch = 6.0f;
        auto yanks = [&] (const Played& o) { int k = 0; const auto g = SwingGrid::make (q.stretch.rate, 120.0, 0.0, 0.0); for (int j = 2; j < 15; ++j) { const double due = g.timeOf (j); if (rmsOf (o.l, (size_t) ((due + 0.008) * sr), (size_t) ((due + 0.045) * sr)) > 0.012) ++k; } return k; };
        const int calm = yanks (play (q, still, 0.0, 1.0f)); int last = -1;
        const int turned = yanks (play (q, [&] (LiveSpec& v, double at) { const int j = (int) (at * 60.0); if (j == last) return false; last = j; v.stretch.stretch = 6.0f + 0.5f * (float) std::sin (7.0 * at); return true; }, 0.0, 1.0f));
        check (calm >= 12 && turned == calm, "no yank is lost while a knob keeps turning", num (turned, 0) + " of " + num (calm, 0));
    }
    // ---- Pan random, Drive, Low cut, and a kick that still rips
    {
        auto lean = [&] (const Played& o) { double most = 0.0; const auto g = SwingGrid::make (s.stretch.rate, 120.0, 0.0, 0.0); for (int j = 2; j < 11; ++j) { const size_t a = (size_t) ((g.timeOf (j) + 0.01) * sr), b = a + (size_t) (0.03f * sr); most = std::max (most, std::fabs (20.0 * std::log10 ((rmsOf (o.l, a, b) + 1e-6) / (rmsOf (o.r, a, b) + 1e-6)))); } return most; };
        LiveSpec q = s; q.stretch.width = 0.0f; q.stretch.freeze = 0.0f; const Played middle = play (q, still, 0.0, 1.0f); q.stretch.panRandom = 1.0f; const Played about = play (q, still, 0.0, 1.0f);
        check (lean (middle) < 3.0 && lean (about) > 8.0, "Pan random throws the yanks about", "up to " + num (lean (about)) + " dB more on one side; without it " + num (lean (middle)) + " dB");
        LiveSpec d = s; const Played plain = play (d, still, 0.0, 1.0f); d.stretch.drive = 0.6f; const Played pushed = play (d, still, 0.0, 1.0f); const size_t a = (size_t) (0.1 * sr), b = (size_t) (1.2 * sr);
        auto crest = [&] (const Played& o) { float pk = 0.0f; for (size_t i = a; i < b; ++i) pk = std::max (pk, std::fabs (o.l[i])); return 20.0 * std::log10 (pk / rmsOf (o.l, a, b)); }; const double louder = 20.0 * std::log10 (rmsOf (pushed.l, a, b) / rmsOf (plain.l, a, b));
        check (std::fabs (louder) < 4.0 && crest (pushed) < crest (plain) - 3.0, "Drive makes it denser, not much louder", "its peaks stand " + num (crest (pushed)) + " dB above the rest instead of " + num (crest (plain)) + ", at " + num (louder) + " dB");
        std::vector<float> kick ((size_t) (0.35f * sr)); for (size_t i = 0; i < kick.size(); ++i) { const float t = (float) i / sr; kick[i] = 0.8f * std::sin (6.2831853f * (48.0f * t + 5.0f * (1.0f - std::exp (-t * 30.0f)))) * std::exp (-t * 8.0f); }
        LiveSpec c = s; const Played boom = play (c, still, 0.0, 0.0f, 40.0, &kick); c.stretch.lowCut = 200.0f; const Played lean2 = play (c, still, 0.0, 0.0f, 40.0, &kick);
        auto share = [&] (const Played& o, double hz, bool above) { double z = 0, all = 1e-12, part = 0; const double k = 1.0 - std::exp (-6.2831853 * hz / sr); for (size_t i = a; i < b && i < o.l.size(); ++i) { z += k * (o.l[i] - z); const double x = above ? o.l[i] - z : z; part += x * x; all += (double) o.l[i] * o.l[i]; } return 10.0 * std::log10 (part / all + 1e-12); };
        check (share (boom, 1500.0, true) > -16.0, "a kick still rips", "what is above 1.5 kHz is " + num (share (boom, 1500.0, true)) + " dB of the whole; in the kick itself there is next to nothing");
        check (share (lean2, 90.0, false) < share (boom, 90.0, false) - 5.0, "Low cut keeps the rip out of the bass", num (share (boom, 90.0, false)) + " dB of it is below 90 Hz, with the corner at 200 Hz " + num (share (lean2, 90.0, false)) + " dB");
    }
    // ---- it lasts as long as it should, and it ends
    {
        LiveSpec q = s; q.stretch.stretch = 4.0f; const Played four = play (q, still); q.stretch.stretch = 64.0f; const Played most = play (q, still);
        check (four.finished && std::fabs ((double) four.l.size() / sr - 4.0 * n / sr) < 1.2, "four times as long lasts four times as long", num ((double) four.l.size() / sr) + " s, from a hit of " + num ((double) n / sr) + " s");
        check (most.finished && most.l.size() < (size_t) (26.0f * sr), "sixty-four times: the hand lets go after 24 seconds", num ((double) most.l.size() / sr) + " s");
        q.stretch.stretch = 8.0f; q.stretch.gateBeats = 1.0; q.stretch.decayMs = 120.0f; const Played gated = play (q, still);
        check (gated.finished && gated.l.size() < (size_t) (0.95f * sr), "the gate closes it", num ((double) gated.l.size() / sr, 2) + " s, for a gate of 0.50 s and a decay of 0.12 s");
    }
    // ---- its level: near the hit's, and remembered
    {
        float hitPk = 0.0f; for (size_t i = 0; i < hl.size(); ++i) hitPk = std::max (hitPk, std::max (std::fabs (hl[i]), std::fabs (hr[i])));
        const Played first = play (s, still); const float level = fx.measuredGain(); const Played again = play (s, still, 0.0, level);
        float pk = 0.0f; bool finite = true; for (const auto* o : { &first, &again }) for (size_t i = 0; i < o->l.size(); ++i) { finite = finite && std::isfinite (o->l[i]) && std::isfinite (o->r[i]); pk = std::max (pk, std::max (std::fabs (o->l[i]), std::fabs (o->r[i]))); }
        check (finite && pk < 2.0f * hitPk && pk > 0.4f * hitPk, "it is about as loud as the hit", "peak " + num (pk, 2) + ", the hit's is " + num (hitPk, 2) + "; it settled at a level of " + num (level, 2));
        const Played same = play (s, still, 0.0, level), other = play (s, still, 2.0, level);
        check (alike (again, same, sr, 0.0, 1.5) < -90.0, "the same place in the song rips the same way", "to the last bit or so");
        check (alike (again, other, sr, 0.2, 1.5) > -12.0, "another place another way", "they differ by " + num (alike (again, other, sr, 0.2, 1.5)) + " dB");
    }
    // ---- a knob is heard at once
    {
        const float level = 1.0f; const Played left = play (s, still, 0.0, level);
        struct Turn { const char* name; std::function<void (StretchParams&)> set; };
        std::string late; double worst = 0.0;
        for (const Turn& t : std::vector<Turn> { { "Screech", [] (StretchParams& p) { p.screechHz = 2800.0f; } }, { "Adhesive", [] (StretchParams& p) { p.adhesive = 1.0f; } }, { "Roll", [] (StretchParams& p) { p.roll = 1.0f; } }, { "Peel", [] (StretchParams& p) { p.peel = 0.2f; } },
                                                    { "Freeze", [] (StretchParams& p) { p.freeze = 1.0f; } }, { "Wet", [] (StretchParams& p) { p.wet = 0.2f; } }, { "Grain", [] (StretchParams& p) { p.grainMs = 30.0f; } }, { "Rasp", [] (StretchParams& p) { p.rasp = 1.0f; } } })
        {
            bool done = false; const double turn = 0.262;       // in the middle of a yank
            const Played o = play (s, [&] (LiveSpec& q, double at) { if (done || at < turn) return false; done = true; t.set (q.stretch); return true; }, 0.0, level, 1.0);
            double heard = 1.0; for (size_t i = (size_t) (turn * sr); i < o.l.size(); ++i) if (std::fabs (o.l[i] - left.l[i]) > 0.01f) { heard = (double) i / sr - turn; break; }
            if (heard > worst) { worst = heard; late = t.name; }
        }
        check (worst < 0.012, "knobs are heard at once, while it rips", "the slowest of eight (" + late + ") after " + num (1000.0 * worst) + " ms");
        const Played faster = play (s, [] (LiveSpec& q, double at) { if (at < 0.3 || q.stretch.rate.beats < 0.2) return false; q.stretch.rate.beats = 0.125; return true; }, 0.0, level, 1.5);
        check (rmsOf (faster.l, (size_t) (0.45f * sr), (size_t) (0.5f * sr)) > 0.004, "a new jump rate is taken up by the next yank", "yanks go on at the new rate");
    }
    // ---- Freeze on a smooth tone: no clicks, whatever is turned
    {
        std::vector<float> tone ((size_t) (0.6f * sr)); for (size_t i = 0; i < tone.size(); ++i) { const float t = (float) i / sr; tone[i] = 0.5f * std::sin (6.2831853f * 330.0f * t) * std::min (1.0f, t * 60.0f); }
        LiveSpec q = s; q.stretch.peel = 0.0f; q.stretch.freeze = 1.0f; q.stretch.attackMs = 0.0f; q.stretch.stretch = 5.0f;
        const double calm = corner (play (q, still, 0.0, 1.0f, 2.0, &tone), sr, 0.05, 2.0); double worst = 0.0; int k = 0;
        const std::vector<std::function<void (StretchParams&, float)>> turns { [] (StretchParams& p, float x) { p.freeze = x; }, [] (StretchParams& p, float x) { p.stretch = 1.0f + 12.0f * x; }, [] (StretchParams& p, float x) { p.creep = x; }, [] (StretchParams& p, float x) { p.wet = x; },
            [] (StretchParams& p, float x) { p.rate.beats = x < 0.5f ? 0.25 : 0.5; }, [] (StretchParams& p, float x) { p.slipMs = 10.0f + 100.0f * x; }, [] (StretchParams& p, float x) { p.lines.clear(); p.lines.push_back ({ true, 200.0f, 600.0f, 0.3f, 0.2f * x, 0.0f, 0.0f, 1.0f, 2.0f * x - 1.0f }); } };
        for (const auto& t : turns) { int last = -1; worst = std::max (worst, corner (play (q, [&] (LiveSpec& v, double at) { const int j = (int) (at * 60.0); if (j == last || at < 0.2) return false; last = j; t (v.stretch, (float) (0.5 - 0.5 * std::cos (8.0 * at))); return true; }, 0.0, 1.0f, 2.0, &tone), sr, 0.05, 2.0) / calm); ++k; }
        check (worst < 4.0, "Freeze stays smooth while knobs turn", num ((double) k, 0) + " of them; the sharpest corner is " + num (worst) + " times that of a knob left alone");
    }
    // ---- the lines
    {
        const Played none = play (s, still, 0.0, 1.0f); LiveSpec q = s; q.stretch.lines.push_back ({ true, 1500.0f, 6000.0f, 0.3f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f }); const Played idle = play (q, still, 0.0, 1.0f);
        double most = 0.0; for (double at = 0.02; at < 1.4; at += 0.02) { const double a = rmsOf (none.l, (size_t) (at * sr), (size_t) ((at + 0.02) * sr)), b = rmsOf (idle.l, (size_t) (at * sr), (size_t) ((at + 0.02) * sr)); if (a > 1.0e-3) most = std::max (most, std::fabs (20.0 * std::log10 (b / a))); }
        check (most < 2.0, "a line that is not moved changes nothing", "every 20 ms as loud as without it, to " + num (most) + " dB");
        // a band pulled 60 ms later: its sound is there when the rest of the yank is over
        auto high = [&] (const Played& o, double from, double to) { double z[4] {}, e = 0; const double a = 1.0 - std::exp (-6.2831853 * 1500.0 / sr); for (size_t i = (size_t) ((from - 0.01) * sr); i < (size_t) (to * sr); ++i) { double x = o.l[i]; for (double& q : z) { q += a * (x - q); x -= q; } if (i >= (size_t) (from * sr)) e += x * x; } return std::sqrt (e / ((to - from) * sr)); };
        LiveSpec dry = s; dry.stretch.freeze = 0.0f; dry.stretch.slipMs = 40.0f; dry.stretch.grit = 0.0f; LiveSpec late = dry; late.stretch.lines.push_back ({ true, 1500.0f, 9000.0f, 0.3f, 0.06f, 0.0f, 0.0f, 1.0f, 0.0f });
        const Played a = play (dry, still, 0.0, 1.0f), b = play (late, still, 0.0, 1.0f); const double early0 = high (a, 0.25, 0.285), early1 = high (b, 0.25, 0.285), after0 = high (a, 0.311, 0.345), after1 = high (b, 0.311, 0.345);
        check (early1 < 0.6 * early0 && after1 > 2.0 * after0, "a line pulls its band later", "in the yank " + num (20.0 * std::log10 (early1 / early0)) + " dB, 60 ms on " + num (20.0 * std::log10 (after1 / after0)) + " dB");
    }
    // ---- anything, turned to anything, while it plays
    {
        std::mt19937 g (7); auto u = [&g] (float a, float b) { return a + (b - a) * (float) (g() >> 8) / 16777216.0f; };
        auto any = [&] (StretchParams& p)
        {
            p.rate.tempo = u (0, 1) < 0.7f; p.rate.beats = std::exp2 (u (-4, 1)); p.rate.ms = u (10, 1000); p.rate.swing = u (0.5f, 0.75f); p.stretch = std::exp2 (u (0, 6)); p.creep = u (0, 1); p.holdFade = u (0, 1); p.snap = u (0, 1); p.slipMs = u (1, 200); p.grit = u (0, 1); p.tear = u (0, 1); p.tape = u (0, 1);
            p.peel = u (0, 1); p.freeze = u (0, 1); p.screechHz = u (100, 4000); p.adhesive = u (0, 1); p.grainMs = u (1, 60); p.rasp = u (0, 1); p.roll = u (0, 1); p.rollBody = (int) u (0, 7); p.rollSize = u (0.5f, 3); p.strip = u (0, 1); p.width = u (0, 1); p.rush = u (0, 1) < 0.5f ? 0.0f : u (-1, 1); p.panRandom = u (0, 1); p.drive = u (0, 1) < 0.4f ? 0.0f : u (0, 1); p.lowCut = u (0, 1) < 0.5f ? 20.0f : u (20, 1000); p.gateBeats = u (0, 1) < 0.5f ? 0.0 : u (0.1f, 6); p.gateMs = u (0, 1) < 0.5f ? 0.0 : u (20, 3000); p.decayMs = u (20, 2000);
            p.lines.clear(); for (int k = (int) u (0, 6.99f); k > 0; --k) p.lines.push_back ({ u (0, 1) < 0.9f, std::exp2 (u (4.4f, 14)), std::exp2 (u (4.4f, 14)), u (0, 2), u (-0.5f, 0.5f), u (0, 1) < 0.5f ? 0.0f : u (-0.5f, 0.5f), u (0, 1) < 0.5f ? 0.0f : u (0, 1), u (0, 2), u (-1, 1) });
        };
        bool finite = true; float pk = 0.0f; int ended = 0; const int rounds = 40;
        for (int k = 0; k < rounds; ++k)
        {
            LiveSpec q = s; any (q.stretch); q.stretch.attackMs = u (0, 200); q.stretch.seed = (uint32_t) k; int last = 0;
            const Played o = play (q, [&] (LiveSpec& v, double at) { const int j = (int) (at * 20.0); if (j == last || at > 2.0) return false; last = j; const float keep = v.stretch.attackMs; any (v.stretch); v.stretch.attackMs = keep; return true; }, u (0, 60));
            if (! o.finished) std::printf ("     hit %d did not end\n", k);
            for (size_t i = 0; i < o.l.size(); ++i) { finite = finite && std::isfinite (o.l[i]) && std::isfinite (o.r[i]); pk = std::max (pk, std::max (std::fabs (o.l[i]), std::fabs (o.r[i]))); } ended += o.finished ? 1 : 0;
        }
        check (finite && ended == rounds && pk < 4.0f, "everything turned at random, twenty times a second", num (rounds, 0) + " hits, all of them end; the loudest moment " + num (pk, 2));
    }
    // ---- the work it takes
    {
        const Played o = play (s, still, 0.0, 1.0f); LiveSpec q = s; for (float f : { 100.0f, 500.0f, 2500.0f }) q.stretch.lines.push_back ({ true, f, 4.5f * f, 0.3f, 0.03f, 0.04f, 0.2f, 1.0f, 0.0f }); const Played three = play (q, still, 0.0, 1.0f);
        std::printf ("     Friction Stretch takes %.2f %% of a core, with three lines %.2f %%\n", 100.0 * o.ms / (1000.0 * (double) o.l.size() / sr), 100.0 * three.ms / (1000.0 * (double) three.l.size() / sr));
    }
    return bad;
}

int main()
{
    {   // the switch itself, on this chip: on while it is there, and off again after it
        volatile float small = 1.0e-37f, by = 0.01f, before = 0.0f, in = 1.0f, after = 0.0f; before = small * by; { const nb::NoTinyNumbers noTiny; in = small * by; } after = small * by;
        const bool good = before > 0.0f && in == 0.0f && after > 0.0f; std::printf ("numbers too small to hear are taken as nothing where NeoBeat asks for it, and only there: %s\n", good ? "yes" : "NO"); if (! good) return 1;
    }
    const nb::NoTinyNumbers noTiny;          // as the plug-in runs: nothing smaller than an ordinary float
    const float sr = 48000.0f;
    // a hit: a decaying tone + noise burst, 0.4 s
    const int n = (int) (0.4f * sr);
    std::vector<float> hl ((size_t) n), hr ((size_t) n);
    uint32_t x = 12345;
    for (int i = 0; i < n; ++i)
    {
        x = x * 1664525u + 1013904223u;
        const float nz = ((float) (x >> 8) / 8388608.0f - 1.0f);
        const float t = (float) i / sr;
        const float v = 0.6f * std::sin (6.2831853f * 180.0f * t) * std::exp (-t * 9.0f) + 0.3f * nz * std::exp (-t * 30.0f) + 0.2f * std::sin (6.2831853f * 1320.0f * t) * std::exp (-t * 14.0f);
        hl[(size_t) i] = v; hr[(size_t) i] = v * 0.9f;
    }
    LiveFxPools pool; pool.prepare (sr);
    LiveFx fx; fx.prepare (sr, &pool);
    const auto& info = matrixFxInfo();
    int bad = 0;
    // Effects that play the hit again, with nothing of it there: none at all, or its first few samples, or all of a very short
    // one. (Nothing at all happens when every recorder is taken; it ended the program once.)
    {
        int wrong = 0, runs = 0;
        for (int kind = 1; kind <= 3; ++kind)
            for (int f = 0; f < (kind == 1 ? (int) info.size() : 1); ++f)
                for (int len = -1; len <= 6; ++len)
                    for (int whole = 0; whole < 2; ++whole)
                    {
                        LiveSpec s; s.kind = kind; s.fx = (MatrixFx) f; s.seed = 7; s.version = 1; s.bounce.surface = 3; s.bounce.space = 0.5f; s.bounce.around = 0.5f; s.bounce.ring = 0.5f; s.stretch.freeze = 0.5f;
                        if (kind == 1) for (size_t k = 0; k < info[(size_t) f].params.size() && k < 8; ++k) s.p[k] = info[(size_t) f].params[k].def;
                        if (! LiveFx::needsHit (s)) continue;
                        fx.start (s, 120.0, 0.0, 0.0f, false); ++runs;
                        const HitView view { len < 0 ? nullptr : hl.data(), len < 0 ? nullptr : hr.data(), std::max (0, len), whole == 1 };
                        std::array<float, 256> l {}, r {};
                        for (int b = 0; b < 200 && ! fx.finished(); ++b)
                        {
                            l.fill (0.0f); r.fill (0.0f); fx.process (l.data(), r.data(), l.data(), r.data(), 256, view, b > 2);
                            for (int i = 0; i < 256; ++i) if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i]) || std::fabs (l[(size_t) i]) > 2.0f) { ++wrong; break; }
                        }
                    }
        if (wrong > 0 || runs < 40) ++bad;
        std::printf ("%s %d starts without the hit, or with a few samples of it: nothing breaks (%d wrong)\n", wrong == 0 && runs >= 40 ? "ok:  " : "FAIL:", runs, wrong);
    }
    for (int f = 0; f < (int) info.size(); ++f)
    {
        LiveSpec s; s.kind = 1; s.fx = (MatrixFx) f; s.seed = 7; s.version = 1;
        for (size_t k = 0; k < info[(size_t) f].params.size() && k < 8; ++k) s.p[k] = info[(size_t) f].params[k].def;
        float known = 0.0f; double first = 0.0;
        for (int pass = 0; pass < 2; ++pass)
        {
        fx.start (s, 120.0, 0.0, known, known > 0.0f);
        const int lat = fx.latency();
        const int total = n + (int) (9.0f * sr);
        std::vector<float> ol, orr; ol.reserve ((size_t) total); orr.reserve ((size_t) total);
        const int B = 256;
        std::vector<float> il ((size_t) B), ir ((size_t) B), bl ((size_t) B), br ((size_t) B);
        const auto t0 = std::chrono::steady_clock::now();
        int64_t pos = 0; int produced = 0;
        while (! fx.finished() && produced < total)
        {
            for (int i = 0; i < B; ++i) { const int64_t q = pos + i; il[(size_t) i] = q < n ? hl[(size_t) q] : 0.0f; ir[(size_t) i] = q < n ? hr[(size_t) q] : 0.0f; }
            HitView hv { hl.data(), hr.data(), n, true };
            fx.process (il.data(), ir.data(), bl.data(), br.data(), B, hv, pos >= n);
            pos += B;
            for (int i = 0; i < B; ++i) { ol.push_back (bl[(size_t) i]); orr.push_back (br[(size_t) i]); }
            produced += B;
        }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        // offline reference
        FxSettings fs = FxSettings::defaults ((MatrixFx) f); fs.seed = 7;
        std::vector<float> rl, rr;
        MatrixFxEngine eng; eng.process ((MatrixFx) f, fs, hl.data(), hr.data(), n, sr, rl, rr);
        // both channels, always: the input is deliberately lopsided (the right is 0.9 of
        // the left), so anything that treats one channel differently from the other shows
        // up as a balance that no longer matches the offline render's balance.
        bool nan = false; float pk = 0;
        for (size_t i = 0; i < ol.size(); ++i)
        {
            if (! std::isfinite (ol[i]) || ! std::isfinite (orr[i])) nan = true;
            pk = std::max (pk, std::max (std::fabs (ol[i]), std::fabs (orr[i])));
        }
        const double liveR = rmsOf (ol, (size_t) lat, (size_t) lat + (size_t) n), refR = rmsOf (rl, 0, (size_t) n), inR = rmsOf (hl, 0, (size_t) n);
        const double liveTail = rmsOf (ol, (size_t) lat + (size_t) n, ol.size()), refTail = rmsOf (rl, (size_t) n, rl.size());
        const double liveRr = rmsOf (orr, (size_t) lat, (size_t) lat + (size_t) n), refRr = rmsOf (rr, 0, (size_t) n);
        const double liveBal = 20.0 * std::log10 (std::max (1e-9, liveR) / std::max (1e-9, liveRr));
        const double refBal  = 20.0 * std::log10 (std::max (1e-9, refR)  / std::max (1e-9, refRr));
        // the tail must be decaying, not growing: a feedback path that runs away can sit
        // under the peak limit for the length of this render and still be wrong.
        const size_t tailFrom = (size_t) lat + (size_t) n, tailMid = tailFrom + (ol.size() - tailFrom) / 2;
        const double tailEarly = rmsOf (ol, tailFrom, tailMid), tailLate = rmsOf (ol, tailMid, ol.size());
        const double growth = 20.0 * std::log10 (std::max (1e-9, tailLate) / std::max (1e-9, tailEarly));
        const double cost = ms / (1000.0 * produced / sr) * 100.0;
        known = fx.measuredGain();
        if (pass == 0) { first = liveR; continue; }
        const double dB = 20.0 * std::log10 (liveR / std::max (1e-9, refR));
        const bool ok = ! nan && pk < 1.6f && std::fabs (dB) < (f == (int) MatrixFx::Shimmer ? 4.0 : 2.5) && fx.finished()
                     && std::fabs (liveBal - refBal) < 3.0   // the same stereo picture as the render
                     && growth < 3.0;                        // a tail that decays
        if (! ok) ++bad;
        std::printf ("%-24s %s first %.4f (%+.1f dB) 2nd %+.1f dB |", info[(size_t) f].name, ok ? "ok " : "BAD", first, 20.0 * std::log10 (first / std::max (1e-9, refR)), dB); std::printf (" lat %4d  in %.4f live %.4f ref %.4f | tail live %.4f (%.2fs) ref %.4f (%.2fs) | pk %.2f cost %.1f%%\n", lat, inR, liveR, refR,
                     liveTail, (double) (ol.size() - lat - n) / sr, refTail, (double) ((int) rl.size() - n) / sr, pk, cost);
        std::printf ("%-24s    balance live %+.1f dB ref %+.1f dB (%+.1f) | tail %+.1f dB over its own length\n", "", liveBal, refBal, liveBal - refBal, growth);
        }
    }
    bad += bounceTests (fx, hl, hr, sr);
    bad += frictionTests (fx, hl, hr, sr);
    std::printf (bad == 0 ? "LIVE FX PASS\n" : "LIVE FX FAIL (%d)\n", bad);
    return bad;
}
