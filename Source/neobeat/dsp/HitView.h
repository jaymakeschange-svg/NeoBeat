// NeoBeat — a hit as the effects that play it again see it: its samples, as far as they are known.
#pragma once

#include <algorithm>

namespace nb
{
struct HitView
{
    const float* l = nullptr; const float* r = nullptr;      // the same pointer twice: a mono sound
    int len = 0;
    bool final = false;                                      // len is the whole hit; otherwise it is still coming in
};

// Between four samples (a cubic through them): x[0] is the one before.
inline float cubic4 (float y0, float y1, float y2, float y3, float f) noexcept
{
    return ((((0.5f * (y3 - y0) + 1.5f * (y1 - y2)) * f + (y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3)) * f + 0.5f * (y2 - y0)) * f + y1);
}
// The sound at pos (in samples); silence outside it.
inline float cubicAt (const float* x, int n, double pos) noexcept
{
    if (x == nullptr || pos < 0.0 || pos >= n - 1) return 0.0f;
    const int i = (int) pos; const float f = (float) (pos - i);
    if (i >= 1 && i + 2 < n) return cubic4 (x[i - 1], x[i], x[i + 1], x[i + 2], f);
    auto at = [&] (int k) { return x[std::min (n - 1, std::max (0, k))]; };
    return cubic4 (at (i - 1), at (i), at (i + 1), at (i + 2), f);
}
} // namespace nb
