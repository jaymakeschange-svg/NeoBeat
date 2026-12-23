// NeoBeat — kits. Every sound has a pad in one of them, and all keep the same
// pad roles, so any pattern plays on any kit:
//   1 kick  2 kick 2  3 snare  4 snare 2  5 closed hat  6 open hat  7 hat 3
//   8 rim/bonk  9 thud  10 clank  11 junk  12 drop  13 horn  14 stab  15 bell  16 fx
#pragma once

#include "Edition.h"
#include "Engine.h"
#include <cstdlib>
#include <string>
#include <vector>

namespace nb
{
struct KitPad
{
    const char* sound;
    float tune = 0.0f, decay = 1.0f, tone = 0.0f, drive = 0.0f, hollow = -1.0f /* -1: the sound's default */, evolve = 0.5f, pan = 0.0f, levelDb = 0.0f;
    int choke = 0;
};

struct Kit
{
    std::string name;
    std::array<KitPad, 16> pads;
};

// The four older kits come first: a saved set keeps its kit by its place in the list. A new preset starts with the first of the
// others, and the menus show those first.
constexpr int kFirstKit = 4;
constexpr int kCleanKit = 16;                                       // the one the tester's edition has (Edition.h)
constexpr int kStartKit = kTester ? kCleanKit : kFirstKit;

inline const std::vector<Kit>& kits()
{
    static const std::vector<Kit> k = {
        { "Rubber City", { {
            { "round5/R5_02_rubber_drumhead_kick" },
            { "r6/bark_kick" },
            { "round5/R5_08_rubber_snare", 0, 1, 0, 0, -1, 0.5f, 0.0f, 3.0f },
            { "r6/screech_snare", 0, 1, 0, 0, -1, 0.5f, 0.1f, 0.0f },
            { "round5/R5_09_metal_hat", 0, 1, 0, 0, -1, 0.5f, 0.15f, 4.0f, 1 },
            { "round5/R5_10_metal_hat_open", 0, 1, 0, 0, -1, 0.5f, 0.15f, 1.0f, 1 },
            { "r6/drill_hat", 0, 1, 0, 0, -1, 0.5f, -0.25f, -3.0f },
            { "round5/R5_03_inner_tube_bonk", 0, 1, 0, 0, -1, 0.5f, -0.2f, -3.0f },
            { "round5/R5_04_thud_rubber", 0, 1, 0, 0, -1, 0.5f, 0.0f, -2.0f },
            { "round5/R5_01_clank_coupled_metal", 0, 1, 0, 0, -1, 0.5f, 0.2f, -5.0f },
            { "round5/R5_05_junkyard_clank", 0, 1, 0, 0, -1, 0.5f, -0.3f, -6.0f },
            { "round5/R5_06_liquid_metal_drop", 0, 1, 0, 0, -1, 0.5f, 0.3f, -5.0f },
            { "r6/horn_bonk", 0, 1, 0, 0, -1, 0.5f, -0.1f, -5.0f },
            { "r6/brake_stab", 0, 1, 0, 0, -1, 0.5f, 0.1f, -6.0f },
            { "r6/bell_clank", 0, 1, 0, 0, -1, 0.5f, 0.25f, -7.0f },
            { "r6/train_door", 0, 1, 0, 0, -1, 0.5f, -0.25f, -5.0f } } } },
        { "Clank Yard", { {
            { "round5/R5_02_rubber_drumhead_kick" },
            { "round4/A0_round3_core" },
            { "round4/A3_tight", 0, 1, 0, 0, -1, 0.5f, 0.0f, 0.0f },
            { "round4/A5_bounce", 0, 1, 0, 0, -1, 0.5f, 0.1f, -1.0f },
            { "round4/C2_short", 0, 1, 0, 0, -1, 0.5f, 0.15f, -3.0f, 1 },
            { "round4/C3_bright", 0, 1, 0, 0, -1, 0.5f, 0.15f, -4.0f, 1 },
            { "round4/C8_cluster_hit", 0, 1, 0, 0, -1, 0.5f, -0.25f, -3.0f },
            { "lab/ih_knock", 0, 1, 0, 0, -1, 0.5f, -0.2f, -2.0f },
            { "round4/A4_float", 0, 1, 0, 0, -1, 0.5f, 0.0f, -2.0f },
            { "round4/A1_buoyant_core", 0, 1, 0, 0, -1, 0.5f, 0.2f, -3.0f },
            { "round4/A6_spring", 0, 1, 0, 0, -1, 0.5f, -0.3f, -3.0f },
            { "round4/A2_long_ring", 0, 1, 0, 0, -1, 0.5f, 0.3f, -4.0f },
            { "round4/A7_big_room", 0, 1, 0, 0, -1, 0.5f, -0.1f, -4.0f },
            { "round4/C1_core", 0, 1, 0, 0, -1, 0.5f, 0.1f, -5.0f },
            { "round4/C4_dark_bell", 0, 1, 0, 0, -1, 0.5f, 0.25f, -5.0f },
            { "round4/C7_gong", 0, 1, 0, 0, -1, 0.5f, -0.25f, -6.0f } } } },
        { "Latex Float", { {
            { "round5/R5_02_rubber_drumhead_kick" },
            { "round4/B3_deep", 0, 1, 0, 0, -1, 0.5f, 0.0f, -1.0f },
            { "round5/R5_08_rubber_snare", 0, 1, 0, 0, -1, 0.5f, 0.0f, 3.0f },
            { "round4/B2_snap", 0, 1, 0, 0, -1, 0.5f, 0.1f, -1.0f },
            { "round4/C5_pure_metal", 0, 1, 0, 0, -1, 0.5f, 0.15f, -4.0f, 1 },
            { "round4/C6_shimmer", 0, 1, 0, 0, -1, 0.5f, 0.15f, -5.0f, 1 },
            { "round4/B8_stutter", 0, 1, 0, 0, -1, 0.5f, -0.25f, -3.0f },
            { "lab/ih_ding", 0, 1, 0, 0, -1, 0.5f, -0.2f, -3.0f },
            { "round4/B6_drop", 0, 1, 0, 0, -1, 0.5f, 0.0f, -2.0f },
            { "round5/R5_07_impedance_swap", 0, 1, 0, 0, -1, 0.5f, 0.2f, -3.0f },
            { "round4/B1_core", 0, 1, 0, 0, -1, 0.5f, -0.3f, -3.0f },
            { "round4/B4_liquid", 0, 1, 0, 0, -1, 0.5f, 0.3f, -3.0f },
            { "round4/B5_pure", 0, 1, 0, 0, -1, 0.5f, -0.1f, -4.0f },
            { "round4/B7_bounce", 0, 1, 0, 0, -1, 0.5f, 0.1f, -4.0f },
            { "r6/bell_clank", 0, 1, 0, 0, -1, 0.5f, 0.25f, -6.0f },
            { "r6/jet_riser", 0, 1, 0, 0, -1, 0.5f, 0.0f, -6.0f } } } },
        // MaterialLab (by Marbelite): the learned impacts, same pad roles
        { "MaterialLab", { {
            { "ml/basketball", -5.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.0f },
            { "ml/hollow_pan_bigger", 0, 1, 0, 0, -1, 0.5f, 0.0f, -1.0f },
            { "ml/tin_can", 0, 1, 0, 0, -1, 0.5f, 0.0f, 0.0f },
            { "ml/bucket", 0, 1, 0, 0, -1, 0.5f, 0.05f, 0.0f },
            { "ml/clank_higher", 7.0f, 0.3f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "ml/clank", 7.0f, 0.8f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "ml/tube_clank_higher", 5.0f, 0.4f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.0f },
            { "ml/pvc_pipe", 0, 1, 0, 0, -1, 0.5f, -0.2f, -3.0f },
            { "ml/basketball_soft", 0, 1, 0, 0, -1, 0.5f, 0.0f, -2.0f },
            { "ml/clank", 0, 1, 0, 0, -1, 0.5f, 0.2f, -4.0f },
            { "ml/tube_clank", 0, 1, 0, 0, -1, 0.5f, -0.3f, -4.0f },
            { "ml/clank_drop", 0, 1, 0, 0, -1, 0.5f, 0.3f, -4.0f },
            { "ml/hollow_pan", 0, 1, 0, 0, -1, 0.5f, -0.1f, -4.0f },
            { "snap/short", 0, 1, 0, 0, -1, 0.5f, 0.1f, -4.0f },
            { "ml/clank_longer", 0, 1, 0, 0, -1, 0.5f, 0.25f, -6.0f },
            { "snap/full", 0, 1, 0, 0, -1, 0.5f, 0.0f, -4.0f } } } },
        // the kits of December 2026 (tools/make_kits.py)
        { "Karatejaq", { {
            { "forge/kick_deep", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_karatejaq", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_karatejaq_low", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -0.5f },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.0f, 1 },
            { "forge/hat_open", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.5f },
            { "forge/knock", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/deep_drum", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, -0.5f },
            { "forge/pipe", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -2.0f },
            { "forge/pipe_low", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -2.5f },
            { "forge/drop_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -3.5f },
            { "forge/horn", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.5f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.5f },
            { "forge/ding", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.5f },
            { "forge/train_door", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f } } } },
        { "Shutter", { {
            { "forge/kick_zap", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 4.5f },
            { "forge/kick_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/snare_shutter", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/snare_shutter_kachick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_closed", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "forge/hat_open", 0.0f, 0.7f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/snare_shutter_small", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.5f },
            { "forge/rim", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/thud", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/clank", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -2.0f },
            { "forge/clank_junk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.0f },
            { "forge/liquid_drop", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.5f },
            { "forge/horn", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.5f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/bell_glass", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.0f },
            { "forge/jet_riser", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.0f } } } },
        { "PVCBlock", { {
            { "forge/kick_pipe", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_pvcblock", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.5f },
            { "forge/snare_pvcblock_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.0f },
            { "forge/hat_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -4.5f, 1 },
            { "forge/hat_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.5f, 1 },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.5f },
            { "forge/block", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -3.5f },
            { "forge/bonk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.0f },
            { "forge/pipe", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -2.0f },
            { "forge/pipe_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/latex_chirp", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -3.0f },
            { "forge/block_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -4.5f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.5f },
            { "forge/bell_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.5f },
            { "forge/train_door", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f } } } },
        { "Iron Yard", { {
            { "forge/kick_iron", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_deep", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_iron", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_shutter_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_iron", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_closed", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.5f },
            { "forge/clank_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -3.5f },
            { "forge/deep_drum", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, -0.5f },
            { "forge/clank", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -2.0f },
            { "forge/anvil", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.0f },
            { "forge/clank_fall", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.0f },
            { "forge/clank_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.0f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/gong", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.0f },
            { "forge/metal_tail", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -4.0f } } } },
        { "Latex Room", { {
            { "forge/kick_latex", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/kick_soft", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/snare_latex", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.5f },
            { "forge/clap", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -4.5f, 1 },
            { "forge/hat_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.5f, 1 },
            { "forge/hat_shaker", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f },
            { "forge/bonk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -2.5f },
            { "forge/thud", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/latex", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -3.0f },
            { "forge/latex_deep", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/latex_bounce", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.5f },
            { "forge/latex_chirp", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -3.5f },
            { "forge/bubble", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -3.5f },
            { "forge/bell_glass", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.0f },
            { "forge/drop_rise", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.5f } } } },
        { "New Jack", { {
            { "forge/kick_deep", 0.0f, 0.8f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/clap_big", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.0f },
            { "forge/snare_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_closed", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "forge/hat_open", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_shaker", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f },
            { "forge/rim", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/deep_drum", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, -0.5f },
            { "forge/clank_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -4.0f },
            { "forge/pipe_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/drop_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -3.5f },
            { "forge/horn", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.5f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/ding", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.5f },
            { "forge/jet_riser", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.0f } } } },
        { "Night Drive", { {
            { "forge/kick_long", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_sub", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_round", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.5f },
            { "forge/clap", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_closed", 3.0f, 0.8f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "forge/hat_open", 3.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_shaker", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f },
            { "forge/rim", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/thud", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/clank_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -4.0f },
            { "forge/ding", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.0f },
            { "forge/bubble", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -2.5f },
            { "forge/liquid_drop", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.0f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.5f },
            { "forge/bell_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.5f },
            { "forge/tail_shimmer", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.0f } } } },
        { "Big Hall", { {
            { "forge/kick_room", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/kick_driven", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/snare_huge", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/clap_big", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -0.5f },
            { "forge/hat_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -7.0f, 1 },
            { "forge/hat_open", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -6.5f },
            { "forge/knock", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/deep_drum", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, -0.5f },
            { "forge/clank_bell", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -2.5f },
            { "forge/anvil", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.0f },
            { "forge/liquid_drop", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.5f },
            { "forge/horn", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.5f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/gong", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.0f },
            { "forge/train_door", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f } } } },
        { "Old Camera", { {
            { "forge/kick_soft", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 4.0f },
            { "forge/kick_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_shutter_old", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_shutter_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 1.0f },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.0f, 1 },
            { "forge/hat_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.5f, 1 },
            { "forge/hat_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.0f },
            { "forge/knock", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/thud", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/pipe_low", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -1.5f },
            { "forge/clank_low", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.5f },
            { "forge/drop_rise", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -5.0f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -6.0f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/bell_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.5f },
            { "forge/metal_tail", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -4.0f } } } },
        { "Rust", { {
            { "forge/kick_dirty", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_driven", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/snare_deep", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.5f },
            { "forge/snare_wire", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_iron", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_open", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.5f },
            { "forge/block_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -3.5f },
            { "forge/deep_drum", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, -0.5f },
            { "forge/clank_junk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -3.0f },
            { "forge/anvil", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -4.0f },
            { "forge/clank_fall", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.0f },
            { "forge/horn", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -5.5f },
            { "forge/brake_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.0f },
            { "forge/clank_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -5.0f },
            { "forge/train_door", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f } } } },
        { "Glass and Rubber", { {
            { "forge/kick_round", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 4.0f },
            { "forge/kick_latex", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.5f },
            { "forge/snare_whip", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/snare_shutter_bright", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 1.5f },
            { "forge/hat_closed", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "forge/hat_ring", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_shaker", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -7.0f },
            { "forge/bonk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -2.5f },
            { "forge/block", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.0f },
            { "forge/clank_rise", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -3.0f },
            { "forge/clank_bell", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/bubble", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -2.5f },
            { "forge/latex", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -4.5f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.5f },
            { "forge/bell_glass", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.0f },
            { "forge/tail_shimmer", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.0f } } } },
        { "Small Room", { {
            { "forge/kick_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/kick_round", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 3.0f },
            { "forge/snare_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/snare_breath", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.0f },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.0f, 1 },
            { "forge/hat_closed", 0.0f, 1.6f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -5.5f, 1 },
            { "forge/hat_dark", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.0f },
            { "forge/rim", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/bonk", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 1.0f },
            { "forge/clank_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -3.0f },
            { "forge/pipe_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/block", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -4.0f },
            { "forge/block_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -4.5f },
            { "forge/latex_chirp", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -4.0f },
            { "forge/ding", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.5f },
            { "forge/bubble", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -3.0f } } } },
        { "Clean Kit", { {
            { "forge/kick_round", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 4.0f },
            { "forge/kick_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.5f },
            { "forge/snare_wire", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 2.0f },
            { "forge/clap", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, 0.5f },
            { "forge/hat_closed", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.0f, 1 },
            { "forge/hat_open", 0.0f, 0.7f, 0.0f, 0.0f, -1, 0.5f, 0.15f, -6.5f, 1 },
            { "forge/hat_tick", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -5.5f },
            { "forge/rim", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.2f, -1.5f },
            { "forge/thud", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.0f, 0.5f },
            { "forge/clank_tight", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.2f, -3.0f },
            { "forge/pipe_short", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.3f, -3.5f },
            { "forge/drop_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.3f, -3.5f },
            { "forge/block_high", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.1f, -4.5f },
            { "forge/spring_stab", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.1f, -6.5f },
            { "forge/ding", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, 0.25f, -4.5f },
            { "forge/metal_tail", 0.0f, 1.0f, 0.0f, 0.0f, -1, 0.5f, -0.25f, -4.0f } } } },
        // (to here)
    };
    return k;
}

// For the command-line renderer: load a kit straight into the engine's pads.
inline void applyKit (Engine& e, const Kit& kit)
{
    for (int i = 0; i < 16; ++i)
    {
        const auto& kp = kit.pads[(size_t) i];
        auto& ps = e.pads[(size_t) i];
        ps = PadSettings();
        ps.sound = std::max (0, e.lib().find (kp.sound));
        ps.tune = kp.tune; ps.decay = kp.decay; ps.tone = kp.tone; ps.drive = kp.drive;
        ps.hollow = kp.hollow >= 0.0f ? kp.hollow : e.lib().sounds[(size_t) ps.sound].defaultHollow;
        ps.evolve = kp.evolve; ps.pan = kp.pan; ps.levelDb = kp.levelDb; ps.choke = kp.choke;
        if (e.lib().sounds[(size_t) ps.sound].hasRoom) ps.space = -1.0f;        // the room it was made in
        if (const char* c = std::getenv ("NB_CHAR")) ps.character = std::atoi (c) != 0;
    }
}
// the kits that are here, by their numbers in the whole list
inline const std::vector<int>& kitsHere()
{
    static const std::vector<int> list = [] { std::vector<int> l; if (kTester) l = { kCleanKit }; else for (int i = 0; i < (int) kits().size(); ++i) l.push_back (i); return l; }();
    return list;
}
} // namespace nb
