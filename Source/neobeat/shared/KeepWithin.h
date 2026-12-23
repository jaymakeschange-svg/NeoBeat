// Shared by NeoBeat, Batchcut and MidiJaQ - a setting that comes from a file: kept to what its knob can do, and what is not a
// number at all becomes `otherwise`. (A plain limit lets a "nan" through: every comparison with it is false.)
#pragma once

namespace nsr
{
template <typename T> inline void keepWithin (T& x, double lo, double hi, double otherwise) noexcept
{
    const double v = (double) x; x = (T) (v >= lo && v <= hi ? v : v < lo ? lo : v > hi ? hi : otherwise);
}
} // namespace nsr
