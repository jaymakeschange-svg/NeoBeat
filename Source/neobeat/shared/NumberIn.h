// Shared by NeoBeat, Batchcut and MidiJaQ - a number from a saved project, a preset or a .NJQ file. A damaged file can say
// "nan" or "inf", and a limit lets a nan straight through (every comparison with it is false): one such number, and every
// sound after it is gone until the project is opened again. So whatever is not a number is taken as if it were not there.
#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

namespace nsr
{
inline double numberIn (const juce::XmlElement& e, juce::StringRef name, double otherwise = 0.0)
{
    const double v = e.getDoubleAttribute (name, otherwise);
    return std::isfinite (v) ? v : otherwise;
}
// one number of a list ("0.5 0.2 0.9"), kept between its limits
inline float numberOf (const juce::String& word, float least, float most, float otherwise = 0.0f)
{
    const float v = word.getFloatValue();
    return std::isfinite (v) ? juce::jlimit (least, most, v) : juce::jlimit (least, most, otherwise);
}
// The host's parameters as a state holds them, before they are handed over: one whose value is not a number loses it, and
// takes its default instead.
inline void dropLostNumbers (juce::XmlElement& parameters)
{
    for (auto* p : parameters.getChildIterator()) if (p->hasAttribute ("value") && ! std::isfinite (p->getDoubleAttribute ("value"))) p->removeAttribute ("value");
}
} // namespace nsr
