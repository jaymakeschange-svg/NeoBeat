// Shared by NeoBeat, Batchcut and MidiJaQ - the mouse wheel, and two fingers on a trackpad. A wheel sends one message for a notch.
// A trackpad sends dozens for one swipe, goes on sending them for a while after the fingers are gone and, on a Mac, where the page
// follows the fingers, sends them the other way round. A control that took each one for a notch would fly to its end at a touch.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace nsr
{
// How far up something is asked to go. What still rolls after the fingers have gone counts for nothing.
inline float wheelUp (const juce::MouseWheelDetails& w) noexcept { return w.isInertial ? 0.0f : w.isReversed ? -w.deltaY : w.deltaY; }

// The same in whole steps, for something that is counted: one for a notch, one for about a centimetre and a half of a swipe.
struct WheelSteps
{
    int operator() (const juce::MouseWheelDetails& w)
    {
        const float d = wheelUp (w); if (d == 0.0f) return 0;
       #if JUCE_MAC
        const bool notch = ! w.isSmooth;                                   // (a Mac's wheel says how fast it is turned, not how far)
       #else
        const bool notch = ! w.isSmooth && std::fabs (d) >= 0.15f;         // (a trackpad's messages are smaller than any notch)
       #endif
        if (notch) { left = 0.0f; return d > 0.0f ? 1 : -1; }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - last > 400 || (d > 0.0f) != (left > 0.0f)) left = 0.0f;       // another swipe, or the other way
        last = now; left += d;
        const int n = (int) (left / 0.15f); left -= 0.15f * (float) n; return n;
    }
private:
    float left = 0.0f; juce::uint32 last = 0;
};
} // namespace nsr
