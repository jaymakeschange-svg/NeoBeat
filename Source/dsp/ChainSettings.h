// NeoBeat 3.0 - the sound chain's settings, as the chain view edits them and the project saves them
// (the chain itself: MasterChain.h).
#pragma once

#include <algorithm>

namespace nb
{
// What the chain view edits; saved with the project. 0..1 values are the Airwindows controls as they are; the
// transient designer reads -1..+1 like each lane's transient knob.
struct ChainSettings
{
    static constexpr int kColourModes = 8;     // Dark, Rock, Lush, Vibe, Halo, Punch, Steel, Tube
    int colourMode = 6;                        // Steel: his choice for the default, 18 Dec 2026 (step 2 opened on Dark)
    float colourAmount = 0.2f;                 // always on; how much of the coloured signal
    bool compOn = true;
    float compThreshold = 0.5f, compRatio = 0.2f, compSpeed = 0.19202020202020202f, compMakeup = 0.5f, compMix = 0.5f;
    bool transientOn = true;
    float transient = 0.5f;                    // -1 softens attacks, 0 leaves them, +1 lifts them (MasterChain::pointAmount)
    float transientSpeed = 0.5f;
    float transientCeilingDb = 6.0f;           // the most a transient may be lifted (Point itself has no ceiling)
    bool disperserOn = false;
    float disperserAmount = 0.5f, disperserFrequency = 200.0f, disperserPinch = 0.5f;
    float air = 0.5f, fire = 0.5f, stone = 0.5f, range = 0.5f;   // the mastering EQ: 0.5 is flat

    bool operator== (const ChainSettings& o) const noexcept
    {
        return colourMode == o.colourMode && colourAmount == o.colourAmount && compOn == o.compOn && compThreshold == o.compThreshold
            && compRatio == o.compRatio && compSpeed == o.compSpeed && compMakeup == o.compMakeup && compMix == o.compMix
            && transientOn == o.transientOn && transient == o.transient && transientSpeed == o.transientSpeed
            && transientCeilingDb == o.transientCeilingDb && disperserOn == o.disperserOn && disperserAmount == o.disperserAmount
            && disperserFrequency == o.disperserFrequency && disperserPinch == o.disperserPinch && air == o.air && fire == o.fire
            && stone == o.stone && range == o.range;
    }
    bool operator!= (const ChainSettings& o) const noexcept { return ! (*this == o); }
};

inline const char* colourModeName (int m)
{
    static const char* names[] = { "Dark", "Rock", "Lush", "Vibe", "Halo", "Punch", "Steel", "Tube" };
    return names[std::max (0, std::min (m, ChainSettings::kColourModes - 1))];
}

} // namespace nb
