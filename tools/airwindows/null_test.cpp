// Null test: an Airwindows original and NeoBeat's port of it are fed the same sound in the same blocks, and
// must give the same output, sample for sample, at three sample rates and over many settings. Compiled once
// per plugin by tools/airwindows/null_test.sh (PLUGIN, PLUGIN_ID, NUM_PARAMS and HAS_FPD come from there).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#define STR2(x) #x
#define STR(x) STR2 (x)

#define private public          // to read the original's dither seeds and start the port from the same ones
#include ORIGINAL_HEADER
#undef private
#include PORT_HEADER

namespace
{
// Two channels of test sound, different on each side: kicks that fall in pitch, snares and hats of noise, a
// held tone, stretches of exact silence and a whisper at -80 dBFS (the paths near silence), and passages
// pushed to +6 dBFS so the saturators and the clipper have work to do.
std::vector<float> testSound (int channel, double sr, double seconds)
{
    std::mt19937 rng (17u + (unsigned) channel);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    const int n = (int) (sr * seconds);
    std::vector<float> x ((size_t) n, 0.0f);
    const double beat = 60.0 / 112.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, inBeat = std::fmod (t, beat), section = t / seconds;
        double s = 0.0;
        // kick
        s += std::exp (-inBeat * 18.0) * std::sin (2.0 * M_PI * (48.0 * inBeat + 30.0 * (1.0 - std::exp (-inBeat * 30.0)) / 30.0 * 4.0));
        // snare on the off-beat, hat every eighth
        const double off = std::fmod (t + beat * 0.5, beat);
        s += 0.5 * std::exp (-off * 25.0) * uni (rng);
        s += 0.15 * std::exp (-std::fmod (t, beat * 0.5) * 80.0) * uni (rng);
        // a held tone, slightly different per side
        s += 0.2 * std::sin (2.0 * M_PI * (220.0 + 3.0 * channel) * t);
        if (section > 0.30 && section < 0.40) s = 0.0;                         // exact silence
        else if (section >= 0.40 && section < 0.50) s = 1.0e-4 * uni (rng);    // a whisper
        else if (section >= 0.75) s *= 2.0;                                    // pushed: peaks near +6 dBFS
        x[(size_t) i] = (float) s;
    }
    return x;
}

using Setting = std::vector<float>;

std::vector<Setting> settings()
{
    std::vector<Setting> s;
#if PLUGIN_ID == 1      // BussColors4: every colour, wet and at NeoBeat's 20%, trims moved
    for (int c = 0; c < 8; ++c) { const float a = (c + 0.5f) / 8.0f; s.push_back ({ a, 0.5f, 0.5f, 1.0f }); s.push_back ({ a, 0.5f, 0.5f, 0.2f }); }
    s.push_back ({ 0.0f, 0.75f, 0.4f, 1.0f }); s.push_back ({ 0.9f, 0.25f, 0.6f, 0.5f });
#elif PLUGIN_ID == 2    // Logical4: its defaults, NeoBeat's 50% wet, and the ratio, threshold and speed across their range
    s.push_back ({ 0.5f, 0.2f, 0.19202020202020202f, 0.5f, 1.0f }); s.push_back ({ 0.5f, 0.2f, 0.19202020202020202f, 0.5f, 0.5f });
    for (float b : { 0.0f, 0.6f, 0.85f, 1.0f }) s.push_back ({ 0.5f, b, 0.192f, 0.5f, 1.0f });
    for (float a : { 0.2f, 0.8f }) s.push_back ({ a, 0.5f, 0.192f, 0.6f, 1.0f });
    for (float c : { 0.0f, 1.0f }) s.push_back ({ 0.4f, 0.4f, c, 0.5f, 0.7f });
#elif PLUGIN_ID == 3    // Point: neutral, lifting and softening attacks, fast and slow, trimmed
    for (float b : { 0.5f, 0.0f, 0.3f, 0.7f, 1.0f }) s.push_back ({ 0.5f, b, 0.5f });
    for (float c : { 0.0f, 1.0f }) s.push_back ({ 0.5f, 0.7f, c });
    s.push_back ({ 0.3f, 0.65f, 0.4f }); s.push_back ({ 0.7f, 0.35f, 0.6f });
#elif PLUGIN_ID == 4    // Stonefire: flat, each band cut and boosted, and the range moved
    s.push_back ({ 0.5f, 0.5f, 0.5f, 0.5f });
    for (float v : { 0.0f, 0.25f, 0.75f, 1.0f }) { s.push_back ({ v, 0.5f, 0.5f, 0.5f }); s.push_back ({ 0.5f, v, 0.5f, 0.5f }); s.push_back ({ 0.5f, 0.5f, v, 0.5f }); }
    for (float d : { 0.0f, 1.0f }) s.push_back ({ 0.6f, 0.4f, 0.7f, d });
#elif PLUGIN_ID == 5    // ClipOnly2 has no settings
    s.push_back ({});
#else                   // the reverbs and delays: every control at its ends and its middle, then eight mixed settings
    for (float v : { 0.0f, 0.5f, 1.0f }) s.push_back (Setting (NUM_PARAMS, v));
    std::mt19937 rng (2026u);
    for (int k = 0; k < 8; ++k) { Setting v; for (int i = 0; i < NUM_PARAMS; ++i) v.push_back ((float) (rng() % 1001u) / 1000.0f); s.push_back (v); }
#endif
    return s;
}

void setPort (aw::PLUGIN& p, const Setting& v)
{
    (void) p; (void) v;
#if NUM_PARAMS > 0
    p.A = v[0];
#endif
#if NUM_PARAMS > 1
    p.B = v[1];
#endif
#if NUM_PARAMS > 2
    p.C = v[2];
#endif
#if NUM_PARAMS > 3
    p.D = v[3];
#endif
#if NUM_PARAMS > 4
    p.E = v[4];
#endif
#if NUM_PARAMS > 5
    p.F = v[5];
#endif
}
} // namespace

int main()
{
    long long samples = 0, differing = 0;
    double worst = 0.0;
    int runs = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto inL = testSound (0, sr, 4.0), inR = testSound (1, sr, 4.0);
        const int n = (int) inL.size();
        for (const auto& setting : settings())
        {
            auto original = std::make_unique<PLUGIN> (nullptr);
            original->setSampleRate (sr);
            for (int i = 0; i < (int) setting.size(); ++i) original->setParameter (i, setting[(size_t) i]);
            auto held = std::make_unique<aw::PLUGIN>();      // some hold seconds of sound: too large for the stack
            aw::PLUGIN& port = *held;
            port.prepare (sr);
#if HAS_FPD
            port.reset (original->fpdL, original->fpdR);
#endif
            setPort (port, setting);

            std::vector<float> oL ((size_t) n), oR ((size_t) n), pL ((size_t) n), pR ((size_t) n);
            std::mt19937 blocks (99u);
            for (int pos = 0; pos < n;)
            {
                const int len = std::min (n - pos, 1 + (int) (blocks() % 1024u));   // hosts send blocks of any size
                float* oi[2] = { const_cast<float*> (inL.data()) + pos, const_cast<float*> (inR.data()) + pos };
                float* oo[2] = { oL.data() + pos, oR.data() + pos };
                original->processReplacing (oi, oo, len);
                float* po[2] = { pL.data() + pos, pR.data() + pos };
                port.processReplacing (oi, po, len);
                pos += len;
            }
            for (int i = 0; i < n; ++i)
                for (auto [a, b] : { std::pair<float, float> { oL[(size_t) i], pL[(size_t) i] }, std::pair<float, float> { oR[(size_t) i], pR[(size_t) i] } })
                {
                    ++samples;
                    if (std::memcmp (&a, &b, sizeof a) != 0) { ++differing; worst = std::max (worst, (double) std::fabs (a - b)); }
                }
            ++runs;
        }
    }
    if (differing == 0)
        std::printf ("%s: %d runs (3 sample rates x %d settings), %.1f million samples: every one identical to the original.\n",
                     STR (PLUGIN), runs, runs / 3, samples / 1.0e6);
    else
        std::printf ("FAIL: %s: %lld of %lld samples differ from the original, by up to %.3g.\n", STR (PLUGIN), differing, samples, worst);
    return differing == 0 ? 0 : 1;
}
