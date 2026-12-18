// NeoBeat 3.0 - reading a sample between its own samples without dulling it: a band-limited windowed-sinc
// interpolator (fix N1, 18 Dec 2026). Linear interpolation, used before, takes about 2 dB off 8-16 kHz and
// 4 dB above 16 kHz from a 44.1 kHz sample played in a 48 kHz session; this one is flat to 18 kHz there
// (-0.4 dB at 19 kHz, -1.7 dB at 20 kHz; tools/test_chain.cpp measures it).
//
// 24 taps, Kaiser window (beta 7), 256 phases blended linearly. The cutoff is 0.97 of the sample's own
// Nyquist when the sample is read at or below its speed; read faster (a sample tuned up, or from a higher
// rate), the cutoff falls in step, from a set of tables a tenth apart, so the sound does not fold back into
// the audible band. A sample read at exactly its own speed from a whole position is returned as stored (the
// callers check for that and skip the filter).
//
// The tables are built once, on first use: Engine::prepare asks for them, so it never happens on the audio
// thread.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nb
{
class SincReader
{
public:
    static constexpr int kTaps = 24, kHalf = kTaps / 2, kPhases = 256, kTables = 16;

    static const SincReader& get() { static const SincReader r; return r; }

    // the table for reading at `step` source samples per output sample
    int tableFor (double step) const noexcept
    {
        const double want = cutoffs[0] / std::max (step, 1.0);
        for (int k = 0; k < kTables; ++k) if (cutoffs[(size_t) k] <= want + 1.0e-9) return k;
        return kTables - 1;
    }
    double cutoff (int table) const noexcept { return cutoffs[(size_t) std::max (0, std::min (table, kTables - 1))]; }

    // one channel at position pos (in source samples), with the table chosen for the read speed
    float read (const std::vector<float>& x, double pos, int table) const noexcept { return read (x.data(), (int64_t) x.size(), pos, table); }
    float read (const float* x, int64_t n, double pos, int table) const noexcept
    {
        const int64_t i = (int64_t) std::floor (pos);
        const double ph = (pos - (double) i) * kPhases;
        const int p0 = std::min ((int) ph, kPhases - 1);
        const float b = (float) (ph - p0);
        const float* t0 = coef.data() + ((size_t) table * (kPhases + 1) + (size_t) p0) * kTaps;
        const float* t1 = t0 + kTaps;
        const int64_t first = i - kHalf + 1;
        float acc = 0.0f;
        if (first >= 0 && first + kTaps <= n)          // the whole window inside the sample: no checks per tap
        {
            const float* s = x + first;
            for (int k = 0; k < kTaps; ++k) acc += s[k] * (t0[k] + b * (t1[k] - t0[k]));
            return acc;
        }
        for (int k = 0; k < kTaps; ++k)                  // near either end: what lies outside counts as silence
        {
            const int64_t j = first + k;
            if (j < 0 || j >= n) continue;
            acc += x[j] * (t0[k] + b * (t1[k] - t0[k]));
        }
        return acc;
    }

private:
    SincReader()
    {
        for (int t = 0; t < kTables; ++t) cutoffs[(size_t) t] = 0.97 * std::pow (0.9, t);
        // the window depends only on where each tap falls, so it is worked out once for every table
        std::vector<double> window ((size_t) (kPhases + 1) * kTaps);
        const double beta = 7.0, i0b = bessel0 (beta);
        for (int p = 0; p <= kPhases; ++p)
            for (int k = 0; k < kTaps; ++k)
            {
                const double x = distance (p, k), r = x / (kHalf + 0.5);
                window[(size_t) p * kTaps + (size_t) k] = std::fabs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
            }
        coef.assign ((size_t) kTables * (kPhases + 1) * kTaps, 0.0f);
        for (int t = 0; t < kTables; ++t)
            for (int p = 0; p <= kPhases; ++p)
            {
                const double fc = cutoffs[(size_t) t];
                std::array<double, kTaps> h {};
                double sum = 0.0;
                for (int k = 0; k < kTaps; ++k)
                {
                    const double x = distance (p, k);
                    constexpr double pi = 3.14159265358979323846;     // MSVC has no M_PI without _USE_MATH_DEFINES
                    const double s = std::fabs (x) < 1.0e-12 ? fc : std::sin (pi * fc * x) / (pi * x);
                    h[(size_t) k] = s * window[(size_t) p * kTaps + (size_t) k];
                    sum += h[(size_t) k];
                }
                for (int k = 0; k < kTaps; ++k)                                    // unity gain at DC for every phase
                    coef[((size_t) t * (kPhases + 1) + (size_t) p) * kTaps + (size_t) k] = (float) (h[(size_t) k] / sum);
            }
    }
    // how far tap k lies from the read point, at phase p
    static double distance (int p, int k) noexcept { return (double) (k - kHalf + 1) - (double) p / kPhases; }
    static double bessel0 (double x)
    {
        double s = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); s += term; }
        return s;
    }
    std::array<double, kTables> cutoffs {};
    std::vector<float> coef;   // [table][phase 0..kPhases][tap]
};
} // namespace nb
