// Measures how loud each of NeoBeat's own sounds is at full velocity and a lane level of 0 dB, the way a sample is
// measured (Source/neobeat/shared/Loudness.h), and writes the table Preset Design levels them with:
//
//   g++ -std=c++17 -O2 -I . tools/stock_loudness.cpp -o stock_loudness && ./stock_loudness > Source/engine/StockLoudness.h
#include "Source/engine/Engine.h"
#include "Source/neobeat/shared/Loudness.h"
#include <cstdio>
#include <memory>

int main()
{
    auto e = std::make_unique<nb::Engine>();
    e->prepare (48000.0f);
    std::printf ("// Written by tools/stock_loudness.cpp: how loud each of NeoBeat's own sounds is at full velocity and a lane\n"
                 "// level of 0 dB (BS.1770, the loudest 400 ms). Preset Design sets them level with a folder's sounds by it.\n"
                 "#pragma once\n\n#include <string>\n#include <utility>\n#include <vector>\n\nnamespace nb\n{\n"
                 "inline const std::vector<std::pair<std::string, float>>& stockLoudness()\n{\n    static const std::vector<std::pair<std::string, float>> t {\n");
    const auto& lib = e->lib();
    for (size_t i = 0; i < lib.sounds.size(); ++i)
    {
        nb::PadSettings ps; ps.sound = (int) i;
        nb::Rendered r; e->renderHit (ps, 1.0f, 4.0f, r);
        const auto lv = nbk::measureLevel (r.l, r.r, 48000.0);
        std::printf ("        { \"%s\", %.1ff },\n", lib.sounds[i].id.c_str(), (double) lv.lufs);
    }
    std::printf ("    };\n    return t;\n}\n// what a sound not in the table is taken for\nconstexpr float kStockLoudness = -15.0f;\ninline float loudnessOfStock (const std::string& id)\n{\n    for (const auto& s : stockLoudness()) if (s.first == id) return s.second;\n    return kStockLoudness;\n}\n} // namespace nb\n");
}
