// NeoBeat — the patterns Preset Design needed and the bank did not have (step 9): 16 breakbeats for Jungle,
// 160-175 BPM, and Flux's worlds, three of order and three of chaos. All original. Written like Presets.h: one
// character per 16th, a line that is shorter than the pattern goes round.
//
// The breakbeats keep a break's habits without being one: the kick answers itself early in the bar and again just
// after the middle, the snare holds beats 2 and 4 until it does not, and the quiet snares between them carry the
// roll of it.
//
// Flux is after a rigid world and a chaotic one that take turns. Both run seven bars, because that is where their
// two clocks meet: the kick, snare and hats count four beats, the accents count seven (28 sixteenths, four times).
#pragma once

#include "Presets.h"

namespace nb
{
namespace presetdata
{
// clang-format off
inline const std::vector<Def>& breakDefs()
{
    static const std::vector<Def> d = {
    { "Night Drive Break", "Breakbeat", 168, 0.52f, {
        { K,  "x.x.......x.x...|x.x.....x.x.....", 0 },
        { S,  "....X..o.o..X..o|....X..o.o..X.o.", 3 },
        { CH, "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.x.xx", -2 },
        { OH, "................|..............x.", 0 } } },
    { "Rooftop Pressure", "Breakbeat", 172, 0.50f, {
        { K,  "x.....x...x.....|..x...x...x..x..", 0 },
        { S,  "....X..o....X..o|.o..X..o.o....X.", 2 },
        { H3, "x.xxx.xxx.xxx.xx", 0 },
        { RM, "...o......o.....|...o......o..o..", 0 } } },
    { "Subway Chopper", "Breakbeat", 165, 0.54f, {
        { K,  "x.x...x.....x...|x.x...x...x.....", 0 },
        { S,  "....X.......X.o.|....X..X....X.oo", 3 },
        { S2, "..........o.....|..o.............", 3 },
        { CH, "xoxoxoxoxoxoxoxo", -2 },
        { OH, "......x.........|......x.......x.", 0 } } },
    { "Loose Bolt Roll", "Breakbeat", 170, 0.51f, {
        { K,  "x.........xx....|x..x......x.....", 0 },
        { S,  "....X..o.o..X...|....X..o.oX...2.", 2 },
        { CH, "x.x.x.x.x.x.x.x.", -2 },
        { H3, "..g...g...g...g.", 0 },
        { JK, ".......x........|...........x....", 0 } } },
    { "Tower Block Three", "Breakbeat", 160, 0.56f, {
        { K,  "x..x......x..x..|x..x......x...x.", 0 },
        { S,  "....X..o....X...|....X..o.o..X..o", 4 },
        { RM, "x.....x.....x...|..x.....x.....x.", 0 },
        { CH, "..x...x...x...x.", 0 } } },
    { "Warehouse Rinse", "Breakbeat", 174, 0.50f, {
        { K,  "x.x.......x.....|x.x.......x..x..", 0 },
        { S,  "....X..X.o..X...|....X..X.o....X.", 2 },
        { CH, "xgxgxgxgxgxgxgxg", -2 },
        { OH, "x...............|........x.......", 0 } } },
    { "Steppers Relay", "Breakbeat", 168, 0.52f, {
        { K,  "x.....x.x.......|x.....x.x..x....", 0 },
        { S,  "....X.......X...|....X.......X..o", 3 },
        { CH, "x.xxx.xxx.xxx.xx", -2 },
        { TH, "..........x..x..|..........x..x.x", 0 } } },
    { "Half Step Shadow", "Breakbeat", 170, 0.53f, {
        { K,  "x.....x...x.....|x..x......x..x..", 0 },
        { S,  "........X.......|........X.....o.", 4 },
        { S2, "....o......o....|....o.....o.....", 4 },
        { CH, "x.o.x.o.x.o.x.o.|x.o.x.o.x.o.x.2.", -2 },
        { BL, "..............x.|................", 0 } } },
    { "Tape Cut Tango", "Breakbeat", 166, 0.55f, {
        { K,  "x..x..x...x.....|x..x......x.x...", 0 },
        { S,  "....X.....o.X..X|....X..o....X..X", 3 },
        { CH, "x.x.x.x.x.x.x.x.", -2 },
        { JK, "......o...o.....|..o.....o.......", 0 } } },
    { "Snare Rush Hour", "Breakbeat", 172, 0.50f, {
        { K,  "x.x.......x.....|x.x.......x.....", 0 },
        { S,  "....X..o.o..X...|....X..o.o..3.4.", 2 },
        { CH, "x.x.x.x.x.x.x.x.|x.x.x.x.x.......", -2 },
        { RM, "..............o.|................", 0 } } },
    { "Concrete Stairwell", "Breakbeat", 164, 0.57f, {
        { K,  "x.....x...xx....|x.....x...x...x.", 0 },
        { S,  "....X.o.....X.o.|....X.o.o...X...", 4 },
        { RM, "..x..x..x..x..x.|..x..x..x..x.x.x", 0 },
        { H3, "gogogogogogogogo", 0 } } },
    { "Night Runner", "Breakbeat", 175, 0.50f, {
        { K,  "x.........x.....|x.........x..x..", 0 },
        { S,  "....X.......X...|....X.......X...", 2 },
        { S2, ".......g.g.....g|.......g.g.o...g", 2 },
        { CH, "xoxxxoxxxoxxxoxx", -2 },
        { OH, "..............x.|................", 0 } } },
    { "Broken Escalator", "Breakbeat", 162, 0.60f, {
        { K,  "x.x..x....x..x..|x.x..x....x.....", 0 },
        { S,  "....X..o.o..X...|....X..o.oX...2.", 4 },
        { CL, "...x.......x....|...x.......x..x.", 0 },
        { CH, "x.xox.xox.xox.xo", -2 } } },
    { "Double Take", "Breakbeat", 169, 0.52f, {
        { K,  "x.....x...x.....|x.....x...x..x..", 0 },
        { S,  "....X..X....X..X|....X..X..o.X...", 3 },
        { CH, "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.t.x.", -2 },
        { TH, "..........x.....|............x.x.", 0 } } },
    { "Basement Flight", "Breakbeat", 171, 0.51f, {
        { K,  "x..x......x.....|..x...x...x.....", 0 },
        { S,  ".o..X..o.o..X..o|.o..X..o.o....X.", 3 },
        { H3, "x.x.x.x.x.x.x.x.", 0 },
        { CH, "..x...x...x...x.", 0 } } },
    { "Fog On The Flyover", "Breakbeat", 160, 0.58f, {
        { K,  "x.........x.....|x.....x...x.....", 0 },
        { S,  "....X.......X...|....X....o..X...", 4 },
        { CH, "x.xgx.xgx.xgx.xg", -2 },
        { OH, "......x.........|..............x.", 0 },
        { BL, "x...............|........x.......", 0 },
        { DR, "................|....o...........", 0 } } },
    };
    return d;
}

// Flux: the kick, snare and hats in bars of 16 steps, the accents in turns of 28 (seven beats); 112 steps in all.
inline const std::vector<Def>& fluxDefs()
{
    static const std::vector<Def> d = {
    { "Order: Ticking Room", "Flux", 104, 0.50f, {
        { K,  "x.....x.........", 0 },
        { S,  "....X.......X...", 0 },
        { CH, "x.x.x.x.x.x.x.x.", 0 },
        { CL, "X.......X.......X...........", 0 },
        { RM, "....x.......x.......x..x....", 0 } } },
    { "Order: March Of Relays", "Flux", 96, 0.50f, {
        { K,  "x...x...x...x...", 0 },
        { S2, "............X...", 0 },
        { H3, "x.xxx.xxx.xxx.xx", 0 },
        { CL, "X.....X.....X.....X.....X...", 0 },
        { BL, "x...........................", 0 } } },
    { "Order: Glass Corridor", "Flux", 112, 0.50f, {
        { K,  "x.....x...x.....", 0 },
        { S,  "....X.......X...", 0 },
        { CH, "xgxgxgxgxgxgxgxg", 0 },
        { RM, "X..X..X..X..X..X..X..X..X...", 0 },
        { HN, "x.............x.............", 0 } } },
    { "Chaos: Loose Wires", "Flux", 104, 0.56f, {
        { K,  "x..x.......x..x.|..x..x....x.....", 0 },
        { S,  "....X..o...X...o|.o....X...o.X...", 0 },
        { JK, "x.xx...x..r...x.x...4...x..x", 0 },
        { DR, "......x...........x.........", 0 },
        { FX, "............x...............|............................", 0 } } },
    { "Chaos: Falling Shelves", "Flux", 96, 0.58f, {
        { K,  "x.x....x..x.....|x....x....x..x..", 0 },
        { S2, "....X....x..X...|...X....o...X.r.", 0 },
        { CL, "..x..x.x....x..3....x..x....", 0 },
        { TH, "x.........x..x........x...x.", 0 },
        { ST, "........x..............x....", 0 } } },
    { "Chaos: Swarm In The Vent", "Flux", 112, 0.54f, {
        { K,  "x......x..x...x.|x..x......x.....", 0 },
        { S,  "....X.......X..X|....X..X......X.", 0 },
        { H3, "x.2.x..x3.x.x..2x.x.4.x..x.x", 0 },
        { JK, "...x......x....x......x..x..", 0 },
        { BL, "x..........x................", 0 } } },
    };
    return d;
}
// clang-format on

// How long each of these is: the breakbeats two bars like every other pattern, Flux seven.
constexpr int kFluxSteps = 112;
} // namespace presetdata

inline const std::vector<Preset>& breakPresets()
{
    static const std::vector<Preset> list = presetdata::build (presetdata::breakDefs());
    return list;
}
inline const std::vector<Preset>& fluxPresets()
{
    static const std::vector<Preset> list = presetdata::build (presetdata::fluxDefs(), presetdata::kFluxSteps);
    return list;
}
} // namespace nb
