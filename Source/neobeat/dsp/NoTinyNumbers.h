// NeoBeat — numbers too small to hear, and up to a hundred times slower to work with than any other (a tail or a filter that
// has all but died away is full of them), are taken as nothing while this is alive. A host does it for the audio thread;
// a thread of our own that makes sound needs it too.
#pragma once

#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif
#include <cstdint>

namespace nb
{
class NoTinyNumbers
{
public:
   #if defined(__SSE__) || defined(_M_X64)
    NoTinyNumbers() noexcept : was (_mm_getcsr()) { _mm_setcsr (was | 0x8040u); }
    ~NoTinyNumbers() { _mm_setcsr (was); }
private:
    unsigned int was;
   #elif defined(__aarch64__)
    // an ARM chip, as in every Mac since the end of 2020: one bit of its own settings does it
    NoTinyNumbers() noexcept { asm volatile ("mrs %0, fpcr" : "=r" (was)); set (was | (uint64_t (1) << 24)); }
    ~NoTinyNumbers() { set (was); }
private:
    static void set (uint64_t to) noexcept { asm volatile ("msr fpcr, %0" : : "r" (to)); }
    uint64_t was;
   #else
    NoTinyNumbers() noexcept {}
   #endif
public:
    NoTinyNumbers (const NoTinyNumbers&) = delete;
    NoTinyNumbers& operator= (const NoTinyNumbers&) = delete;
};
} // namespace nb
