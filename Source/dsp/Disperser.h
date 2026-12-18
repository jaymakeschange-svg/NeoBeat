// NeoBeat 3.0 - the disperser: a stack of identical second-order all-pass filters, as Kilohearts describes
// its Disperser. Every frequency comes out at the level it went in; only its delay changes, most around the
// chosen frequency, so a hit's attack is smeared or sharpened in time without an EQ's colour.
//
//   Amount     how many sections (0 to 32): more sections, more delay, a more pronounced effect
//   Frequency  where the delay is centred, 20 Hz to 20 kHz
//   Pinch      the sections' Q, 0.5 to 16: higher concentrates the delay around the frequency
//
// Off by default in the sound chain. The coefficients follow R. Bristow-Johnson's audio-EQ cookbook (the
// all-pass section); they are recalculated only when a control moves.
#pragma once

#include <array>
#include <cmath>

namespace nb
{
class Disperser
{
public:
    static constexpr int kMaxSections = 32;

    void prepare (double sampleRate) noexcept { sr = sampleRate; set (amount, frequency, pinch, true); reset(); }
    void reset() noexcept { for (auto& s : st) s = {}; }

    // amount 0..1, frequency in Hz, pinch 0..1 (mapped to Q 0.5..16 on a log scale)
    void set (float newAmount, float newFrequency, float newPinch, bool force = false) noexcept
    {
        if (! force && newAmount == amount && newFrequency == frequency && newPinch == pinch) return;
        amount = newAmount; frequency = newFrequency; pinch = newPinch;
        sections = (int) std::lround (std::fmin (1.0f, std::fmax (0.0f, amount)) * kMaxSections);
        const double f = std::fmin (std::fmax ((double) frequency, 20.0), 0.45 * sr);
        const double q = 0.5 * std::pow (32.0, (double) std::fmin (1.0f, std::fmax (0.0f, pinch)));
        constexpr double pi = 3.14159265358979323846;     // MSVC has no M_PI without _USE_MATH_DEFINES
        const double w = 2.0 * pi * f / sr, alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        b0 = (1.0 - alpha) / a0; b1 = -2.0 * std::cos (w) / a0;     // b2 = 1, a1 = b1, a2 = b0 (an all-pass)
    }

    int numSections() const noexcept { return sections; }

    void process (float* L, float* R, int n) noexcept
    {
        if (sections <= 0) return;
        for (int i = 0; i < n; ++i)
        {
            double l = L[i], r = R[i];
            for (int k = 0; k < sections; ++k)
            {
                auto& s = st[(size_t) k];
                // transposed direct form II: y = b0 x + z1; z1 = b1 x - a1 y + z2; z2 = x - b0 y
                const double yl = b0 * l + s.l1;
                s.l1 = b1 * l - b1 * yl + s.l2; s.l2 = l - b0 * yl; l = yl;
                const double yr = b0 * r + s.r1;
                s.r1 = b1 * r - b1 * yr + s.r2; s.r2 = r - b0 * yr; r = yr;
            }
            L[i] = (float) l; R[i] = (float) r;
        }
    }

private:
    struct State { double l1 = 0.0, l2 = 0.0, r1 = 0.0, r2 = 0.0; };
    std::array<State, kMaxSections> st {};
    double sr = 48000.0, b0 = 1.0, b1 = 0.0;
    float amount = 0.5f, frequency = 200.0f, pinch = 0.5f;
    int sections = 16;
};
} // namespace nb
