#include "Blocks.h"

namespace ui
{
LaneShapes::LaneShapes (NeoBeatProcessor& p) : juce::Thread ("NeoBeat lane shapes"), proc (p) { startThread (juce::Thread::Priority::low); }
LaneShapes::~LaneShapes() { signalThreadShouldExit(); notify(); stopThread (4000); }

bool LaneShapes::look (int d)
{
    d = juce::jlimit (0, nb::kMaxDrums - 1, d); bool changed = false; std::array<float, 16> loud {}; float most = 1.0e-4f;
    for (int p = 0; p < 16; ++p)
    {
        Job j; j.ps = proc.laneSettings (d, p);
        if (d == 0) j.algo = proc.project.mod.algos[(size_t) p];
        uint64_t h = 1469598103934665603ull;
        auto mix = [&h] (uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
        auto num = [&mix] (float v) { mix ((uint64_t) (int64_t) std::lround (v * 200.0f)); };
        mix ((uint64_t) j.ps.sound); mix (j.ps.useSample ? nb::SampleData::of (j.ps.sample) : 0); mix ((uint64_t) (j.ps.place + 1)); mix ((uint64_t) j.algo.type);
        for (float v : { j.ps.tune, j.ps.decay, j.ps.tone, j.ps.drive, j.ps.hollow, j.ps.evolve, j.ps.body, j.ps.fat, j.ps.space, j.algo.type > 0 ? j.algo.amount : 0.0f, j.algo.type > 0 ? j.algo.mix : 0.0f }) num (v);
        j.key = h;
        auto& have = last[(size_t) d][(size_t) p]; auto& key = keys[(size_t) d][(size_t) p];
        if (key != h || have == nullptr)
        {
            const std::lock_guard<std::mutex> g (lock);
            if (const auto f = known.find (h); f != known.end()) { if (have != f->second) { have = f->second; changed = true; } key = h; }
            else
            {
                bool there = false; for (const auto& x : wanted) there = there || x.key == h;
                if (! there && busy != h) { if (wanted.size() > 64) wanted.pop_front(); wanted.push_back (j); notify(); }
            }
        }
        loud[(size_t) p] = have != nullptr ? have->top * std::pow (10.0f, proc.laneValue (d, p, "level") / 20.0f) : 0.0f; most = std::max (most, loud[(size_t) p]);
    }
    for (int p = 0; p < 16; ++p)
    {
        const float w = juce::jlimit (0.22f, 1.0f, std::pow (loud[(size_t) p] / most, 0.7f)); auto& was = weights[(size_t) d][(size_t) p];
        if (std::fabs (w - was) > 0.01f) { was = w; changed = true; }
    }
    return changed;
}
void LaneShapes::run()
{
    const nb::NoTinyNumbers noTiny;
    nb::ForgePool forges; forges.prepare (32000.0f, 2);
    auto voice = std::make_unique<nb::PadVoice>(); voice->prepare (32000.0f, nb::RateTables::of (proc.library().tables.rubbers, 48000.0), forges);
    while (! threadShouldExit())
    {
        Job j; bool any = false;
        {
            const std::lock_guard<std::mutex> g (lock);
            busy = 0; if (! wanted.empty()) { j = wanted.back(); wanted.pop_back(); any = true; busy = j.key; }         // the newest first: it is the one being looked at
        }
        if (! any) { wait (-1); continue; }
        auto s = std::make_shared<Shape> (strike (*voice, proc.library(), j));
        const std::lock_guard<std::mutex> g (lock);
        if (known.size() > 900) known.clear();
        known[j.key] = std::move (s);
    }
}
Shape LaneShapes::strike (nb::PadVoice& v, const nb::Library& lib, const Job& j)
{
    constexpr float sr = 32000.0f; constexpr int slice = 144;                    // 4.5 ms
    auto ps = j.ps; ps.levelDb = 0.0f; ps.pan = 0.0f; ps.choke = 0; ps.fromHit = true;      // the picture begins at the step, as the hit does
    v.algoSpec = j.algo.type > 0 ? &j.algo : nullptr; v.algoOffset = 0.0f;
    nb::VoicePlacement vp; vp.place = ps.place >= 0 && ps.place < nb::kNumPlaces ? ps.place : -1;
    v.start (lib, 0, ps, 1.0f, 1u, 1u, vp);
    std::vector<float> pk; float top = 0.0f; int last = 0;
    for (int k = 0; k < 320 && v.isActive(); ++k)
    {
        float m = 0.0f; for (int i = 0; i < slice; ++i) { float l = 0.0f, r = 0.0f; v.render (l, r); m = std::max (m, std::max (std::fabs (l), std::fabs (r))); }
        if (! std::isfinite (m)) m = 0.0f;
        pk.push_back (m); top = std::max (top, m); if (m > 0.004f * top) last = k;
        if (k - last > 24) break;
    }
    v.kill();
    Shape s; s.top = top; s.seconds = (float) (last + 1) * slice / sr;
    if (top <= 0.0f) return s;
    for (int c = 0; c <= last && c < (int) pk.size(); ++c)
    {
        const float x = pk[(size_t) c] / top;
        auto at = [&] (int i) { return i < 0 || i >= (int) pk.size() ? 0.0f : pk[(size_t) i] / top; };
        if (x < 0.006f || (c > 0 && (x < at (c - 1) || x < at (c + 1)))) continue;
        bool big = true; for (int q = c - 6; q <= c + 6; ++q) if (at (q) > x) { big = false; break; }
        s.peaks.push_back ({ (float) c * slice / sr, std::pow (std::min (1.0f, x), 0.72f), big });
    }
    return s;
}

void Blocks::add (const Shape& s, float x0, float pps, float end, float gain, float len, juce::Colour c, float line, float fill, bool thin)
{
    const float R = c.getFloatRed(), G = c.getFloatGreen(), B = c.getFloatBlue();
    auto lay = [&] (int x, int k, float a)
    {
        if (x < 0 || x >= w || a <= 0.0f) return;
        float* p = &cell[(size_t) ((k * w + x) * 4)]; const float q = 1.0f - a;
        p[0] = p[0] * q + R * a; p[1] = p[1] * q + G * a; p[2] = p[2] * q + B * a; p[3] = p[3] * q + a;
    };
    for (const auto& pk : s.peaks)
    {
        const float x = x0 + pk.at * pps; if (x >= end) break;
        const float n = std::min ((float) K, pk.level * gain * (float) K); if (n < 0.12f) continue;
        const bool small = thin && ! pk.big; const int a = (int) std::floor (x), b = (int) std::ceil (std::min (x + len, end));
        for (int k = 0; (float) k < n; ++k)
        {
            const float f = std::min (1.0f, n - (float) k);
            if (! small) { const float cover = fill * f * (thin ? 0.4f + 0.6f * std::min (1.0f, (float) k / 4.0f) : 1.0f - 0.45f * (float) k / (float) K); for (int q = a; q < b; ++q) lay (q, k, cover); }
            const float bright = line * f * (small ? 0.2f : 1.0f), part = x - (float) a;                      // the line lies between two points where it has to
            lay (a, k, bright * (1.0f - part)); lay (a + 1, k, bright * part);
        }
    }
}
void Blocks::draw (juce::Image::BitmapData& o, float y, float bh, float gap) const
{
    for (int k = 0; k < K; ++k)
        for (int side = 0; side < 2; ++side)
        {
            const float top = side == 0 ? y - (float) (k + 1) * bh + 0.5f * gap : y + (float) k * bh + 0.5f * gap;
            const int y0 = std::max (0, juce::roundToInt (top)), y1 = std::min (o.height, std::max (y0 + 1, juce::roundToInt (top + bh - gap)));
            const float* p = &cell[(size_t) (k * w * 4)];
            for (int x = 0; x < std::min (w, o.width); ++x, p += 4)
            {
                if (p[3] <= 0.002f) continue;
                for (int yy = y0; yy < y1; ++yy)
                {
                    auto* d = reinterpret_cast<juce::PixelARGB*> (o.getPixelPointer (x, yy));
                    const float q = 1.0f - p[3];
                    auto put = [q] (float add, juce::uint8 was) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (255.0f * add + q * (float) was)); };
                    d->setARGB (put (p[3], d->getAlpha()), put (p[0], d->getRed()), put (p[1], d->getGreen()), put (p[2], d->getBlue()));
                }
            }
        }
}
} // namespace ui
