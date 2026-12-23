// NeoBeat — which of the ready-made things this copy of it comes with.
//
// NeoBeat has them all. The tester's edition (cmake -DNEOBEAT_TESTER=ON) has one kit of the sixteen cleanest sounds and five
// patterns of every genre, and no other preset: "the rest will come from the testers own sounds" (the user, 23 December 2026).
//
// A sound, a kit and a pattern keep the number they have in NeoBeat's own lists, so a set or a preset made with the one opens in
// the other as it was saved. What an edition doesn't have is left out of its menus, and most of it out of the program too
// (TesterData.h). A lane that asks for a sound that isn't here is silent, says so by its name, and keeps the sound's number.
//
// Preset Design isn't in it either ("Take preset design out of the mac version", the same day): no tile on the start screen, and
// its room is never made. What Preset Design made in NeoBeat opens here like any other preset.
#pragma once

#include "../neobeat/engine/PatternBank.h"
#include <algorithm>
#include <string>
#include <vector>

#ifndef NEOBEAT_TESTER
 #define NEOBEAT_TESTER 0
#endif

namespace nb
{
constexpr bool kTester = NEOBEAT_TESTER != 0;
constexpr bool kPresetDesign = ! kTester;
constexpr const char* kNotHere = "Not in this edition";
constexpr const char* kVersion = "3.1.2";

// The patterns that are here, by their numbers in the whole list.
inline const std::vector<int>& patternsHere()
{
    static const std::vector<int> list = []
    {
        std::vector<int> l;
        if (kTester)
            l = { 0, 1, 3, 5, 6,                 // Swingbeat: Swingbeat Classic, Pocket Talk, Block Party Step, Corner Store, Fade Line
                  10, 11, 12, 15, 18,            // Triplet Roll: Roll Call, Hat Waterfall, Snare Stutter, Kick Triplets, Tom Tumble
                  20, 21, 23, 26, 27,            // Go-Go Bounce: Go-Go Pocket, Cowbell Strut, Chuck Bounce, Junkyard Percussion, Bell Pattern Bounce
                  30, 32, 34, 36, 39,            // Hard Swing: Steel Toe, Horn Section, Rivet Gun, Iron Lung, Full Weight
                  40, 42, 45, 47, 49,            // Metal Silk: Chrome Slow Jam, Bell Tower Swing, Mercury Drops, Glass Elevator, City Lights Out
                  128, 130, 131, 134, 135,       // House: Chicago Jack, Warehouse Stab, Garage Shuffle, Pearl Basement, Swing House
                  136, 137, 139, 140, 143,       // Techno: Motor Grid, Belleville Steel, Clank Polymeter, Minimal Rubber, Swing Techno
                  144, 146, 151, 154, 155,       // Breakbeat: Night Drive Break, Subway Chopper, Half Step Shadow, Concrete Stairwell, Night Runner
                  160, 161, 162, 163, 165 };     // Flux: Ticking Room, March Of Relays, Glass Corridor, Loose Wires, Swarm In The Vent
        else
            for (int i = 0; i < numPatterns(); ++i) l.push_back (i);
        return l;
    }();
    return list;
}
// where a pattern stands among them (-1: it isn't here)
inline int patternPlace (int number)
{
    const auto& l = patternsHere(); const auto it = std::lower_bound (l.begin(), l.end(), number);
    return it != l.end() && *it == number ? (int) (it - l.begin()) : -1;
}
// the next one (by 1) or the one before (by -1), round and round; for a pattern that isn't here, its nearest neighbour
inline int patternBeside (int number, int by)
{
    const auto& l = patternsHere(); const int n = (int) l.size();
    int at = (int) (std::lower_bound (l.begin(), l.end(), number) - l.begin());
    if (patternPlace (number) >= 0) at += by; else if (by < 0) --at;
    return l[(size_t) (((at % n) + n) % n)];
}
// its name as the menus write it: with its number in NeoBeat, where all of them are there to count
inline std::string patternLabel (int number)
{
    const auto name = patternPreset (number).name; if (kTester) return name;
    auto n = std::to_string (number + 1); while (n.size() < 3) n = "0" + n;
    return n + "  " + name;
}
} // namespace nb
