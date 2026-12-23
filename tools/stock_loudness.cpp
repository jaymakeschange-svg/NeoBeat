// Measures how loud each of NeoBeat's own sounds is at full velocity and a lane level of 0 dB, the way a sample is
// measured (Source/neobeat/shared/Loudness.h), and writes the table Preset Design levels them with:
//
//   g++ -std=c++17 -O2 -I . tools/stock_loudness.cpp -o stock_loudness && ./stock_loudness > Source/engine/StockLoudness.h
//   ./stock_loudness hit > tools/forge/hit-loudness.txt       the forge's sounds by their loudest 100 ms instead: how hard a hit
//                                                             lands, which is what a kit is balanced by (tools/make_kits.py)
#include "Source/engine/Engine.h"
#include "Source/neobeat/shared/Loudness.h"
#include <cstdio>
#include <memory>

// the loudest `window` seconds of a sound, K-weighted
static double loudest (const nb::Rendered& r, double sr, double window)
{
    nbk::Biquad sh, hp; nbk::kWeighting (sr, sh, hp); const size_t n = r.l.size(); std::vector<double> e (n + 1, 0.0);
    for (const auto* x : { &r.l, &r.r })
    {
        double s1 = 0, s2 = 0, h1 = 0, h2 = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double v = (*x)[i], y = sh.b0 * v + s1; s1 = sh.b1 * v - sh.a1 * y + s2; s2 = sh.b2 * v - sh.a2 * y;
            const double z = hp.b0 * y + h1; h1 = hp.b1 * y - hp.a1 * z + h2; h2 = hp.b2 * y - hp.a2 * z; e[i + 1] += z * z;
        }
    }
    for (size_t i = 1; i <= n; ++i) e[i] += e[i - 1];
    const size_t w = std::min (n, (size_t) (window * sr)); double best = 1.0e-12;
    for (size_t t = 0; t + w <= n; t += 48) best = std::max (best, (e[t + w] - e[t]) / (double) w);
    return -0.691 + 10.0 * std::log10 (best);
}

int main (int argc, char**)
{
    auto e = std::make_unique<nb::Engine>();
    e->prepare (48000.0f);
    if (argc > 1)
    {
        for (size_t i = (size_t) e->lib().firstForge; i < e->lib().sounds.size(); ++i)
        {
            nb::PadSettings ps; ps.sound = (int) i; if (e->lib().sounds[i].hasRoom) ps.space = -1.0f;
            nb::Rendered r; e->renderHit (ps, 1.0f, 4.0f, r); std::printf ("%s %.1f\n", e->lib().sounds[i].id.c_str(), loudest (r, 48000.0, 0.1));
        }
        return 0;
    }
    std::printf ("// Written by tools/stock_loudness.cpp: how loud each of NeoBeat's own sounds is at full velocity and a lane\n"
                 "// level of 0 dB (BS.1770, the loudest 400 ms). Preset Design sets them level with a folder's sounds by it.\n"
                 "#pragma once\n\n#include <string>\n#include <utility>\n#include <vector>\n\nnamespace nb\n{\n"
                 "inline const std::vector<std::pair<std::string, float>>& stockLoudness()\n{\n    static const std::vector<std::pair<std::string, float>> t {\n");
    const auto& lib = e->lib();
    for (size_t i = 0; i < lib.sounds.size(); ++i)
    {
        nb::PadSettings ps; ps.sound = (int) i; if (lib.sounds[i].hasRoom) ps.space = -1.0f;      // with the room it was made in, as a lane plays it
        nb::Rendered r; e->renderHit (ps, 1.0f, 4.0f, r);
        const auto lv = nbk::measureLevel (r.l, r.r, 48000.0);
        std::printf ("        { \"%s\", %.1ff },\n", lib.sounds[i].id.c_str(), (double) lv.lufs);
    }
    std::printf ("    };\n    return t;\n}\n// what a sound not in the table is taken for\nconstexpr float kStockLoudness = -15.0f;\ninline float loudnessOfStock (const std::string& id)\n{\n    for (const auto& s : stockLoudness()) if (s.first == id) return s.second;\n    return kStockLoudness;\n}\n} // namespace nb\n");
}
