// NeoBeat — the few of Intel's four-numbers-at-once instructions that the FFT and the partials are written with, for an ARM chip: every
// Mac since the end of 2020. Each does here exactly what it does there, so that both kinds of Mac, and Windows, work out the same.
#pragma once

#include <arm_neon.h>

namespace nb
{
namespace neon
{
using __m128 = float32x4_t;
inline __m128 _mm_setzero_ps() noexcept { return vdupq_n_f32 (0.0f); }
inline __m128 _mm_set1_ps (float x) noexcept { return vdupq_n_f32 (x); }
inline __m128 _mm_setr_ps (float a, float b, float c, float d) noexcept { const float x[4] { a, b, c, d }; return vld1q_f32 (x); }
inline __m128 _mm_loadu_ps (const float* p) noexcept { return vld1q_f32 (p); }
inline __m128 _mm_load_ps (const float* p) noexcept { return vld1q_f32 (p); }
inline void _mm_storeu_ps (float* p, __m128 a) noexcept { vst1q_f32 (p, a); }
inline void _mm_store_ps (float* p, __m128 a) noexcept { vst1q_f32 (p, a); }
inline __m128 _mm_add_ps (__m128 a, __m128 b) noexcept { return vaddq_f32 (a, b); }
inline __m128 _mm_sub_ps (__m128 a, __m128 b) noexcept { return vsubq_f32 (a, b); }
inline __m128 _mm_mul_ps (__m128 a, __m128 b) noexcept { return vmulq_f32 (a, b); }
// four rows become four columns
inline void turnRows (__m128& a, __m128& b, __m128& c, __m128& d) noexcept
{
    const float32x4_t ab0 = vtrn1q_f32 (a, b), ab1 = vtrn2q_f32 (a, b), cd0 = vtrn1q_f32 (c, d), cd1 = vtrn2q_f32 (c, d);
    const float64x2_t p = vreinterpretq_f64_f32 (ab0), q = vreinterpretq_f64_f32 (ab1), r = vreinterpretq_f64_f32 (cd0), s = vreinterpretq_f64_f32 (cd1);
    a = vreinterpretq_f32_f64 (vtrn1q_f64 (p, r)); b = vreinterpretq_f32_f64 (vtrn1q_f64 (q, s)); c = vreinterpretq_f32_f64 (vtrn2q_f64 (p, r)); d = vreinterpretq_f32_f64 (vtrn2q_f64 (q, s));
}
} // namespace neon
} // namespace nb

#define _MM_TRANSPOSE4_PS(a, b, c, d) nb::neon::turnRows (a, b, c, d)
