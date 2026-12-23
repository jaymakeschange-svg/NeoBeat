// NeoBeat — maths for the loops that run over a thousand values at a time: four at once where the machine can (SSE2 or NEON, so
// every PC and every Mac), the same formulas one after the other elsewhere. Good to about a millionth: far below anything heard.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define NB_SSE2 1
#elif defined(__aarch64__)
 #include <arm_neon.h>
#endif

namespace nb
{
// four numbers, handled as one. A comparison gives a mask: every bit of a lane set, or none.
struct F4
{
   #ifdef NB_SSE2
    __m128 v;
    F4() noexcept : v (_mm_setzero_ps()) {}
    F4 (__m128 x) noexcept : v (x) {}
    F4 (float x) noexcept : v (_mm_set1_ps (x)) {}
    F4 (float a, float b, float c, float d) noexcept : v (_mm_setr_ps (a, b, c, d)) {}
    static F4 load (const float* p) noexcept { return _mm_loadu_ps (p); }
    static F4 loadBack (const float* p) noexcept { const __m128 x = _mm_loadu_ps (p); return _mm_shuffle_ps (x, x, _MM_SHUFFLE (0, 1, 2, 3)); }      // p[3], p[2], p[1], p[0]
    void store (float* p) const noexcept { _mm_storeu_ps (p, v); }
    void storeBack (float* p) const noexcept { _mm_storeu_ps (p, _mm_shuffle_ps (v, v, _MM_SHUFFLE (0, 1, 2, 3))); }
    void storeRounded (int32_t* p) const noexcept { _mm_storeu_si128 (reinterpret_cast<__m128i*> (p), _mm_cvtps_epi32 (v)); }
    float first() const noexcept { return _mm_cvtss_f32 (v); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return _mm_add_ps (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) noexcept { return _mm_sub_ps (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) noexcept { return _mm_mul_ps (a.v, b.v); }
    friend F4 operator/ (F4 a, F4 b) noexcept { return _mm_div_ps (a.v, b.v); }
    friend F4 operator> (F4 a, F4 b) noexcept { return _mm_cmpgt_ps (a.v, b.v); }
    friend F4 operator< (F4 a, F4 b) noexcept { return _mm_cmplt_ps (a.v, b.v); }
    friend F4 operator>= (F4 a, F4 b) noexcept { return _mm_cmpge_ps (a.v, b.v); }
    friend F4 operator== (F4 a, F4 b) noexcept { return _mm_cmpeq_ps (a.v, b.v); }
    friend F4 operator& (F4 a, F4 b) noexcept { return _mm_and_ps (a.v, b.v); }
    friend F4 operator| (F4 a, F4 b) noexcept { return _mm_or_ps (a.v, b.v); }
    static F4 pick (F4 mask, F4 yes, F4 no) noexcept { return _mm_or_ps (_mm_and_ps (mask.v, yes.v), _mm_andnot_ps (mask.v, no.v)); }
    static F4 least (F4 a, F4 b) noexcept { return _mm_min_ps (a.v, b.v); }
    static F4 most (F4 a, F4 b) noexcept { return _mm_max_ps (a.v, b.v); }
    static F4 root (F4 a) noexcept { return _mm_sqrt_ps (a.v); }
    static F4 size (F4 a) noexcept { return _mm_and_ps (a.v, _mm_castsi128_ps (_mm_set1_epi32 (0x7fffffff))); }
    static F4 signOf (F4 a) noexcept { return _mm_and_ps (a.v, _mm_castsi128_ps (_mm_set1_epi32 ((int) 0x80000000u))); }
    static F4 withSign (F4 a, F4 sign) noexcept { return _mm_xor_ps (a.v, sign.v); }
    static F4 rounded (F4 a) noexcept { return _mm_cvtepi32_ps (_mm_cvtps_epi32 (a.v)); }
    static bool any (F4 mask) noexcept { return _mm_movemask_ps (mask.v) != 0; }
    static F4 powerOfTwo (F4 whole) noexcept { return _mm_castsi128_ps (_mm_slli_epi32 (_mm_add_epi32 (_mm_cvtps_epi32 (whole.v), _mm_set1_epi32 (127)), 23)); }
    // x = m * 2^e with m around 1 (0.707 to 1.414)
    static void split (F4 x, F4& m, F4& e) noexcept
    {
        const __m128i bits = _mm_castps_si128 (x.v), from = _mm_set1_epi32 (0x3f3504f3), k = _mm_srai_epi32 (_mm_sub_epi32 (bits, from), 23);
        e = _mm_cvtepi32_ps (k); m = _mm_castsi128_ps (_mm_sub_epi32 (bits, _mm_slli_epi32 (k, 23)));
    }
   #elif defined(__aarch64__)
    // the same on an ARM chip, instruction by instruction
    float32x4_t v;
    F4() noexcept : v (vdupq_n_f32 (0.0f)) {}
    F4 (float32x4_t x) noexcept : v (x) {}
    F4 (float x) noexcept : v (vdupq_n_f32 (x)) {}
    F4 (float a, float b, float c, float d) noexcept { const float x[4] { a, b, c, d }; v = vld1q_f32 (x); }
    static F4 load (const float* p) noexcept { return vld1q_f32 (p); }
    static F4 loadBack (const float* p) noexcept { return turned (vld1q_f32 (p)); }
    void store (float* p) const noexcept { vst1q_f32 (p, v); }
    void storeBack (float* p) const noexcept { vst1q_f32 (p, turned (v)); }
    void storeRounded (int32_t* p) const noexcept { vst1q_s32 (p, vcvtnq_s32_f32 (v)); }
    float first() const noexcept { return vgetq_lane_f32 (v, 0); }
    static float32x4_t turned (float32x4_t x) noexcept { x = vrev64q_f32 (x); return vextq_f32 (x, x, 2); }
    static uint32x4_t bits (F4 a) noexcept { return vreinterpretq_u32_f32 (a.v); }
    static F4 from (uint32x4_t x) noexcept { return vreinterpretq_f32_u32 (x); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return vaddq_f32 (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) noexcept { return vsubq_f32 (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) noexcept { return vmulq_f32 (a.v, b.v); }
    friend F4 operator/ (F4 a, F4 b) noexcept { return vdivq_f32 (a.v, b.v); }
    friend F4 operator> (F4 a, F4 b) noexcept { return from (vcgtq_f32 (a.v, b.v)); }
    friend F4 operator< (F4 a, F4 b) noexcept { return from (vcltq_f32 (a.v, b.v)); }
    friend F4 operator>= (F4 a, F4 b) noexcept { return from (vcgeq_f32 (a.v, b.v)); }
    friend F4 operator== (F4 a, F4 b) noexcept { return from (vceqq_f32 (a.v, b.v)); }
    friend F4 operator& (F4 a, F4 b) noexcept { return from (vandq_u32 (bits (a), bits (b))); }
    friend F4 operator| (F4 a, F4 b) noexcept { return from (vorrq_u32 (bits (a), bits (b))); }
    static F4 pick (F4 mask, F4 yes, F4 no) noexcept { return vbslq_f32 (bits (mask), yes.v, no.v); }
    static F4 least (F4 a, F4 b) noexcept { return vbslq_f32 (vcltq_f32 (a.v, b.v), a.v, b.v); }          // (the second one where either is no number, as on Intel's)
    static F4 most (F4 a, F4 b) noexcept { return vbslq_f32 (vcgtq_f32 (a.v, b.v), a.v, b.v); }
    static F4 root (F4 a) noexcept { return vsqrtq_f32 (a.v); }
    static F4 size (F4 a) noexcept { return vabsq_f32 (a.v); }
    static F4 signOf (F4 a) noexcept { return from (vandq_u32 (bits (a), vdupq_n_u32 (0x80000000u))); }
    static F4 withSign (F4 a, F4 sign) noexcept { return from (veorq_u32 (bits (a), bits (sign))); }
    static F4 rounded (F4 a) noexcept { return vcvtq_f32_s32 (vcvtnq_s32_f32 (a.v)); }
    static bool any (F4 mask) noexcept { return vmaxvq_u32 (bits (mask)) != 0; }
    static F4 powerOfTwo (F4 whole) noexcept { return vreinterpretq_f32_s32 (vshlq_n_s32 (vaddq_s32 (vcvtnq_s32_f32 (whole.v), vdupq_n_s32 (127)), 23)); }
    static void split (F4 x, F4& m, F4& e) noexcept
    {
        const int32x4_t b = vreinterpretq_s32_f32 (x.v), k = vshrq_n_s32 (vsubq_s32 (b, vdupq_n_s32 (0x3f3504f3)), 23);
        e = vcvtq_f32_s32 (k); m = vreinterpretq_f32_s32 (vsubq_s32 (b, vshlq_n_s32 (k, 23)));
    }
   #else
    std::array<float, 4> v {};
    F4() noexcept = default;
    F4 (float x) noexcept : v { x, x, x, x } {}
    F4 (float a, float b, float c, float d) noexcept : v { a, b, c, d } {}
    static F4 load (const float* p) noexcept { return { p[0], p[1], p[2], p[3] }; }
    static F4 loadBack (const float* p) noexcept { return { p[3], p[2], p[1], p[0] }; }
    void store (float* p) const noexcept { for (size_t i = 0; i < 4; ++i) p[i] = v[i]; }
    void storeBack (float* p) const noexcept { for (size_t i = 0; i < 4; ++i) p[3 - i] = v[i]; }
    void storeRounded (int32_t* p) const noexcept { for (size_t i = 0; i < 4; ++i) p[i] = (int32_t) std::lrint (v[i]); }
    float first() const noexcept { return v[0]; }
    template <class F> static F4 each (F4 a, F f) noexcept { for (auto& x : a.v) x = f (x); return a; }
    template <class F> static F4 both (F4 a, F4 b, F f) noexcept { for (size_t i = 0; i < 4; ++i) a.v[i] = f (a.v[i], b.v[i]); return a; }
    static uint32_t bits (float x) noexcept { uint32_t u; std::memcpy (&u, &x, 4); return u; }
    static float from (uint32_t u) noexcept { float x; std::memcpy (&x, &u, 4); return x; }
    static float yes (bool b) noexcept { return from (b ? 0xffffffffu : 0u); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x + y; }); }
    friend F4 operator- (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x - y; }); }
    friend F4 operator* (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x * y; }); }
    friend F4 operator/ (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x / y; }); }
    friend F4 operator> (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return yes (x > y); }); }
    friend F4 operator< (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return yes (x < y); }); }
    friend F4 operator>= (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return yes (x >= y); }); }
    friend F4 operator== (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return yes (x == y); }); }
    friend F4 operator& (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return from (bits (x) & bits (y)); }); }
    friend F4 operator| (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return from (bits (x) | bits (y)); }); }
    static F4 pick (F4 mask, F4 yes, F4 no) noexcept { F4 r; for (size_t i = 0; i < 4; ++i) r.v[i] = bits (mask.v[i]) != 0 ? yes.v[i] : no.v[i]; return r; }
    static F4 least (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x < y ? x : y; }); }
    static F4 most (F4 a, F4 b) noexcept { return both (a, b, [] (float x, float y) { return x > y ? x : y; }); }
    static F4 root (F4 a) noexcept { return each (a, [] (float x) { return std::sqrt (x); }); }
    static F4 size (F4 a) noexcept { return each (a, [] (float x) { return std::fabs (x); }); }
    static F4 signOf (F4 a) noexcept { return each (a, [] (float x) { return from (bits (x) & 0x80000000u); }); }
    static F4 withSign (F4 a, F4 sign) noexcept { return both (a, sign, [] (float x, float s) { return from (bits (x) ^ bits (s)); }); }
    static F4 rounded (F4 a) noexcept { return each (a, [] (float x) { return std::nearbyint (x); }); }
    static bool any (F4 mask) noexcept { for (float x : mask.v) if (bits (x) != 0) return true; return false; }
    static F4 powerOfTwo (F4 whole) noexcept { return each (whole, [] (float x) { return from ((uint32_t) ((int32_t) x + 127) << 23); }); }
    static void split (F4 x, F4& m, F4& e) noexcept
    {
        for (size_t i = 0; i < 4; ++i)
        {
            const int32_t b = (int32_t) bits (x.v[i]), k = (b - 0x3f3504f3) >> 23;
            e.v[i] = (float) k; m.v[i] = from ((uint32_t) (b - k * (1 << 23)));
        }
    }
   #endif
    F4& operator+= (F4 o) noexcept { return *this = *this + o; }
    F4& operator*= (F4 o) noexcept { return *this = *this * o; }
};

namespace quick
{
constexpr float kTurn = 6.2831853071795865f, kPi = 3.1415926535897932f;

// an angle, brought back to -pi .. pi
inline F4 wrapped (F4 a) noexcept { return a - F4 (kTurn) * F4::rounded (a * F4 (1.0f / kTurn)); }

// two to the power of x
inline F4 exp2 (F4 x) noexcept
{
    x = F4::least (F4 (126.0f), F4::most (F4 (-126.0f), x));
    const F4 n = F4::rounded (x), f = x - n;
    const F4 p = F4 (1.0f) + f * (F4 (0.693147181f) + f * (F4 (0.240226507f) + f * (F4 (0.0555041087f) + f * (F4 (0.00961812911f) + f * (F4 (0.00133335581f) + f * F4 (0.000154035304f))))));
    return p * F4::powerOfTwo (n);
}
// the logarithm to the base of two; x above zero
inline F4 log2 (F4 x) noexcept
{
    F4 m, e; F4::split (F4::most (x, F4 (1.0e-37f)), m, e);
    const F4 t = (m - F4 (1.0f)) / (m + F4 (1.0f)), s = t * t;
    return e + t * (F4 (2.88539008f) + s * (F4 (0.961796694f) + s * (F4 (0.577078016f) + s * (F4 (0.412198583f) + s * F4 (0.320598898f)))));
}
inline F4 exp (F4 x) noexcept { return quick::exp2 (x * F4 (1.44269504f)); }

inline F4 sineCore (F4 x) noexcept                                  // x in -pi/2 .. pi/2
{
    const F4 s = x * x;
    return x * (F4 (1.0f) - s * F4 (1.0f / 6.0f) * (F4 (1.0f) - s * F4 (1.0f / 20.0f) * (F4 (1.0f) - s * F4 (1.0f / 42.0f) * (F4 (1.0f) - s * F4 (1.0f / 72.0f)))));
}
// sine and cosine; x in -pi .. pi
inline void sinCos (F4 x, F4& sn, F4& cs) noexcept
{
    const F4 a = F4::size (x), half (0.5f * kPi);
    sn = F4::withSign (sineCore (F4::pick (a > half, F4 (kPi) - a, a)), F4::signOf (x));
    cs = sineCore (half - a);
}
inline F4 sin (F4 x) noexcept { F4 s, c; sinCos (wrapped (x), s, c); return s; }
inline F4 cos (F4 x) noexcept { return sineCore (F4 (0.5f * kPi) - F4::size (wrapped (x))); }

// The same to the last digit a float holds, for an oscillator that is turned by them thousands of times; x in -pi .. pi.
inline void sinCosFine (F4 x, F4& sn, F4& cs) noexcept
{
    const F4 q = F4::rounded (x * F4 (0.636619772f)), r = (x - q * F4 (1.57079637f)) + q * F4 (4.37113883e-8f), s = r * r;      // q quarter turns, and what is left
    const F4 a = r + r * s * (F4 (-1.6666654611e-1f) + s * (F4 (8.3321608736e-3f) + s * F4 (-1.9515295891e-4f)));
    const F4 b = F4 (1.0f) - F4 (0.5f) * s + s * s * (F4 (4.166664568298827e-2f) + s * (F4 (-1.388731625493765e-3f) + s * F4 (2.443315711809948e-5f)));
    const F4 one = q == F4 (1.0f), back = q == F4 (-1.0f), odd = one | back, two = F4::size (q) == F4 (2.0f), minus (-0.0f);
    sn = F4::withSign (F4::pick (odd, b, a), (two | back) & minus);
    cs = F4::withSign (F4::pick (odd, a, b), (two | one) & minus);
}

inline F4 atan2 (F4 y, F4 x) noexcept
{
    const F4 ax = F4::size (x), ay = F4::size (y), mx = F4::most (ax, ay), mn = F4::least (ax, ay);
    const F4 a = mn / F4::most (mx, F4 (1.0e-30f)), s = a * a;
    F4 r = a * (F4 (0.99997726f) + s * (F4 (-0.33262347f) + s * (F4 (0.19354346f) + s * (F4 (-0.11643287f) + s * (F4 (0.05265332f) + s * F4 (-0.01172120f))))));
    r = F4::pick (ay > ax, F4 (0.5f * kPi) - r, r);
    r = F4::pick (x < F4 (0.0f), F4 (kPi) - r, r);
    return F4::pick (mx < F4 (1.0e-30f), F4 (0.0f), F4::withSign (r, F4::signOf (y)));
}

// one at a time
inline float exp2 (float x) noexcept { return quick::exp2 (F4 (x)).first(); }
inline float log2 (float x) noexcept { return quick::log2 (F4 (x)).first(); }
inline float sin (float x) noexcept { return quick::sin (F4 (x)).first(); }
inline float cos (float x) noexcept { return quick::cos (F4 (x)).first(); }
} // namespace quick
} // namespace nb
