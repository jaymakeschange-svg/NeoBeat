// Written by tools/stock_loudness.cpp: how loud each of NeoBeat's own sounds is at full velocity and a lane
// level of 0 dB (BS.1770, the loudest 400 ms). Preset Design sets them level with a folder's sounds by it.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace nb
{
inline const std::vector<std::pair<std::string, float>>& stockLoudness()
{
    static const std::vector<std::pair<std::string, float>> t {
        { "round5/R5_01_clank_coupled_metal", -17.7f },
        { "round5/R5_02_rubber_drumhead_kick", -18.9f },
        { "round5/R5_03_inner_tube_bonk", -16.7f },
        { "round5/R5_04_thud_rubber", -20.1f },
        { "round5/R5_05_junkyard_clank", -18.4f },
        { "round5/R5_06_liquid_metal_drop", -14.9f },
        { "round5/R5_07_impedance_swap", -16.1f },
        { "round5/R5_08_rubber_snare", -19.9f },
        { "round5/R5_09_metal_hat", -27.7f },
        { "round5/R5_10_metal_hat_open", -20.7f },
        { "r6/horn_bonk", -14.6f },
        { "r6/bell_clank", -15.5f },
        { "r6/drill_hat", -16.8f },
        { "r6/screech_snare", -17.3f },
        { "r6/bark_kick", -18.6f },
        { "r6/train_door", -19.0f },
        { "r6/brake_stab", -17.9f },
        { "r6/jet_riser", -12.5f },
        { "round4/A0_round3_core", -16.7f },
        { "round4/A1_buoyant_core", -20.6f },
        { "round4/A2_long_ring", -18.9f },
        { "round4/A3_tight", -19.9f },
        { "round4/A4_float", -17.6f },
        { "round4/A5_bounce", -17.9f },
        { "round4/A6_spring", -19.3f },
        { "round4/A7_big_room", -18.4f },
        { "round4/B1_core", -14.9f },
        { "round4/B2_snap", -16.0f },
        { "round4/B3_deep", -13.1f },
        { "round4/B4_liquid", -17.4f },
        { "round4/B5_pure", -17.1f },
        { "round4/B6_drop", -15.8f },
        { "round4/B7_bounce", -16.6f },
        { "round4/B8_stutter", -18.0f },
        { "round4/C1_core", -14.4f },
        { "round4/C2_short", -14.3f },
        { "round4/C3_bright", -14.5f },
        { "round4/C4_dark_bell", -12.9f },
        { "round4/C5_pure_metal", -11.8f },
        { "round4/C6_shimmer", -13.0f },
        { "round4/C7_gong", -14.0f },
        { "round4/C8_cluster_hit", -19.0f },
        { "lab/ih_knock", -19.4f },
        { "lab/ih_ding", -21.5f },
        { "ml/clank", -18.5f },
        { "ml/tube_clank", -17.6f },
        { "ml/hollow_pan", -19.3f },
        { "ml/tin_can", -19.4f },
        { "ml/pvc_pipe", -16.9f },
        { "ml/bucket", -20.8f },
        { "ml/basketball", -19.7f },
        { "ml/clank_higher", -17.9f },
        { "ml/clank_bigger", -17.6f },
        { "ml/clank_longer", -17.1f },
        { "ml/clank_warble", -18.0f },
        { "ml/clank_frozen", -18.3f },
        { "ml/clank_bloom", -17.8f },
        { "ml/clank_soft", -18.9f },
        { "ml/clank_buoyant", -18.2f },
        { "ml/clank_drop", -18.4f },
        { "ml/clank_elsewhere", -18.5f },
        { "ml/tin_can_warble", -19.0f },
        { "ml/tin_can_soft", -18.6f },
        { "ml/bucket_bloom", -20.0f },
        { "ml/basketball_soft", -19.8f },
        { "ml/hollow_pan_bigger", -19.1f },
        { "ml/tube_clank_higher", -18.2f },
        { "ml/pvc_pipe_buoyant", -18.0f },
        { "snap/full", -18.2f },
        { "snap/half", -17.8f },
        { "snap/short", -17.1f },
        { "snap/flick", -20.0f },
        { "snap/zip", -15.4f },
        { "snap/slow", -18.4f },
        { "snap/tight", -19.2f },
        { "snap/slack", -18.1f },
        { "snap/one", -17.7f },
        { "snap/squeal", -17.7f },
        { "snap/climb", -18.1f },
        { "snap/metal", -15.7f },
        { "snap/metal_flick", -15.5f },
        { "snap/held", -16.7f },
        { "snap/rub", -16.9f },
        { "snap/rub_zip", -14.2f },
    };
    return t;
}
// what a sound not in the table is taken for
constexpr float kStockLoudness = -15.0f;
inline float loudnessOfStock (const std::string& id)
{
    for (const auto& s : stockLoudness()) if (s.first == id) return s.second;
    return kStockLoudness;
}
} // namespace nb
