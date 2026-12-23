// NeoBeat — the FFT of everything that runs live: complex, in place, any power of two from 16 up (the live effects take
// 2048, LiveFft). Four at a time (radix 4, without a sorting pass), so it takes a quarter of the time the plain one did.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define NB_FOUR 1
#elif defined(__aarch64__)
 #include "FourNeon.h"
 #define NB_FOUR 1
#endif

namespace nb
{
#if defined(NB_FOUR) && defined(__aarch64__)
using namespace neon;
#endif
template <int Points>
struct QuickFft
{
    static constexpr int kN = Points;
    struct Tables
    {
        std::array<float, 2 * kN + 8> w {};    // the turns of every pass, one pass after the other: once, twice and three times (real, imaginary)
        std::array<float, kN> win {};          // the window the frames are cut with
        Tables()
        {
            size_t o = 0;
            for (int n = kN; n > 2; n /= 4)
                for (int p = 0; p < n / 4; ++p)
                    for (int k = 1; k <= 3; ++k) { const double a = -6.283185307179586 * k * p / n; w[o++] = (float) std::cos (a); w[o++] = (float) std::sin (a); }
            for (int i = 0; i < kN; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / kN));
        }
    };
    static const Tables& tables() { static const Tables t; return t; }

    // in place; inverse scales by 1/N
    static void run (float* re, float* im, bool inverse) noexcept
    {
        if (inverse) std::swap (re, im);                    // the inverse is the same with the two parts exchanged
        alignas (16) float wr[kN], wi[kN];
        float* xr = re; float* xi = im; float* yr = wr; float* yi = wi;
        const float* w = tables().w.data();
        int s = 1, n = kN;                                  // how many transforms run side by side by now, and how long they still are
        for (; n > 2; n /= 4, s *= 4)
        {
            const int m = n / 4;
            if (s == 1) { first (xr, xi, yr, yi, w); w += 6 * m; }
            else for (int p = 0; p < m; ++p, w += 6) four (xr + s * p, xi + s * p, s * m, yr + 4 * s * p, yi + 4 * s * p, s, w);
            std::swap (xr, yr); std::swap (xi, yi);
        }
        const float k = inverse ? 1.0f / kN : 1.0f;
        if (n == 2)                                         // 2048 is 2 x 4 x 4 x 4 x 4 x 4: one pass of two is left (1024 is all fours)
        {
            const int h = kN / 2;
            for (int q = 0; q < h; ++q)
            {
                const float a = xr[q], b = xr[q + h], c = xi[q], d = xi[q + h];
                yr[q] = k * (a + b); yr[q + h] = k * (a - b); yi[q] = k * (c + d); yi[q + h] = k * (c - d);
            }
            xr = yr; xi = yi;
        }
        else if (inverse) for (int q = 0; q < kN; ++q) { xr[q] *= k; xi[q] *= k; }
        if (xr != re) { std::copy_n (xr, kN, re); std::copy_n (xi, kN, im); }
    }

private:
   #ifdef NB_FOUR
    struct C4 { __m128 r, i; };
    static C4 turned (__m128 r, __m128 i, __m128 wr, __m128 wi) noexcept { return { _mm_sub_ps (_mm_mul_ps (r, wr), _mm_mul_ps (i, wi)), _mm_add_ps (_mm_mul_ps (r, wi), _mm_mul_ps (i, wr)) }; }
    struct Out { __m128 r0, i0; C4 one, two, three; };
    static Out cross (const float* xr, const float* xi, int apart, const __m128* w) noexcept
    {
        const __m128 ar = _mm_loadu_ps (xr), ai = _mm_loadu_ps (xi), br = _mm_loadu_ps (xr + apart), bi = _mm_loadu_ps (xi + apart);
        const __m128 cr = _mm_loadu_ps (xr + 2 * apart), ci = _mm_loadu_ps (xi + 2 * apart), dr = _mm_loadu_ps (xr + 3 * apart), di = _mm_loadu_ps (xi + 3 * apart);
        const __m128 pr = _mm_add_ps (ar, cr), pi = _mm_add_ps (ai, ci), mr = _mm_sub_ps (ar, cr), mi = _mm_sub_ps (ai, ci);
        const __m128 qr = _mm_add_ps (br, dr), qi = _mm_add_ps (bi, di), jr = _mm_sub_ps (di, bi), ji = _mm_sub_ps (br, dr);
        return { _mm_add_ps (pr, qr), _mm_add_ps (pi, qi), turned (_mm_sub_ps (mr, jr), _mm_sub_ps (mi, ji), w[0], w[1]), turned (_mm_sub_ps (pr, qr), _mm_sub_ps (pi, qi), w[2], w[3]),
                 turned (_mm_add_ps (mr, jr), _mm_add_ps (mi, ji), w[4], w[5]) };
    }
    static void first (const float* xr, const float* xi, float* yr, float* yi, const float* w) noexcept
    {
        constexpr int m = kN / 4;
        for (int p = 0; p < m; p += 4, w += 24)
        {
            __m128 t[6]; for (int k = 0; k < 6; ++k) t[k] = _mm_setr_ps (w[k], w[k + 6], w[k + 12], w[k + 18]);
            Out o = cross (xr + p, xi + p, m, t);
            _MM_TRANSPOSE4_PS (o.r0, o.one.r, o.two.r, o.three.r); _MM_TRANSPOSE4_PS (o.i0, o.one.i, o.two.i, o.three.i);
            float* r = yr + 4 * p; float* i = yi + 4 * p;
            _mm_storeu_ps (r, o.r0); _mm_storeu_ps (r + 4, o.one.r); _mm_storeu_ps (r + 8, o.two.r); _mm_storeu_ps (r + 12, o.three.r);
            _mm_storeu_ps (i, o.i0); _mm_storeu_ps (i + 4, o.one.i); _mm_storeu_ps (i + 8, o.two.i); _mm_storeu_ps (i + 12, o.three.i);
        }
    }
    static void four (const float* xr, const float* xi, int apart, float* yr, float* yi, int s, const float* w) noexcept
    {
        __m128 t[6]; for (int k = 0; k < 6; ++k) t[k] = _mm_set1_ps (w[k]);
        for (int q = 0; q < s; q += 4)
        {
            const Out o = cross (xr + q, xi + q, apart, t);
            _mm_storeu_ps (yr + q, o.r0); _mm_storeu_ps (yi + q, o.i0); _mm_storeu_ps (yr + s + q, o.one.r); _mm_storeu_ps (yi + s + q, o.one.i);
            _mm_storeu_ps (yr + 2 * s + q, o.two.r); _mm_storeu_ps (yi + 2 * s + q, o.two.i); _mm_storeu_ps (yr + 3 * s + q, o.three.r); _mm_storeu_ps (yi + 3 * s + q, o.three.i);
        }
    }
   #else
    static void first (const float* xr, const float* xi, float* yr, float* yi, const float* w) noexcept
    { for (int p = 0; p < kN / 4; ++p, w += 6) four (xr + p, xi + p, kN / 4, yr + 4 * p, yi + 4 * p, 1, w); }
    static void four (const float* xr, const float* xi, int apart, float* yr, float* yi, int s, const float* w) noexcept
    {
        for (int q = 0; q < s; ++q)
        {
            const float ar = xr[q], ai = xi[q], br = xr[apart + q], bi = xi[apart + q], cr = xr[2 * apart + q], ci = xi[2 * apart + q], dr = xr[3 * apart + q], di = xi[3 * apart + q];
            const float pr = ar + cr, pi = ai + ci, mr = ar - cr, mi = ai - ci, qr = br + dr, qi = bi + di, jr = di - bi, ji = br - dr;
            yr[q] = pr + qr; yi[q] = pi + qi;
            auto turn = [&] (int k, float r, float i) { yr[k * s + q] = r * w[2 * k - 2] - i * w[2 * k - 1]; yi[k * s + q] = r * w[2 * k - 1] + i * w[2 * k - 2]; };
            turn (1, mr - jr, mi - ji); turn (2, pr - qr, pi - qi); turn (3, mr + jr, mi + ji);
        }
    }
   #endif
};
using LiveFft = QuickFft<2048>;
} // namespace nb
